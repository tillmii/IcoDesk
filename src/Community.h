#pragma once
#include "ModuleDefinition.h"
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
struct Timer {
  uint32_t elapsed = 0, last = 0;
  bool running = false;
  void tick(uint32_t now, uint32_t duration)
  {
    if (running && duration) elapsed = (uint64_t(elapsed) + uint32_t(now - last)) % duration;
    last = now;
  }
};
}
