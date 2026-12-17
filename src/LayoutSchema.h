#pragma once
#include "ModuleDefinition.h"

namespace Layout {
constexpr size_t bytes = 8192, pool = 16384;
inline bool text(JsonVariantConst v, size_t max, bool empty=false)
{
  auto s=v.as<JsonString>();
  if (!s || s.size()>max || (!empty && !s.size())) return false;
  for (size_t i=0;i<s.size();++i) if (s.c_str()[i]<32 || s.c_str()[i]>126) return false;
  return true;
}
inline bool key(const char* s)
{
  return s && *s && strlen(s)<=20 && strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")==strlen(s)
    && strcmp(s,"__proto__") && strcmp(s,"constructor") && strcmp(s,"prototype");
}
inline bool hash(const char* s)
{
  return s && strlen(s)==32 && strspn(s,"0123456789abcdef")==32;
}
inline bool integer(JsonVariantConst v,int low,int high)
{
  return v.is<int>() && v.as<int>()>=low && v.as<int>()<=high;
}
inline bool field(JsonObjectConst f, JsonVariantConst v)
{
  auto type=f["type"];
  if (type=="number") return integer(f["min"],-999999,999999) && integer(f["max"],-999999,999999)
    && integer(v,f["min"],f["max"]);
  if (type=="checkbox") return v.is<bool>();
  if (!text(v,40,true)) return false;
  const char* s=v;
  if (type=="color") return ModuleSettings::color(s);
  if (type=="time") return strlen(s)==5 && s[2]==':' && strspn(s,"0123456789")==2 &&
    strspn(s+3,"0123456789")==2 && atoi(s)<24 && atoi(s+3)<60;
  if (type=="date") {
    if (strlen(s)!=10 || s[4]!='-' || s[7]!='-' || strspn(s,"0123456789")!=4 ||
        strspn(s+5,"0123456789")!=2 || strspn(s+8,"0123456789")!=2) return false;
    int y=atoi(s),m=atoi(s+5),d=atoi(s+8);
    const int days[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    return y>=2000 && y<=2099 && m>=1 && m<=12 && d>=1 && d<=days[m]+(m==2 && y%4==0);
  }
  if (type=="select") {
    auto options=f["options"].as<JsonArrayConst>();
    if (!options.size() || options.size()>12) return false;
    bool found=false;
    for (auto option:options) {
      if (!text(option,40)) return false;
      if (option==s) found=true;
    }
    return found;
  }
  return type=="text";
}
inline bool scalar(JsonVariantConst v)
{
  return integer(v,-999999,999999) || text(v,64) || v.is<bool>();
}
inline bool valid(JsonObjectConst def, JsonObjectConst values=JsonObjectConst())
{
  auto elements=def["layout"].as<JsonArrayConst>();
  auto settings=def["settings"].as<JsonArrayConst>();
  auto state=def["state"].as<JsonObjectConst>();
  auto actions=def["actions"].as<JsonObjectConst>();
  if (def["engine"]!="layout-v1" || !text(def["id"],32) || !text(def["title"],18) ||
      !integer(def["version"],1,65535) || !elements.size() || elements.size()>32 ||
      settings.size()>12 || state.size()>16 || measureJson(def)>bytes ||
      (def.containsKey("settings") && settings.isNull()) || (def.containsKey("state") && state.isNull()) ||
      (def.containsKey("actions") && actions.isNull()) ||
      (!values.isNull() && values.size()!=settings.size())) return false;
  for (JsonObjectConst f:settings) {
    const char* name=f["key"];
    if (!key(name) || !text(f["label"],48) || !field(f,f["default"]) ||
        (!values.isNull() && !field(f,values[name]))) return false;
    unsigned matches=0;
    for (JsonObjectConst other:settings) if (other["key"]==name) ++matches;
    if (matches!=1) return false;
  }
  for (auto pair:state) if (!key(pair.key().c_str()) || !integer(pair.value(),-999999,999999)) return false;
  auto persist=def["persist"].as<JsonArrayConst>();
  if ((def.containsKey("persist") && persist.isNull()) || persist.size()>16) return false;
  for (JsonVariantConst v:persist) {
    const char* name=v.as<const char*>();
    if (!text(v,20) || !key(name) || !state.containsKey(name)) return false;
    int matches=0;
    for (JsonVariantConst k:persist) if (k==name) ++matches;
    if (matches!=1) return false;
  }
  for (auto pair:actions) {
    auto event=pair.key().c_str();
    auto list=pair.value().as<JsonArrayConst>();
    if ((strcmp(event,"onClick") && strcmp(event,"onNewDay")) || list.isNull() || list.size()>16) return false;
    for (JsonObjectConst a:list) {
      for (JsonVariantConst k:persist) {
        if (a.containsKey("pulseMs") && k==a["target"]) return false;
        if (a["daily"]==true && (k=="done" || k=="streak" || k=="best")) return false;
      }
      auto t=a["type"];
      if(a.containsKey("daily") && (a["daily"]!=true || strcmp(event,"onClick") || t!="toggle" ||
          a["target"]!="done" || !state.containsKey("streak") || !state.containsKey("best") || list.size()!=1)) return false;
      if(a.containsKey("pulseMs") && (t!="set" || !integer(a["pulseMs"],100,60000))) return false;
      if (!key(a["target"]) || !state.containsKey(a["target"].as<const char*>()) ||
          (t!="toggle" && t!="reset" && !((t=="set" || t=="increment" || t=="decrement") && scalar(a["value"])))) return false;
    }
  }
  for (JsonObjectConst e:elements) {
    auto t=e["type"];
    if (!integer(e["x"],0,127) || !integer(e["y"],0,159) ||
        (e.containsKey("color") && !text(e["color"],64)) ||
        (e.containsKey("visible") && !scalar(e["visible"]))) return false;
    if (e.containsKey("stroke") && (!integer(e["stroke"],1,9) || e["stroke"].as<int>()%2==0)) return false;
    if (t=="text" || t=="number") {
      if (!scalar(e["value"]) || (e.containsKey("size") && !integer(e["size"],1,5)) ||
          (e.containsKey("decimals") && !integer(e["decimals"],0,3)) ||
          (e.containsKey("align") && e["align"]!="left" && e["align"]!="right" && e["align"]!="center")) return false;
    } else if (t=="line") {
      if (!integer(e["x2"],0,127) || !integer(e["y2"],0,159)) return false;
    } else if (t=="rect" || t=="progress") {
      if (!integer(e["width"],1,128) || !integer(e["height"],1,160)) return false;
    } else if (t=="circle" || t=="ring") {
      if (!integer(e["radius"],1,64)) return false;
    } else return false;
    if ((t=="progress" || t=="ring") && (!scalar(e["value"]) || !scalar(e["max"]))) return false;
    if (e.containsKey("fill") && !e["fill"].is<bool>()) return false;
    if (e.containsKey("vertical") && !e["vertical"].is<bool>()) return false;
  }
  return true;
}
}
