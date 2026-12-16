#pragma once
#include <cstdint>
#include <cstddef>

namespace esphome::rtl_radio {

constexpr uint32_t DEFAULT_RATE = 250000;
constexpr int gains[] = {0, 9, 14, 27, 37, 77, 87, 125, 144, 157, 166, 197, 207, 229,
                         254, 280, 297, 328, 338, 364, 372, 386, 402, 421, 434, 439, 445, 480, 496};
constexpr size_t gain_count = sizeof(gains) / sizeof(gains[0]);

struct Settings {
  uint32_t hz = 99500000;
  uint32_t rate = DEFAULT_RATE;
  bool manual = false;
  int gain = 0;
  bool agc = false;
};

inline bool valid_hz(uint32_t hz) { return hz >= 24000000 && hz <= 1766000000; }

inline void hello(uint8_t (&bytes)[12], uint8_t tuner) {
  const uint8_t header[] = {'R','T','L','0', 0,0,0,tuner, 0,0,0,gain_count};
  for (size_t i = 0; i < sizeof(header); ++i) bytes[i] = header[i];
}

// rtl_tcp commands are a single byte followed by a network-order uint32.
// A TCP read can end in the middle of any command.
struct Commands {
  unsigned used = 0;
  uint8_t command = 0;
  uint32_t value = 0;
  void read(Settings &next, const uint8_t *data, size_t count) {
    for (size_t i = 0; i < count; ++i) {
      if (!used) {
        command = data[i];
        value = 0;
      } else {
        value = (value << 8) | data[i];
      }
      if (++used != 5) continue;
      used = 0;
      switch (command) {
        case 0x01: if (valid_hz(value)) next.hz = value; break;
        case 0x02: if (value >= 226000 && value <= 300000) next.rate = value; break;
        case 0x03: next.manual = value != 0; break;
        case 0x04: if (value <= 496) next.gain = value; break;
        case 0x08: next.agc = value != 0; break;
        case 0x0d: if (value < gain_count) next.gain = gains[value]; break;
      }
    }
  }
};
}
