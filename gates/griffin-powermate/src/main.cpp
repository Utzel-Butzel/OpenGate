#include <Telemetry.h>
using namespace UsbGate;
int position;
unsigned presses;
bool held;
void input(const uint8_t *p, size_t n) {
  if (n < 3)
    return;
  int delta = int8_t(p[1]);
  bool pushed = p[0] & 1;
  if (!delta && held == pushed)
    return;
  if (pushed && !held)
    presses++;
  held = pushed;
  position = constrain(position + delta, 0, 100);
  report(R"({"level":%d,"delta":%d,"pressed":%s,"presses":%u})", position, delta, held ? "true" : "false",
         presses);
}
void setup() {
  Telemetry::begin("powermate",
                   "<progress max=100 "
                   "id=level></progress><script>window.render=s=>$('level').value=s.last.level||0</script>",
                   "og-powermate");
  start(0x077d, 0x0410, Kind::Hid, input, nullptr, [] {
    held = false;
    position = 50;
  });
}
void loop() {
  Telemetry::update();
}
