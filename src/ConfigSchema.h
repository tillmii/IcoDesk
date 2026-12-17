#pragma once
#include "ModuleSettings.h"
#include "Community.h"

namespace ConfigSchema {
constexpr size_t capacity = 12288;
constexpr const char* colorKeys[] = {"background", "foreground", "accent", "danger"};
constexpr const char* berlin = "CET-1CEST,M3.5.0,M10.5.0/3";

inline void defaults(JsonDocument& doc)
{
  doc.clear();
  doc["version"] = 1;
  doc["name"] = "IcoDesk";
  doc["hostname"] = "icodesk";
  doc["timezone"] = berlin;
  doc["startModule"] = "DateTime";
  doc["rotationSeconds"] = 0;
  doc["body"] = "#dadde3";
  doc["ring"] = "#53ebbf";
  auto palette = doc.createNestedObject("colors");
  palette["background"] = "#000000";
  palette["foreground"] = "#FFFFFF";
  palette["accent"] = "#00FFFF";
  palette["danger"] = "#FF0000";
  auto modules = doc.createNestedArray("modules");
  for (const auto& def : ModuleSettings::registry)
  {
    auto entry = modules.createNestedObject();
    entry["name"] = def.id;
    entry["enabled"] = true;
    def.defaults(entry.createNestedObject("config"));
  }
}

// Only upgrade persisted files. Incomplete API submissions still fail validation.
inline void addMissingModules(JsonDocument& doc)
{
  auto modules = doc["modules"].as<JsonArray>();
  if (modules.isNull() || !modules.size() || doc["version"] != 1) return;
  for (const auto& def : ModuleSettings::registry)
  {
    bool found = false;
    for (JsonObjectConst entry : modules)
      if (entry["name"] == def.id) { found = true; break; }
    if (found) continue;
    auto entry = modules.createNestedObject();
    entry["name"] = def.id;
    entry["enabled"] = def.required;
    def.defaults(entry.createNestedObject("config"));
  }
}

inline bool valid(JsonObjectConst root)
{
  const char* host = root["hostname"] | "";
  const char* name = root["name"] | "";
  const size_t n = strlen(host);
  if (!root["version"].is<int>() || root["version"] != 1 ||
      !*name || strlen(name) > 32 || strpbrk(name, "<>&\"'\r\n") ||
      !n || n > 31 || host[0] == '-' || host[n-1] == '-' ||
      strspn(host, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-") != n)
    return false;
  if (root["timezone"] != berlin && root["timezone"] != "UTC0") return false;
  if (!root["rotationSeconds"].is<unsigned>() || root["rotationSeconds"] > 86400) return false;
  if (root.containsKey("adaptWeb") && !root["adaptWeb"].is<bool>()) return false;
  // Version 1 files created before case synchronization have neither field.
  if (root.containsKey("body") || root.containsKey("ring")) {
    if (!ModuleSettings::color(root["body"].as<const char*>()) ||
        !ModuleSettings::color(root["ring"].as<const char*>())) return false;
  }
  for (auto key : colorKeys)
    if (!ModuleSettings::color(root["colors"][key].as<const char*>())) return false;

  auto modules = root["modules"].as<JsonArrayConst>();
  bool startFound = false;
  size_t installed = 0;
  const char* ids[Community::limit];
  for (JsonObjectConst entry : modules)
  {
    if (!Community::dynamic(entry)) continue;
    if (installed >= Community::limit || !Community::validEntry(entry)) return false;
    const char* id = entry["name"];
    for (size_t i=0; i<installed; ++i) if (!strcmp(ids[i], id)) return false;
    ids[installed++] = id;
    if (entry["enabled"] && root["startModule"] == id) startFound = true;
  }
  if (modules.size() != ModuleSettings::count + installed) return false;
  for (const auto& def : ModuleSettings::registry)
  {
    bool found = false;
    for (JsonObjectConst entry : modules)
    {
      if (entry["name"] != def.id) continue;
      if (found || !entry["enabled"].is<bool>() || (def.required && !entry["enabled"]) ||
          !entry["config"].is<JsonObjectConst>() ||
          !def.validate(entry["config"].as<JsonObjectConst>())) return false;
      found = true;
      if (entry["enabled"] && root["startModule"] == def.id) startFound = true;
    }
    if (!found) return false;
  }
  return startFound;
}
}
