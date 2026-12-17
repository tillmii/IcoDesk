#include "WifiScreen.h"
#include "Display.h"
#include "ConfigWeb.h"
#include "ConfigManager.h"
#include <WiFi.h>
#include <qrcode.h>
#include "Encoder.h"

using WiFiService::Link;

static void drawWifiQr(esp_qrcode_handle_t code)
{
  const int size = esp_qrcode_get_size(code);
  const int scale = 112 / (size + 8); // Four white modules on each side.
  const int left = (128 - size * scale) / 2;
  const int top = (112 - size * scale) / 2;
  tft.fillRect(8, 0, 112, 112, ST77XX_WHITE);
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x)
      if (esp_qrcode_get_module(code, x, y))
        tft.fillRect(left + x * scale, top + y * scale, scale, scale, ST77XX_BLACK);
}

void WifiScreen::showPin()
{
  tft.fillScreen(colors[0]);
  // Six 15 × 35 glyphs, centered with a small gap between the two triples.
  tft.setFont(nullptr);
  const char* pin = ConfigWeb::pin();
  for (int i = 0; i < 6; ++i)
    tft.drawChar(7 + 19*i + (i >= 3 ? 4 : 0), 62, pin[i], colors[1], colors[0], 3, 5);
}

void WifiScreen::initialize()
{
  shown = WiFiService::status();
  tft.fillScreen(colors[0]);
  if (shown == Link::Portal)
  {
    const char* hotspot = WiFiService::name();
    const char* password = WiFiService::passcode();
    char payload[64];
    snprintf(payload, sizeof(payload), "WIFI:T:WPA;S:%s;P:%s;;", hotspot, password);
    esp_qrcode_config_t qr = {drawWifiQr, 3, ESP_QRCODE_ECC_MED};
    if (esp_qrcode_generate(&qr, payload) != ESP_OK)
      line("Mit Handy verbinden", 52);
    line(hotspot, 116, 1, 2);
    line(String("Passwort: ") + password, 131);
    line("192.168.4.1", 146, 1, 2);
    return;
  }
  line("WLAN", 12, 2, 2);
  if (shown == Link::Online)
  {
    String host = String(ConfigManager::current()["hostname"].as<const char*>()) + ".local";
    line(host.length() <= 21 ? host : String("Verbunden"), 42);
    line(WiFi.localIP().toString(), 62, 1, 2);
    line("Speicher-PIN", 89);
    line(ConfigWeb::pin(), 105, 2);
  }
  else if (shown == Link::ResetFailed) line("Reset fehlgeschlagen", 74, 1, 3);
  else line(shown == Link::Connecting ? "Verbinde..." : "Offline", 74);
  line("Reset: 5 s halten", 140);
}
void WifiScreen::refresh() { if (shown != WiFiService::status()) initialize(); }

bool WifiScreen::handleButton(bool active, bool down)
{
  static bool wasDown = false;
  static bool holding = false;
  static unsigned long start;
  static int drawn;
  if (down && !wasDown && active)
  {
    holding = true;
    start = millis();
    drawn = -1;
  }
  wasDown = down;
  if (!holding) return false;
  if (!down || !active)
  {
    holding = false;
    if (active) onClick();
    return false;
  }
  const unsigned long elapsed = millis() - start;
  if (elapsed < 350) return true;
  if (drawn < 0)
  {
    tft.fillScreen(colors[0]);
    line("WLAN-Reset", 22, 2, 3);
    line("Zugangsdaten loeschen", 56);
    tft.drawRect(10, 78, 108, 14, colors[1]);
    line("Zum Abbrechen", 114);
    line("loslassen", 130);
  }
  const int width = elapsed >= 5000 ? 104 : elapsed * 104 / 5000;
  if (width != drawn)
  {
    tft.fillRect(12, 80, width, 10, colors[3]);
    drawn = width;
  }
  if (elapsed >= 5000 && Encoder::down())
  {
    holding = false;
    const bool saved = WiFiService::requestReset();
    tft.fillScreen(colors[0]);
    line(saved ? "Neustart..." : "Reset fehlgeschlagen", 74);
    Display::present();
    delay(800);
    if (saved) ESP.restart();
    initialize();
  }
  return true;
}
