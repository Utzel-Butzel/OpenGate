#pragma once
#include <array>
#include <cstdint>
#include <cstring>

namespace PL81 {
struct Settings {
  uint8_t brightness, step;
  int kelvin() const { return 2900 + (step * 4100 + 9) / 18; }
};

inline int number(const char *text, int limit) {
  if (!*text) return -1;
  int n = 0;
  for (; *text; ++text) {
    if (*text < '0' || *text > '9') return -1;
    n = 10 * n + (*text - '0');
    if (n > limit) return -1;
  }
  return n;
}

inline bool parse(const char *brightness, const char *kelvin, Settings &result) {
  int b = number(brightness, 100), k = number(kelvin, 7000);
  if (b < 0 || k < 2900) return false;
  result = {uint8_t(b), uint8_t(((k - 2900) * 18 + 2050) / 4100)};
  return true;
}

using Frame = std::array<uint8_t, 8>;
inline Frame encode(Settings s) {
  Frame f = {0x3a, 2, 3, 1, s.brightness, s.step};
  uint16_t sum = 0;
  for (int i = 0; i < 6; ++i) sum += f[i];
  f[6] = sum >> 8;
  f[7] = sum & 0xff;
  return f;
}

// USB transfers can split or combine serial frames. Match the entire eight-byte
// window so a lost byte or a 0x3a brightness value cannot break synchronization.
class Panel {
  Frame window{}, target{};
public:
  enum Phase { Waiting, Ready, Queued, Sent, Confirmed };
  Phase phase = Waiting;
  Settings reported{};

  void receive(uint8_t byte) {
    memmove(window.data(), window.data() + 1, window.size() - 1);
    window.back() = byte;
    Settings next{window[4], window[5]};
    if (next.brightness > 100 || next.step > 18 || window != encode(next)) return;
    reported = next;
    if (phase == Waiting) phase = Ready;
    if (phase == Sent && window == target) phase = Confirmed;
  }

  bool request(Settings setting) {
    if (phase != Ready) return false;
    target = encode(setting);
    phase = Queued;
    return true;
  }

  bool take(Frame &out) {
    if (phase != Queued) return false;
    phase = Sent;
    out = target;
    return true;
  }

  void finish() {
    if (phase != Waiting) phase = Ready;
  }
};
}
