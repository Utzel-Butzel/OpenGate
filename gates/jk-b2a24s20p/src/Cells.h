#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
struct Cells {
  int count = 0, min = 65536, max = 0, minIndex = 0, maxIndex = 0;
};
inline bool decodeCells(const uint8_t *data, size_t n, Cells &out) {
  if (n != 300 || memcmp(data, "\x55\xaa\xeb\x90\x02", 5))
    return false;
  uint8_t check = 0;
  for (int i = 0; i < 299; i++)
    check += data[i];
  if (check != data[299])
    return false;
  Cells cells;
  for (int i = 0; i < 24; i++) {
    int v = data[i * 2 + 6] | data[i * 2 + 7] << 8;
    if (!v)
      continue;
    if (v > 6000)
      return false;
    ++cells.count;
    if (v < cells.min) {
      cells.min = v;
      cells.minIndex = i + 1;
    }
    if (v > cells.max) {
      cells.max = v;
      cells.maxIndex = i + 1;
    }
  }
  if (cells.count < 2)
    return false;
  out = cells;
  return true;
}
