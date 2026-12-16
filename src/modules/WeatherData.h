#pragma once
#include <ArduinoJson.h>
#include <cstring>

namespace WeatherData {
struct Reading {
  float current, low, high;
  int nowCode, nextCode;
  bool night;
  char tomorrow[11];
};

bool latest(Reading& out);

inline bool temperature(JsonVariantConst v)
{
  const float value = v.as<float>();
  return v.is<float>() && value >= -100 && value <= 70;
}

inline bool code(JsonVariantConst v)
{
  return v.is<int>() && v >= 0 && v <= 99;
}

// Open-Meteo starts its daily array at local midnight at the selected place.
inline bool parse(JsonObjectConst root, Reading& out)
{
  const auto current = root["current"];
  const auto daily = root["daily"];
  const auto low = daily["temperature_2m_min"][1];
  const auto high = daily["temperature_2m_max"][1];
  const char* date = daily["time"][1] | "";
  if (!temperature(current["temperature_2m"]) || !temperature(low) || !temperature(high) ||
      low.as<float>() > high.as<float>() || !code(current["weather_code"]) ||
      !code(daily["weather_code"][1]) || strlen(date) != 10 ||
      date[4] != '-' || date[7] != '-') return false;
  out.current = current["temperature_2m"].as<float>();
  out.low = low.as<float>();
  out.high = high.as<float>();
  out.nowCode = current["weather_code"].as<int>();
  out.nextCode = daily["weather_code"][1].as<int>();
  out.night = current["is_day"] == 0;
  memcpy(out.tomorrow, date, 11);
  return true;
}

enum Sky { Clear, Mixed, Clouds, Fog, Rain, Snow, Storm };
inline Sky sky(int wmo)
{
  if (wmo == 0) return Clear;
  if (wmo <= 2) return Mixed;
  if (wmo == 3) return Clouds;
  if (wmo == 45 || wmo == 48) return Fog;
  if (wmo >= 95) return Storm;
  if ((wmo >= 71 && wmo <= 77) || wmo == 85 || wmo == 86) return Snow;
  return Rain;
}
}
