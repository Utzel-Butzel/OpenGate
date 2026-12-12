#pragma once
#include <stdint.h>

namespace Wave {
constexpr uint32_t rate = 48000;
constexpr uint32_t sampleFrames = rate * 10;
// ESP32-S3 is little endian. For live streams use unknown RIFF/data lengths.
struct Header {
  char riff[4] = {'R','I','F','F'};
  uint32_t size;
  char format[8] = {'W','A','V','E','f','m','t',' '};
  uint32_t fmtSize = 16;
  uint16_t pcm = 1;
  uint16_t channels;
  uint32_t sampleRate = rate;
  uint32_t bytesPerSecond;
  uint16_t blockAlign;
  uint16_t bits = 16;
  char data[4] = {'d','a','t','a'};
  uint32_t bytes;

  Header(uint16_t count, bool live) : channels(count), bytesPerSecond(rate * count * 2),
      blockAlign(count * 2), bytes(live ? UINT32_MAX : sampleFrames * count * 2) {
    size = live ? UINT32_MAX : bytes + 36;
  }
};
static_assert(sizeof(Header) == 44, "PCM WAV header size");
}
