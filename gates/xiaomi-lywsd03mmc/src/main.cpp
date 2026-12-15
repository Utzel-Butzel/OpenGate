#include <Peripheral.h>
using namespace Peripheral;
bool openMijia() {
  return subscribe(find("ebe0ccb0-7a0a-4b0c-8a1a-6ff2997da3a6", "ebe0ccc1-7a0a-4b0c-8a1a-6ff2997da3a6"));
}
void sample(Characteristic *, const uint8_t *p, size_t n) {
  if (n == 5 && p[2] <= 100)
    report(R"({"temperature_C":%.2f,"humidity_percent":%u,"battery_mV":%u})", int16_t(le(p)) * .01, p[2],
           le(p + 3));
}
void setup() { start(); }
void loop() { service(openMijia, sample); }
