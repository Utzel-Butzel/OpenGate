#include <Trend.h>
#include <Wire.h>
using namespace Bridge;
bool waiting;
uint32_t nextAt;
float ph;
void setup() {
  Wire.begin(8, 9, 100000);
  static String html = String("<h1 id=ph>Waiting for pH</h1>") + Trend::plot + R"HTML(
 <button onclick="post('/marker')">Mark external calibration</button>
 <script>window.render=s=>$('ph').textContent=s.sequence&&s.age_s<90?'pH '+s.last.ph:s.state</script>)HTML";
  begin(html.c_str());
  Trend::route();
  web.on("/marker", HTTP_POST, [] {
    if (!allowed())
      return;
    if (!sequence || millis() - updated > 90000)
      return reply(503, "No recent reading");
    Trend::record(ph, 600000, true);
    reply(200, "Marked. The probe settings have not changed");
  });
}
void loop() {
  poll();
  if (!due(nextAt))
    return;
  if (!waiting) {
    Wire.beginTransmission(0x63);
    Wire.write('R');
    waiting = Wire.endTransmission() == 0;
    nextAt = millis() + (waiting ? 1000 : 5000);
    if (!waiting)
      state = "check I2C";
    return;
  }
  waiting = false;
  nextAt = millis() + 59000;
  int count = Wire.requestFrom(uint8_t(0x63), size_t(16));
  if (count < 3 || Wire.read() != 1) {
    state = "read failed";
    return;
  }
  char text[16] = {};
  for (int i = 0; i < count - 1; i++)
    text[i] = Wire.read();
  char *end;
  float v = strtof(text, &end);
  if (end == text || *end || !isfinite(v) || v < 0 || v > 14) {
    state = "invalid reading";
    return;
  }
  state = "receiving";
  ph = v;
  report(R"({"ph":%.3f})", v);
  Trend::record(ph, 600000);
}
