#include "Radio.h"
#include "Soil.h"
#include <Bridge.h>
using namespace Bridge;
struct Bed {
  uint32_t timestamp;
  String id, json;
};
Bed beds[8];
unsigned band;
bool radio;
void setup() {
  prefs.begin("wh51", false);
  band = prefs.getUInt("band", 868);
  begin(
      R"HTML(<label>Receiver <select id=band><option>868</option><option>433</option><option>915</option></select> MHz</label>
 <button onclick="post('/band',new URLSearchParams({mhz:$('band').value}))">Save and restart</button>
 <div id=beds></div>
 <script>let loaded=false;
 window.render=async s=>{
 const box=$('beds');
 try{
 const b=await(await fetch('/beds',{cache:'no-store'})).json();
 if(!loaded){$('band').value=b.mhz;loaded=true}
 box.replaceChildren();
 for(const {reading:r,age_s} of b.sensors){
 const label=document.createElement("p"),meter=document.createElement("meter");
 label.textContent=r.id+" · "+r.moisture_percent+"% · "+r.battery_mV+" mV · "+age_s+"s ago";
 meter.max=100;meter.value=r.moisture_percent;meter.style="width:100%;height:2rem";label.append(meter);box.append(label)
 }
 if(!b.sensors.length)box.textContent="No recent readings on "+b.mhz+" MHz"
 }catch{box.textContent="Receiver unavailable"}
 }
 </script>)HTML");
  web.on("/band", HTTP_POST, [] {
    if (!allowed())
      return;
    String v = web.arg("mhz");
    if (v != "433" && v != "868" && v != "915")
      return reply(400, "Unsupported band");
    if (!prefs.putUInt("band", v.toInt()))
      return reply(500, "Storage error");
    reply(200, "Restarting");
    delay(250);
    ESP.restart();
  });
  web.on("/beds", HTTP_GET, [] {
    String list = "[";
    for (auto &bed : beds)
      if (bed.id.length() && millis() - bed.timestamp < 300000) {
        if (list.length() > 1)
          list += ',';
        list += String("{\"age_s\":") + String((millis() - bed.timestamp) / 1000) +
                ",\"reading\":" + bed.json + "}";
      }
    web.send(200, "application/json", String("{\"mhz\":") + band + ",\"sensors\":" + list + "]}");
  });
  radio = Radio::tune(band);
  state = radio ? "listening" : "check CC1101";
}
void loop() {
  poll();
  uint8_t p[14];
  if (!radio || !Radio::receive(p) || !validSoil(p))
    return;
  char id[7];
  snprintf(id, sizeof id, "%02x%02x%02x", p[1], p[2], p[3]);
  report(R"({"id":"%s","moisture_percent":%u,"battery_mV":%u,"adc":%u})", id, p[6], (p[4] & 31) * 100,
         ((p[7] & 1) << 8) | p[8]);
  Bed *slot = &beds[0];
  for (auto &b : beds) {
    if (b.id == id) {
      slot = &b;
      break;
    }
    if (!b.id.length() || millis() - b.timestamp > millis() - slot->timestamp)
      slot = &b;
  }
  *slot = {millis(), String(id), values};
}
