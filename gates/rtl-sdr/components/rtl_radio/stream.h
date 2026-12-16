#pragma once
#include "protocol.h"
#include <atomic>

namespace esphome::rtl_radio {
constexpr int frame_size = 1024;
struct Monitor {
  std::atomic<const char *> state{"Starting"};
  std::atomic<uint32_t> hz{99500000}, rate{DEFAULT_RATE}, tune{0};
  std::atomic<bool> connected{false};
  std::atomic<int> tuner{0};
  void publish(const uint8_t *iq);
};
extern Monitor monitor;
void stream_task(void *);
}
