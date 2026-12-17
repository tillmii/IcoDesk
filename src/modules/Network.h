#pragma once
#include "../ModuleDefinition.h"

namespace ModuleSettings { namespace Network {
IcoMod* create(JsonObjectConst);
constexpr Definition definition = {
  "WiFi", "WLAN", "Verbindung, PIN und WLAN-Reset", "⌁", "1.0.0", false, Role::Network,
  nullptr, 0, create
};
}}
