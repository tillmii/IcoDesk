#include "Network.h"
#include "WifiScreen.h"

IcoMod* ModuleSettings::Network::create(JsonObjectConst)
{
  static WifiScreen network;
  return &network;
}
