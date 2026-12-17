// Host test. Compile with src and ArduinoJson/src on the include path.
#include "ConfigSchema.h"
#include "Habit.h"
#include "HabitStore.h"
#include "CounterStore.h"
#include <vector>
#include "Trial.h"
#include "modules/WeatherData.h"
#include <cassert>
#include <iostream>
#include <fstream>

// No display hardware in the host build.
IcoMod* ModuleSettings::Logo::create(JsonObjectConst) { return nullptr; }
IcoMod* ModuleSettings::DateTime::create(JsonObjectConst) { return nullptr; }
IcoMod* ModuleSettings::Network::create(JsonObjectConst) { return nullptr; }
IcoMod* ModuleSettings::Weather::create(JsonObjectConst) { return nullptr; }

struct MemoryPreferences {
  std::vector<unsigned char> data;
  bool fail=false;
  bool begin(const char*,bool) { return true; }
  bool isKey(const char*) { return !data.empty(); }
  size_t getBytes(const char*,void* dst,size_t n) {
    if (n!=data.size()) return 0;
    memcpy(dst,data.data(),n);
    return n;
  }
  size_t putBytes(const char*,const void* src,size_t n) {
    if (!fail) {
      data.resize(n);
      memcpy(data.data(),src,n);
    }
    return n;
  }
};

int main()
{
  {
    DynamicJsonDocument def(4096),saved(1536);
    std::ifstream file("marketplace/layouts/counter.json");
    assert(!deserializeJson(def,file));
    def["state"]["temp"]=5;
    auto keys=def.createNestedArray("persist");
    keys.add("count");
    auto layout=def.as<JsonObjectConst>();
    assert(Layout::valid(layout));
    int before[]={42,19},after[]={0,5},day=0;
    Layout::snapshotCounters(saved,layout,before,700000);
    assert(saved["values"].size()==1);
    assert(Layout::restoreCounters(layout,saved.as<JsonObjectConst>(),after,day));
    assert(after[0]==42 && after[1]==5 && day==0);
    keys.add("count");
    assert(!Layout::valid(layout));
    keys[1]="missing";
    assert(!Layout::valid(layout));
    keys.remove(1);
    def["actions"]["onClick"][0]["type"]="set";
    def["actions"]["onClick"][0]["pulseMs"]=100;
    assert(!Layout::valid(layout));
  }
  {
    MemoryPreferences store;
    DynamicJsonDocument config(1024);
    assert(!deserializeJson(config,R"({"modules":[{"name":"m-a","moduleId":"layout"},{"name":"m-b","moduleId":"layout"}]})"));
    auto root=config.as<JsonObjectConst>();
    Layout::Habit first,second,restored;
    first.toggle(100);
    first.toggle(101);
    second.toggle(101);
    assert(Layout::habitRecord(store,"m-a",first,true,root));
    assert(Layout::habitRecord(store,"m-b",second,true,root));
    assert(Layout::habitRecord(store,"m-a",restored,false,root));
    assert(restored.last==101 && restored.streak(101)==2 && restored.best==2);
    restored.toggle(101);
    assert(restored.best==1);
    store.fail=true;
    assert(!Layout::habitRecord(store,"m-a",restored,true,root));
    assert(Layout::habitRecord(store,"m-a",restored,false,root) && restored.best==2);
    assert(Layout::habitRecord(store,"m-b",restored,false,root) && restored.best==1);
  }
  Layout::Habit habit;
  int today=Community::dayNumber(2028,2,28);
  habit.toggle(today);
  assert(habit.streak(today+1)==1 && habit.best==1);
  habit.toggle(today+1);
  habit.toggle(Community::dayNumber(2028,3,1));
  assert(habit.series==3 && habit.best==3);
  habit.toggle(today+2);
  assert(habit.streak(today+2)==2 && habit.best==2);
  assert(habit.streak(today+3)==0);
  habit.toggle(today+3);
  assert(habit.series==1 && habit.best==2);
  habit.toggle(today+3);
  assert(habit.series==0 && habit.best==2);
  StaticJsonDocument<ConfigSchema::capacity> doc;
  ConfigSchema::defaults(doc);
  auto valid = [&]() { return !doc.overflowed() && ConfigSchema::valid(doc.as<JsonObjectConst>()); };
  assert(valid());
  doc["adaptWeb"] = false;
  assert(valid());
  doc["adaptWeb"] = "false";
  assert(!valid());
  doc.remove("adaptWeb");
  doc.remove("body");
  assert(!valid());
  doc.remove("ring");
  assert(valid());
  doc["body"] = "#001122";
  doc["ring"] = "invalid";
  assert(!valid());
  doc["ring"] = "#c0a3ff";
  assert(valid());
  auto extra = doc["modules"].createNestedObject();
  extra["name"] = "Community";
  extra["enabled"] = true;
  doc["startModule"] = "Community";
  auto cfg = extra.createNestedObject("config");
  cfg["engine"] = "interval-v1";
  cfg["title"] = "Test";
  auto phases = cfg.createNestedArray("phases");
  assert(!valid());
  for (int i = 0; i < 8; ++i)
  {
    auto phase = phases.createNestedObject();
    phase["label"] = "Fokus";
    phase["seconds"] = 3599;
  }
  assert(valid());
  extra["name"] = "m-online";
  doc["startModule"] = "m-online";
  extra["moduleId"] = "net-test";
  assert(!valid());
  extra["revision"] = 1;
  assert(valid());
  extra["revision"] = 65536;
  assert(!valid());
  extra["revision"] = 2;
  extra["moduleId"] = "net-../test";
  assert(!valid());
  extra.remove("revision");
  extra.remove("moduleId");
  extra["name"] = "Community";
  doc["startModule"] = "Community";
  phases[0]["seconds"] = 0;
  assert(!valid());
  phases[0]["seconds"] = 1;
  extra["enabled"] = false;
  assert(!valid());
  extra["enabled"] = true;
  assert(valid());
  std::string installed;
  serializeJson(doc, installed);
  assert(!deserializeJson(doc, installed));
  assert(valid());
  doc["modules"][4]["config"]["engine"] = "script";
  assert(!valid());
  ConfigSchema::defaults(doc);
  assert(Community::targetDay("2028-02-29") + 1 == Community::targetDay("2028-03-01"));
  assert(!Community::targetDay("2027-02-29") && !Community::targetDay("2027-04-31"));
  const char* names[] = {"m-a","m-b","m-c","m-d","m-e","m-f","m-g","m-h","m-i"};
  for (int i=0; i<9; ++i) {
    auto m = doc["modules"].createNestedObject();
    m["name"] = names[i];
    m["enabled"] = true;
    m["moduleId"] = "world";
    auto c = m.createNestedObject("config");
    c["title"] = "Tokyo";
    c["engine"] = "world-v1";
    c["offset"] = 540;
    doc["startModule"] = names[i];
    assert(valid() == (i<8));
    if (i==1) {
      m["name"] = names[0];
      doc["startModule"] = names[0];
      assert(!valid());
      m["name"] = names[1];
      c["offset"] = -721;
      assert(!valid());
      c["offset"] = 0;
      m["moduleId"] = "water";
      assert(!valid());
      m["moduleId"] = "world";
    }
  }
  ConfigSchema::defaults(doc);
  assert(!deserializeJson(doc, R"({"name":"m-world","moduleId":"world","enabled":true,"config":{"engine":"world-v1","title":"Tokio","offset":540}})"));
  // Parsed positive integers use unsigned storage, unlike assigned signed ints.
  assert(Community::validEntry(doc.as<JsonObjectConst>()));
  for (int offset : {-721,-720,0,840,841}) {
    doc["config"]["offset"] = offset;
    assert(Community::validEntry(doc.as<JsonObjectConst>()) == (offset>=-720 && offset<=840));
  }
  ConfigSchema::defaults(doc);
  for (auto name : {"minimal-clock","counter","hydration","motto","system-monitor","day-ring"}) {
    std::ifstream file(std::string("marketplace/layouts/")+name+".json");
    DynamicJsonDocument layout(Layout::pool);
    assert(file && !deserializeJson(layout,file));
    auto root=layout.as<JsonObjectConst>();
    assert(Layout::valid(root));
    for (auto shape : layout["layout"].as<JsonArray>()) {
      if (shape["type"]=="text" || shape["type"]=="number") continue;
      for (int stroke=0;stroke<=11;stroke++) {
        shape["stroke"]=stroke;
        assert(Layout::valid(root)==(stroke%2==1 && stroke<=9));
      }
      shape.remove("stroke");
    }
    layout["layout"][0]["x"]=128;
    assert(!Layout::valid(root));
    layout["layout"][0]["x"]=0;
    layout["layout"][0]["type"]="script";
    assert(!Layout::valid(root));
  }
  {
    std::ifstream file("marketplace/community.json");
    DynamicJsonDocument catalog(512*1024);
    assert(file && !deserializeJson(catalog,file));
    for(JsonObjectConst item:catalog["modules"].as<JsonArrayConst>()) {
      DynamicJsonDocument layout(Layout::pool);
      assert(layout.set(item["layout"]) && Layout::valid(layout.as<JsonObjectConst>()));
    }
  }
  Trial::Request request{};
  Trial::Lease lease;
  assert(!deserializeJson(doc, R"({"action":"start","id":"0123456789abcdef0123456789abcdef","entry":{"name":"m-trial","enabled":true,"moduleId":"world","config":{"engine":"world-v1","title":"Tokyo","offset":540}}})"));
  assert(Trial::parse(doc.as<JsonObjectConst>(),request));
  assert(lease.accepts(request));
  strcpy(lease.owner,request.owner);
  lease.renewed = 0xfffffff0u;
  assert(!lease.expired(5983) && lease.expired(5984));
  assert(!lease.accepts(request));
  request.action = Trial::Action::Renew;
  assert(lease.accepts(request));
  request.owner = "other";
  assert(!lease.accepts(request));
  lease.clear();
  assert(!lease.accepts(request));
  doc["entry"]["config"]["offset"] = 900;
  assert(!Trial::parse(doc.as<JsonObjectConst>(),request));
  ConfigSchema::defaults(doc);
  Community::Timer timer;
  timer.toggle(0xfffffff0ULL);
  assert(timer.elapsed(0x1000003d8ULL) == 1000);
  timer.toggle(0x1000003d8ULL);
  assert(timer.elapsed(0x100001000ULL) == 1000);
  timer.toggle(0x100001000ULL);
  assert(timer.elapsed(0x100001000ULL+9500)%10000 == 500);
  timer.reset(0, true);
  assert(timer.elapsed(3000) == 3000);
  StaticJsonDocument<4096> catalog;
  auto list = catalog.to<JsonArray>();
  for (const auto& def : ModuleSettings::registry)
  {
    def.describe(list.createNestedObject());
    assert(ModuleSettings::find(def.id));
  }
  assert(!catalog.overflowed());
  assert(list[0]["fields"][1]["min"] == 20);
  assert(list[2]["required"] == false);
  assert(list[0]["defaults"]["animationSpeed"] == 120);
  std::string json;
  serializeJson(doc, json);
  assert(!deserializeJson(doc, json));
  assert(valid());
  assert(doc["modules"][1]["name"] == doc["startModule"]);
  doc["modules"].remove(3);
  doc["modules"][0]["config"]["animationSpeed"] = 250;
  assert(!valid());
  ConfigSchema::addMissingModules(doc);
  assert(valid());
  assert(doc["modules"][0]["config"]["animationSpeed"] == 250);
  assert(doc["modules"][3]["name"] == "Weather");
  assert(doc["modules"][3]["enabled"] == false);
  auto place = doc["modules"][3]["config"]["location"].as<JsonObject>();
  assert(place["name"] == "Berlin");
  place["latitude"] = -91;
  assert(!valid());
  place["latitude"] = -33.9;
  assert(valid());
  place["longitude"] = 181;
  assert(!valid());
  ConfigSchema::defaults(doc);
  doc["modules"][1]["enabled"] = false;
  assert(!valid());
  doc["startModule"] = "Logo";
  assert(valid());
  doc["modules"][2]["enabled"] = false;
  assert(valid());
  doc["startModule"] = "WiFi";
  assert(!valid());
  doc["startModule"] = "Logo";
  doc["modules"][2]["enabled"] = true;
  doc["modules"][1]["name"] = "Logo";
  assert(!valid());
  ConfigSchema::defaults(doc);
  doc["hostname"] = "-bad";
  assert(!valid());
  doc["hostname"] = "desk-2";
  doc["rotationSeconds"] = 20;
  doc["timezone"] = "UTC0";
  assert(valid());
  doc["rotationSeconds"] = -1;
  assert(!valid());
  doc["rotationSeconds"] = 0;
  doc["colors"]["danger"] = "#00XY00";
  assert(!valid());
  ConfigSchema::defaults(doc);
  doc["modules"][0]["config"]["animationSpeed"] = 0;
  assert(!valid());
  assert(!deserializeJson(doc, R"({"current":{"temperature_2m":-1.5,"is_day":0,"weather_code":0},
    "daily":{"time":["2026-12-31","2027-01-01"],"weather_code":[0,73],
    "temperature_2m_min":[-2,-5],"temperature_2m_max":[3,1]}})"));
  WeatherData::Reading sample = {};
  assert(WeatherData::parse(doc.as<JsonObjectConst>(),sample));
  assert(sample.night && sample.current == -1.5 && sample.low == -5 && sample.high == 1);
  assert(WeatherData::sky(sample.nextCode) == WeatherData::Snow);
  assert(!strcmp(sample.tomorrow, "2027-01-01"));
  doc["daily"]["temperature_2m_min"][1] = nullptr;
  assert(!WeatherData::parse(doc.as<JsonObjectConst>(),sample));
  assert(sample.low == -5);
  std::cout << "Config and weather tests passed\n";
}
