#pragma once
#include "ReaderProtocol.h"

namespace TagHost {
struct Snapshot {
  Reader::Mode mode = Reader::Mode::None;
  const char *status = "Waiting for a USB reader";
  char id[Reader::maxId + 1]{};
  uint32_t sequence = 0;
};
void begin();
Snapshot latest();
}
