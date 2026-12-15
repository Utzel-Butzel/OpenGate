#pragma once
#include <stddef.h>
#include <stdint.h>
namespace UsbBootKeyboard {
// Optional mouse support for hosts accepting either kind of boot interface.
// All callbacks run on the USB task. Return false to fall back to boot mode.
struct MouseSupport {
  bool (*configure)(const uint8_t *descriptor, size_t length);
  void (*input)(const uint8_t *bytes, size_t length, bool boot);
  void (*ready)(bool mouse, bool boot);
};
void begin(void (*onReport)(const uint8_t *), void (*onReset)(), const MouseSupport *support = nullptr);
const char *status();
}
