#pragma once
#include <stdint.h>
#include <stddef.h>
namespace Nikon {
inline uint32_t get(const uint8_t *p) {
  return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24);
}
inline void put(uint8_t *p, uint32_t v) {
  for (int i = 0; i < 4; i++)
    p[i] = v >> (8 * i);
}
// OpenSession uses transaction zero. Capture without autofocus, target the card.
inline unsigned command(uint8_t *p, uint32_t id) {
  put(p, id ? 20 : 16);
  put(p + 4, 1u | ((id ? 0x9207u : 0x1002u) << 16));
  put(p + 8, id);
  put(p + 12, id ? 0xffffffff : 1);
  if (id)
    put(p + 16, 0);
  return p[0];
}
inline uint16_t response(const uint8_t *p, size_t n, uint32_t id) {
  if (n < 12 || n > 32 || get(p) != n || p[4] != 3 || p[5] || get(p + 8) != id)
    return 0;
  return p[6] | p[7] << 8;
}
} // namespace Nikon
