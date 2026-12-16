#pragma once
#include "../ModuleDefinition.h"

namespace ModuleSettings { namespace DateTime {
constexpr Field fields[] = {
  {"showDate", "Mit Datum beginnen", Kind::Toggle, 0, 0, 0, nullptr}
};
IcoMod* create(JsonObjectConst);
constexpr Definition definition = {
  "DateTime", "Uhrzeit", "Per Knopfdruck zwischen Uhrzeit und Datum wechseln", "◷", "1.0.0", false, Role::Clock,
  fields, sizeof(fields) / sizeof(fields[0]), create
};
}}
