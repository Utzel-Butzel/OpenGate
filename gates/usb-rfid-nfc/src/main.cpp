#include <Arduino.h>
#include <GateImprov.h>
#include <WebServer.h>
#include <WiFi.h>
#include "TagHost.h"

namespace {
WebServer web(80);
void tag() {
  auto s = TagHost::latest();
  const char *mode = s.mode == Reader::Mode::Ccid ? "ccid" :
                     s.mode == Reader::Mode::Keyboard ? "keyboard" : "none";
  // Identifiers have already passed the reader-specific character and length checks.
  char json[384];
  snprintf(json, sizeof(json), "{\"mode\":\"%s\",\"status\":\"%s\",\"sequence\":%lu,\"id\":%s%s%s}",
           mode, s.status, (unsigned long)s.sequence, s.id[0] ? "\"" : "null", s.id, s.id[0] ? "\"" : "");
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", json);
}
void page() {
  web.send_P(200, "text/html; charset=utf-8", R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>USB RFID &amp; NFC reader</title><style>
body{font:1.1rem system-ui;max-width:38rem;margin:3rem auto;padding:0 1rem}
dt{margin-top:1rem}dd{margin:.25rem 0}#id{font:1.5rem ui-monospace,monospace;overflow-wrap:anywhere}
</style><h1>USB RFID &amp; NFC reader</h1><p id="status" role="status">Connecting…</p>
<dl><dt>Last identifier</dt><dd id="id">—</dd><dt>Reader mode</dt><dd id="mode">—</dd>
<dt>Scan number</dt><dd id="sequence">—</dd></dl><a href="/tag">Tag JSON</a>
<script>
async function refresh(){
  try{
    const reply=await fetch('/tag',{cache:'no-store'});
    if(!reply.ok) throw Error();
    const tag=await reply.json();
    for(const key of ['status','mode','id','sequence'])
      document.getElementById(key).textContent=tag[key]??'—';
  }catch{
    document.getElementById('status').textContent='Gate unreachable';
    for(const key of ['mode','id','sequence']) document.getElementById(key).textContent='—';
  }
  setTimeout(refresh,500);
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
  TagHost::begin();
  web.on("/", HTTP_GET, page);
  web.on("/tag", HTTP_GET, tag);
  web.begin();
}
void loop() {
  GateImprov::poll();
  web.handleClient();
  static IPAddress lastAddress;
  IPAddress address = WiFi.localIP();
  if (address != lastAddress) {
    lastAddress = address;
    if (uint32_t(address)) Serial.printf("RFID/NFC: http://%s/\n", address.toString().c_str());
  }
  delay(2);
}
