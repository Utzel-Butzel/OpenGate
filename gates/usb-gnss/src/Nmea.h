#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

namespace Nmea {
struct Fix {
  bool valid = false;
  double latitude = 0, longitude = 0;
  char utc[9]{};
};

inline bool digit(char c) { return c >= '0' && c <= '9'; }
inline bool decimal(const char *s, size_t whole) {
  for (size_t i = 0; i < whole; ++i) if (!digit(*s++)) return false;
  if (!*s) return true;
  if (*s++ != '.' || !digit(*s)) return false;
  while (digit(*s)) ++s;
  return *s == 0;
}
inline bool coordinate(const char *s, const char *hemisphere, bool latitude, double &out) {
  const size_t degDigits = latitude ? 2 : 3;
  if (!decimal(s, degDigits + 2) || strlen(hemisphere) != 1) return false;
  const char dir = hemisphere[0];
  if (latitude ? (dir != 'N' && dir != 'S') : (dir != 'E' && dir != 'W')) return false;
  unsigned degrees = 0;
  for (size_t i = 0; i < degDigits; ++i) degrees = degrees * 10 + s[i] - '0';
  double minutes = atof(s + degDigits);
  unsigned limit = latitude ? 90 : 180;
  if (minutes >= 60 || degrees > limit || (degrees == limit && minutes != 0)) return false;
  out = (degrees + minutes / 60) * ((dir == 'S' || dir == 'W') ? -1 : 1);
  return true;
}
inline bool utc(const char *s, char *out) {
  if (!decimal(s, 6)) return false;
  if (strncmp(s, "24", 2) >= 0 || s[2] >= '6' ||
      (s[4] >= '6' && strncmp(s, "235960", 6) != 0)) return false;
  const char formatted[] = {s[0],s[1],':',s[2],s[3],':',s[4],s[5],0};
  memcpy(out, formatted, sizeof(formatted));
  return true;
}
inline int hexDigit(char c) {
  if (digit(c)) return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}
inline bool parse(char *body, Fix &fix) {
  char *star = strchr(body, '*');
  if (!star || strlen(star + 1) != 2) return false;
  int hi = hexDigit(star[1]), lo = hexDigit(star[2]);
  if (hi < 0 || lo < 0) return false;
  uint8_t sum = 0;
  for (char *p = body; p < star; ++p) sum ^= *p;
  if (sum != hi * 16 + lo) return false;
  *star = 0;

  char *field[16] = {body};
  size_t count = 1;
  for (char *p = body; *p; ++p) {
    if (*p != ',') continue;
    if (count == 16) return false;
    *p = 0;
    field[count++] = p + 1;
  }
  if (strlen(body) != 5 || body[0] < 'A' || body[0] > 'Z' || body[1] < 'A' || body[1] > 'Z')
    return false;
  const bool gga = strcmp(body + 2, "GGA") == 0;
  if (!gga && strcmp(body + 2, "RMC") != 0) return false;
  if (count < 10) return false;
  Fix next;
  if (gga) {
    if (strlen(field[6]) != 1 || !digit(field[6][0])) return false;
    next.valid = field[6][0] >= '1' && field[6][0] <= '5';
  } else {
    if (strcmp(field[2], "A") != 0 && strcmp(field[2], "V") != 0) return false;
    next.valid = field[2][0] == 'A';
    if (count > 12 && *field[12])
      next.valid = next.valid && strlen(field[12]) == 1 && strchr("ADPRF", field[12][0]);
  }
  const int lat = gga ? 2 : 3;
  if (next.valid && !(utc(field[1], next.utc) &&
      coordinate(field[lat], field[lat+1], true, next.latitude) &&
      coordinate(field[lat+2], field[lat+3], false, next.longitude))) return false;
  fix = next;
  return true;
}

// USB transfers can split any field or contain parts of multiple sentences.
class Stream {
  char line[128];
  size_t used = 0;
  bool receiving = false;
public:
  void reset() { receiving = false; used = 0; }
  bool feed(uint8_t byte, Fix &fix) {
    if (byte == '$') { used = 0; receiving = true; return false; }
    if (!receiving) return false;
    if (byte == '\r' || byte == '\n') {
      receiving = false;
      line[used] = 0;
      return parse(line, fix);
    }
    if (used == sizeof(line) - 1 || byte < 32 || byte > 126) reset();
    else line[used++] = char(byte);
    return false;
  }
};
constexpr int64_t maxAgeUs = 5000000;
inline bool fresh(int64_t received, int64_t now) { return received >= 0 && now - received < maxAgeUs; }
}
