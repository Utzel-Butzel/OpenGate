#pragma once
#include "ScaleProtocol.h"

namespace Scale {
struct Sample {
  const char *state = "disconnected";
  Reading reading{};
  int64_t reportedUs = 0;
  bool hasWeight = false;

  void accept(Result result, const Reading &next, int64_t now) {
    if (result == Result::Ignore) return;
    if (result == Result::Invalid) { *this = Sample{}; state = "invalid_report"; return; }
    // A status-only report may invalidate a weight, but cannot refresh its age.
    if (result == Result::Status && hasWeight && reading.status == next.status) return;
    reading = next;
    reportedUs = now;
    state = stateName(next.status);
    hasWeight = result == Result::Weight;
  }
  void expire(int64_t now) {
    if (reportedUs && now - reportedUs >= 10000000) {
      state = "stale";
      hasWeight = false;
    }
  }
};
void begin();
Sample sample();
}
