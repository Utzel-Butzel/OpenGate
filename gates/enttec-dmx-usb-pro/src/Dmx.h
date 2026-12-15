#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace Lighting {
// Enttec label 6, 513 bytes including start code. Short frames zero unused channels.
struct Frame {
  uint8_t out[518] = {0x7e, 6, 1, 2, 0};
  bool load(const uint8_t *p, size_t n) {
    if (n < 20 || n > 530 || n % 2 || memcmp(p, "Art-Net\0\x00\x50", 10) || (p[10] * 256 + p[11]) < 14 ||
        p[14] || p[15] || size_t(p[16] * 256 + p[17]) != n - 18)
      return false;
    memset(out + 5, 0, 512);
    memcpy(out + 5, p + 18, n - 18);
    out[517] = 0xe7;
    return true;
  }
};
} // namespace Lighting
