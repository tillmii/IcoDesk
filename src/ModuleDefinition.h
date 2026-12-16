#pragma once
#include <ArduinoJson.h>
#include <cstring>

class IcoMod;

namespace ModuleSettings {
inline bool color(const char* value)
{
  return value && value[0] == '#' && strlen(value) == 7 &&
         strspn(value + 1, "0123456789abcdefABCDEF") == 6;
}

enum class Kind { Toggle, Number, Color, Location };
enum class Role { Normal, Splash, Clock, Network };

struct Location {
  const char* name;
  double latitude;
  double longitude;
};

struct Field {
  const char* key;
  const char* label;
  Kind kind;
  int initial;
  int low;
  int high;
  const char* hex;
  const Location* location;

  void setDefault(JsonObject obj) const
  {
    if (kind == Kind::Location)
    {
      auto place = obj.createNestedObject(key);
      place["name"] = location->name;
      place["latitude"] = location->latitude;
      place["longitude"] = location->longitude;
    }
    else if (kind == Kind::Color) obj[key] = hex;
    else if (kind == Kind::Toggle) obj[key] = bool(initial);
    else obj[key] = initial;
  }

  bool valid(JsonVariantConst value) const
  {
    if (kind == Kind::Location)
    {
      const char* name = value["name"] | "";
      const double lat = value["latitude"].as<double>();
      const double lon = value["longitude"].as<double>();
      return *name && strlen(name) <= 96 && !strpbrk(name, "\r\n") &&
             value["latitude"].is<double>() && lat >= -90 && lat <= 90 &&
             value["longitude"].is<double>() && lon >= -180 && lon <= 180;
    }
    if (kind == Kind::Color) return color(value.as<const char*>());
    if (kind == Kind::Toggle) return value.is<bool>();
    return value.is<int>() && value >= low && value <= high;
  }
};

struct Definition {
  const char* id;
  const char* title;
  const char* description;
  const char* icon;
  const char* version;
  bool required;
  Role role;
  const Field* fields;
  size_t fieldCount;
  IcoMod* (*create)(JsonObjectConst);

  void defaults(JsonObject obj) const
  {
    for (size_t i = 0; i < fieldCount; ++i) fields[i].setDefault(obj);
  }

  bool validate(JsonObjectConst obj) const
  {
    for (size_t i = 0; i < fieldCount; ++i)
      if (!fields[i].valid(obj[fields[i].key])) return false;
    return true;
  }

  void describe(JsonObject out) const
  {
    out["id"] = id;
    out["title"] = title;
    out["description"] = description;
    out["icon"] = icon;
    out["version"] = version;
    out["required"] = required;
    auto options = out.createNestedArray("fields");
    for (size_t i = 0; i < fieldCount; ++i)
    {
      const auto& f = fields[i];
      auto field = options.createNestedObject();
      field["key"] = f.key;
      field["label"] = f.label;
      field["type"] = f.kind == Kind::Location ? "location" :
                      f.kind == Kind::Toggle ? "checkbox" : f.kind == Kind::Color ? "color" : "number";
      if (f.kind == Kind::Number)
      {
        field["min"] = f.low;
        field["max"] = f.high;
      }
    }
    defaults(out.createNestedObject("defaults"));
  }
};
}
