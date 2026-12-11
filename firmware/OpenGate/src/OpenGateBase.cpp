#include "OpenGateBase.h"
#include <Arduino.h>
#include <WiFi.h>
#include <GateImprov.h>
#include <WebServer.h>

namespace OpenGateBase {
namespace {
WebServer http(80);
const char *name;
Status statusText;
const char *controls;
}

WebServer &server() { return http; }

void begin(const char *gateName, const char *ssid, const char *password, Status status,
           const char *controlsHtml) {
  name = gateName;
  statusText = status;
  controls = controlsHtml;
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(ssid, password)) {
    Serial.println("Could not start the access point");
  } else {
    Serial.printf("%s: %s at %s\n", name, ssid, WiFi.softAPIP().toString().c_str());
  }
  http.on("/", HTTP_GET, [] {
    String page = F("<!doctype html><meta name='viewport' content='width=device-width'><title>OpenGate</title><h1>");
    page += name;
    page += F("</h1><p>");
    page += statusText();
    page += F("</p><p><a href='/'>Refresh</a> &middot; <a href='/status'>Device status (JSON)</a></p>");
    page += controls;
    http.send(200, "text/html; charset=utf-8", page);
  });
  http.on("/status", HTTP_GET, [] {
    String json = F("{\"gate\":\"");
    json += name;
    json += F("\",\"chip\":\"");
    json += ESP.getChipModel();
    json += F("\",\"status\":\"");
    json += statusText();
    json += F("\",\"free_heap_bytes\":");
    json += ESP.getFreeHeap();
    json += "}";
    http.sendHeader("Cache-Control", "no-store");
    http.send(200, "application/json", json);
  });
  http.begin();
  GateImprov::begin();
}

void poll() {
  GateImprov::poll();
  http.handleClient();
}
}
