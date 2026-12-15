#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Preferences.h>
#include <GateImprov.h>
#include <BLEDevice.h>
#include <mbedtls/aes.h>
#include "Shunt.h"
#include "Page.h"

namespace {
WebServer web(80);
Preferences prefs;
struct Pairing {
  uint8_t mac[6], key[16];
} target{};
using Shunt::Packet;
QueueHandle_t incoming;
Shunt::Reading value;
uint32_t last;
bool configured, fresh;
const char *state = "Waiting for broadcast";

class Broadcasts : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice device) override {
    auto data = device.getManufacturerData();
    const auto *p = reinterpret_cast<const uint8_t *>(data.data());
    Packet pkt;
    if (!Shunt::unpack(p, data.size(), pkt)) return;
    memcpy(pkt.mac, device.getAddress().getNative(), 6);
    xQueueSend(incoming, &pkt, 0);
  }
} broadcasts;

void receive(const Packet &pkt) {
  if (!configured || memcmp(pkt.mac, target.mac, 6)) return;
  const uint8_t *p = pkt.payload;
  fresh = false;
  state = "Check encryption key";
  if (p[2] != target.key[0]) return;
  // Only 15 bytes of ciphertext, so AES-CTR needs one block.
  uint8_t counter[16] = {p[0], p[1]}, plain[16];
  mbedtls_aes_context aes;
  mbedtls_aes_init(&aes);
  bool ok = !mbedtls_aes_setkey_enc(&aes, target.key, 128) &&
            !mbedtls_aes_crypt_ecb(&aes, MBEDTLS_AES_ENCRYPT, counter, plain);
  mbedtls_aes_free(&aes);
  if (!ok) return;
  for (int i = 0; i < 15; ++i) plain[i] ^= p[3 + i];
  if (!Shunt::decode(plain, value)) return;
  fresh = true;
  last = millis();
  state = "Receiving";
}

void status() {
  String json = String("{\"configured\":") + (configured ? "true" : "false") + ",\"state\":\"" +
                (configured ? state : "Setup required") + "\",\"fresh\":" + (fresh ? "true" : "false");
  if (fresh) {
    auto field = [&](const char *key, bool missing, float number, int places) {
      json += String(",\"") + key + "\":" + (missing ? String("null") : String(number, places));
    };
    field("voltage_V", value.voltage == 0x7fff, value.voltage / 100.f, 2);
    field("current_A", value.current == 0x1fffff, value.current / 1000.f, 3);
    field("consumed_Ah", value.consumed == 0xfffff, value.consumed * -0.1f, 1);
    field("soc_percent", value.soc == 1023, value.soc / 10.f, 1);
    field("alarm_bits", false, value.alarms, 0);
  }
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", json + "}");
}

void configure() {
  if (web.header("X-OpenGate") != "1" || digitalRead(0) != LOW)
    return web.send(403, "text/plain", "Hold BOOT while saving or forgetting.");
  Pairing next{};
  if (web.hasArg("forget")) {
    if (configured && !prefs.remove("pair")) return web.send(500, "text/plain", "Erase failed");
    configured = false;
  } else {
    if (!Shunt::hex(web.arg("mac").c_str(), next.mac, 6, true) ||
        !Shunt::hex(web.arg("key").c_str(), next.key, 16))
      return web.send(400, "text/plain", "Check MAC and 32 hex digits.");
    if (prefs.putBytes("pair", &next, sizeof(next)) != sizeof(next))
      return web.send(500, "text/plain", "Storage error");
    configured = true;
  }
  target = next;
  fresh = false;
  state = "Waiting for broadcast";
  web.send(200, "text/plain", configured ? "Saved" : "Forgotten");
}
}  // namespace

void setup() {
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  prefs.begin("shunt", false);
  configured = prefs.getBytesLength("pair") == sizeof(target) &&
               prefs.getBytes("pair", &target, sizeof(target)) == sizeof(target);
  incoming = xQueueCreate(8, sizeof(Packet));
  BLEDevice::init("OpenGate SmartShunt");
  auto *scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&broadcasts, true);
  scan->setActiveScan(false);
  scan->setInterval(160);
  scan->setWindow(80);
  if (!incoming || !scan->start(0, nullptr, false)) state = "Scan unavailable";
  const char *headers[] = {"X-OpenGate"};
  web.collectHeaders(headers, 1);
  web.on("/", HTTP_GET, [] { web.send_P(200, "text/html; charset=utf-8", page); });
  web.on("/status", HTTP_GET, status);
  web.on("/pair", HTTP_POST, configure);
  web.begin();
}

void loop() {
  GateImprov::poll();
  Packet pkt;
  while (incoming && xQueueReceive(incoming, &pkt, 0)) receive(pkt);
  if (fresh && millis() - last >= 30000) {
    fresh = false;
    state = "Broadcast expired";
  }
  web.handleClient();
  delay(2);
}
