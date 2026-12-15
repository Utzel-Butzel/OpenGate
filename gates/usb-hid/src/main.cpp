#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <GateImprov.h>
#include <UsbBootKeyboard.h>
#include "Input.h"
#include "Actions.h"
#include "Page.h"

namespace {
WebServer web(80);
WebSocketsServer ws(81);
char token[33];
bool listeners[WEBSOCKETS_SERVER_CLIENT_MAX]{};
uint32_t connecting[WEBSOCKETS_SERVER_CLIENT_MAX]{};
QueueHandle_t reports;
Input::Mouse mouse;
Input::Report state;
Input::Motion motion;
enum Device { Offline, Keyboard, Mouse, WheelMouse };
std::atomic<Device> device{Offline};
std::atomic<unsigned> dropped{0};
uint32_t generation;
bool live;

void reset() {
  device = Offline;
  Actions::session = 0;
}
void ready(bool pointer, bool boot) {
  device = !pointer ? Keyboard : !boot && mouse.wheel ? WheelMouse : Mouse;
}
void enqueue(Input::Report &r) {
  r.time = millis();
  if (!xQueueSend(reports, &r, 0)) {
    ++dropped;
    // Losing a release would leave REST clients with a stuck key. Fail closed.
    Actions::session = 0;
  }
}
void keyboardInput(const uint8_t *p) {
  Input::Report r;
  r.session = Actions::session;
  if (!r.session) return;
  if (r.keyboard(p)) enqueue(r);
  else ++dropped;
}
void mouseInput(const uint8_t *p, size_t n, bool boot) {
  static uint32_t previous;
  Input::Report r;
  r.session = Actions::session;
  if (!r.session) return;
  if (r.session != previous) {
    mouse.buttons = {};
    previous = r.session;
  }
  if (mouse.decode(r, p, n, boot)) enqueue(r);
}
const UsbBootKeyboard::MouseSupport support{
  [](const uint8_t *p, size_t n) { return mouse.configure(p, n); }, mouseInput, ready
};

void stop() {
  Actions::session = 0;
  live = false;
  state = {};
  motion = {};
  xQueueReset(reports);
  xQueueReset(Actions::queue);
  memset(listeners, 0, sizeof(listeners));
  ws.disconnect();
}
bool streaming() { return live && Actions::session && device != Offline; }
void changeMode() {
  String mode = web.arg("mode");
  if (mode != "off" && mode != "actions" && mode != "live")
    return web.send(400, "text/plain", "Choose off, actions or live");
  stop();
  if (mode != "off") {
    if (device == Offline) return web.send(409, "text/plain", "Connect a keyboard or mouse first");
    live = mode == "live";
    Actions::session = ++generation;
  }
  web.send(200, "application/json", "{\"mode\":\"" + mode + "\"}");
}
void appendName(String &json, const char *name) {
  if (!json.endsWith("[")) json += ',';
  json += '"';
  json += name;
  json += '"';
}
String values(const Input::Report &r) {
  String json;
  json.reserve(260);
  json = "\"keys\":[";
  char name[16];
  for (auto code : r.keys) if (code) appendName(json, Input::keyName(code, name));
  json += "],\"modifiers\":[";
  for (int i = 0; i < 4; ++i) if (r.mods & (17 << i)) appendName(json, Input::modNames[i]);
  json += "],\"buttons\":[";
  for (int i = 0; i < 5; ++i) if (r.buttons & (1 << i)) appendName(json, Input::buttonNames[i]);
  json += "],\"timestamp\":";
  json += r.time;
  return json;
}
void status() {
  Device d = device.load();
  String json = String("{\"usb\":\"") + UsbBootKeyboard::status() +
    "\",\"device\":\"" + (d == Offline ? "none" : d == Keyboard ? "keyboard" : "mouse") +
    "\",\"wheel\":" + (d == WheelMouse ? "true" : "false") +
    ",\"mode\":\"" + (!Actions::session ? "off" : live ? "live" : "actions") +
    "\",\"dropped\":" + dropped.load() + ",\"missed\":" + Actions::missed.load() +
    ",\"result\":\"" + Actions::result.load() + "\",\"rules\":[";
  for (int i = 0; i < Actions::count; ++i) {
    const auto &r = Actions::rules[i];
    if (i) json += ',';
    json += String("{\"trigger\":\"") + r.trigger + "\",\"kind\":\"" +
            (!r.trigger[0] ? "empty" : r.broker[0] ? "mqtt" : "http") + "\"}";
  }
  json += "]";
  if (streaming()) {
    json += "," + values(state);
    json += ",\"x\":";
    json += motion.x;
    json += ",\"y\":";
    json += motion.y;
    json += ",\"scroll\":";
    json += motion.scroll;
  }
  web.send(200, "application/json", json + "}");
}
void socketEvent(uint8_t i, WStype_t type, uint8_t *p, size_t n) {
  if (type == WStype_CONNECTED || type == WStype_DISCONNECTED) {
    listeners[i] = false;
    connecting[i] = type == WStype_CONNECTED ? (millis() | 1u) : 0;
  } else if (type == WStype_TEXT && connecting[i] && int32_t(millis() - connecting[i]) <= 3000 &&
             n == 32 && !memcmp(token, p, n) && streaming()) {
    listeners[i] = true;
    connecting[i] = 0;
    String initial = "{\"type\":\"state\"," + values(state) + "}";
    ws.sendTXT(i, initial);
  } else if (type != WStype_PING && type != WStype_PONG) {
    ws.disconnect(i);
  }
}

void process(const Input::Report &r) {
  if (r.session != Actions::session) return;
  if (live) motion.add(r);
  Input::changes(state, r, [&](const char *type, const char *key, bool press) {
    if (press) Actions::trigger(key, r.time, r.session);
    if (!streaming()) return;
    String json;
    for (unsigned i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; ++i) {
      if (!listeners[i]) continue;
      if (!json.length()) {
        json = String("{\"type\":\"") + type + "\",\"key\":\"" + key + "\"," + values(r);
        if (!strcmp(type, "move")) json += ",\"dx\":" + String(r.dx) + ",\"dy\":" + String(r.dy);
        if (!strcmp(type, "wheel")) json += ",\"wheel\":" + String(r.wheel);
        json += "}";
      }
      ws.sendTXT(i, json);
    }
  });
  state = r;
}
bool authorized() {
  web.sendHeader("Cache-Control", "no-store");
  if (web.header("X-OpenGate-Token") == token) return true;
  web.send(401, "text/plain", "Check the token from UART.");
  return false;
}
}

void setup() {
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.onEvent([](WiFiEvent_t) { Actions::session = 0; }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  for (int i = 0; i < 4; ++i) snprintf(token + i * 8, 9, "%08x", unsigned(esp_random()));
  Serial.printf("\nOpenGate HID token: %s\n", token);
  Actions::begin();
  reports = xQueueCreate(96, sizeof(Input::Report));
  ESP_ERROR_CHECK(reports ? ESP_OK : ESP_ERR_NO_MEM);
  UsbBootKeyboard::begin(keyboardInput, reset, &support);
  const char *headers[] = {"X-OpenGate-Token"};
  web.collectHeaders(headers, 1);
  web.on("/", HTTP_GET, [] {
    web.sendHeader("X-Frame-Options", "DENY");
    web.send_P(200, "text/html; charset=utf-8", page);
  });
  web.on("/status", HTTP_GET, [] { if (authorized()) status(); });
  web.on("/mode", HTTP_POST, [] { if (authorized()) changeMode(); });
  web.on("/rule", HTTP_POST, [] {
    if (!authorized()) return;
    if (Actions::session) return web.send(409, "text/plain", "Stop input before editing rules.");
    Actions::save(web);
  });
  web.begin();
  ws.begin();
  ws.onEvent(socketEvent);
  ws.enableHeartbeat(15000, 3000, 2);
}

void loop() {
  GateImprov::poll();
  if ((live || state.session || Actions::session) &&
      (!Actions::session || device == Offline || WiFi.status() != WL_CONNECTED)) stop();
  web.handleClient();
  ws.loop();
  for (unsigned i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; ++i)
    if (connecting[i] && int32_t(millis() - connecting[i]) > 3000) ws.disconnect(i);
  Input::Report r;
  for (int i = 0; i < 32 && xQueueReceive(reports, &r, 0); ++i) process(r);
  delay(1);
}
