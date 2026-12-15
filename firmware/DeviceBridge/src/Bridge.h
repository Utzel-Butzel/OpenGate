#pragma once
#include <Arduino.h>
#include <GateImprov.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

// Each Gate runs one device driver. Only the Arduino loop touches the HTTP state.
namespace Bridge {
inline WebServer web(80);
inline Preferences prefs;
inline String target;
inline String storageKey;
inline const char *state = "waiting";
inline uint32_t updated;
inline unsigned sequence;
inline String values = "{}";
inline bool due(uint32_t when) { return int32_t(millis() - when) >= 0; }
inline uint16_t le(const uint8_t *p) { return p[0] | p[1] << 8; }
inline uint16_t be(const uint8_t *p) { return p[1] | p[0] << 8; }

inline void report(const char *format, ...) {
  char result[400];
  va_list args;
  va_start(args, format);
  int n = vsnprintf(result, sizeof result, format, args);
  va_end(args);
  if (n <= 0 || size_t(n) >= sizeof result)
    return;
  values = result;
  updated = millis();
  ++sequence;
}
inline void reply(int code, const char *message) {
  web.send(code, "application/json", String("{\"result\":\"") + message + "\"}");
}
inline bool allowed() {
  if (web.header("X-OpenGate") == "1")
    return true;
  reply(403, "Missing X-OpenGate header");
  return false;
}
inline void status() {
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json",
           String("{\"state\":\"") + state + "\",\"target\":\"" + target + "\",\"sequence\":" + sequence +
               ",\"age_s\":" + (sequence ? String((millis() - updated) / 1000) : String("null")) +
               ",\"last\":" + values + "}");
}
inline bool validId(const String &id, bool mac) {
  if (id.length() != (mac ? 17 : 12))
    return false;
  for (size_t i = 0; i < id.length(); ++i)
    if (mac && i % 3 == 2 ? id[i] != ':' : !isxdigit((unsigned char)id[i]))
      return false;
  return true;
}

inline void begin(const char *controls = "", const char *address = nullptr) {
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  const char *headers[] = {"X-OpenGate"};
  web.collectHeaders(headers, 1);
  if (address) {
    bool mac = strchr(address, ':');
    prefs.begin("og-device", false);
    storageKey = String(GATE_NAME).substring(0, 15);
    target = prefs.getString(storageKey.c_str());
    if (!validId(target, mac))
      target = "";
    web.on("/target", HTTP_POST, [mac] {
      if (!allowed())
        return;
      if (digitalRead(0))
        return reply(403, "Hold BOOT");
      String id = web.arg("id");
      id.toLowerCase();
      if (!(mac && id == "clear") && !validId(id, mac))
        return reply(400, "Invalid address");
      if (!prefs.putString(storageKey.c_str(), id))
        return reply(500, "Storage failed");
      reply(200, "Saved. Restarting");
      delay(250);
      ESP.restart();
    });
  }
  web.on("/", HTTP_GET, [controls, address] {
    String html = F(
        R"HTML(<!doctype html><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1">
<style>body{margin:6vh auto;padding:0 1rem;max-width:38rem;font:17px system-ui;color:#172734}
small{color:#057569}pre{padding:1rem;background:#edf5f4;border-radius:12px;overflow:auto}
input,button{padding:.65rem;font:inherit;margin:.25rem 0}button{background:#096457;color:white;border:0;border-radius:8px;cursor:pointer}
canvas,img{max-width:100%}</style><small>OpenGate</small><h2>)HTML");
    html += GATE_NAME;
    html += F(R"HTML(</h2><pre id="data">Connecting…</pre><p id="msg"></p>
<script>
const $=id=>document.getElementById(id);
async function post(path,body){
  try{const r=await fetch(path,{method:"POST",headers:{"X-OpenGate":"1"},body});
  $("msg").textContent=(await r.json()).result;return r.ok}
  catch{$("msg").textContent="Connection lost. Check the device before retrying.";return false}
}
async function refresh(){
  try{let s=await (await fetch("/status")).json();$("data").textContent=JSON.stringify(s,null,2);window.render?.(s)}
  catch{$("data").textContent="Offline"}finally{setTimeout(refresh,1000)}
}refresh()
</script>)HTML");
    if (address) {
      html +=
          "<p>Hold BOOT while saving the device address. The board restarts.</p><input id=addr placeholder='";
      html += address;
      html +=
          "'><button onclick=\"post('/target',new URLSearchParams({id:$('addr').value}))\">Save</button><hr>";
    }
    html += controls;
    web.send(200, "text/html; charset=utf-8", html);
  });
  web.on("/status", HTTP_GET, status);
  web.begin();
}
inline void poll() {
  GateImprov::poll();
  web.handleClient();
  delay(1);
}
} // namespace Bridge
