#include <Peripheral.h>
using namespace Peripheral;
Characteristic *general;
unsigned distance, elapsed;
bool openMonitor() {
  const char *uuid = "ce060030-43e5-11e4-916c-0800200c9a66";
  general = find(uuid, "ce060031-43e5-11e4-916c-0800200c9a66");
  distance = elapsed = 0;
  return subscribe(general) && subscribe(find(uuid, "ce060032-43e5-11e4-916c-0800200c9a66"));
}
void rowing(Characteristic *c, const uint8_t *p, size_t n) {
  if (c == general && n >= 19) {
    elapsed = le(p) | p[2] << 16;
    distance = le(p + 3) | p[5] << 16;
  } else if (c != general && n >= 16) {
    report(R"({"elapsed_s":%.2f,"distance_m":%.1f,"stroke_rate":%u,"pace_s_500m":%.2f})", elapsed * .01,
           distance * .1, p[5], le(p + 7) * .01);
  }
}
void setup() { start(); }
void loop() { service(openMonitor, rowing); }
