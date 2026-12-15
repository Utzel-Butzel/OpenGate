#pragma once
#include "Bridge.h"
namespace Options {
using namespace Bridge;
inline bool number(const char *field, int low, int high, int &out) {
  String s = web.arg(field);
  long v = s.toInt();
  if (String(v) != s || v < low || v > high)
    return false;
  out = v;
  return true;
}
inline IPAddress address;
inline bool local(const String &host) {
  IPAddress ip;
  if (!ip.fromString(host) || ip.toString() != host)
    return false;
  if (ip[0] != 10 && !(ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31) && !(ip[0] == 192 && ip[1] == 168))
    return false;
  if (!ip[3] || ip[3] == 255)
    return false;
  address = ip;
  return true;
}
inline const char *hostForm = R"HTML(<input id=ip placeholder="192.168.1.40">
<button onclick="post('/host',new URLSearchParams({ip:$('ip').value}))">Save IP while holding BOOT</button>)HTML";
inline void network(const char *controls, const char *key) {
  static String page = String(hostForm) + controls;
  begin(page.c_str());
  prefs.begin(key, false);
  target = prefs.getString("host");
  if (!local(target)) {
    target = "";
    state = "set IP";
  }
  web.on("/host", HTTP_POST, [] {
    if (!allowed())
      return;
    if (digitalRead(0))
      return reply(403, "Hold BOOT");
    if (!local(web.arg("ip")))
      return reply(400, "Expected private IPv4 address");
    prefs.putString("host", web.arg("ip"));
    reply(200, "Restarting");
    delay(250);
    ESP.restart();
  });
}
} // namespace Options
