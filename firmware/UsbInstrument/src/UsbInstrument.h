#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Instrument {
struct Port {
  uint8_t input = 0, output = 0, size = 0;
};

// Only alternate setting zero and one packet per IN transfer. This also
// keeps the FTDI two-byte status prefix aligned with each bulk packet.
inline Port findPort(const uint8_t *p, size_t length, uint8_t iface, bool serial) {
  Port port;
  bool match = false;
  while (length >= 2 && p[0] >= 2 && p[0] <= length) {
    if (p[1] == 4) {
      if (match) break;
      match = p[0] >= 9 && p[2] == iface && p[3] == 0 && p[5] == (serial ? 255 : 3);
    } else if (match && p[1] == 5 && p[0] >= 7 && (p[3] & 3) == (serial ? 2 : 3) &&
               (p[2] & 15) && p[4] && !p[5] && p[4] <= 64) {
      if (p[2] & 0x80) {
        port.input = p[2];
        port.size = p[4];
      } else port.output = p[2];
    }
    length -= p[0];
    p += p[0];
  }
  return port;
}

struct Driver {
  uint8_t iface;
  bool serial;
  bool (*accept)(uint16_t vendor, uint16_t product);
  void (*connected)();
  void (*input)(const uint8_t *, size_t);
  void (*tick)();
  void (*offline)(const char *reason);
  uint16_t outputBytes = 64;  // A HID report can span several USB packets.
};

void begin(const Driver &driver);
// Helpers below run on the USB client task only. One IN and one OUT/control
// transfer may be pending. Buffers belong to the transport.
bool reading();
bool writing();
void read();
void write(const uint8_t *bytes, size_t n);
void control(uint8_t type, uint8_t request, uint16_t value, uint16_t index,
             const uint8_t *data = nullptr, uint8_t length = 0);
}
