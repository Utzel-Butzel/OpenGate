#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <GateImprov.h>
#include <UsbInstrument.h>
#include <PubSubClient.h>
#include <cJSON.h>
#include <mbedtls/base64.h>
#include <atomic>
#include "Deck.h"
#include "Page.h"

namespace {
using namespace Deck;
WebServer web(80);
WiFiClient transport;
PubSubClient mqtt(transport);
struct Broker {
  char ip[16], user[65], password[97];
} broker{};
struct Action {
  char label[33], mode[8], target[201], payload[201];
  uint16_t bytes[2];
} actions[keys]{};
bool lit[keys]{}, mounted;
String result = "No presses yet";
const char *stateRoot = "opengate/deck/";

// The USB task owns HID traffic. Network requests and filesystem access
// stay on the loop task, with one full output report queued at a time.
struct Press {
  uint8_t key;
  uint32_t time;
};
QueueHandle_t events, frames;
std::atomic<const char *> usb{"Waiting for USB"};
std::atomic<bool> redraw{false};
uint16_t held, dirty;
uint8_t frame[reportSize];
bool accept(uint16_t vid, uint16_t pid) { return vid == 0x0fd9 && pid == 0x0080; }
void connected() {
  xQueueReset(frames);
  held = 0;
  usb = "Connected";
  redraw = true;
}
void offline(const char *reason) {
  usb = reason;
  xQueueReset(events);
  xQueueReset(frames);
}
void input(const uint8_t *p, size_t n) {
  auto mask = presses(p, n, held);
  for (uint8_t i = 0; i < keys; ++i)
    if (mask & (1u << i)) {
      Press event{i, millis()};
      xQueueSend(events, &event, 0);
    }
}
void tick() {
  if (!Instrument::reading()) Instrument::read();
  if (!Instrument::writing() && xQueueReceive(frames, frame, 0)) Instrument::write(frame, sizeof(frame));
}

String path(int i) { return "/key" + String(i + 1); }
void draw() {
  static int i;
  static uint16_t pageNo;
  static size_t left;
  static File f;
  static uint8_t data[chunk], out[reportSize];
  if (redraw.exchange(false)) {
    f.close();
    left = 0;
    dirty = 0x7fff;
  }
  if (!mounted || !uxQueueSpacesAvailable(frames)) return;
  if (!left) {
    if (!dirty) return;
    i = __builtin_ctz(dirty);
    dirty &= ~(1u << i);
    const auto &a = actions[i];
    if (!a.bytes[0]) return;
    f = LittleFS.open(path(i), "r");
    if (!f || !f.seek(sizeof(Action) + (lit[i] ? a.bytes[0] : 0))) {
      f.close();
      return;
    }
    left = a.bytes[lit[i]];
    pageNo = 0;
  }
  const size_t count = std::min(left, chunk);
  if (f.read(data, count) != count) {
    left = 0;
    f.close();
    return;
  }
  left -= report(out, i, pageNo++, data, left);
  if (!left) f.close();
  xQueueSend(frames, out, 0);
}

int indexOfKey(const String &key) {
  int n = key.toInt();
  return n >= 1 && n <= keys && String(n) == key ? n - 1 : -1;
}
bool indicator(int i, const String &value) {
  if (i < 0 || (value != "ON" && value != "OFF")) return false;
  lit[i] = value == "ON";
  dirty |= 1u << i;
  return true;
}
void message(char *topic, uint8_t *payload, unsigned length) {
  String name(topic);
  if (!name.startsWith(stateRoot) || !name.endsWith("/state") || length > 3) return;
  indicator(indexOfKey(name.substring(strlen(stateRoot), name.length() - 6)),
            String((char *)payload, length));
}

void brokerLoop() {
  static uint32_t retry;
  if (!broker.ip[0] || WiFi.status() != WL_CONNECTED) return;
  if (!mqtt.connected() && int32_t(millis() - retry) >= 0) {
    IPAddress ip;
    if (!ip.fromString(broker.ip)) return;
    mqtt.setServer(ip, 1883);
    String id = "opengate-" + WiFi.macAddress();
    if (mqtt.connect(id.c_str(), broker.user[0] ? broker.user : nullptr,
                     broker.user[0] ? broker.password : nullptr))
      mqtt.subscribe("opengate/deck/+/state");
    retry = millis() + 10000;
  }
  mqtt.loop();
}

void run(int i) {
  const auto &a = actions[i];
  result = "Key " + String(i + 1) + " · ";
  if (!strcmp(a.mode, "mqtt")) {
    bool sent = mqtt.connected() && mqtt.publish(a.target, a.payload);
    result += sent ? "Published" : "MQTT unavailable";
  } else if (!strcmp(a.mode, "http")) {
    WiFiClient client;
    HTTPClient http;
    http.setConnectTimeout(1500);
    http.setTimeout(1500);
    if (!http.begin(client, a.target)) {
      result += "Bad URL";
      return;
    }
    http.addHeader("Content-Type", "text/plain");
    int code = http.POST(String(a.payload));
    result += code > 0 ? "HTTP " + String(code) : String("Webhook failed");
    http.end();
  } else
    result += "Unassigned";
}

bool authorized() {
  if (web.header("X-OpenGate") == "1" && digitalRead(0) == LOW) return true;
  web.send(403, "text/plain", "Hold BOOT while saving.");
  return false;
}
template <size_t N>
bool field(const char *key, char (&dest)[N]) {
  String value = web.arg(key);
  if (value.length() >= N || value.indexOf('\r') >= 0 || value.indexOf('\n') >= 0) return false;
  value.toCharArray(dest, N);
  return true;
}

bool store(const String &name, const void *header, size_t n, const uint8_t *data = nullptr,
           size_t length = 0) {
  File f = LittleFS.open("/pending", "w");
  bool ok = f && f.write((const uint8_t *)header, n) == n && (!length || f.write(data, length) == length);
  f.close();
  return ok && LittleFS.rename("/pending", name);
}
void saveBroker() {
  if (!authorized()) return;
  Broker b{};
  IPAddress ip;
  if (!field("ip", b.ip) || !field("user", b.user) || !field("password", b.password) ||
      (b.ip[0] && !ip.fromString(b.ip)))
    return web.send(400, "text/plain", "Check broker settings");
  if (!mounted || !store("/broker", &b, sizeof(b))) return web.send(500, "text/plain", "Storage error");
  mqtt.disconnect();
  broker = b;
  web.send(200, "text/plain", "Broker saved");
}

void saveKey() {
  if (!authorized()) return;
  Action a{};
  int i = indexOfKey(web.arg("key"));
  if (i < 0 || !field("label", a.label) || !field("mode", a.mode) || !field("target", a.target) ||
      !field("payload", a.payload))
    return web.send(400, "text/plain", "Check field lengths");
  String mode(a.mode), target(a.target);
  if (!(mode == "none" ||
        (mode == "mqtt" && target.length() && target.indexOf('#') < 0 && target.indexOf('+') < 0) ||
        (mode == "http" && target.startsWith("http://") && target.length() > 7)))
    return web.send(400, "text/plain", "Enter an http:// URL or MQTT topic");
  constexpr size_t limit = 8192;
  std::unique_ptr<uint8_t, decltype(&free)> data((uint8_t *)ps_malloc(limit * 2), free);
  if (!data) return web.send(503, "text/plain", "Check PSRAM");
  size_t total = 0;
  for (int j = 0; j < 2; ++j) {
    String encoded = web.arg(j ? "on" : "off");
    size_t n;
    uint8_t *p = data.get() + total;
    if (mbedtls_base64_decode(p, limit, &n, (const uint8_t *)encoded.c_str(), encoded.length()) || n < 4 ||
        p[0] != 255 || p[1] != 216 || p[n - 2] != 255 || p[n - 1] != 217)
      return web.send(400, "text/plain", "Invalid JPEG");
    a.bytes[j] = n;
    total += n;
  }
  if (!mounted || !store(path(i), &a, sizeof(a), data.get(), total))
    return web.send(500, "text/plain", "Storage error");
  actions[i] = a;
  dirty |= 1u << i;
  web.send(200, "text/plain", "Key saved");
}

void status() {
  auto *root = cJSON_CreateObject();
  cJSON_AddStringToObject(root, "usb", usb.load());
  cJSON_AddStringToObject(root, "result", result.c_str());
  cJSON_AddBoolToObject(root, "mounted", mounted);
  cJSON_AddBoolToObject(root, "mqtt", mqtt.connected());
  auto *list = cJSON_AddArrayToObject(root, "keys");
  for (int i = 0; i < keys; ++i) {
    auto *key = cJSON_CreateObject();
    cJSON_AddStringToObject(key, "label", actions[i].label);
    cJSON_AddStringToObject(key, "mode", actions[i].mode);
    cJSON_AddBoolToObject(key, "on", lit[i]);
    cJSON_AddItemToArray(list, key);
  }
  char *data = cJSON_PrintUnformatted(root);
  web.sendHeader("Cache-Control", "no-store");
  web.send(data ? 200 : 503, "application/json", data ? data : "{}");
  cJSON_free(data);
  cJSON_Delete(root);
}

void load() {
  File f = LittleFS.open("/broker", "r");
  Broker saved{};
  if (f && f.size() == sizeof(saved) && f.read((uint8_t *)&saved, sizeof(saved)) == sizeof(saved) &&
      !saved.ip[15] && !saved.user[64] && !saved.password[96])
    broker = saved;
  f.close();
  for (int i = 0; i < keys; ++i) {
    f = LittleFS.open(path(i), "r");
    Action a{};
    if (f && f.read((uint8_t *)&a, sizeof(a)) == sizeof(a) &&
        f.size() == sizeof(a) + a.bytes[0] + a.bytes[1] && !a.label[32] && !a.target[200] && !a.mode[7] &&
        !a.payload[200])
      actions[i] = a;
    f.close();
  }
}
}  // namespace

void setup() {
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  mounted = LittleFS.begin(false);
  if (mounted) load();
  events = xQueueCreate(16, sizeof(Press));
  frames = xQueueCreate(1, reportSize);
  ESP_ERROR_CHECK(events && frames ? ESP_OK : ESP_ERR_NO_MEM);
  Instrument::begin({0, false, accept, connected, input, tick, offline, reportSize});
  mqtt.setBufferSize(512);
  mqtt.setSocketTimeout(2);
  mqtt.setCallback(message);
  const char *headers[] = {"X-OpenGate"};
  web.collectHeaders(headers, 1);
  web.on("/", HTTP_GET, [] { web.send_P(200, "text/html; charset=utf-8", page); });
  web.on("/status", HTTP_GET, status);
  web.on("/key", HTTP_POST, saveKey);
  web.on("/broker", HTTP_POST, saveBroker);
  web.on("/initialize", HTTP_POST, [] {
    if (!authorized()) return;
    if (!mounted) mounted = LittleFS.begin(true);
    web.send(mounted ? 200 : 500, "text/plain", mounted ? "Storage ready" : "Storage unavailable");
  });
  web.on("/state", HTTP_POST, [] {
    bool ok = web.header("X-OpenGate") == "1" && indicator(indexOfKey(web.arg("key")), web.arg("state"));
    web.send(ok ? 200 : 400, "text/plain", ok ? "Updated" : "Check key, state and header");
  });
  web.begin();
}

void loop() {
  GateImprov::poll();
  web.handleClient();
  brokerLoop();
  Press press;
  if (xQueueReceive(events, &press, 0) && millis() - press.time < 3000) run(press.key);
  draw();
  delay(2);
}
