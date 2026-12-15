#include <LocalHook.h>
#include <Peripheral.h>
using namespace Peripheral;
Characteristic *power, *cadence;
int watts, halfRpm;
uint32_t powerAt, cadenceAt, since;
bool triggered;
int delivery;
bool joinTrainer() {
  power = find("00001818-0000-1000-8000-00805f9b34fb", "00002a63-0000-1000-8000-00805f9b34fb");
  cadence = find("00001826-0000-1000-8000-00805f9b34fb", "00002ad2-0000-1000-8000-00805f9b34fb");
  powerAt = cadenceAt = since = 0;
  triggered = false;
  return subscribe(power) && subscribe(cadence);
}
void sample(Characteristic *source, const uint8_t *p, size_t n) {
  if (n < 2)
    return;
  uint32_t now = millis();
  if (source == power && n >= 4) {
    watts = int16_t(le(p + 2));
    if (now - powerAt > 5000 || watts < 150)
      since = 0;
    if (watts < 130)
      triggered = false;
    if (watts >= 150 && !since)
      since = now;
    powerAt = now;
  } else if (source == cadence && (p[0] & 4)) {
    size_t pos = 2 + (!(p[0] & 1) ? 2 : 0) + (p[0] & 2 ? 2 : 0);
    if (n < pos + 2)
      return;
    halfRpm = le(p + pos);
    cadenceAt = now;
  } else
    return;
  String w = powerAt && now - powerAt < 5000 ? String(watts) : String("null");
  String rpm =
      cadenceAt && now - cadenceAt < 5000 && halfRpm != 65535 ? String(halfRpm / 2., 1) : String("null");
  report(R"({"watts":%s,"rpm":%s,"delivery":%d})", w.c_str(), rpm.c_str(), delivery);
}
void setup() {
  String html = String(R"HTML(<h1 id=train>Waiting for trainer</h1>
 <script>window.render=s=>{let v=s.last;$('train').textContent=s.state=='connected'&&s.age_s<5?(v.watts??'—')+' W · '+(v.rpm??'—')+' rpm':'Waiting for trainer'}</script>
 <p>Fan trigger after 30 seconds at 150 W or more. Rearms below 130 W.</p>)HTML") +
                LocalHook::form;
  start(html.c_str());
  LocalHook::configure("kickr_hook");
}
void loop() {
  if (service(joinTrainer, sample) && since && !triggered && millis() - powerAt < 5000 &&
      millis() - since >= 30000) {
    triggered = true;
    delivery = LocalHook::deliver(R"({"event":"fan_on"})");
  }
}
