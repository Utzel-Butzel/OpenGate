#pragma once
class WebServer;

namespace OpenGateBase {
using Status = const char *(*)();
void begin(const char *gateName, const char *ssid, const char *password, Status status,
           const char *controlsHtml = "");
WebServer &server();
void poll();
}
