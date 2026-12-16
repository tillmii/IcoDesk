#pragma once
#include <stdint.h>
#include <string.h>

// All calls are serialized by the WebServer task. A second tab cannot
// extend or dismiss a prompt that belongs to a different dialog.
class PinPrompt {
  char owner[33] = {};
  uint32_t opened = 0, window = 0, blockedAt = 0;
  bool blocked = false;
  unsigned starts = 0;
public:
  bool expire(uint32_t now) {
    if (!owner[0] || now - opened < 60000) return false;
    owner[0] = 0;
    blocked = true;
    blockedAt = opened + 60000;
    return true;
  }
  bool open(const char* id, uint32_t now) {
    if (strlen(id)!=32 || strspn(id,"0123456789abcdef")!=32) return false;
    if (owner[0]) return !strcmp(id,owner);
    if (blocked && now - blockedAt < 15000) return false;
    blocked = false;
    if (!starts || now - window >= 75000) { window = now; starts = 0; }
    if (starts >= 4) return false;
    ++starts;
    opened = now;
    memcpy(owner,id,sizeof(owner));
    return true;
  }
  bool close(const char* id, uint32_t now) {
    if (!owner[0] || strcmp(id,owner)) return false;
    owner[0] = 0;
    if (now - opened >= 15000) { blocked = true; blockedAt = now; }
    return true;
  }
  void authenticated() { owner[0] = 0; starts = 0; blocked = false; }
};
