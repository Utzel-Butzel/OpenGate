#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Instrument {
struct Port {
  uint8_t input = 0, output = 0, size = 0;
  uint8_t number = 0;
  uint16_t reportBytes = 0;
};

// Match the interface, not just the first IN endpoint of a composite device.
enum class Kind { Legacy, Hid, GameCube, Serial, Midi, Ptp, Cdc };
inline Port selectPort(const uint8_t *p, size_t length, Kind kind, uint8_t iface = 255) {
  Port port;
  bool match = false;
  bool interrupt = kind == Kind::Hid || kind == Kind::GameCube;
  while (length >= 2 && p[0] >= 2 && p[0] <= length) {
    if (p[1] == 4) {
      if (port.input)
        break;
      port = {};
      match = p[0] >= 9 && p[3] == 0 && (iface == 255 || p[2] == iface);
      if (match) {
        port.number = p[2];
        switch (kind) {
        case Kind::Hid:
          match = p[5] == 3;
          break;
        case Kind::GameCube:
          match = p[5] == 255 || p[5] == 3;
          break;
        case Kind::Midi:
          match = p[5] == 1 && p[6] == 3;
          break;
        case Kind::Ptp:
          match = p[5] == 6;
          break;
        case Kind::Cdc:
          match = p[5] == 10;
          break;
        default:
          match = p[5] == 255;
        }
      }
    } else if (match && p[1] == 0x21 && p[0] >= 9 && p[6] == 0x22) {
      port.reportBytes = p[7] | (p[8] << 8);
    } else if (match && p[1] == 5 && p[0] >= 7 && (p[3] & 3) == (interrupt ? 3 : 2) && (p[2] & 15) && p[4] &&
               !p[5] && p[4] <= 64) {
      if (p[2] & 128) {
        port.input = p[2];
        port.size = p[4];
      } else
        port.output = p[2];
    }
    length -= p[0];
    p += p[0];
  }
  return port;
}

// Only alternate setting zero and one packet per IN transfer. This also
// keeps the FTDI two-byte status prefix aligned with each bulk packet.
inline Port findPort(const uint8_t *p, size_t length, uint8_t iface, bool serial) {
  return selectPort(p, length, serial ? Kind::Serial : Kind::Hid, iface);
}

struct Driver {
  uint8_t iface;
  bool serial;
  bool (*accept)(uint16_t vendor, uint16_t product);
  void (*connected)();
  void (*input)(const uint8_t *, size_t);
  void (*tick)();
  void (*offline)(const char *reason);
  uint16_t outputBytes = 64; // A HID report can span several USB packets.
  Kind kind = Kind::Legacy;
  void (*controlData)(const uint8_t *, size_t) = nullptr;
  uint16_t controlBytes = 8;
};

void begin(const Driver &driver);
// Extended profiles pump events from loop(), serializing callbacks with HTTP.
void poll();
const Port &activePort();
// Helpers below run on the USB client task only. One IN and one OUT/control
// transfer may be pending. Buffers belong to the transport.
bool reading();
bool writing();
void read();
void write(const uint8_t *bytes, size_t n);
void control(uint8_t type, uint8_t request, uint16_t value, uint16_t index, const uint8_t *data = nullptr,
             uint16_t length = 0);
} // namespace Instrument
