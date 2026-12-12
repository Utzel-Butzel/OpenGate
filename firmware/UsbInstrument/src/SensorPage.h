#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <GateImprov.h>
#include <esp_timer.h>
#include "UsbInstrument.h"
#include "Measurement.h"

namespace SensorPage {
using Instrument::Measurement;
inline WebServer web(80);
inline portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
inline Measurement snapshot;
// Only the USB task modifies pending. HTTP reads the complete published copy.
inline Measurement pending;
inline void publish() {
  portENTER_CRITICAL(&lock);
  snapshot = pending;
  portEXIT_CRITICAL(&lock);
}
inline void reset(const char *reason, const char *model = "") {
  pending = {};
  pending.status = reason;
  pending.model = model;
  publish();
}
inline void offline(const char *reason) { reset(reason); }

inline void readings() {
  portENTER_CRITICAL(&lock);
  Measurement s = snapshot;
  portEXIT_CRITICAL(&lock);
  const auto now = esp_timer_get_time();
  auto number = [now](const Instrument::Value &value, int precision) {
    return value.current(now) ? String(value.number, precision) : String("null");
  };
  if (!(s.temperature.current(now) || s.co2.current(now) || s.humidity.current(now)) &&
      (s.temperature.time >= 0 || s.co2.time >= 0)) s.status = "No fresh data";
  char json[240];
  snprintf(json, sizeof(json),
           "{\"model\":\"%s\",\"status\":\"%s\",\"temperature_c\":%s,\"humidity_pct\":%s,\"co2_ppm\":%s}",
           s.model, s.status, number(s.temperature, 2).c_str(), number(s.humidity, 1).c_str(),
           number(s.co2, 0).c_str());
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", json);
}

inline void page() {
  web.send_P(200, "text/html; charset=utf-8", R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Sensor · OpenGate</title>
<style>
body{max-width:460px;margin:10vh auto;padding:0 20px;font:16px/1.5 system-ui;background:#f4f4ed;color:#153a34}
small{letter-spacing:.13em;font-weight:650}h1{font-size:1.75rem;margin:.5em 0}
output{color:#486761}section{margin:20px 0;border-radius:20px;background:white;overflow:hidden}
article{padding:18px 22px;border-bottom:1px solid #eee}strong{font-size:2rem;display:block;font-variant-numeric:tabular-nums}a{color:inherit}
</style><small>OPENGATE / SENSOR</small><h1>USB sensor</h1><output aria-live="polite">Connecting…</output>
<section></section><a href="/readings">View JSON</a>
<script>
const metrics=[['co2_ppm','Carbon dioxide','ppm'],['temperature_c','Temperature','°C'],['humidity_pct','Relative humidity','%']];
async function refresh(){
  let data;
  try {
    const response=await fetch('/readings',{cache:'no-store',signal:AbortSignal.timeout(3500)});
    data=await response.json();
  } catch { data={status:'Gate unreachable'}; }
  document.querySelector('h1').textContent=data.model||'USB sensor';
  document.querySelector('output').textContent=data.status;
  const list=document.querySelector('section');
  list.replaceChildren();
  for(const [key,name,unit] of metrics){
    if(data[key]==null)continue;
    const row=document.createElement('article'), value=document.createElement('strong');
    value.textContent=data[key]+' '+unit;
    row.append(name,value);
    list.append(row);
  }
  setTimeout(refresh,1500);
}
refresh();
</script></html>)HTML");
}

inline void begin(const Instrument::Driver &profile) {
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  Instrument::begin(profile);
  web.on("/", HTTP_GET, page);
  web.on("/readings", HTTP_GET, readings);
  web.begin();
}
inline void poll() {
  GateImprov::poll();
  web.handleClient();
  delay(2);
}
}
