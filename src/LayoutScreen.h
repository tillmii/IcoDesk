#pragma once
#include "LayoutStore.h"
#include "Display.h"
#include "RandomUtils.h"
#include "TimeService.h"
#include "modules/WeatherData.h"
#include <WiFi.h>
#include <esp_timer.h>

namespace Layout {
// The active screen is the only one that reads the shared parsed template.
inline JsonObjectConst definition(JsonObjectConst cfg)
{
  if (cfg.containsKey("definition")) return cfg["definition"].as<JsonObjectConst>();
  static DynamicJsonDocument cached(0);
  static String key;
  const char* id=cfg["key"];
  if (key!=id) {
    key="";
    if (!cached.capacity()) cached=DynamicJsonDocument(pool);
    if (!load(cached,id)) return JsonObjectConst();
    key=id;
  }
  return cached.as<JsonObjectConst>();
}

class Screen {
  int state[16]={};
  uint32_t checked=0, signature=0;
  int day=0;
  bool initialized=false, dirty=true;
  JsonObjectConst def,values;
  struct tm clock={};
  bool synced=false;

  int slot(const char* name) const
  {
    int i=0;
    for (auto pair:def["state"].as<JsonObjectConst>()) {
      if (!strcmp(pair.key().c_str(),name)) return i;
      ++i;
    }
    return -1;
  }
  String resolve(JsonVariantConst raw) const
  {
    if (raw.isNull()) return "";
    String token=raw.as<String>();
    if (!token.startsWith("{{") || !token.endsWith("}}")) return token;
    String k=token.substring(2,token.length()-2);
    if (k.startsWith("settings.")) return values[k.c_str()+9].as<String>();
    if (k.startsWith("state.")) {
      int i=slot(k.c_str()+6);
      return i<0?"--":String(state[i]);
    }
    if (k=="system.freeHeap") return String(ESP.getFreeHeap());
    if (k=="system.uptime") return String((uint32_t)(esp_timer_get_time()/1000000));
    if (k=="wifi.rssi") return WiFi.isConnected()?String(WiFi.RSSI()):String("--");
    if (k=="wifi.connected") return WiFi.isConnected()?"true":"false";
    if (k.startsWith("weather.")) {
      WeatherData::Reading w;
      if (!WeatherData::latest(w)) return "--";
      if (k=="weather.temperature") return String(w.current,1);
      if (k=="weather.minimum") return String(w.low,1);
      if (k=="weather.maximum") return String(w.high,1);
      if (k=="weather.code") return String(w.nowCode);
    }
    if (!synced) return "--";
    if (k=="date.yearProgress") {
      const int y=clock.tm_year+1900;
      const bool leap=y%4==0 && (y%100!=0 || y%400==0);
      return String(clock.tm_yday*100/(leap?366:365));
    }
    if (k.startsWith("time.binary")) {
      int n=k=="time.binaryHour"?clock.tm_hour:k=="time.binaryMinute"?clock.tm_min:clock.tm_sec;
      String bits;
      for(int mask=32;mask;mask>>=1) bits+=(n&mask)?'1':'0';
      return bits;
    }
    if (k=="time.wordHour") {
      static const char* const hours[]={"zwoelf","eins","zwei","drei","vier","fuenf","sechs","sieben","acht","neun","zehn","elf"};
      return hours[(clock.tm_hour+(clock.tm_min>=25))%12];
    }
    if (k=="time.wordMinute") {
      static const char* const minutes[]={"Punkt","fuenf nach","zehn nach","Viertel nach","zwanzig nach","fuenf vor halb","halb","fuenf nach halb","zwanzig vor","Viertel vor","zehn vor","fuenf vor"};
      return minutes[clock.tm_min/5];
    }
    if (k=="date.dayProgress") return String((clock.tm_hour*60+clock.tm_min)*100/1440);
    if (k=="date.weekday") {
      const char* days[]={"Sonntag","Montag","Dienstag","Mittwoch","Donnerstag","Freitag","Samstag"};
      return days[clock.tm_wday];
    }
    const char* format=k=="time.clock"?"%H:%M":k=="time.hour"?"%H":k=="time.minute"?"%M":
      k=="time.second"?"%S":k=="date.formatted"?"%d.%m.%Y":nullptr;
    char result[16];
    if (!format || !strftime(result,sizeof(result),format,&clock)) return "--";
    return result;
  }
  void run(const char* event)
  {
    for (JsonObjectConst a:def["actions"][event].as<JsonArrayConst>()) {
      const char* target=a["target"];
      int i=slot(target);
      if (i<0) continue;
      auto type=a["type"];
      long value=resolve(a["value"]).toInt();
      value=constrain(value,-999999L,999999L);
      if (type=="increment") value=state[i]+value;
      if (type=="decrement") value=state[i]-value;
      if (type=="toggle") value=!state[i];
      if (type=="reset") value=def["state"][target].as<int>();
      state[i]=constrain(value,-999999L,999999L);
    }
  }
  static uint16_t color(const String& c)
  {
    if (ModuleSettings::color(c.c_str())) return RandomUtils::convertHexStringTo16BitColor(c.c_str());
    return colors[c=="background"?0:c=="accent"?2:c=="danger"?3:1];
  }
  void draw(JsonObjectConst e)
  {
    String visible=resolve(e["visible"]);
    if (visible=="false" || visible=="0" || visible=="--") return;
    auto type=e["type"];
    int x=e["x"],y=e["y"],w=e["width"],h=e["height"],r=e["radius"];
    uint16_t c=color(resolve(e["color"]));
    String value=resolve(e["value"]);
    if (type=="text" || type=="number") {
      if (type=="number" && value!="--") value=String(value.toFloat(),e["decimals"] | 0);
      int size=e["size"] | 1;
      int width=value.length()*6*size;
      if (e["align"]=="center") x-=width/2;
      if (e["align"]=="right") x-=width;
      tft.setTextSize(size);
      tft.setTextColor(c);
      tft.setCursor(x,y);
      tft.print(value);
    } else if (type=="line") tft.drawLine(x,y,e["x2"].as<int>(),e["y2"].as<int>(),c);
    else if (type=="rect") {
      if (e["fill"]) tft.fillRect(x,y,w,h,c);
      else tft.drawRect(x,y,w,h,c);
    } else if (type=="circle") {
      if (e["fill"]) tft.fillCircle(x,y,r,c);
      else tft.drawCircle(x,y,r,c);
    } else {
      float limit=resolve(e["max"]).toFloat();
      float ratio=limit>0 ? value.toFloat()/limit : 0;
      ratio=isfinite(ratio)?constrain(ratio,0.f,1.f):0;
      if (type=="progress") {
        tft.drawRect(x,y,w,h,c);
        if (e["vertical"]) tft.fillRect(x,y+h-int(h*ratio),w,int(h*ratio),c);
        else tft.fillRect(x,y,int(w*ratio),h,c);
      } else {
        tft.drawCircle(x,y,r,c);
        for (int i=0;i<int(360*ratio);++i) {
          float angle=i*0.017453293f;
          tft.fillCircle(x+roundf(sinf(angle)*r),y-roundf(cosf(angle)*r),2,c);
        }
      }
    }
  }
public:
  void reset() { initialized=false; day=0; }
  void enter(JsonObjectConst cfg)
  {
    def=definition(cfg);
    values=cfg["values"].as<JsonObjectConst>();
    dirty=true;
    if (def.isNull()) { tft.fillScreen(colors[0]); line("Layout fehlt",70); return; }
    if (!initialized) {
      int i=0;
      for (auto p:def["state"].as<JsonObjectConst>()) state[i++]=p.value().as<int>();
      initialized=true;
    }
    refresh();
  }
  void click() { if (!def.isNull()) { run("onClick"); dirty=true; refresh(); } }
  void refresh()
  {
    if (def.isNull() || (!dirty && millis()-checked<100)) return;
    checked=millis();
    time_t now=time(nullptr);
    synced=TimeService::ready(now);
    if (synced) {
      localtime_r(&now,&clock);
      int today=clock.tm_year*400+clock.tm_yday;
      if (day && day!=today) run("onNewDay");
      day=today;
    }
    uint32_t next=2166136261u;
    auto elements=def["layout"].as<JsonArrayConst>();
    for (JsonObjectConst e:elements) {
      for (const char* key:{"value","visible","max","color"}) {
        const char* token=e[key];
        if (!token || token[0]!='{') continue;
        String s=resolve(e[key]);
        for (size_t i=0;i<=s.length();++i) next=(next^s.c_str()[i])*16777619u;
      }
    }
    if (!dirty && signature==next) return;
    signature=next;
    dirty=false;
    tft.setFont(nullptr);
    tft.setTextWrap(false);
    tft.fillScreen(colors[0]);
    for (JsonObjectConst e:elements) draw(e);
    tft.setTextWrap(true);
  }
};
}
