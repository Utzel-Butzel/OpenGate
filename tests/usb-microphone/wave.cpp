#include "../../gates/usb-microphone/src/Wave.h"
#include <cassert>
#include <cstdio>

int main() {
  for (uint16_t ch = 1; ch <= 2; ++ch) {
    Wave::Header live(ch, true);
    assert(live.bytes == UINT32_MAX && live.size == UINT32_MAX);
    Wave::Header sample(ch, false);
    assert(sample.bytes == 960000u * ch && sample.size == 36 + sample.bytes);
    assert(sample.bytesPerSecond == 96000u * ch && sample.blockAlign == 2 * ch);
    assert(fwrite(&sample, sizeof(sample), 1, stdout) == 1);
  }
}
