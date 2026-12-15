#include "Leak.h"
#include <Bridge.h>
using namespace Bridge;
QueueHandle_t bursts;
// Capture only pulse widths here. Decode repeated rows in the foreground.
void IRAM_ATTR edge() {
  static uint32_t previous;
  static uint64_t row;
  static unsigned bits;
  uint32_t now = micros(), dt = now - previous;
  previous = now;
  if (digitalRead(4)) {
    if (dt > 1400) {
      bits = 0;
      row = 0;
    }
    return;
  }
  if (dt < 220 || dt > 1250) {
    bits = 0;
    row = 0;
    return;
  }
  row = (row << 1) | (dt > 680);
  if (++bits == 48) {
    xQueueSendFromISR(bursts, &row, nullptr);
    bits = 0;
    row = 0;
  }
}
struct Sensor {
  uint16_t id;
  uint32_t seen;
  int battery;
  const char *event;
  bool wet;
};
Sensor sensors[16];
unsigned used;
void setup() {
  begin(
      R"HTML(<p>Last events · a button press clears the leak flag after drying. Check the physical alarms independently.</p><div id=list></div>
 <script>window.render=async()=>{if($('list').contains(document.activeElement))return;let rows=await(await fetch('/sensors')).json(),box=$('list');box.replaceChildren();for(let s of rows){
 let line=document.createElement('p'),label=document.createElement('input');label.placeholder=s.id;label.value=localStorage[s.id]||'';label.onchange=()=>localStorage[s.id]=label.value;
 line.append(label,' '+s.id+' · '+s.event+' · '+s.age_s+' s ago'+(s.leak?' · LEAK':''));if(s.leak)line.style.color='#b11';box.append(line)}}</script>)HTML");
  web.on("/sensors", HTTP_GET, [] {
    String list = "[";
    for (unsigned i = 0; i < used; i++) {
      auto s = sensors[i];
      char row[155];
      snprintf(row, sizeof row, R"({"id":"%04X","event":"%s","age_s":%u,"battery":%d,"leak":%s})", s.id,
               s.event, (millis() - s.seen) / 1000, s.battery, s.wet ? "true" : "false");
      if (i)
        list += ',';
      list += row;
    }
    web.send(200, "application/json", list + "]");
  });
  bursts = xQueueCreate(32, sizeof(uint64_t));
  if (!bursts)
    return;
  pinMode(4, INPUT);
  attachInterrupt(4, edge, CHANGE);
  state = "listening";
}
void loop() {
  poll();
  static uint64_t prior;
  static unsigned count;
  static uint32_t seen;
  uint64_t row;
  while (bursts && xQueueReceive(bursts, &row, 0)) {
    if (row != prior || millis() - seen > 450)
      count = 0;
    prior = row;
    seen = millis();
    if (++count != 3)
      continue;
    Alarm a;
    if (!parseLeak(row, a))
      continue;
    unsigned i = 0;
    while (i < used && sensors[i].id != a.id)
      i++;
    if (i == used) {
      if (used < 16)
        used++;
      else {
        i = 0;
        for (unsigned j = 1; j < 16; j++)
          if (seen - sensors[j].seen > seen - sensors[i].seen)
            i = j;
      }
      sensors[i] = {a.id, seen, -1, a.name, false};
    }
    auto &s = sensors[i];
    s.seen = seen;
    s.event = a.name;
    if (a.battery >= 0)
      s.battery = a.battery;
    if (!strcmp(a.name, "leak"))
      s.wet = true;
    if (!strcmp(a.name, "button"))
      s.wet = false;
    report(R"({"id":"%04X","event":"%s","battery":%d,"leak":%s})", a.id, a.name, s.battery,
           s.wet ? "true" : "false");
  }
}
