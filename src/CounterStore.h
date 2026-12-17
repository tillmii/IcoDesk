#pragma once
#include "LayoutSchema.h"

namespace Layout {
inline bool retained(JsonObjectConst def,const char* key) {
  for (JsonVariantConst v:def["persist"].as<JsonArrayConst>()) if (v==key) return true;
  return false;
}

inline bool restoreCounters(JsonObjectConst def,JsonObjectConst saved,int* state,int& day) {
  auto values=saved["values"].as<JsonObjectConst>();
  if (values.isNull() || !saved["day"].is<int>() || saved["day"].as<int>()<0) return false;
  for (auto v:values) if (!integer(v.value(),-999999,999999)) return false;
  int i=0;
  bool restored=false;
  for (auto p:def["state"].as<JsonObjectConst>()) {
    const char* k=p.key().c_str();
    if (retained(def,k) && values.containsKey(k)) {
      state[i]=values[k].as<int>();
      restored=true;
    }
    ++i;
  }
  if (restored && def["actions"]["onNewDay"].size()) day=saved["day"];
  return true;
}
inline void snapshotCounters(JsonDocument& doc,JsonObjectConst def,const int* state,int day) {
  doc.clear();
  doc["day"]=def["actions"]["onNewDay"].size()?day:0;
  auto values=doc.createNestedObject("values");
  int i=0;
  for (auto p:def["state"].as<JsonObjectConst>()) {
    const char* k=p.key().c_str();
    if (retained(def,k)) values[k]=state[i];
    ++i;
  }
}
}

#ifdef ARDUINO
#include <LittleFS.h>
namespace Layout {
// The layout hash changes on edits. The installed module name stays stable.
inline String counterPath(const char* id) { return String("/cnt/")+id; }
inline bool saveCounters(const char* id,JsonObjectConst def,const int* state,int day) {
  if (!LittleFS.exists("/cnt") && !LittleFS.mkdir("/cnt")) return false;
  DynamicJsonDocument doc(1536);
  snapshotCounters(doc,def,state,day);
  if (doc.overflowed()) return false;
  const char* pending="/cnt/.tmp";
  File f=LittleFS.open(pending,"w");
  if (!f) return false;
  const size_t n=serializeJson(doc,f);
  f.close();
  if (n!=measureJson(doc)) return false;
  File check=LittleFS.open(pending,"r");
  if (!check || check.size()!=n) return false;
  String data;
  if (!data.reserve(n) || serializeJson(doc,data)!=n) return false;
  for (size_t i=0;i<n;++i) if (check.read()!=data[i]) return false;
  check.close();
  return LittleFS.rename(pending,counterPath(id).c_str());
}
inline bool loadCounters(const char* id,JsonObjectConst def,int* state,int& day) {
  const String path=counterPath(id);
  if (!LittleFS.exists(path)) return true;
  if (!def["persist"].size()) return LittleFS.remove(path);
  DynamicJsonDocument doc(1536);
  File file=LittleFS.open(path,"r");
  if (!file || file.size()>1024 || deserializeJson(doc,file)) return false;
  file.close();
  const auto saved=doc.as<JsonObjectConst>();
  if (!restoreCounters(def,saved,state,day)) return false;
  for (auto p:saved["values"].as<JsonObjectConst>())
    if (!retained(def,p.key().c_str())) return saveCounters(id,def,state,day);
  return true;
}
inline void collectCounters(JsonObjectConst config) {
  if (!LittleFS.exists("/cnt")) return;
  File dir=LittleFS.open("/cnt");
  while (File f=dir.openNextFile()) {
    String name=f.name();
    f.close();
    if (!name.startsWith("m-")) continue;
    bool installed=false;
    for (JsonObjectConst m:config["modules"].as<JsonArrayConst>())
      if (m["moduleId"]=="layout" && m["name"]==name.c_str()) installed=true;
    if (!installed) LittleFS.remove(counterPath(name.c_str()));
  }
}
}
#endif
