#pragma once
#include "Bridge.h"
#include <HTTPClient.h>
namespace LocalHook {
using namespace Bridge;
inline bool localHook(const String &url) {
  if (!url.length())
    return true;
  if (!url.startsWith("http://") || url.length() > 190)
    return false;
  for (unsigned i = 7; i < url.length(); i++) {
    char c = url[i];
    if (!isalnum((unsigned char)c) && !strchr(".-_:~/?=&%", c))
      return false;
  }
  int slash = url.indexOf('/', 7), colon = url.indexOf(':', 7);
  if (slash < 8)
    return false;
  if (colon < 0 || colon > slash)
    colon = slash;
  if (colon != slash) {
    String port = url.substring(colon + 1, slash);
    long number = port.toInt();
    if (number < 1 || number > 65535 || String(number) != port)
      return false;
  }
  IPAddress ip;
  String host = url.substring(7, colon);
  if (!ip.fromString(host) || ip.toString() != host)
    return false;
  return ip[0] == 10 || (ip[0] == 192 && ip[1] == 168) || (ip[0] == 172 && ip[1] >= 16 && ip[1] < 32);
}

inline String destination;
inline const char *form =
    R"HTML(<form onsubmit="event.preventDefault();post('/hook',new URLSearchParams(new FormData(this)))">
<label>Local webhook <input name=url id=hook placeholder="http://192.168.1.40/event"></label>
<button>Save while holding BOOT</button></form>
<script>fetch('/hook').then(r=>r.json()).then(h=>$('hook').value=h.url)</script>)HTML";
inline void configure(const char *key) {
  destination = prefs.getString(key);
  if (!localHook(destination))
    destination = "";
  web.on("/hook", HTTP_GET,
         [] { web.send(200, "application/json", String("{\"url\":\"") + destination + "\"}"); });
  web.on("/hook", HTTP_POST, [key] {
    if (!allowed())
      return;
    if (digitalRead(0))
      return reply(403, "Hold BOOT");
    String url = web.arg("url");
    if (!web.hasArg("url") || !localHook(url))
      return reply(400, "Expected a private HTTP address and path");
    prefs.putString(key, url);
    destination = url;
    reply(200, "Saved");
  });
}
inline int deliver(const char *json) {
  if (!destination.length())
    return 0;
  WiFiClient tcp;
  HTTPClient http;
  http.setTimeout(1200);
  http.setConnectTimeout(800);
  if (!http.begin(tcp, destination))
    return -1;
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(String(json));
  http.end();
  return code;
}
} // namespace LocalHook
