#pragma once
#include "Habit.h"
#include "Community.h"
#include "ConfigManager.h"
#include <Preferences.h>

namespace Layout {
// One bounded NVS blob. Reclaim removed instances on the next write.
inline bool habitRecord(const char* id,Habit& habit,bool write) {
  struct Record { char name[25]; Habit value; };
  Record records[Community::limit]={};
  Preferences prefs;
  if (!prefs.begin("icodesk-habits",!write)) return false;
  if (prefs.isKey("v1") && prefs.getBytes("v1",records,sizeof(records))!=sizeof(records)) return false;
  Record* available=nullptr;
  for (auto& row:records) {
    if (!strncmp(row.name,id,sizeof(row.name))) {
      if (!write) { habit=row.value; return true; }
      available=&row;
      break;
    }
    if (write && !available) {
      bool used=false;
      for (JsonObjectConst m:ConfigManager::current()["modules"].as<JsonArrayConst>())
        if (m["name"]==row.name && m["moduleId"]=="layout") used=true;
      if (!used) available=&row;
    }
  }
  if (!write || !available) return false;
  strlcpy(available->name,id,sizeof(available->name));
  available->value=habit;
  return prefs.putBytes("v1",records,sizeof(records))==sizeof(records);
}
}
