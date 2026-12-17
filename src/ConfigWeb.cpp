#include "ConfigWeb.h"
#include "PinPrompt.h"
#include "Trial.h"
#include "LayoutStore.h"
#include "LiveSocket.h"
#include "Display.h"
#include "ModuleManager.h"
#include "RandomUtils.h"
#include <esp_rom_crc.h>
#include "ConfigManager.h"
#include "ConfigSchema.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>
#include "generated/ConfigPage.h"

namespace ConfigWeb {
namespace {
WebServer server(80);
char code[7];
char sessionKey[33];
constexpr char firmwareTarget[] = "IcoDesk-ESP32-1536-v1";
bool restarting = false;
unsigned long savedAt = 0;
unsigned long lastFailure = 0;
bool failed = false;
PinPrompt prompt;
bool displayActive = false;
SemaphoreHandle_t displayMutex = nullptr;
wifi_ps_type_t previousSleep = WIFI_PS_NONE;
unsigned long lastFrame = 0;

void reply(int status, const String& body)
{
  server.sendHeader("Cache-Control", "no-store");
  server.send(status, "application/json", body);
}

void systemStatus()
{
  // Image verification walks flash. Do it once, not on every poll.
  static const uint32_t imageSize = ESP.getSketchSize();
  const auto* app = esp_ota_get_running_partition();
  StaticJsonDocument<768> stats;
  stats["version"] = "0.9.10";
  stats["target"] = firmwareTarget;
  stats["address"] = app ? app->address : 0;
  stats["build"] = __DATE__ " " __TIME__;
  stats["uptime"] = uint32_t(esp_timer_get_time() / 1000000LL);
  stats["rssi"] = WiFi.RSSI();
  stats["image"] = imageSize;
  stats["slot"] = app ? app->size : 0;
  stats["flash"] = ESP.getFlashChipSize();
  stats["free"] = ESP.getFreeHeap();
  stats["minimum"] = ESP.getMinFreeHeap();
  stats["largest"] = ESP.getMaxAllocHeap();
  stats["heap"] = ESP.getHeapSize();
  if (ConfigManager::storageReady())
  {
    stats["fsSize"] = LittleFS.totalBytes();
    stats["fsUsed"] = LittleFS.usedBytes();
  }
  String json;
  serializeJson(stats, json);
  reply(200, json);
}

void expirePrompt()
{
  if (prompt.expire(millis())) ModuleManager::requestPinScreen(false);
}

void pinDisplay()
{
  expirePrompt();
  const String id = server.header("X-IcoDesk-Dialog");
  if (id.length() != 32) return reply(400, "{}");
  const auto action = server.arg("plain");
  if (action == "open") {
    if (!prompt.open(id.c_str(),millis())) return reply(429, "{}");
    ModuleManager::requestPinScreen(true);
  } else if (action == "close") {
    if (prompt.close(id.c_str(),millis())) ModuleManager::requestPinScreen(false);
  } else return reply(400, "{}");
  reply(200, "{}");
}

int authError(bool allowSession = true)
{
  if (allowSession && server.hasHeader("X-IcoDesk-Session"))
    return server.header("X-IcoDesk-Session") == sessionKey ? 0 : 403;
  if (failed && millis() - lastFailure < 3000)
    return 429;
  if (server.header("X-IcoDesk-Pin") != code)
  {
    failed = true;
    lastFailure = millis();
    return 403;
  }
  failed = false;
  prompt.authenticated();
  ModuleManager::requestPinScreen(false);
  return 0;
}

}

bool applyDesign(const String& design)
{
  // Only an editing tab renews its RAM-only colors. A lost connection expires
  // automatically in the display loop, even if the web task is busy.
  if (design == "reset") ModuleManager::previewColors(nullptr);
  else if (design.length()) {
    if (design.length() != 28) return false;
    unsigned int palette[4];
    for (size_t i = 0; i < 4; ++i) {
      const String hex = design.substring(i * 7, i * 7 + 7);
      if (!ModuleSettings::color(hex.c_str())) return false;
      palette[i] = RandomUtils::convertHexStringTo16BitColor(hex.c_str());
    }
    ModuleManager::previewColors(palette);
  }
  return true;
}

void unlockDisplay() { xSemaphoreGive(displayMutex); }

const uint8_t* captureDisplay(size_t& size, int* targetDirection)
{
  if (!displayMutex || !xSemaphoreTake(displayMutex, pdMS_TO_TICKS(700))) return nullptr;
  if (!displayActive) {
    // Avoid waiting for the next Wi-Fi beacon on every frame request.
    previousSleep = WiFi.getSleep();
    if (previousSleep != WIFI_PS_NONE) WiFi.setSleep(false);
    displayActive = true;
  }
  lastFrame = millis();
  auto image = Display::snapshot(size, targetDirection);
  if (!image) unlockDisplay();
  return image;
}

namespace {
void displayFrame()
{
  if (int status = authError()) return reply(status, "{}");
  if (!applyDesign(server.header("X-IcoDesk-Colors"))) return reply(400, "{}");
  size_t size = 0;
  auto image = captureDisplay(size);
  if (!image) return reply(503, "{}");
  struct Release { ~Release() { unlockDisplay(); } } release;
  String id(esp_rom_crc32_le(0, image, size), HEX);
  server.sendHeader("Cache-Control", "no-store");
  if (server.arg("since") == id) return server.send(204);
  server.sendHeader("X-Frame-Id", id);
  if (!server.hasHeader("X-IcoDesk-Session"))
    server.sendHeader("X-IcoDesk-Session", sessionKey);
  server.send_P(200, "application/octet-stream", reinterpret_cast<const char*>(image), size);
}

void displayInput()
{
  if (int status = authError()) return reply(status, "{}");
  const String action = server.arg("plain");
  const int input = action == "left" ? -1 : action == "right" ? 1 : action == "tap" ? 2 : 0;
  if (!input) return reply(400, "{}");
  if (!ModuleManager::remoteInput(input)) return reply(409, "{}");
  reply(202, "{}");
}

// WebServer parses a complete multipart request within one handleClient call.
struct FirmwareUpload {
  const esp_partition_t* slot = nullptr;
  esp_ota_handle_t handle = 0;
  size_t expected = 0, written = 0, matched = 0;
  int error = 0;
  bool active = false, complete = false, compatible = false;

  void receive()
  {
    auto& file = server.upload();
    if (error) return;
    if (file.status == UPLOAD_FILE_START)
    {
      error = authError(false);
      if (error) return;
      if (slot || file.name != "firmware") { error = 400; return; }
      slot = esp_ota_get_next_update_partition(nullptr);
      if (!slot || slot->size != 0x180000) { error = 409; return; }
      expected = server.header("X-Firmware-Size").toInt();
      if (expected < 288 || expected > slot->size) error = 413;
    }
    else if (file.status == UPLOAD_FILE_WRITE)
    {
      const size_t n = file.currentSize;
      if (!slot || complete || n > expected - written) { error = 400; return; }
      if (!n) return;
      if (!active)
      {
        if (file.buf[0] != 0xe9) { error = 422; return; }
        if (esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &handle) != ESP_OK)
        { error = 500; return; }
        active = true;
      }
      // Compatibility hint across chunk boundaries, not a signature.
      for (size_t i = 0; i < n && !compatible; ++i)
      {
        matched = file.buf[i] == firmwareTarget[matched] ? matched + 1 :
                  (file.buf[i] == firmwareTarget[0] ? 1 : 0);
        compatible = matched == sizeof(firmwareTarget) - 1;
      }
      if (esp_ota_write(handle, file.buf, n) != ESP_OK) { error = 500; return; }
      written += n;
    }
    else if (file.status == UPLOAD_FILE_END) complete = true;
    else error = 400;
  }

  void finish()
  {
    if (error) return reply(error, "{}");
    if (!active || !complete || written != expected || !compatible) return reply(422, "{}");
    active = false; // esp_ota_end releases the handle even on validation failure.
    if (esp_ota_end(handle) != ESP_OK) return reply(422, "{}");
    if (esp_ota_set_boot_partition(slot) != ESP_OK) return reply(500, "{}");
    reply(200, "{}");
    savedAt = millis();
    restarting = true;
  }
};
FirmwareUpload firmware;

void save()
{
  if (int status = authError()) return reply(status, "{}");
  const String& body = server.arg("plain");
  if (body.length() > ConfigSchema::capacity) return reply(413, "{}");
  DynamicJsonDocument doc(ConfigSchema::capacity);
  if (deserializeJson(doc, body)) return reply(400, "{}");
  // A tab still running the older UI omits both fields on save.
  const auto current = ConfigManager::current();
  if (!doc.containsKey("body") && !doc.containsKey("ring") && current.containsKey("body")) {
    doc["body"] = current["body"].as<String>();
    doc["ring"] = current["ring"].as<String>();
  }
  if (doc.overflowed() || !ConfigSchema::valid(doc.as<JsonObjectConst>())) return reply(400, "{}");
  if (!Layout::referencesValid(doc.as<JsonObjectConst>())) return reply(400, "{}");
  if (!ConfigManager::save(doc.as<JsonObjectConst>())) return reply(500, "{}");
  Layout::collect(doc.as<JsonObjectConst>(),current);
  const bool reboot = ConfigManager::current()["hostname"] != doc["hostname"];
  if (!reboot) ConfigManager::applyFromWeb(doc);
  reply(200, reboot ? "{\"restart\":true}" : "{\"restart\":false}");
  if (reboot)
  {
    savedAt = millis();
    restarting = true;
  }
}
}

const char* pin() { return code; }

void begin()
{
  for (int i = 0; i < 4; ++i)
    snprintf(sessionKey + i * 8, 9, "%08lx", (unsigned long)esp_random());
  snprintf(code, sizeof(code), "%06lu", (unsigned long)(esp_random() % 1000000));
  const char* host = ConfigManager::current()["hostname"].as<const char*>();
  if (MDNS.begin(host)) MDNS.addService("http", "tcp", 80);
  else Serial.println("mDNS unavailable, use the IP address");
  const char* headers[] = {"X-IcoDesk-Pin", "X-Firmware-Size", "X-IcoDesk-Session", "X-IcoDesk-Colors", "X-IcoDesk-Dialog"};
  server.collectHeaders(headers, 5);
  server.on("/", HTTP_GET, [] {
    server.sendHeader("Cache-Control", "no-store");
    server.sendHeader("X-Frame-Options", "DENY");
    server.sendHeader("Content-Encoding", "gzip");
    server.send_P(200, "text/html; charset=utf-8",
                  reinterpret_cast<const char*>(configPage), sizeof(configPage));
  });
  server.on("/api/system", HTTP_GET, systemStatus);
  server.on("/api/pin-display", HTTP_POST, pinDisplay);
  server.on("/api/display", HTTP_GET, displayFrame);
  server.on("/api/display", HTTP_POST, displayInput);
  server.on("/api/trial", HTTP_POST, [] {
    if (int status = authError()) return reply(status, "{}");
    const String& body = server.arg("plain");
    if (body.length() > Trial::capacity) return reply(413, R"({"error":"size"})");
    DynamicJsonDocument doc(0);
    // The previous frame's document stays alive until the new draft validates.
    size_t budget = std::min<size_t>(Trial::capacity, 512 + 2 * body.length());
    for (;;) {
      doc = DynamicJsonDocument(budget);
      if (!doc.capacity()) return reply(503, R"({"error":"allocation"})");
      auto error = deserializeJson(doc, body);
      if (!error) break;
      if (error != DeserializationError::NoMemory) return reply(400, R"({"error":"json"})");
      if (budget == Trial::capacity) return reply(413, R"({"error":"complexity"})");
      doc = DynamicJsonDocument(0);
      budget = std::min<size_t>(Trial::capacity, budget * 2);
    }
    doc.shrinkToFit(); // May relocate strings. Extract request references afterwards.
    Trial::Request request{};
    if (!Trial::parse(doc.as<JsonObjectConst>(), request))
      return reply(400, R"({"error":"schema"})");
    request.document=&doc;
    reply(ModuleManager::submitTrial(request), "{}");
  });
  server.on("/api/layout", HTTP_POST, [] {
    if (int status=authError()) return reply(status,"{}");
    const String& body=server.arg("plain");
    if (body.length()>Layout::bytes) return reply(413,"{}");
    DynamicJsonDocument doc(Layout::pool);
    if (deserializeJson(doc,body) || !Layout::valid(doc.as<JsonObjectConst>())) return reply(400,"{}");
    String id=Layout::digest(body);
    if (const char* reason=Layout::store(body,id))
      return reply(507,String("{\"stage\":\"")+reason+"\"}");
    reply(200,String("{\"key\":\"")+id+"\"}");
  });
  server.on("/api/layout", HTTP_GET, [] {
    String id=server.arg("key");
    if (!Layout::hash(id.c_str()) || !Layout::referenced(ConfigManager::current(),id.c_str()))
      return reply(404,"{}");
    File file=LittleFS.open(Layout::path(id.c_str()),"r");
    if (!file || file.size()>Layout::bytes) return reply(404,"{}");
    String raw=Layout::readFile(file);
    if (Layout::digest(raw)!=id) return reply(500,"{}");
    reply(200,raw);
  });
  server.on("/api/modules", HTTP_GET, [] {
    DynamicJsonDocument catalog(4096);
    auto list = catalog.to<JsonArray>();
    for (const auto& def : ModuleSettings::registry)
      def.describe(list.createNestedObject());
    if (catalog.overflowed()) return reply(500, "{}");
    String json;
    serializeJson(catalog, json);
    reply(200, json);
  });
  server.on("/api/config", HTTP_GET, [] {
    String json;
    serializeJson(ConfigManager::current(), json);
    reply(200, json);
  });
  server.on("/api/config", HTTP_PUT, save);
  server.on("/api/firmware", HTTP_POST, [] { firmware.finish(); }, [] { firmware.receive(); });
  server.begin();
  displayMutex = xSemaphoreCreateMutex();
  if (displayMutex) LiveSocket::begin(sessionKey);
}

void update()
{
  if (!restarting)
  {
    expirePrompt();
    server.handleClient();
    LiveSocket::update();
    if (displayMutex && xSemaphoreTake(displayMutex, 0)) {
      if (displayActive && !LiveSocket::active() && millis() - lastFrame > 3000 && Display::releaseSnapshot()) {
        if (previousSleep != WIFI_PS_NONE) WiFi.setSleep(previousSleep);
        displayActive = false;
      }
      unlockDisplay();
    }
    if (firmware.active) esp_ota_abort(firmware.handle);
    firmware = FirmwareUpload{};
  }
  else if (millis() - savedAt >= 1200) ESP.restart();
}
}
