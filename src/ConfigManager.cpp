#include "ConfigManager.h"
#include "ConfigSchema.h"
#include <LittleFS.h>
#include <esp_partition.h>
#include <atomic>

namespace ConfigManager {
namespace {
constexpr char primary[] = "/config.json";
constexpr char backup[] = "/config.bak";
constexpr char pending[] = "/config.tmp";
StaticJsonDocument<ConfigSchema::capacity> active;
bool mounted = false;
std::atomic<JsonDocument*> incoming{nullptr};

bool mount()
{
  if (LittleFS.begin(false)) return true;
  // Never format an existing filesystem on a transient mount failure.
  auto partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                            ESP_PARTITION_SUBTYPE_DATA_SPIFFS, "spiffs");
  if (!partition) return false;
  uint8_t bytes[512];
  for (size_t offset = 0; offset < partition->size; offset += sizeof(bytes))
  {
    if (esp_partition_read(partition, offset, bytes, sizeof(bytes)) != ESP_OK) return false;
    for (auto byte : bytes) if (byte != 0xff) return false;
  }
  return LittleFS.begin(true);
}

bool readConfig(const char* path, JsonDocument& out)
{
  if (!LittleFS.exists(path)) return false;
  File file = LittleFS.open(path, "r");
  if (!file || file.size() > ConfigSchema::capacity || deserializeJson(out, file)) return false;
  while (file.available())
    if (!isspace(file.read())) return false;
  if (strcmp(path, pending) != 0) ConfigSchema::addMissingModules(out);
  return !out.overflowed() && ConfigSchema::valid(out.as<JsonObjectConst>());
}
}

JsonObjectConst current() { return active.as<JsonObjectConst>(); }
bool storageReady() { return mounted; }

void applyFromWeb(JsonDocument& doc)
{
  // WebServer serializes requests. Keep its document alive until the loop copies it.
  incoming.store(&doc);
  while (incoming.load()) delay(1);
}

bool consumeUpdate()
{
  auto* doc = incoming.load();
  if (!doc) return false;
  active.set(doc->as<JsonObjectConst>());
  incoming.store(nullptr);
  return true;
}

bool save(JsonObjectConst candidate)
{
  if (!mounted || !ConfigSchema::valid(candidate)) return false;
  const size_t size = measureJson(candidate);
  if (size > ConfigSchema::capacity) return false;
  File file = LittleFS.open(pending, "w");
  if (!file) return false;
  const size_t written = serializeJson(candidate, file);
  file.close();
  DynamicJsonDocument check(ConfigSchema::capacity);
  if (written != size || !readConfig(pending, check)) return false;
  // Only a valid primary may replace the last known good backup.
  if (readConfig(primary, check) && !LittleFS.rename(primary, backup)) return false;
  return LittleFS.rename(pending, primary);
}

void begin()
{
  mounted = mount();
  if (mounted && readConfig(primary, active))
  {
    Serial.println("Config: loaded /config.json");
    return;
  }
  if (mounted && readConfig(backup, active))
    Serial.println("Config: recovered backup");
  else
  {
    ConfigSchema::defaults(active);
    Serial.println("Config: using defaults");
  }
  if (!save(current())) Serial.println("Config: persistence unavailable, running in RAM");
}
}
