#pragma once
#include "ModuleDefinition.h"
#include "LayoutSchema.h"
namespace Community {
inline bool label(JsonVariantConst v, size_t limit)
{
  const auto s = v.as<JsonString>();
  if (!s || !s.size() || s.size() > limit || s.c_str()[0] == ' ') return false;
  for (size_t i = 0; i < s.size(); ++i)
    if (s.c_str()[i] < 32 || s.c_str()[i] > 126) return false;
  return true;
}
inline bool valid(JsonObjectConst cfg)
{
  auto phases = cfg["phases"].as<JsonArrayConst>();
  if (cfg.size() != 3 || cfg["engine"] != "interval-v1" || !label(cfg["title"], 18) ||
      !phases.size() || phases.size() > 8) return false;
  for (JsonObjectConst phase : phases)
    if (phase.size() != 2 || !label(phase["label"], 10) ||
        !phase["seconds"].is<int>() || phase["seconds"] < 1 || phase["seconds"] > 3599)
      return false;
  return true;
}
constexpr size_t limit = 8;
inline bool dynamic(JsonObjectConst entry)
{
  const char* id = entry["name"] | "";
  return !strcmp(id, "Community") || !strncmp(id, "m-", 2);
}

// Gregorian calendar day number, independent of DST and time_t width.
inline int dayNumber(int y, int m, int d)
{
  y -= m <= 2;
  return 365*y + y/4 - y/100 + y/400 + (153*(m > 2 ? m-3 : m+9)+2)/5 + d;
}
inline int targetDay(const char* date)
{
  if (!date || strlen(date) != 10 || date[4] != '-' || date[7] != '-') return 0;
  for (int i=0; i<10; ++i)
    if (i != 4 && i != 7 && (date[i] < '0' || date[i] > '9')) return 0;
  int y = atoi(date), m = atoi(date+5), d = atoi(date+8);
  if (y < 2000 || y > 2099 || m < 1 || m > 12 || d < 1) return 0;
  int day = dayNumber(y,m,d);
  return day < dayNumber(y + (m==12), m%12+1, 1) ? day : 0;
}

inline bool validEntry(JsonObjectConst entry, bool trial=false)
{
  auto cfg = entry["config"].as<JsonObjectConst>();
  if (!entry["enabled"].is<bool>()) return false;
  if (entry["name"] == "Community") return entry.size() == 3 && valid(cfg);
  const char* id = entry["name"] | "";
  if (!label(entry["name"], 24) || strlen(id) < 3 ||
      strspn(id, "abcdefghijklmnopqrstuvwxyz0123456789-") != strlen(id) ||
      !label(cfg["title"],18)) return false;
  auto pkg = entry["moduleId"];
  const char* packageId = pkg | "";
  if (!strncmp(packageId, "net-", 4)) {
    const char* chars = "abcdefghijklmnopqrstuvwxyz0123456789-";
    return entry.size() == 5 && label(pkg, 15) && packageId[4] && packageId[4] != '-' &&
           strspn(packageId, chars) == strlen(packageId) && entry["revision"].is<uint16_t>() &&
           entry["revision"].as<uint16_t>() > 0 && valid(cfg);
  }
  if (entry.size() != 4) return false;
  auto engine = cfg["engine"];
  if (pkg == "layout") {
    auto values=cfg["values"].as<JsonObjectConst>();
    if (cfg.size()!=4 || engine!="layout-v1" || values.isNull() || values.size()>12) return false;
    return trial ? Layout::valid(cfg["definition"].as<JsonObjectConst>(),values)
                 : Layout::hash(cfg["key"].as<const char*>());
  }
  if (pkg == "stopwatch") return cfg.size() == 2 && engine == "stopwatch-v1";
  if (cfg.size() != 3) return false;
  if (pkg == "countdown" || pkg == "life") return engine == "countdown-v1" &&
      label(cfg["date"],10) && targetDay(cfg["date"].as<const char*>());
  if (pkg == "water") return engine == "reminder-v1" && cfg["minutes"].is<int>() &&
      cfg["minutes"] >= 1 && cfg["minutes"] <= 1440;
  if (pkg == "world") return engine == "world-v1" && cfg["offset"].is<int>() &&
      cfg["offset"].as<int>() >= -720 && cfg["offset"].as<int>() <= 840;
  return (pkg == "pomodoro" || pkg == "breath" || pkg == "training" ||
          pkg == "coffee" || pkg == "focus" || pkg == "custom") && valid(cfg);
}
struct Timer {
  uint64_t started = 0, accumulated = 0;
  bool running = false;
  void reset(uint64_t now, bool start)
  {
    started = now;
    accumulated = 0;
    running = start;
  }
  uint64_t elapsed(uint64_t now) const
  {
    return accumulated + (running ? now - started : 0);
  }
  void toggle(uint64_t now)
  {
    accumulated = elapsed(now);
    started = now;
    running = !running;
  }
};
}
