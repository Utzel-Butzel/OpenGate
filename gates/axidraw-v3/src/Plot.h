#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
// x,y in tenths of a millimeter, relative to the manually positioned origin.
// Every new stroke begins with a pen-up travel point.
namespace Plot {
struct Point {
  int16_t x, y;
  bool draw;
};
inline bool parse(const char *s, Point *points, unsigned &count, unsigned capacity) {
  count = 0;
  while (*s) {
    if (count == capacity || (*s != 'M' && *s != 'L') || (!count && *s != 'M'))
      return false;
    bool draw = *s++ == 'L';
    char *end;
    long x = strtol(s, &end, 10);
    if (end == s || *end != ',' || x < 0 || x > 800)
      return false;
    s = end + 1;
    long y = strtol(s, &end, 10);
    if (end == s || *end != ';' || y < 0 || y > 800)
      return false;
    points[count++] = {int16_t(x), int16_t(y), draw};
    s = end + 1;
  }
  return count >= 2;
}
} // namespace Plot
