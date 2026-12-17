#pragma once
#include "Habit.h"
#include "Community.h"
#include "ConfigManager.h"
#ifdef ARDUINO
#include <Preferences.h>
#endif

namespace Layout {
// One bounded NVS blob. Reclaim removed instances on the next write.
template<class Store>
bool habitRecord(Store& prefs,const char* id,Habit& habit,bool write,JsonObjectConst config) {
  struct Record { char name[25]; Habit value; };
  Record records[Community::limit]={};
  // Open read/write to distinguish a new namespace from an NVS failure.
  if (!prefs.begin("icodesk-habits",false)) return false;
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
      for (JsonObjectConst m:config["modules"].as<JsonArrayConst>())
        if (m["name"]==row.name && m["moduleId"]=="layout") used=true;
      if (!used) available=&row;
    }
  }
  if (!write) { habit=Habit{}; return true; }
  if (!available || strlen(id)>=sizeof(available->name)) return false;
  memcpy(available->name,id,strlen(id)+1);
  available->value=habit;
  if (prefs.putBytes("v1",records,sizeof(records))!=sizeof(records)) return false;
  Record check[Community::limit];
  return prefs.getBytes("v1",check,sizeof(check))==sizeof(check) &&
         memcmp(records,check,sizeof(records))==0;
}
#ifdef ARDUINO
inline bool habitRecord(const char* id,Habit& habit,bool write) {
  Preferences prefs;
  return habitRecord(prefs,id,habit,write,ConfigManager::current());
}
#endif
}
