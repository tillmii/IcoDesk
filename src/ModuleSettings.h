#pragma once
#include "modules/Logo.h"
#include "modules/DateTime.h"
#include "modules/Network.h"
#include "modules/Weather.h"

namespace ModuleSettings {
constexpr Definition registry[] = {Logo::definition, DateTime::definition, Network::definition, Weather::definition};
constexpr size_t count = sizeof(registry) / sizeof(registry[0]);

inline const Definition* find(const char* id)
{
  for (const auto& def : registry)
    if (id && strcmp(def.id, id) == 0) return &def;
  return nullptr;
}
}
