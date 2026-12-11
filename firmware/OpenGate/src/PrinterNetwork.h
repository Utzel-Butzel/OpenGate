#pragma once

namespace PrinterNetwork {
void begin(const char *name, const char *ssid, const char *password, const char *controls = "");
const char *hostname();
void poll();
}
