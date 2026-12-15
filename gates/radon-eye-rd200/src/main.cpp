#include <Peripheral.h>
#include <cmath>
using namespace Peripheral;
struct Reading {
  uint32_t seconds;
  float value;
};
Reading history[144];
unsigned pos, count;
uint32_t requestAt, logAt;
Characteristic *command;
uint8_t opcode;
bool connectMonitor() {
  requestAt = millis() + 500;
  const char *svc = "00001523-1212-efde-1523-785feabcd123";
  opcode = 0x50;
  command = find(svc, "00001524-1212-efde-1523-785feabcd123");
  if (command)
    return subscribe(find(svc, "00001525-1212-efde-1523-785feabcd123"));
  svc = "00001523-0000-1000-8000-00805f9b34fb";
  opcode = 0x40;
  command = find(svc, "00001524-0000-1000-8000-00805f9b34fb");
  return command && subscribe(find(svc, "00001525-0000-1000-8000-00805f9b34fb"));
}
void sample(Characteristic *, const uint8_t *p, size_t n) {
  float v[3];
  if (!n || p[0] != opcode || n < (opcode == 0x50 ? 20 : 68))
    return;
  for (unsigned i = 0; i < 3; i++) {
    if (opcode == 0x50) {
      memcpy(v + i, p + 2 + 4 * i, 4);
      v[i] *= 37;
    } else
      v[i] = le(p + 33 + 2 * i);
    if (!std::isfinite(v[i]) || v[i] < 0 || v[i] > 100000)
      return;
  }
  report(R"({"current_Bq_m3":%.1f,"day_Bq_m3":%.1f,"month_Bq_m3":%.1f})", v[0], v[1], v[2]);
  if (!count || due(logAt)) {
    history[pos] = {millis() / 1000, v[0]};
    pos = (pos + 1) % 144;
    if (count < 144)
      count++;
    logAt = millis() + 600000;
  }
}
void setup() {
  start(R"HTML(<h2 id=now>Waiting for reading</h2>
 <script>window.render=s=>{$('now').textContent=s.sequence&&s.age_s<130?s.last.current_Bq_m3+" Bq/m³":"Waiting for reading"}</script>
 <a href="/history.csv"  download>Download recent samples</a>)HTML");
  web.on("/history.csv", HTTP_GET, [] {
    String csv = "uptime_s,current_Bq_m3\n";
    csv.reserve(3600);
    for (unsigned i = 0; i < count; i++) {
      auto r = history[(pos + 144 - count + i) % 144];
      csv += String(r.seconds) + "," + String(r.value, 1) + "\n";
    }
    web.send(200, "text/csv", csv);
  });
}
void loop() {
  if (service(connectMonitor, sample) && due(requestAt)) {
    send(command, {opcode});
    requestAt = millis() + 60000;
  }
}
