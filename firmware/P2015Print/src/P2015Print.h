#pragma once

namespace P2015Print {
void begin(bool hasLpd);
// Call after RawUsbPrinter::poll on the same loop that owns the USB endpoint.
void poll();
}
