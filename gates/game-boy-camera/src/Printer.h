#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef ARDUINO
#include <Arduino.h>
#else
#define IRAM_ATTR
#endif
// Printer data arrives in 20-tile rows. Decode run-length packets directly
// into the next row buffer, committing only after a correct checksum.
struct Printer {
  static constexpr unsigned capacity = 320 * 24;
  uint8_t tiles[capacity]{};
  unsigned used = 0, cursor = 0, repeat = 0;
  uint8_t phase = 0, command = 0, compressed = 0, status = 0, remainingPolls = 0, params[4]{};
  uint16_t length = 0, index = 0, sum = 0, checksum = 0;
  bool run = false, invalid = false;
  volatile unsigned available = 0;
  uint8_t palette = 0xe4;
  void IRAM_ATTR push(uint8_t v) {
    if (cursor >= capacity)
      invalid = true;
    else
      tiles[cursor++] = v;
  }
  void IRAM_ATTR consume(uint8_t b) {
    if (command == 2 && index < 4)
      params[index] = b;
    if (command != 4 || invalid)
      return;
    if (!compressed) {
      push(b);
      return;
    }
    if (!repeat) {
      run = b & 128;
      repeat = (b & 127) + (run ? 2 : 1);
      return;
    }
    if (run) {
      while (repeat) {
        push(b);
        --repeat;
      }
    } else {
      push(b);
      --repeat;
    }
  }
  void IRAM_ATTR commit() {
    if (checksum != sum) {
      status |= 1;
      return;
    }
    status &= ~1;
    if (command == 15) {
      if (remainingPolls && !--remainingPolls)
        status = 0;
      return;
    }
    if (available) {
      status = 6;
      return;
    }
    if (command == 1 || command == 8) {
      used = 0;
      status = 0;
      remainingPolls = 0;
      return;
    }
    if (command == 4 && !invalid && !repeat) {
      used = cursor;
      status = used ? 8 : 0;
      return;
    }
    if (command == 2 && length == 4 && used && used % 320 == 0 && !(status & 16)) {
      palette = params[2];
      available = used;
      used = 0;
      status = 6;
      remainingPolls = 3;
      return;
    }
    status = 16;
  }
  uint8_t IRAM_ATTR exchange(uint8_t b) {
    switch (phase) {
    case 0:
      if (b == 0x88)
        phase = 1;
      break;
    case 1:
      phase = b == 0x33 ? 2 : b == 0x88 ? 1 : 0;
      break;
    case 2:
      sum = command = b;
      phase++;
      break;
    case 3:
      compressed = b;
      sum += b;
      phase++;
      break;
    case 4:
      length = b;
      sum += b;
      phase++;
      break;
    case 5:
      length |= uint16_t(b) << 8;
      sum += b;
      index = repeat = 0;
      cursor = used;
      invalid = available || length > capacity || compressed > 1;
      phase = length ? 6 : 7;
      break;
    case 6:
      sum += b;
      consume(b);
      if (++index == length)
        phase = 7;
      break;
    case 7:
      checksum = b;
      phase++;
      break;
    case 8:
      checksum |= uint16_t(b) << 8;
      phase++;
      return 0x81;
    case 9:
      commit();
      phase++;
      return status;
    default:
      phase = 0;
    }
    return 0;
  }
  uint8_t pixel(unsigned x, unsigned y) const {
    const uint8_t *t = tiles + 320 * (y / 8) + 16 * (x / 8) + 2 * (y % 8);
    unsigned bit = 7 - x % 8;
    unsigned val = ((t[0] >> bit) & 1) | (((t[1] >> bit) & 1) << 1);
    return (palette >> (2 * val)) & 3;
  }
};
