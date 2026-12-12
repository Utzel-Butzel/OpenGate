#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>
#define ESPHOME_LOG_LEVEL 0
#define ESPHOME_LOG_LEVEL_VERBOSE 5
#define ESP_LOGV(...)
#define ESP_LOGVV(...)
#define ESP_LOGD(...)
#define ESP_LOGW(...)
namespace esphome { namespace uart {
struct UARTDevice {
  std::deque<uint8_t> in;
  std::vector<uint8_t> out;
  int available() { return in.size(); }
  uint8_t read() { auto b = in.front(); in.pop_front(); return b; }
  void write_byte(uint8_t b) { out.push_back(b); }
  void write_array(const uint8_t *p, size_t n) { out.insert(out.end(), p, p+n); }
  void flush() {}
};
}}
