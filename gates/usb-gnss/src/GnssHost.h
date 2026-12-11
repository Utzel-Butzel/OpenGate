#pragma once
#include "Nmea.h"

namespace GnssHost {
struct Snapshot {
  const char *status = "Waiting for a USB receiver";
  Nmea::Fix fix;
  int64_t received = -1;
};
void begin();
Snapshot latest();
}
