#pragma once
#include "Community.h"

namespace Trial {
constexpr size_t capacity = Layout::pool + 2048;
enum class Action { Start, Change, Renew, Stop };

struct Request {
  Action action;
  const char* owner;
  JsonObjectConst entry;
  DynamicJsonDocument* document;
  int status;
};

inline bool parse(JsonObjectConst body, Request& request)
{
  if (!Community::label(body["id"],32)) return false;
  request.owner = body["id"];
  if (strspn(request.owner,"0123456789abcdef") != 32) return false;
  auto action = body["action"];
  if (action == "start") request.action = Action::Start;
  else if (action == "change") request.action = Action::Change;
  else if (action == "renew") request.action = Action::Renew;
  else if (action == "stop") request.action = Action::Stop;
  else return false;
  if (request.action == Action::Renew || request.action == Action::Stop) return body.size() == 2;
  request.entry = body["entry"].as<JsonObjectConst>();
  return body.size() == 3 && request.entry["name"] == "m-trial" &&
         request.entry["enabled"] == true && Community::validEntry(request.entry,true);
}

struct Lease {
  char owner[33] = {};
  uint32_t renewed = 0;
  bool active() const { return owner[0] != 0; }
  bool expired(uint32_t now) const { return active() && uint32_t(now-renewed) >= 6000; }
  bool accepts(const Request& request) const
  {
    if (request.action == Action::Start) return !active();
    return active() && !strcmp(owner,request.owner);
  }
  void clear() { owner[0] = 0; }
};
}
