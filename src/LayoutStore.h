#pragma once
#include "LayoutSchema.h"
#include <LittleFS.h>
#include <mbedtls/sha256.h>

namespace Layout {
// Keep paths below 32 bytes, including the directory and trailing NUL.
// Verify the complete identifier on reads and refuse prefix collisions.
inline String path(const char* id) { return String("/modules/")+String(id).substring(0,20); }
inline String readFile(File& file)
{
  String raw;
  const size_t n=file.size();
  if (!n || n>bytes || !raw.reserve(n)) return raw;
  uint8_t block[256];
  while (raw.length()<n) {
    size_t nr=file.read(block,sizeof(block));
    if (!nr || !raw.concat(reinterpret_cast<const char*>(block),nr)) return String();
  }
  return raw;
}
inline String digest(const String& body)
{
  unsigned char sha[32];
  mbedtls_sha256_ret((const unsigned char*)body.c_str(),body.length(),sha,0);
  char hex[33];
  for (int i=0;i<16;++i) snprintf(hex+2*i,3,"%02x",sha[i]);
  return String(hex);
}
inline bool load(JsonDocument& doc, const char* id)
{
  if (!hash(id)) return false;
  File file=LittleFS.open(path(id),"r");
  if (!file || file.size()>bytes) return false;
  String raw=readFile(file);
  return digest(raw)==id && !deserializeJson(doc,raw) && valid(doc.as<JsonObjectConst>());
}
inline const char* store(const String& raw, const String& id)
{
  if (!hash(id.c_str())) return "digest";
  String target=path(id.c_str());
  if (LittleFS.exists(target)) {
    File existing=LittleFS.open(target,"r");
    if (existing && readFile(existing)==raw) return nullptr;
    return "conflict";
  }
  if (LittleFS.totalBytes()-LittleFS.usedBytes()<raw.length()+32768) return "space";
  if (!LittleFS.exists("/modules") && !LittleFS.mkdir("/modules")) return "mkdir";
  const char* temp="/modules/pending";
  File file=LittleFS.open(temp,"w");
  if (!file) return "open";
  size_t n=file.write((const uint8_t*)raw.c_str(),raw.length());
  file.close();
  if (n!=raw.length()) return "write";
  File check=LittleFS.open(temp,"r");
  if (!check || readFile(check)!=raw) return "verify";
  check.close();
  if (!LittleFS.rename(temp,target.c_str())) return "rename";
  return nullptr;
}
inline bool referencesValid(JsonObjectConst config)
{
  for (JsonObjectConst m:config["modules"].as<JsonArrayConst>()) {
    if (m["moduleId"]!="layout") continue;
    DynamicJsonDocument doc(pool);
    auto c=m["config"];
    if (!load(doc,c["key"]) || !valid(doc.as<JsonObjectConst>(),c["values"].as<JsonObjectConst>())) return false;
  }
  return true;
}
inline bool referenced(JsonObjectConst config,const char* id)
{
  for (JsonObjectConst m:config["modules"].as<JsonArrayConst>())
    if (m["moduleId"]=="layout" && !strncmp(m["config"]["key"] | "",id,strlen(id))) return true;
  return false;
}
// Only remove our own immutable assets once both configuration generations are known.
inline void collect(JsonObjectConst primary,JsonObjectConst backup)
{
  if (!LittleFS.exists("/modules")) return;
  File dir=LittleFS.open("/modules");
  while (File f=dir.openNextFile()) {
    String name=f.name();
    f.close();
    if (name.length()!=20) continue;
    const char* id=name.c_str();
    if (strspn(id,"0123456789abcdef")==20 && !referenced(primary,id) && !referenced(backup,id)) LittleFS.remove(path(id));
  }
}
}
