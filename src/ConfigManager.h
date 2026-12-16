#pragma once
#include <ArduinoJson.h>

namespace ConfigManager {
void begin();
bool storageReady();
JsonObjectConst current();
// Persist first. The web task waits while the display loop applies the new settings.
bool save(JsonObjectConst candidate);
void applyFromWeb(JsonDocument& doc);
bool consumeUpdate();
}
