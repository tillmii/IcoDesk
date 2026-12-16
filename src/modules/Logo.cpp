#include "Logo.h"
#include "Display.h"
#include "IcoMod_Logo.h"

IcoMod* ModuleSettings::Logo::create(JsonObjectConst params)
{
  StaticJsonDocument<192> copy;
  auto options = copy.to<JsonObject>();
  options["logoColor"] = params["logoColor"].as<const char*>();
  options["animationSpeed"] = params["animationSpeed"].as<unsigned>();
  static IcoMod_Logo logo(&tft, colors, options);
  logo = IcoMod_Logo(&tft, colors, options);
  if (params["animate"].as<bool>()) logo.onClick();
  return &logo;
}
