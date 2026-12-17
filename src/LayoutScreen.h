#pragma once
#include "LayoutStore.h"
#include "HabitStore.h"
#include "CounterStore.h"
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
  Habit habit;
  bool daily=false;
  bool habitError=false;
  bool counterError=false,loadError=false;
  const char* owner=nullptr;
  uint32_t expires[16]={};
  void syncHabit() {
    state[slot("done")]=habit.last==day;
    state[slot("streak")]=habit.streak(day);
    state[slot("best")]=habit.best;
  }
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
    bool changed=false;
    for (JsonObjectConst a:def["actions"][event].as<JsonArrayConst>()) {
      const char* target=a["target"];
      int i=slot(target);
      if (i<0) continue;
      if (daily && a["daily"]==true) {
        if (synced) {
          Habit next=habit;
          if (owner && habitError && !habitRecord(owner,next,false)) continue;
          next.toggle(day);
          habitError=owner && !habitRecord(owner,next,true);
          if (habitError) {
            Serial.println("Habit: save failed");
            continue;
          }
          habit=next;
          syncHabit();
        }
        continue;
      }
      auto type=a["type"];
      uint32_t duration=a["pulseMs"] | 0;
      expires[i]=duration ? (millis()+duration) : 0;
      if (duration && !expires[i]) expires[i]=1;
      long value=resolve(a["value"]).toInt();
      value=constrain(value,-999999L,999999L);
      if (type=="increment") value=state[i]+value;
      if (type=="decrement") value=state[i]-value;
      if (type=="toggle") value=!state[i];
      if (type=="reset") value=def["state"][target].as<int>();
      const int next=constrain(value,-999999L,999999L);
      if (next!=state[i] && owner && retained(def,target)) changed=true;
      state[i]=next;
    }
    // Commit once per event, even when several selected values changed.
    if (owner && !loadError && def["persist"].size() &&
        (changed || counterError || !strcmp(event,"onNewDay"))) {
      counterError=!saveCounters(owner,def,state,day);
      dirty=true;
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
    const int stroke=e["stroke"] | (type=="ring"?5:1);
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
    } else if (type=="line") {
      const int dx=e["x2"].as<int>()-x,dy=e["y2"].as<int>()-y;
      const int radius=stroke/2;
      if (!radius) tft.drawLine(x,y,x+dx,y+dy,c);
      else {
        const int steps=max(1,max(abs(dx),abs(dy)));
        for(int i=0;i<=steps;i++) tft.fillCircle(x+i*dx/steps,y+i*dy/steps,radius,c);
      }
    }
    else {
      if (type=="rect" || type=="progress") {
        if (type=="rect" && e["fill"]) {
          tft.fillRect(x,y,w,h,c);
          return;
        }
        // Match borderOutset in editor.js. Leave room for progress on narrow bars.
        const int pad=type=="rect" ? stroke/2 : max(stroke/2,stroke-max(0,(min(w,h)-2)/2));
        x-=pad; y-=pad; w+=2*pad; h+=2*pad;
        if (min(w,h)<=2*stroke) {
          tft.fillRect(x,y,w,h,c);
          return;
        }
        for(int i=0;i<stroke;i++) tft.drawRect(x+i,y+i,w-2*i,h-2*i,c);
        if (type=="rect") return;
        x+=stroke; y+=stroke; w-=2*stroke; h-=2*stroke;
      }
      if (type=="circle") {
        if (e["fill"]) tft.fillCircle(x,y,r,c);
        else if (stroke==1) tft.drawCircle(x,y,r,c);
        else {
          // Rasterize the annulus without clearing elements underneath it.
          const float outer=r+stroke*0.5f, inner=max(0.f,r-stroke*0.5f);
          for(int dy=-int(outer);dy<=int(outer);dy++){
            int edge=int(sqrtf(outer*outer-dy*dy));
            int gap=int(ceilf(sqrtf(max(0.f,inner*inner-dy*dy))));
            if (!gap) tft.drawFastHLine(x-edge,y+dy,2*edge+1,c);
            else if (gap<=edge) {
              tft.drawFastHLine(x-edge,y+dy,edge-gap+1,c);
              tft.drawFastHLine(x+gap,y+dy,edge-gap+1,c);
            }
          }
        }
        return;
      }
      float limit=resolve(e["max"]).toFloat();
      float ratio=limit>0 ? value.toFloat()/limit : 0;
      ratio=isfinite(ratio)?constrain(ratio,0.f,1.f):0;
      if (type=="progress") {
        if (e["vertical"]) tft.fillRect(x,y+h-int(h*ratio),w,int(h*ratio),c);
        else tft.fillRect(x,y,int(w*ratio),h,c);
      } else {
        if (stroke>1) tft.drawCircle(x,y,r,c);
        for (int i=0;i<int(360*ratio);++i) {
          float angle=i*0.017453293f;
          tft.fillCircle(x+roundf(sinf(angle)*r),y-roundf(cosf(angle)*r),stroke/2,c);
        }
      }
    }
  }
public:
  void reset() { initialized=false; day=0; }
  void enter(JsonObjectConst cfg,const char* id)
  {
    def=definition(cfg);
    values=cfg["values"].as<JsonObjectConst>();
    dirty=true;
    if (def.isNull()) { tft.fillScreen(colors[0]); line("Layout fehlt",70); return; }
    if (!initialized) {
      owner=cfg.containsKey("definition")?nullptr:id;
      habit=Habit{};
      daily=false;
      memset(expires,0,sizeof(expires));
      for(JsonObjectConst a:def["actions"]["onClick"].as<JsonArrayConst>())
        if(a["daily"]==true) daily=true;
      habitError=daily && owner && !habitRecord(owner,habit,false);
      int i=0;
      for (auto p:def["state"].as<JsonObjectConst>()) state[i++]=p.value().as<int>();
      counterError=loadError=owner && !loadCounters(owner,def,state,day);
      if (daily && day) syncHabit();
      initialized=!loadError;
    }
    refresh();
  }
  void click() { if (!def.isNull()) { dirty=true; refresh(true); } }
  void refresh(bool clicked=false)
  {
    if (def.isNull() || (!dirty && millis()-checked<100)) return;
    checked=millis();
    time_t now=time(nullptr);
    const bool ready=TimeService::ready(now);
    if (daily && ready!=synced) dirty=true;
    synced=ready;
    if (synced) {
      localtime_r(&now,&clock);
      int today=Community::dayNumber(clock.tm_year+1900,clock.tm_mon+1,clock.tm_mday);
      if (today!=day) {
        const bool rollover=day!=0;
        day=today;
        if (rollover && def["actions"]["onNewDay"].size()) run("onNewDay");
        if (daily) syncHabit();
      }
    }
    int index=0;
    for(auto p:def["state"].as<JsonObjectConst>()) {
      if(expires[index] && int32_t(checked-expires[index])>=0) {
        expires[index]=0;
        state[index]=p.value().as<int>();
      }
      ++index;
    }
    if(clicked) run("onClick");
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
    if (counterError || (daily && (habitError || !synced))) {
      tft.fillRect(0,0,128,24,colors[0]);
      line(habitError||counterError?"Speicherfehler":"Warte auf Uhr",8,1,habitError||counterError?3:2);
    }
    tft.setTextWrap(true);
  }
};
}
