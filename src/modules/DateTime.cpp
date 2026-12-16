#include "DateTime.h"
#include "ClockScreen.h"

IcoMod* ModuleSettings::DateTime::create(JsonObjectConst params)
{
  static ClockScreen clock;
  clock.setDateView(params["showDate"].as<bool>());
  return &clock;
}
