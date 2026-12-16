#include "WiFiService.h"
#include "ConfigManager.h"
#include "ConfigWeb.h"
#include "TimeService.h"
#include "SetupPortal.h"
#include <Preferences.h>
#include <WiFiManager.h>
#include <atomic>
#include <esp_wifi.h>

namespace WiFiService {
namespace {
std::atomic<Link> link{Link::Connecting};
char password[9];
char hotspot[sizeof("IcoDesk-FFFFFF")];
// Only this worker runs WiFiManager. The Arduino loop owns the display.
void connect(void*)
{
  // Reset before WiFiManager starts so an in-flight connection cannot re-save credentials.
  Preferences flags;
  if (flags.begin("icodesk", true))
  {
    const bool reset = flags.getBool("resetWifi", false);
    flags.end();
    if (reset)
    {
      wifi_config_t empty = {};
      const bool cleared = WiFi.mode(WIFI_STA) &&
          esp_wifi_set_storage(WIFI_STORAGE_FLASH) == ESP_OK &&
          esp_wifi_set_config(WIFI_IF_STA, &empty) == ESP_OK;
      const bool consumed = flags.begin("icodesk", false) && flags.remove("resetWifi");
      flags.end();
      if (!cleared || !consumed)
      {
        link = Link::ResetFailed;
        vTaskDelete(nullptr);
        return;
      }
    }
  }
  static WiFiManager manager;
  manager.setDebugOutput(false);
  manager.setConnectTimeout(15);
  manager.setSaveConnectTimeout(20);
  manager.setTitle(ConfigManager::current()["name"].as<const char*>());
  manager.setHostname(ConfigManager::current()["hostname"].as<const char*>());
  SetupPortal::attach(manager);
  manager.setAPCallback([](WiFiManager*) { link = Link::Portal; });
  snprintf(hotspot, sizeof(hotspot), "IcoDesk-%06lX", (unsigned long)(esp_random() & 0xFFFFFF));
  snprintf(password, sizeof(password), "%08lu", (unsigned long)(esp_random() % 100000000));
  if (manager.autoConnect(hotspot, password))
  {
    WiFi.setAutoReconnect(true);
    TimeService::begin();
    ConfigWeb::begin();
    link = Link::Online;
    unsigned long lastRetry = millis();
    for (;;)
    {
      ConfigWeb::update();
      delay(5);
      if (WiFi.status() == WL_CONNECTED)
        link = Link::Online;
      else
      {
        link = Link::Offline;
        if (millis() - lastRetry >= 20000)
        {
          WiFi.reconnect();
          lastRetry = millis();
        }
      }
    }
  }
  link = Link::Offline;
  vTaskDelete(nullptr);
}

}

Link status() { return link.load(); }
const char* name() { return hotspot; }
const char* passcode() { return password; }

bool requestReset()
{
  Preferences flags;
  const bool saved = flags.begin("icodesk", false) && flags.putBool("resetWifi", true);
  flags.end();
  return saved;
}

void begin()
{
  if (xTaskCreate(connect, "wifiSetup", 12288, nullptr, 1, nullptr) != pdPASS)
    link = Link::Offline;
}
}
