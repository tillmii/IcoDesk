#pragma once
#include "Community.h"
#include "LayoutScreen.h"
#include "Display.h"
#include "TimeService.h"
#include <esp_timer.h>
#include "IcoMod.h"
namespace Community {
class MarketplaceScreen : public IcoMod {
  JsonObjectConst cfg;
  char package[16] = {};
  Timer timer;
  Layout::Screen layout;
  char layoutKey[33]={};
  uint32_t duration = 0;
  int shown = -1;
  static uint64_t nowMs() { return esp_timer_get_time()/1000; }
  void header()
  {
    tft.setFont(nullptr);
    tft.fillScreen(colors[0]);
    line(cfg["title"].as<const char*>(), 14, 1, 2);
  }
public:
  char id[25] = {};
  void configure(JsonObjectConst entry)
  {
    cfg = entry["config"].as<JsonObjectConst>();
    const char* key=cfg["key"] | "";
    if (cfg.containsKey("definition") || !id[0] || strcmp(layoutKey,key) || strcmp(entry["moduleId"] | "", package)) layout.reset();
    strlcpy(layoutKey,key,sizeof(layoutKey));
    uint32_t next = 0;
    for (JsonObjectConst p : cfg["phases"].as<JsonArrayConst>())
      next += p["seconds"].as<uint32_t>();
    if (cfg["engine"] == "reminder-v1") next = cfg["minutes"].as<uint32_t>()*60;
    if (!id[0] || duration != next || strcmp(entry["moduleId"] | "", package)) {
      timer.reset(nowMs(), cfg["engine"] == "reminder-v1");
    }
    duration = next;
    strlcpy(id, entry["name"].as<const char*>(), sizeof(id));
    strlcpy(package, entry["moduleId"] | "", sizeof(package));
  }
  void initialize() override {
    if (cfg["engine"]=="layout-v1") return layout.enter(cfg,id);
    shown = -1;
    refresh();
  }
  void onClick() override
  {
    if (cfg["engine"]=="layout-v1") return layout.click();
    if (cfg["engine"] == "reminder-v1") timer.reset(nowMs(), true);
    else if (cfg["engine"] == "interval-v1" || cfg["engine"] == "stopwatch-v1") {
      timer.toggle(nowMs());
    }
    initialize();
  }
  void refresh() override
  {
    auto engine = cfg["engine"];
    if (engine=="layout-v1") return layout.refresh();
    char value[24];
    if (engine == "world-v1" || engine == "countdown-v1") {
      time_t now = time(nullptr);
      if (shown == int(now/60)) return;
      shown = int(now/60);
      header();
      if (!TimeService::ready(now)) { line("Warte auf Uhr", 72); return; }
      struct tm tm;
      if (engine == "world-v1") {
        int offset = cfg["offset"];
        now += offset*60;
        gmtime_r(&now, &tm);
        strftime(value,sizeof(value),"%H:%M",&tm);
        line(value,62,3);
        snprintf(value,sizeof(value),"UTC%c%02d:%02d",offset<0?'-':'+',abs(offset)/60,abs(offset)%60);
        line(value,119,1,2);
      } else {
        localtime_r(&now,&tm);
        auto date = cfg["date"].as<const char*>();
        int days = targetDay(date)-dayNumber(tm.tm_year+1900,tm.tm_mon+1,tm.tm_mday);
        snprintf(value,sizeof(value),"%d",abs(days));
        line(days<0?"Seit":days?"Noch":"Heute",40,2);
        if (days) {
          line(value,73,3);
          line(abs(days)==1?"Tag":"Tage",106);
        }
        line(date,134,1,2);
      }
      return;
    }
    uint64_t elapsed = timer.elapsed(nowMs());
    int second = elapsed/1000;
    if (second == shown) return;
    shown = second;
    if (engine == "stopwatch-v1" || engine == "reminder-v1") {
      header();
      bool reminder = engine == "reminder-v1";
      if (reminder && second >= int(duration)) line("Trinken!",67,2,3);
      else {
        int t = reminder ? int(duration)-second : second;
        snprintf(value,sizeof(value),"%02d:%02d:%02d",t/3600,t/60%60,t%60);
        line(value,67,t<360000?2:1);
      }
      line(reminder?"Klick: Getrunken":timer.running?"Klick: Pause":"Klick: Start",136);
      return;
    }
    second %= duration;
    for (JsonObjectConst p : cfg["phases"].as<JsonArrayConst>())
    {
      int length = p["seconds"].as<int>();
      if (second >= length) { second -= length; continue; }
      int remaining = length - second;
      char text[8];
      snprintf(text, sizeof(text), "%02d:%02d", remaining / 60, remaining % 60);
      header();
      line(p["label"].as<const char*>(), 41, 2);
      line(text, 73, 3);
      tft.drawRect(10, 112, 108, 6, colors[2]);
      if (second) tft.fillRect(11, 113, 106 * second / length, 4, colors[2]);
      line(timer.running ? "Klick: Pause" : "Klick: Start", 136);
      break;
    }
  }
};
}
