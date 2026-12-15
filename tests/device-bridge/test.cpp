#include <cassert>
#include <cmath>
#include <Frames.h>
#include "../../gates/aranet4/src/Decode.h"
#include "../../gates/mopeka-pro-check/src/Decode.h"

float field(const BleSensor::Reading &out, const char *name) {
  for (size_t i = 0; i < out.count; ++i)
    if (!strcmp(out.fields[i].key, name))
      return out.fields[i].value;
  return NAN;
}

int main() {
  // Aranet4 manufacturer data layout, with integration enabled and 1091 ppm.
  uint8_t air[] = {2,    7, 0x21, 5,    3,  1,  0, 5,  0, 1,  0x43, 4,
                   0x9f, 1, 0x8b, 0x27, 53, 12, 2, 60, 0, 16, 0,    85};
  BleSensor::Reading r;
  assert(aranet(air, sizeof air, "", r));
  assert(field(r, "co2_ppm") == 1091);
  assert(fabs(field(r, "temperature_C") - 20.75) < .001);
  assert(field(r, "humidity_percent") == 53);
  assert(!aranet(air, sizeof air - 1, "", r));
  air[2] &= ~0x20;
  assert(!aranet(air, sizeof air, "", r));

  uint8_t gas[] = {0x59, 0, 3, 90, 60, 0xe8, 0xc3, 0, 0, 0, 0, 0};
  r = {};
  assert(mopeka(gas, sizeof gas, "", r));
  assert(field(r, "quality") == 3 && field(r, "temperature_C") == 20);
  assert(fabs(field(r, "liquid_mm") - 384.465) < .01);
  gas[6] = 3;
  r = {};
  assert(mopeka(gas, sizeof gas, "", r) && isnan(field(r, "liquid_mm")));
  gas[2] = 5; // Water is a different sensor type.
  assert(!mopeka(gas, sizeof gas, "", r));

  Window<6> lin;
  uint16_t ticks = 0;
  uint8_t bus[] = {0, 0x55, 0x11, 0, 0x55, 0x92, 0x84, 6, 0x44, 0x9e};
  for (auto byte : bus)
    lin.push(byte);
  assert(deskPosition(lin.bytes, ticks) && ticks == 1668);
  lin.bytes[5] ^= 1;
  assert(!deskPosition(lin.bytes, ticks));

  uint8_t radar[] = {0xf4, 0xf3, 0xf2, 0xf1, 13, 0,    2, 0xaa, 3,    45,   0,   22,
                     30,   0,    22,   45,   0,  0x55, 0, 0xf8, 0xf7, 0xf6, 0xf5};
  assert(radarFrame(radar));
  radar[8] = 4;
  assert(!radarFrame(radar));
  uint8_t cn[] = {0xfc, 0x5a, 1, 0x30, 2, 0xca, 1, 0xa8};
  assert(cnSum(cn, sizeof cn) == 0);
  cn[6] = 2;
  assert(cnSum(cn, sizeof cn) != 0);
  assert(modbusCrc((const uint8_t *)"123456789", 9) == 0x4b37);
}
