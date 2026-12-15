#include <DeviceOptions.h>
#include <SPI.h>
using namespace Bridge;
const int cs = 10, irq = 4;
uint32_t strikes, noise, disturbers;
bool active;
uint8_t accessReg(uint8_t reg, int value = -1) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE1));
  digitalWrite(cs, LOW);
  SPI.transfer(reg | (value < 0 ? 0x40 : 0));
  uint8_t result = SPI.transfer(value < 0 ? 0 : value);
  digitalWrite(cs, HIGH);
  if (value < 0) {
    digitalWrite(cs, LOW);
    digitalWrite(cs, HIGH);
  }
  SPI.endTransaction();
  return result;
}
void calibrate(int cap) {
  accessReg(8, cap);
  accessReg(0x3d, 0x96);
  accessReg(8, cap | 0x40);
  delay(2);
  accessReg(8, cap);
  active = (accessReg(8) & 15) == cap && !(accessReg(0x3a) & 0x40) && !(accessReg(0x3b) & 0x40) &&
           (accessReg(0) & 0x3e);
  state = active ? "listening" : "check SPI and calibration";
}
void setup() {
  pinMode(irq, INPUT);
  pinMode(cs, OUTPUT);
  digitalWrite(cs, HIGH);
  SPI.begin(12, 13, 11, cs);
  begin(
      R"HTML(<p>Hobby observations only. Never rely on this for safety.</p><input id=cap type=number min=0 max=120 value=0 step=8> pF
 <button onclick="post('/tune',new URLSearchParams({pf:$('cap').value}))">Set antenna capacitance</button>
 <ol id=events></ol><script>let last=0;window.render=s=>{if(s.sequence>last){last=s.sequence;const li=document.createElement('li');li.textContent=s.last.event+' · '+s.age_s+' s before receipt';$('events').prepend(li);if($('events').children.length>24)$('events').lastChild.remove()}}</script>)HTML");
  prefs.begin("og-as3935", false);
  calibrate(prefs.getUChar("cap", 0));
  web.on("/tune", HTTP_POST, [] {
    if (!allowed())
      return;
    int v;
    if (!Options::number("pf", 0, 120, v) || v % 8)
      return reply(400, "Use steps of 8 pF");
    calibrate(v / 8);
    if (!active)
      return reply(503, "Check module");
    prefs.putUChar("cap", v / 8);
    reply(200, "Calibrated");
  });
}
void loop() {
  poll();
  if (!active || !digitalRead(irq))
    return;
  delay(3);
  unsigned cause = accessReg(3) & 15;
  const char *kind;
  if (cause == 1) {
    noise++;
    kind = "noise";
  } else if (cause == 4) {
    disturbers++;
    kind = "disturber";
  } else if (cause == 8) {
    strikes++;
    kind = "lightning";
  } else
    return;
  int d = accessReg(7) & 63;
  String km = cause == 8 && d != 63 ? String(d) : String("null");
  report(R"({"event":"%s","distance_km":%s,"strikes":%u,"noise":%u,"disturbers":%u})", kind, km.c_str(),
         strikes, noise, disturbers);
}
