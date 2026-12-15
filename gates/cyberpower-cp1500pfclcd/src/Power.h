#pragma once
#include <stdint.h>
#include <stddef.h>
// HID Power Device and Battery System usage pages. Keep Input and Feature
// offsets separate, even where firmware reuses report IDs.
namespace Power {
enum Reading { Charge, Load, AC, Discharging, Runtime, Total };
struct Field {
  uint8_t id, kind, width;
  uint16_t bit;
};
struct Layout {
  Field fields[Total]{};
  uint16_t bits[2][256]{};
  int32_t data[Total] = {-1, -1, -1, -1, -1};

  static int metric(unsigned page, unsigned usage) {
    if (page == 0x84 && usage == 0x35)
      return Load;
    if (page == 0x85)
      switch (usage) {
      case 0x66:
        return Charge;
      case 0xd0:
        return AC;
      case 0x45:
        return Discharging;
      case 0x68:
        return Runtime;
      }
    return -1;
  }
  bool parse(const uint8_t *p, size_t n) {
    struct Globals {
      unsigned page, width, count, id;
    } g{}, stack[8];
    unsigned usages[64], used = 0, depth = 0, matched = 0;
    while (n) {
      uint8_t tag = *p++;
      n--;
      unsigned len = tag & 3;
      if (len == 3)
        len = 4;
      if (tag == 254 || len > n)
        return false;
      unsigned v = 0;
      for (unsigned i = 0; i < len; i++)
        v |= unsigned(*p++) << (8 * i);
      n -= len;
      switch (tag & 0xfc) {
      case 0x04:
        g.page = v;
        break;
      case 0x74:
        g.width = v;
        break;
      case 0x84:
        if (!v || v > 255)
          return false;
        g.id = v;
        break;
      case 0x94:
        g.count = v;
        break;
      case 0xa4:
        if (depth >= 8)
          return false;
        stack[depth++] = g;
        break;
      case 0xb4:
        if (!depth)
          return false;
        g = stack[--depth];
        break;
      case 0x08:
        if (used < 64)
          usages[used++] = len == 4 ? v : (g.page << 16) | (v & 65535);
        break;
      case 0x80:
      case 0xb0: {
        unsigned k = (tag & 0xfc) == 0xb0;
        auto &offset = bits[k][g.id];
        if (!g.width || g.width > 256 || g.count > 4096 || offset + g.count * g.width > 16376)
          return false;
        if (!(v & 1) && g.width <= 32)
          for (unsigned i = 0; i < g.count && i < used; i++) {
            int m = metric(usages[i] >> 16, usages[i] & 65535);
            if (m >= 0 && (!fields[m].width || k)) {
              fields[m] = {uint8_t(g.id), uint8_t(k), uint8_t(g.width), uint16_t(offset + i * g.width)};
              ++matched;
            }
          }
        offset += g.count * g.width;
        break;
      }
      }
      if (!(tag & 12))
        used = 0;
    }
    return matched != 0;
  }
  bool decode(const uint8_t *p, size_t n, unsigned kind) {
    bool changed = false;
    for (int i = 0; i < Total; i++) {
      auto f = fields[i];
      if (!f.width || f.kind != kind || (f.id && (!n || p[0] != f.id)))
        continue;
      unsigned start = f.bit + (f.id ? 8 : 0);
      if (start + f.width > n * 8)
        continue;
      uint32_t v = 0;
      for (unsigned j = 0; j < f.width; j++)
        v |= uint32_t((p[(start + j) / 8] >> ((start + j) % 8)) & 1) << j;
      if ((i == Charge && v > 100) || (i == Load && v > 250) || ((i == AC || i == Discharging) && v > 1) ||
          v > 0x7fffffff)
        continue;
      data[i] = v;
      changed = true;
    }
    return changed;
  }
};
} // namespace Power
