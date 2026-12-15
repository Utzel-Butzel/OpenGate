#include <DeviceOptions.h>
using namespace Bridge;
volatile uint32_t pulses;
void IRAM_ATTR pulse() { ++pulses; }
int speedPercent;
uint32_t lastSample, priorPulses, seconds, saved, runtimeMs;
void setup() {
  pinMode(4, OUTPUT);
  digitalWrite(4, LOW);
  ledcSetup(0, 100, 8);
  ledcAttachPin(5, 0);
  ledcWrite(0, 0);
  pinMode(6, INPUT_PULLUP);
  attachInterrupt(6, pulse, RISING);
  begin(
      R"HTML(<p>Fan speed</p><input id=speed type=range min=0 max=100 value=0 oninput="$('v').textContent=this.value">
 <button onclick="post('/fan',new URLSearchParams({percent:$('speed').value}))">Set <span id=v>0</span>%</button>
 <button onclick="post('/fan',new URLSearchParams({percent:0}))">Off</button>
 <p>After replacing the filter, hold BOOT and <button onclick="post('/filter')">Reset hours</button></p>)HTML");
  prefs.begin("og-air", false);
  seconds = saved = prefs.getUInt("runtime", 0);
  web.on("/filter", HTTP_POST, [] {
    if (!allowed())
      return;
    if (digitalRead(0))
      return reply(403, "Hold BOOT");
    runtimeMs = saved = seconds = 0;
    prefs.putUInt("runtime", 0);
    reply(200, "Counter reset");
  });
  web.on("/fan", HTTP_POST, [] {
    if (!allowed())
      return;
    int v;
    if (!Options::number("percent", 0, 100, v))
      return reply(400, "Expected 0 to 100");
    speedPercent = v;
    if (!v)
      digitalWrite(4, LOW);
    ledcSetup(0, 100 + 2 * v, 8);
    ledcWrite(0, v ? 128 : 0);
    if (v)
      digitalWrite(4, HIGH);
    if (!v && seconds != saved) {
      saved = seconds;
      prefs.putUInt("runtime", saved);
    }
    reply(200, "Applied");
  });
}
void loop() {
  poll();
  uint32_t now = millis(), dt = now - lastSample;
  if (dt < 2000)
    return;
  auto latest = pulses;
  uint32_t rpm = (latest - priorPulses) * 30000 / dt;
  priorPulses = latest;
  lastSample = now;
  if (rpm) {
    runtimeMs += dt;
    seconds += runtimeMs / 1000;
    runtimeMs %= 1000;
  }
  if (seconds - saved >= 900) {
    saved = seconds;
    prefs.putUInt("runtime", saved);
  }
  state = !speedPercent ? "off" : rpm ? "running" : "no tachometer";
  report(R"({"percent":%d,"rpm":%u,"filter_hours":%.3f})", speedPercent, rpm, seconds / 3600.);
}
