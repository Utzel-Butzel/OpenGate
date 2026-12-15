#pragma once
#include <Arduino.h>

namespace FtdiBridge {
void begin(const char *page, uint32_t baud, bool adjustable);
void loop();
}
