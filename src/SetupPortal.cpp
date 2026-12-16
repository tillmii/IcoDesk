#include "SetupPortal.h"
#include "ConfigManager.h"
#include <WiFiManager.h>
#include <ArduinoJson.h>

namespace {
// WiFiManager starts an asynchronous scan when the portal opens.
void showSetup(WiFiManager& manager)
{
  auto& web = *manager.server;
  const int count = WiFi.scanComplete();
  Serial.printf("Setup page: scan=%d, heap=%u, stack=%u\n", count,
                ESP.getFreeHeap(), (unsigned)uxTaskGetStackHighWaterMark(nullptr));
  web.sendHeader("Cache-Control", "no-store");
  web.setContentLength(CONTENT_LENGTH_UNKNOWN);
  web.send(200, "text/html; charset=utf-8", "");
  web.sendContent(R"html(<!doctype html><html lang="de"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>IcoDesk WLAN</title><style>
body{background:#101820;color:#fff;font:17px system-ui;margin:9vh auto;padding:0 22px;max-width:380px}
strong{color:#40e0d0}h1{font-size:26px}p{color:#c3ced7}
input,button{box-sizing:border-box;width:100%;padding:13px;border:0;border-radius:8px;font:inherit;margin:7px 0 20px}
button{background:#40e0d0;font-weight:bold}a{color:#40e0d0}
</style><body><strong>)html");
  web.sendContent(ConfigManager::current()["name"].as<const char*>());
  web.sendContent(R"html(</strong><h1>WLAN einrichten</h1>
<p>W&auml;hle dein 2,4-GHz-WLAN oder gib den Namen ein.</p>
<div id="networks" aria-live="polite">Suche WLANs ...</div>
<button type="button" id="scan">Erneut suchen</button>
<form method="post" action="/wifisave">
<label>WLAN-Name<input required name="s" id="ssid" maxlength="32" autocapitalize="off" spellcheck="false"></label>
<label>WLAN-Passwort<input type="password" name="p" maxlength="64"></label>
<button>Verbinden</button></form>
<p>Nach erfolgreicher Verbindung schaltet sich der IcoDesk-Hotspot ab.</p>
<style>#networks{max-height:12em;overflow:auto;margin-bottom:12px}
#networks button{background:#213541;color:white;text-align:left;margin:0 0 4px;overflow-wrap:anywhere;white-space:pre-wrap}
#scan{padding:5px;background:none;color:#40e0d0}</style>
<script>
const list=document.getElementById('networks'), scan=document.getElementById('scan');
async function loadNetworks(refresh=false, retries=12){
  scan.disabled=true;
  list.textContent='Suche WLANs ...';
  try {
    const response=await fetch('/networks',{method:refresh?'POST':'GET',cache:'no-store'});
    if(response.status===202 && retries>0){
      setTimeout(()=>loadNetworks(false,retries-1),750);
      return;
    }
    if(response.status!==200) throw Error();
    const names=new Set(await response.json());
    list.textContent=names.size?'':'Keine WLANs gefunden.';
    names.forEach(name=>{
      const row=document.createElement('button');
      row.type='button';
      row.textContent=name;
      row.onclick=()=>{
        document.getElementById('ssid').value=name;
        document.querySelector('[name=p]').focus();
      };
      list.appendChild(row);
    });
  } catch(e) { list.textContent='Suche fehlgeschlagen. Bitte erneut suchen oder Namen eingeben.'; }
  scan.disabled=false;
}
scan.onclick=()=>loadNetworks(true);
loadNetworks();
</script></body></html>)html");
  web.sendContent("");
}

void showNetworks(WiFiManager& manager)
{
  auto& web = *manager.server;
  int count = WiFi.scanComplete();
  // Only an explicit retry can trigger a new scan while the phone is connected.
  if (web.method() == HTTP_POST && count != WIFI_SCAN_RUNNING)
    count = WiFi.scanNetworks(true);
  web.sendHeader("Cache-Control", "no-store");
  if (count < 0)
  {
    web.send(count == WIFI_SCAN_RUNNING ? 202 : 503, "application/json", "[]");
    return;
  }
  web.setContentLength(CONTENT_LENGTH_UNKNOWN);
  web.send(200, "application/json", "");
  web.sendContent("[");
  bool first = true;
  for (int i = 0; i < count && i < 64; ++i)
  {
    String ssid = WiFi.SSID(i);
    if (!ssid.length()) continue;
    StaticJsonDocument<96> name;
    name.set(ssid);
    String encoded;
    serializeJson(name, encoded);
    if (!first) web.sendContent(",");
    web.sendContent(encoded);
    first = false;
  }
  web.sendContent("]");
  web.sendContent("");
}
}

void SetupPortal::attach(WiFiManager& manager)
{
  manager.setWebServerCallback([&manager] {
    // Register before the built-in routes. Keep WiFiManager's save handler.
    manager.server->on("/", HTTP_GET, [&manager] { showSetup(manager); });
    manager.server->on("/wifi", HTTP_GET, [&manager] { showSetup(manager); });
    manager.server->on("/networks", HTTP_GET, [&manager] { showNetworks(manager); });
    manager.server->on("/networks", HTTP_POST, [&manager] { showNetworks(manager); });
  });
}
