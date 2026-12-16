#pragma once
#include "../ModuleDefinition.h"

namespace ModuleSettings { namespace Weather {
constexpr Location berlin = {"Berlin", 52.52437, 13.41053};
constexpr Field fields[] = {
  {"location", "Standort", Kind::Location, 0, 0, 0, nullptr, &berlin},
  {"forecast", "Mit der Vorhersage starten", Kind::Toggle, 0, 0, 0, nullptr}
};
IcoMod* create(JsonObjectConst);
constexpr Definition definition = {
  "Weather", "Wetter", "Aktuell und morgen · Open-Meteo", "☀", "1.0.0", false, Role::Normal,
  fields, sizeof(fields) / sizeof(fields[0]), create
};
}}
