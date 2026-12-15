#include <Peripheral.h>
using namespace Peripheral;
Characteristic *io;
const char *queries[] = {"read unit\r", "read set temp\r", "read temp\r"};
bool fahrenheit, awaiting;
unsigned phase;
float goal;
uint32_t nextRead;
bool connectCooker() {
  phase = 0;
  awaiting = false;
  nextRead = millis() + 500;
  io = find("0000ffe0-0000-1000-8000-00805f9b34fb", "0000ffe1-0000-1000-8000-00805f9b34fb");
  return subscribe(io);
}
void reading(Characteristic *, const uint8_t *p, size_t n) {
  if (!awaiting || !n || n > 18)
    return;
  char str[20] = {};
  memcpy(str, p, n);
  if (phase == 0) {
    char c = tolower(p[0]);
    if (c != 'c' && c != 'f')
      return;
    fahrenheit = c == 'f';
  } else {
    char *end;
    float t = strtof(str, &end);
    if (end == str || (*end && *end != '\r' && *end != '\n') || !isfinite(t))
      return;
    if (fahrenheit)
      t = (t - 32) * 5 / 9;
    if (t < -5 || t > 105)
      return;
    if (phase == 1)
      goal = t;
    else
      report(R"({"water_C":%.1f,"target_C":%.1f,"reached":%s})", t, goal, t >= goal ? "true" : "false");
  }
  phase = (phase + 1) % 3;
  awaiting = false;
  nextRead = millis() + (phase ? 200 : 2500);
}
void setup() {
  start(R"HTML(<h2 id=bath></h2><script>let below=false;window.render=s=>{let v=s.last;
 if(s.state!="connected"||s.age_s>10||!s.sequence){$('bath').textContent="Waiting for bath";below=false;return}
 $('bath').textContent=v.water_C+" °C / "+v.target_C+" °C"+(v.reached?" · Ready":"");
 if(below&&v.reached)alert("Water bath reached target");below=!v.reached}</script>)HTML");
}
void loop() {
  if (!service(connectCooker, reading) || !due(nextRead))
    return;
  if (awaiting)
    phase = 0;
  const char *q = queries[phase];
  awaiting = send(io, (const uint8_t *)q, strlen(q));
  nextRead = millis() + 2200;
}
