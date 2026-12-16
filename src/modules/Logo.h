#pragma once
#include "../ModuleDefinition.h"

namespace ModuleSettings { namespace Logo {
constexpr Field fields[] = {
  {"animate", "Animation starten", Kind::Toggle, 1, 0, 0, nullptr},
  {"animationSpeed", "Schrittdauer in ms", Kind::Number, 120, 20, 5000, nullptr},
  {"logoColor", "Logofarbe", Kind::Color, 0, 0, 0, "#40E0D0"}
};
IcoMod* create(JsonObjectConst);
constexpr Definition definition = {
  "Logo", "Logo", "IcoDesk-Logo mit optionaler Animation", "◈", "1.0.0", false, Role::Splash,
  fields, sizeof(fields) / sizeof(fields[0]), create
};
}}
