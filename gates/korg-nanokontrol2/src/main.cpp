#include <UsbGate.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include <mbedtls/sha256.h>
#include <base64.h>
using namespace UsbGate;
WebSocketsClient obs;
String password, channels[8];
bool identified, started;
unsigned requestId;
String digest(const String &value) {
  uint8_t bytes[32];
  mbedtls_sha256_ret((const uint8_t *)value.c_str(), value.length(), bytes, 0);
  return base64::encode(bytes, 32);
}
void sendJson(JsonDocument &request) {
  String message;
  serializeJson(request, message);
  obs.sendTXT(message);
}
void event(WStype_t type, uint8_t *p, size_t n) {
  if (type == WStype_DISCONNECTED) {
    identified = false;
    return;
  }
  if (type != WStype_TEXT || n > 4096)
    return;
  StaticJsonDocument<1536> msg;
  if (deserializeJson(msg, p, n) || !msg.containsKey("op"))
    return;
  int op = msg["op"];
  if (op == 0) {
    StaticJsonDocument<512> hello;
    hello["op"] = 1;
    hello["d"]["rpcVersion"] = 1;
    hello["d"]["eventSubscriptions"] = 0;
    JsonVariant auth = msg["d"]["authentication"];
    if (!auth.isNull()) {
      String salt = auth["salt"].as<String>(), challenge = auth["challenge"].as<String>();
      hello["d"]["authentication"] = digest(digest(password + salt) + challenge);
    }
    sendJson(hello);
  } else if (op == 2)
    identified = true;
  else if (op == 7 && online)
    state = msg["d"]["requestStatus"]["result"].as<bool>() ? "OBS applied" : "OBS rejected";
}
void input(const uint8_t *p, size_t n) {
  for (; n >= 4; n -= 4, p += 4) {
    if ((p[0] & 15) != 11 || (p[1] & 240) != 176 || p[3] > 127)
      continue;
    int cc = p[2], v = p[3];
    bool mute = cc >= 48 && cc < 56;
    if ((cc > 7 && !mute) || (mute && !v))
      continue;
    int i = cc % 8;
    bool send = identified && channels[i].length();
    report(R"({"strip":%d,"cc":%d,"value":%d,"routed":%s})", i + 1, cc, v, send ? "true" : "false");
    if (!send)
      continue;
    StaticJsonDocument<512> msg;
    msg["op"] = 6;
    auto d = msg.createNestedObject("d");
    d["requestId"] = String(++requestId);
    d["requestType"] = mute ? "ToggleInputMute" : "SetInputVolume";
    auto data = d.createNestedObject("requestData");
    data["inputName"] = channels[i];
    if (!mute)
      data["inputVolumeMul"] = v * v / 16129.f;
    sendJson(msg);
  }
}
void setup() {
  begin(R"HTML(<p id=connection></p><form id=route>
<input name=ip placeholder="OBS IPv4 address" required>
<input name=pass type=password placeholder="OBS password" maxlength=100>
<div id=names></div><button>Hold BOOT and save all routes</button></form>
<script>for(let i=0;i<8;i++){let el=document.createElement('input');el.name='s'+i;el.placeholder='Strip '+(i+1)+' · input name';el.maxLength=60;$('names').append(el)}
$('route').onsubmit=e=>{e.preventDefault();post('/obs',new URLSearchParams(new FormData(e.target)))};
window.render=()=>fetch('/obs').then(r=>r.json()).then(j=>$('connection').textContent=j.connected?'OBS connected':'OBS offline')
</script>)HTML");
  prefs.begin("og-korg", false);
  target = prefs.getString("ip");
  password = prefs.getString("pass");
  for (int i = 0; i < 8; i++)
    channels[i] = prefs.getString(("s" + String(i)).c_str());
  web.on("/obs", HTTP_GET, [] {
    web.send(200, "application/json", identified ? "{\"connected\":true}" : "{\"connected\":false}");
  });
  web.on("/obs", HTTP_POST, [] {
    if (!allowed())
      return;
    if (digitalRead(0))
      return reply(403, "Hold BOOT");
    if (!Options::local(web.arg("ip")) || web.arg("pass").length() > 100)
      return reply(400, "Check credentials");
    for (int i = 0; i < 8; i++)
      if (web.arg("s" + String(i)).length() > 60)
        return reply(400, "Input name too long");
    for (int i = 0; i < 8; i++) {
      String key = "s" + String(i);
      prefs.putString(key.c_str(), web.arg(key));
    }
    prefs.putString("ip", web.arg("ip"));
    prefs.putString("pass", web.arg("pass"));
    reply(200, "Saved. Restarting");
    delay(250);
    ESP.restart();
  });
  start(0x0944, 0x0117, Kind::Midi, input);
}
void loop() {
  update();
  if (!WiFi.isConnected())
    return;
  if (!started && Options::local(target)) {
    obs.begin(target, 4455, "/", "");
    obs.onEvent(event);
    obs.setReconnectInterval(5000);
    started = true;
  }
  if (started)
    obs.loop();
}
