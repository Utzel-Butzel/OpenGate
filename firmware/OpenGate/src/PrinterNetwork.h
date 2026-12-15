#pragma once

namespace PrinterNetwork {
void begin(const char *name, const char *ssid, const char *password, const char *controls = "");
// Expose the opt-in setting on printer Gates only.
void offerHttpPrint();
const char *hostname();
void poll();
}
