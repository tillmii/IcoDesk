#include "LiveSocket.h"
#include "Display.h"
#include <atomic>
#include <esp_http_server.h>
#include <lwip/sockets.h>

namespace LiveSocket {
namespace {
const char* key;
httpd_handle_t server = nullptr;
constexpr size_t frameSize = 10273;
constexpr int clients = 2;
std::atomic<bool> pending{false};
std::atomic<unsigned long> lastContact{0};
std::atomic<bool> connected{false};

// Allocated on authentication and freed by HTTPD when the socket closes.
struct Stream {
  unsigned long contact;
  uint32_t version;
  unsigned inFlight;
  bool initialized;
  uint8_t previous[frameSize];
};

// Only the HTTPD worker uses this buffer. A packet starts with a format
// byte (0 raw, 1 RLE, 2 XOR-RLE) and the signed module direction.
uint8_t packet[frameSize + 2];

size_t encode(const uint8_t* src, const uint8_t* base, size_t limit, uint8_t* dst)
{
  auto byteAt = [&](size_t i) -> uint8_t { return base ? src[i] ^ base[i] : src[i]; };
  size_t written = 0;
  for (size_t i = 0; i < frameSize;) {
    if (written + 2 >= limit) return limit;
    const uint8_t value = byteAt(i++);
    uint8_t count = 1;
    while (i < frameSize && count < 255 && byteAt(i) == value) { ++count; ++i; }
    if (dst) { dst[written] = count; dst[written+1] = value; }
    written += 2;
  }
  return written;
}

esp_err_t sendImage(int fd, Stream& stream, const uint8_t* image, int direction)
{
  if (stream.initialized && !memcmp(image, stream.previous, frameSize)) return ESP_OK;
  auto payload = packet + 2;
  size_t length = encode(image, nullptr, frameSize, payload);
  packet[0] = 1;
  if (stream.initialized && encode(image, stream.previous, length, nullptr) < length) {
    length = encode(image, stream.previous, length, payload);
    packet[0] = 2;
  }
  if (length == frameSize) {
    packet[0] = 0;
    memcpy(payload, image, length);
  }
  packet[1] = stream.initialized && image[frameSize-1] != stream.previous[frameSize-1]
      ? uint8_t(direction) : 0;
  memcpy(stream.previous, image, frameSize);
  stream.initialized = true;
  ++stream.inFlight;
  httpd_ws_frame_t frame = {};
  frame.type = HTTPD_WS_TYPE_BINARY;
  frame.payload = packet;
  frame.len = length + 2;
  return httpd_ws_send_frame_async(server, fd, &frame);
}

// Run in the HTTPD task so sockets cannot be recycled during a push.
void push(void*)
{
  int fds[clients];
  size_t count = clients;
  if (httpd_get_client_list(server, &count, fds) != ESP_OK) count = 0;
  const auto revision = Display::revision();
  for (size_t i = 0; i < count; ++i) {
    const int fd = fds[i];
    if (httpd_ws_get_fd_info(server, fd) != HTTPD_WS_CLIENT_WEBSOCKET) continue;
    auto stream = static_cast<Stream*>(httpd_sess_get_ctx(server, fd));
    if (!stream || millis() - stream->contact > 4000 || stream->inFlight >= 2 ||
        (stream->initialized && stream->version == revision)) continue;
    size_t size = 0;
    int direction = 0;
    auto image = ConfigWeb::captureDisplay(size, &direction);
    if (!image) continue;
    stream->version = revision;
    const auto result = size == frameSize ? sendImage(fd, *stream, image, direction) : ESP_FAIL;
    ConfigWeb::unlockDisplay();
    if (result != ESP_OK) httpd_sess_trigger_close(server, fd);
  }
  pending.store(false);
}

esp_err_t handle(httpd_req_t* req)
{
  if (req->method == HTTP_GET) {
    const int enabled = 1;
    setsockopt(httpd_req_to_sockfd(req), IPPROTO_TCP, TCP_NODELAY, &enabled, sizeof(enabled));
    return ESP_OK;
  }
  uint8_t command[61] = {};
  httpd_ws_frame_t input = {};
  input.payload = command;
  if (httpd_ws_recv_frame(req, &input, sizeof(command)-1) != ESP_OK ||
      input.type != HTTPD_WS_TYPE_TEXT) return ESP_FAIL;
  auto stream = static_cast<Stream*>(req->sess_ctx);
  if (stream && input.len == 1 && command[0] == '+') {
    if (stream->inFlight) --stream->inFlight;
    return ESP_OK;
  }
  if (input.len < 32 || input.len > 60 || memcmp(command, key, 32) ||
      strlen(reinterpret_cast<char*>(command)) != input.len) return ESP_FAIL;
  if (!stream) {
    req->sess_ctx = stream = static_cast<Stream*>(calloc(1, sizeof(Stream)));
    if (!stream) return ESP_FAIL;
  }
  if (!ConfigWeb::applyDesign(reinterpret_cast<char*>(command + 32))) return ESP_FAIL;
  stream->contact = millis();
  lastContact.store(stream->contact);
  connected.store(true);
  uint8_t pong = 0;
  httpd_ws_frame_t reply = {};
  reply.type = HTTPD_WS_TYPE_BINARY;
  reply.payload = &pong;
  reply.len = 1;
  return httpd_ws_send_frame(req, &reply);
}
}

bool active() { return connected.load() && millis() - lastContact.load() < 4000; }

void update()
{
  static unsigned long last = 0;
  if (!server || !active() || millis()-last < 33 || pending.exchange(true)) return;
  last = millis();
  if (httpd_queue_work(server, push, nullptr) != ESP_OK) pending.store(false);
}

void begin(const char* sessionKey)
{
  key = sessionKey;
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 81;
  config.max_open_sockets = clients;
  config.lru_purge_enable = true;
  config.stack_size = 6144;
  config.recv_wait_timeout = config.send_wait_timeout = 2;
  httpd_uri_t route = {};
  route.uri = "/api/stream";
  route.method = HTTP_GET;
  route.is_websocket = true;
  route.handler = handle;
  if (httpd_start(&server, &config) != ESP_OK || httpd_register_uri_handler(server, &route) != ESP_OK) {
    if (server) httpd_stop(server);
    server = nullptr;
    Serial.println("Display: WebSocket unavailable, using HTTP");
  }
}
}
