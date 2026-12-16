#pragma once
#include "Community.h"
#include "Display.h"
#include "IcoMod.h"
namespace Community {
class IntervalScreen : public IcoMod {
  Timer timer;
  JsonObjectConst cfg;
  uint32_t duration = 0;
  int shown = -1;
public:
  void configure(JsonObjectConst next)
  {
    cfg = next;
    duration = 0;
    for (JsonObjectConst p : cfg["phases"].as<JsonArrayConst>())
      duration += p["seconds"].as<uint32_t>() * 1000;
    timer = Timer{};
  }
  void initialize() override { shown = -1; refresh(); }
  void onClick() override
  {
    timer.tick(millis(), duration);
    timer.running = !timer.running;
    initialize();
  }
  void refresh() override
  {
    timer.tick(millis(), duration);
    int second = timer.elapsed / 1000;
    if (second == shown) return;
    shown = second;
    for (JsonObjectConst p : cfg["phases"].as<JsonArrayConst>())
    {
      int length = p["seconds"].as<int>();
      if (second >= length) { second -= length; continue; }
      int remaining = length - second;
      char text[8];
      snprintf(text, sizeof(text), "%02d:%02d", remaining / 60, remaining % 60);
      tft.setFont(nullptr);
      tft.fillScreen(colors[0]);
      line(cfg["title"].as<const char*>(), 14, 1, 2);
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
