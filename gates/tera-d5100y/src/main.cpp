#include <Arduino.h>
#include <GateImprov.h>
#include <WebServer.h>
#include <WiFi.h>
#include <atomic>
#include "KeyboardScan.h"
#include "ScannerBle.h"
#include "UsbBootKeyboard.h"

namespace {
KeyboardScan::Decoder decoder;
WebServer web(80);
SemaphoreHandle_t lock;
char latest[KeyboardScan::limit + 1]{};
unsigned sequence = 0;
std::atomic<unsigned> rejected{0};

void storeScan(const char *text) {
  xSemaphoreTake(lock, portMAX_DELAY);
  strcpy(latest, text);
  ++sequence;
  xSemaphoreGive(lock);
  ScannerBle::sendScan(text);
}
void latestJson() {
  xSemaphoreTake(lock, portMAX_DELAY);
  String value(latest);
  unsigned id = sequence;
  xSemaphoreGive(lock);
  // The decoder accepts printable ASCII only.
  value.replace("\\", "\\\\");
  value.replace("\"", "\\\"");
  String json = String("{\"sequence\":") + id + ",\"text\":\"" + value +
    "\",\"usb\":\"" + UsbBootKeyboard::status() + "\",\"bluetooth\":" +
    (ScannerBle::connected() ? "true" : "false") + ",\"rejected\":" + rejected.load() +
    ",\"bleDropped\":" + ScannerBle::dropped() + "}";
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", json);
}
}
void setup() {
  Serial.begin(115200);
  lock = xSemaphoreCreateMutex();
  ESP_ERROR_CHECK(lock ? ESP_OK : ESP_ERR_NO_MEM);
  WiFi.mode(WIFI_AP);
  ESP_ERROR_CHECK(WiFi.softAP("OpenGate-Tera", "opengate-local") ? ESP_OK : ESP_FAIL);
  web.on("/", HTTP_GET, [] {
    web.send(200, "text/html; charset=utf-8", R"HTML(<!doctype html><meta name="viewport" content="width=device-width"><title>Tera D5100Y</title><h1>Tera D5100Y</h1><p id="state"></p><h2>Latest scan</h2><pre id="scan" style="white-space:pre-wrap;overflow-wrap:anywhere"></pre><p><a href="/latest">Latest scan as JSON</a></p><script>async function update(){try{const s=await(await fetch('/latest')).json();document.getElementById('state').textContent=s.usb+' · Scan '+s.sequence+' · Bluetooth '+(s.bluetooth?'connected':'offline')+' · Rejected: '+s.rejected+' · BLE missed: '+s.bleDropped;document.getElementById('scan').textContent=s.text}catch{document.getElementById('state').textContent='Reconnecting…'}finally{setTimeout(update,350)}}update()</script>)HTML");
  });
  web.on("/latest", HTTP_GET, latestJson);
  web.begin();
  GateImprov::begin();
  ScannerBle::begin();
  UsbBootKeyboard::begin([](const uint8_t *keys) {
    decoder.report(keys, storeScan, [] { ++rejected; });
  }, [] { decoder.reset(); });
}
void loop() {
  GateImprov::poll();
  web.handleClient();
  delay(1);
}
