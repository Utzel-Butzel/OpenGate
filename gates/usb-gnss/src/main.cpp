#include <Arduino.h>
#include <GateImprov.h>
#include <WebServer.h>
#include <WiFi.h>
#include "GnssHost.h"

namespace {
WebServer web(80);
void position() {
  const auto s = GnssHost::latest();
  char json[240];
  if (s.fix.valid) {
    snprintf(json, sizeof(json),
      "{\"fix\":true,\"status\":\"%s\",\"latitude\":%.7f,\"longitude\":%.7f,\"utc\":\"%s\"}",
      s.status, s.fix.latitude, s.fix.longitude, s.fix.utc);
  } else {
    snprintf(json, sizeof(json),
      "{\"fix\":false,\"status\":\"%s\",\"latitude\":null,\"longitude\":null,\"utc\":null}", s.status);
  }
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", json);
}

void page() {
  web.send_P(200, "text/html; charset=utf-8", R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>USB GNSS receiver</title><style>
body{font:1.1rem system-ui;max-width:36rem;margin:3rem auto;padding:0 1rem}
dt{margin-top:1rem}dd{margin:.25rem 0;font:1.5rem ui-monospace,monospace}
</style><h1>USB GNSS receiver</h1><p id="status" role="status">Connecting…</p>
<dl><dt>Latitude</dt><dd id="latitude">—</dd><dt>Longitude</dt><dd id="longitude">—</dd>
<dt>Fix time (UTC)</dt><dd id="utc">—</dd></dl><a href="/position">Position JSON</a>
<script>
async function refresh(){
  let data={status:'Gate unreachable'};
  try{
    const reply=await fetch('/position',{cache:'no-store',signal:AbortSignal.timeout(3000)});
    if(reply.ok) data=await reply.json();
  }catch{}
  for(const key of ['status','latitude','longitude','utc'])
    document.getElementById(key).textContent=data[key]??'—';
  setTimeout(refresh,1000);
}
refresh();
</script></html>)HTML");
}
}
void setup() {
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  GnssHost::begin();
  web.on("/",HTTP_GET,page);
  web.on("/position",HTTP_GET,position);
  web.begin();
}
void loop() {
  GateImprov::poll();
  web.handleClient();
  static IPAddress lastAddress;
  IPAddress address = WiFi.localIP();
  if (address != lastAddress) {
    lastAddress = address;
    if (uint32_t(address)) Serial.printf("GNSS: http://%s/\n", address.toString().c_str());
  }
  delay(2);
}
