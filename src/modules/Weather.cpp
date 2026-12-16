#include "Weather.h"
#include "WeatherData.h"
#include "WeatherRoots.h"
#include "IcoMod.h"
#include "Display.h"
#include "TimeService.h"
#include "WiFiService.h"
#include <esp_http_client.h>
#include <esp_tls.h>
#include <mbedtls/x509_crt.h>

namespace {
using namespace WeatherData;
constexpr unsigned long interval = 15UL * 60 * 1000;
struct Snapshot {
  uint32_t generation;
  Reading data;
  unsigned long received;
  bool available;
  bool failed;
};
QueueHandle_t mailbox;
uint32_t activeWeather = 0;
struct Request {
  uint32_t generation;
  char url[256];
};
QueueHandle_t requests;

esp_err_t logTlsError(esp_http_client_event_t* event)
{
  if (event->event_id != HTTP_EVENT_DISCONNECTED || !event->data) return ESP_OK;

  int code = 0, flags = 0;
  const auto error = esp_tls_get_and_clear_last_error(
      static_cast<esp_tls_error_handle_t>(event->data), &code, &flags);
  if (error == ESP_OK && !code && !flags) return ESP_OK;

  Serial.printf("Weather: TLS %s, mbedTLS=%s0x%04X, verify=0x%08X\n",
                esp_err_to_name(error), code < 0 ? "-" : "", unsigned(abs(code)), unsigned(flags));
  if (flags) {
    char details[512];
    if (mbedtls_x509_crt_verify_info(details, sizeof(details), "Weather: ", flags) > 0)
      Serial.print(details);
  } else if (abs(code) == -MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) {
    Serial.println("Weather: certificate verification failed, no verification flags available");
  }
  return ESP_OK;
}

bool download(const char* url, Reading& data)
{
  const time_t now = time(nullptr);
  struct tm utc = {};
  char timestamp[24] = {};
  const bool valid = gmtime_r(&now, &utc) &&
                     strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &utc);
  Serial.printf("Weather: UTC=%s, NTP sync since boot=%s\n",
                valid ? timestamp : "unknown", TimeService::syncedSinceBoot() ? "yes" : "no");
  esp_http_client_config_t options = {};
  options.event_handler = logTlsError;
  options.url = url;
  options.cert_pem = weatherRoots;
  options.timeout_ms = 9000;
  options.user_agent = "IcoDesk/1.0";
  auto client = esp_http_client_init(&options);
  if (!client) {
    Serial.printf("Weather: HTTP init failed, free=%u largest=%u\n", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    return false;
  }
  char body[2048];
  int length = 0;
  const auto error = esp_http_client_open(client, 0);
  const auto headers = error == ESP_OK ? esp_http_client_fetch_headers(client) : -1;
  const int status = headers >= 0 ? esp_http_client_get_status_code(client) : 0;
  if (status == 200)
    length = esp_http_client_read_response(client, body, sizeof(body));
  if (length <= 0 || length >= (int)sizeof(body))
    Serial.printf("Weather: open=%s headers=%d HTTP=%d bytes=%d free=%u largest=%u\n",
                  esp_err_to_name(error), int(headers), status, length,
                  ESP.getFreeHeap(), ESP.getMaxAllocHeap());
  esp_http_client_cleanup(client);
  if (length <= 0 || length >= (int)sizeof(body)) return false;
  StaticJsonDocument<1536> doc;
  const auto jsonError = deserializeJson(doc, body, length);
  if (jsonError) {
    Serial.printf("Weather: JSON %s (%d bytes)\n", jsonError.c_str(), length);
    return false;
  }
  if (parse(doc.as<JsonObjectConst>(), data)) return true;
  Serial.println("Weather: unexpected forecast data");
  return false;
}

void pollWeather(void*)
{
  Snapshot latest = {};
  Request request = {};
  TickType_t wait = portMAX_DELAY;
  for (;;)
  {
    if (xQueueReceive(requests, &request, wait) == pdTRUE)
    {
      latest = {};
      latest.generation = request.generation;
    }
    if (!request.url[0]) { wait = portMAX_DELAY; continue; }
    if (WiFiService::status() != WiFiService::Link::Online || !TimeService::ready(time(nullptr)))
    {
      wait = pdMS_TO_TICKS(1000);
      continue;
    }
    latest.failed = !download(request.url, latest.data);
    if (!latest.failed)
    {
      latest.received = millis();
      latest.available = true;
    }
    else Serial.println("Weather: request failed, retrying in one minute");
    xQueueOverwrite(mailbox, &latest);
    wait = pdMS_TO_TICKS(latest.failed ? 60000UL : interval);
  }
}

void icon(Sky sky, bool night)
{
  const uint16_t ink = colors[1], accent = colors[2];
  if (sky == Clear || sky == Mixed)
  {
    int x = sky == Clear ? 64 : 48;
    tft.fillCircle(x, 57, 14, accent);
    if (night) tft.fillCircle(x+6, 51, 12, colors[0]);
    else for (int i=0; i<8; ++i)
    {
      float a = i * PI / 4;
      tft.drawLine(x+18*cos(a),57+18*sin(a),x+23*cos(a),57+23*sin(a),accent);
    }
    if (sky == Clear) return;
  }
  if (sky == Fog)
  {
    for (int i=0; i<4; ++i) tft.fillRoundRect(35+(i%2)*8, 45+i*9, 50, 4, 2, ink);
    return;
  }
  tft.fillCircle(49, 61, 10, ink);
  tft.fillCircle(63, 53, 14, ink);
  tft.fillCircle(79, 60, 11, ink);
  tft.fillRect(49, 58, 30, 14, ink);
  if (sky == Storm)
  {
    tft.fillTriangle(64,65,57,78,68,78,accent);
    tft.fillTriangle(62,74,72,74,61,88,accent);
  }
  for (int x=51; x<=79; x+=14)
  {
    if (sky == Rain) tft.drawLine(x,76,x-4,85,accent);
    if (sky == Snow) tft.fillCircle(x,80,2,accent);
  }
}

class WeatherScreen : public IcoMod {
  String city;
  bool forecast;
  bool redraw = true;
  unsigned long checked = 0;
  Snapshot cached = {};
  String footer;
  Request request = {};

public:
  void configure(JsonObjectConst settings)
  {
    const auto place = settings["location"];
    city = place["name"].as<const char*>();
    city.replace("ü","ue"); city.replace("ö","oe"); city.replace("ä","ae");
    city.replace("Ü","Ue"); city.replace("Ö","Oe"); city.replace("Ä","Ae"); city.replace("ß","ss");
    if (city.length() > 20) city = city.substring(0,17) + "...";
    forecast = settings["forecast"].as<bool>();
    Request next = {};
    snprintf(next.url, sizeof(next.url),
      "https://api.open-meteo.com/v1/forecast?latitude=%.5f&longitude=%.5f"
      "&current=temperature_2m,weather_code,is_day&daily=weather_code,temperature_2m_min,temperature_2m_max"
      "&timezone=auto&forecast_days=2",
      place["latitude"].as<double>(), place["longitude"].as<double>());
    if (!requests)
    {
      mailbox = xQueueCreate(1, sizeof(Snapshot));
      requests = xQueueCreate(1, sizeof(Request));
      if (!mailbox || !requests || xTaskCreate(pollWeather, "weather", 12288, nullptr, 1, nullptr) != pdPASS)
      {
        if (mailbox) vQueueDelete(mailbox);
        if (requests) vQueueDelete(requests);
        mailbox = requests = nullptr;
        return;
      }
    }
    if (!strcmp(request.url, next.url)) return;
    next.generation = request.generation + 1;
    request = next;
    activeWeather = next.generation;
    cached = {};
    xQueueOverwrite(requests, &request);
  }

  void deactivate() override
  {
    request.url[0] = 0;
    activeWeather = 0;
    cached = {};
    if (requests) xQueueOverwrite(requests, &request);
  }

  void initialize() override { redraw = true; refresh(); }
  void onClick() override { forecast = !forecast; initialize(); }
  void refresh() override
  {
    const auto now = millis();
    if (!redraw && now - checked < 1000) return;
    checked = now;
    Snapshot incoming;
    if (mailbox && xQueuePeek(mailbox, &incoming, 0) == pdTRUE &&
        incoming.generation == request.generation && (cached.generation != incoming.generation ||
        cached.received != incoming.received || cached.failed != incoming.failed))
    {
      cached = incoming;
      redraw = true;
    }
    const bool online = WiFiService::status() == WiFiService::Link::Online;
    const auto age = (millis() - cached.received) / 60000UL;
    String status;
    if (!mailbox) status = "Speicher fehlt";
    else if (!cached.available)
      status = !online ? "WLAN fehlt" : !TimeService::ready(time(nullptr)) ? "Warte auf Zeit" :
               cached.failed ? "Abruf fehlgeschlagen" : "Lade Wetter ...";
    else if (!online || cached.failed || age >= 16)
      status = String(online ? "Alt: " : "Offline: ") + String(age) + " min";
    else status = "Open-Meteo";
    if (!redraw && status == footer) return;
    footer = status;
    redraw = false;
    tft.fillScreen(colors[0]);
    line(city, 5, city.length() <= 10 ? 2 : 1);
    const auto& d = cached.data;
    const bool stale = cached.available && status != "Open-Meteo";
    String heading = forecast ? "Morgen" : "Jetzt";
    if (stale) heading = forecast ? String(d.tomorrow+8)+"."+String(d.tomorrow+5).substring(0,2)+"." : "Letzter Wert";
    line(heading, 25, 1, 2);
    if (!cached.available) { line("--", 68, 3); line(status, 110); return; }
    const Sky state = sky(forecast ? d.nextCode : d.nowCode);
    icon(state, !forecast && d.night);
    const char* labels[] = {"Klar","Wolkig","Bedeckt","Nebel","Regen","Schnee","Gewitter"};
    line(labels[state], 91);
    String temp = forecast ? String(lround(d.low))+" / "+String(lround(d.high)) : String(d.current,1);
    temp += " C";
    const int scale = temp.length() > 10 ? 1 : forecast || temp.length() > 7 ? 2 : 3;
    line(temp, 109, scale);
    tft.drawCircle(64 + (int(temp.length()) * 3 - 10) * scale, 109 + scale, scale, colors[1]);
    line(status, 146, 1, 2);
  }
};
}

bool WeatherData::latest(Reading& out)
{
  Snapshot value;
  if (!activeWeather || !mailbox || xQueuePeek(mailbox,&value,0)!=pdTRUE ||
      value.generation!=activeWeather || !value.available) return false;
  out=value.data;
  return true;
}

IcoMod* ModuleSettings::Weather::create(JsonObjectConst params)
{
  static WeatherScreen screen;
  screen.configure(params);
  return &screen;
}
