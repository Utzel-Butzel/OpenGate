#pragma once
#include <stdint.h>

namespace Instrument {
struct Value {
  float number = 0;
  int64_t time = -1;
  bool current(int64_t now) const { return time >= 0 && now - time < 15000000; }
};
struct Measurement {
  Value temperature, humidity, co2;
  const char *model = "";
  const char *status = "Waiting for USB";
};
}
