#pragma once
#include <WiFi.h>

namespace HttpPrint {
// One NVS record per USB VID/PID. No record means no listener.
struct Settings {
  char key[33];
  char origin[161];
};
bool validOrigin(const char *origin);
const char *model();
const Settings &settings();
bool listening();
bool configure(bool enable, const char *origin);
void poll();
}
