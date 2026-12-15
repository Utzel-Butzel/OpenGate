#pragma once
// Alternate columns shift in opposite directions on each half of the panel.
inline int wireIndex(int x, int y) {
  const int pair = x & ~1;
  const int offset = (7 - (y & 7)) * 16;
  const int low = (15 - pair) ^ ((pair / 2 + (y < 8)) & 1);
  return x & 1 ? low + offset : 240 + low - offset;
}
