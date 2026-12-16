#pragma once
#include "IcoMod.h"
#include "Display.h"
#include "TimeService.h"

class ClockScreen : public IcoMod {
  bool date = false;
  time_t drawnMinute = -1;
public:
  void setDateView(bool enabled) { date = enabled; }
  void initialize() override
  {
    drawnMinute = -1;
    refresh();
  }
  void onClick() override { date = !date; initialize(); }
  void refresh() override
  {
    const time_t now = time(nullptr);
    if (now / 60 == drawnMinute) return;
    drawnMinute = now / 60;
    tft.fillScreen(colors[0]);
    if (!TimeService::ready(now)) // No usable system time yet (before 2024).
    {
      line("--:--", 52, 4);
      line("Warte auf Zeit", 106, 1, 2);
      return;
    }
    struct tm local;
    localtime_r(&now, &local);
    char buffer[16];
    static const char* days[] = {"Sonntag","Montag","Dienstag","Mittwoch","Donnerstag","Freitag","Samstag"};
    line(days[local.tm_wday], 16, 2, 2);
    strftime(buffer, sizeof(buffer), date ? "%d.%m." : "%H:%M", &local);
    line(buffer, 63, date ? 3 : 4);
    strftime(buffer, sizeof(buffer), date ? "%Y" : "%d.%m.%Y", &local);
    line(buffer, 122, 2, 2);
  }
};
