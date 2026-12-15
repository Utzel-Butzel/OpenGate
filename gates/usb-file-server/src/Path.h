#pragma once
#include <string.h>

namespace Files {
inline bool valid(const char *path, size_t size) {
  if (size == 0 || size > 240 || path[0] != '/' || strlen(path) != size) return false;
  if (size == 1) return true;
  size_t start = 1;
  for (size_t i = 1; i <= size; ++i) {
    if (i == size || path[i] == '/') {
      if (i == start || path[i - 1] == '.' || path[i - 1] == ' ') return false;
      start = i + 1;
    } else if ((unsigned char)path[i] < 32 || path[i] == '\\' || path[i] == ':')
      return false;
  }
  return true;
}
}  // namespace Files
