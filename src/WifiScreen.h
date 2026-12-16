#pragma once
#include "IcoMod.h"
#include "WiFiService.h"

class WifiScreen : public IcoMod {
  WiFiService::Link shown = WiFiService::Link::Connecting;
public:
  void initialize() override;
  void showPin();
  void refresh() override;
  void onClick() override { initialize(); }
  bool handleButton(bool active, bool down);
};
