#include <Peripheral.h>
using namespace Peripheral;
bool weighed;
bool openScale() {
  weighed = false;
  return subscribe(find("fff0", "fff1"));
}
void sample(Characteristic *, const uint8_t *p, size_t n) {
  if (n != 22 || le(p) != 0x02a5 || le(p + 3) != 16 || memcmp(p + 6, "\x01\x61\xa1\x00", 4))
    return;
  if (p[19] != 1) {
    weighed = false;
    return;
  }
  if (!weighed)
    report(R"({"weight_kg":%.3f})", (le(p + 10) | p[12] << 16) * .001);
  weighed = true;
}
void setup() { start(); }
void loop() { service(openScale, sample); }
