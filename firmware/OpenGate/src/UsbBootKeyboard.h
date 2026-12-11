#pragma once
#include <stdint.h>
namespace UsbBootKeyboard {
void begin(void (*onReport)(const uint8_t *), void (*onReset)());
const char *status();
}
