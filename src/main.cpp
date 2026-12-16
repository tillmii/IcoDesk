#include <Arduino.h>
#include "Display.h"
#include "Encoder.h"
#include "ModuleManager.h"
#include "WiFiService.h"
#include "ConfigManager.h"

void setup()
{
  Serial.begin(9600);
  Serial.println("IcoDesk is starting...");

  Display::begin();
  Encoder::begin();
#ifndef ICODESK_USE_SERVER
  ConfigManager::begin();
#endif
  ModuleManager::begin();
#ifndef ICODESK_USE_SERVER
  WiFiService::begin();
#endif
}

void loop()
{
  ModuleManager::update();
  Display::present();
  delay(1);
}
