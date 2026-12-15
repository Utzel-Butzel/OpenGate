#pragma once
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <WebServer.h>
#include "Bluetooth.h"

namespace Actions {
struct Broker {
  char ip[16], user[49], password[65];
};
struct Rule {
  char target[161], payload[161];
  Broker broker;
};
Rule rules[Dial::count]{};
struct Job {
  Bluetooth::Press press;
  Rule rule;
};
QueueHandle_t queue;
Preferences storage;
std::atomic<const char *> result{"No actions yet"};
std::atomic<uint32_t> missed{0};

bool local(const String &host) {
  IPAddress ip;
  return ip.fromString(host) && ip.toString() == host &&
    (ip[0] == 10 || (ip[0] == 192 && ip[1] == 168) || (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31));
}
bool valid(const Rule &r) {
  if (r.target[160] || r.payload[160] || r.broker.ip[15] || r.broker.user[48] || r.broker.password[64]) return false;
  String target(r.target);
  if (!target.length()) return false;
  if (r.broker.ip[0])
    return local(r.broker.ip) && target.indexOf('+') < 0 && target.indexOf('#') < 0;
  if (!target.startsWith("http://") || target.indexOf(' ') >= 0) return false;
  int slash = target.indexOf('/', 7);
  String host = slash < 0 ? target.substring(7) : target.substring(7, slash);
  int colon = host.indexOf(':');
  if (colon >= 0) {
    String port = host.substring(colon + 1);
    long n = port.toInt();
    if (n <= 0 || n > 65535 || String(n) != port) return false;
    host.remove(colon);
  }
  return local(host);
}

template<size_t N>
bool field(WebServer &web, const char *name, char (&dest)[N]) {
  String value = web.arg(name);
  if (value.length() >= N || value.length() != strlen(value.c_str())) return false;
  for (auto c : value) if (uint8_t(c) < 32) return false;
  value.toCharArray(dest, N);
  return true;
}
void save(WebServer &web) {
  int index = 0;
  while (index < Dial::count && web.arg("trigger") != Dial::names[index]) ++index;
  if (index == Dial::count) return web.send(400, "text/plain", "Unknown control.");
  Rule r{};
  if (web.arg("clear") != "1" &&
      (!field(web, "target", r.target) || !field(web, "payload", r.payload) ||
       !field(web, "broker", r.broker.ip) || !field(web, "user", r.broker.user) ||
       !field(web, "password", r.broker.password) || !valid(r)))
    return web.send(400, "text/plain", "Check target, private IPv4 address and field lengths.");
  if (!r.broker.ip[0]) r.broker = {};
  if (storage.putBytes(Dial::names[index], &r, sizeof(r)) != sizeof(r))
    return web.send(500, "text/plain", "Storage error.");
  rules[index] = r;
  web.send(200, "application/json", "{\"saved\":true}");
}

void trigger(const Bluetooth::Press &press) {
  const auto &rule = rules[press.index];
  if (!rule.target[0]) return;
  Job job{press, rule};
  if (!xQueueSend(queue, &job, 0)) ++missed;
}

void worker(void *) {
  WiFiClient transport;
  PubSubClient mqtt(transport);
  mqtt.setBufferSize(512);
  mqtt.setSocketTimeout(2);
  Broker active{};
  String id = "dial-" + WiFi.macAddress();
  Job job;
  for (;;) {
    mqtt.loop();
    if (!xQueueReceive(queue, &job, pdMS_TO_TICKS(100))) continue;
    auto current = [&] {
      return job.press.session == Bluetooth::session && millis() - job.press.time < 2000 &&
             WiFi.status() == WL_CONNECTED;
    };
    if (!current()) { ++missed; continue; }
    auto &r = job.rule;
    if (r.broker.ip[0]) {
      // Reuse the connection for successive detents, even across a direction change.
      if (memcmp(&active, &r.broker, sizeof(active))) {
        mqtt.disconnect();
        active = r.broker;
        IPAddress ip;
        ip.fromString(active.ip);
        mqtt.setServer(ip, 1883);
      }
      bool ready = mqtt.connected() || mqtt.connect(id.c_str(), active.user[0] ? active.user : nullptr,
                                                    active.user[0] ? active.password : nullptr);
      result = ready && current() && mqtt.publish(r.target, r.payload) ? "MQTT published" : "MQTT failed";
    } else {
      WiFiClient client;
      HTTPClient http;
      http.setConnectTimeout(1000);
      http.setTimeout(1200);
      int code = 0;
      if (http.begin(client, r.target) && current()) {
        http.addHeader("Content-Type", "text/plain");
        code = http.POST(String(r.payload));
        http.end();
      }
      result = code >= 200 && code < 300 ? "Webhook delivered" : "Webhook failed";
    }
  }
}

void begin() {
  ESP_ERROR_CHECK(storage.begin("d100h-actions", false) ? ESP_OK : ESP_FAIL);
  for (int i = 0; i < Dial::count; ++i) {
    Rule r{};
    if (storage.getBytesLength(Dial::names[i]) == sizeof(r) &&
        storage.getBytes(Dial::names[i], &r, sizeof(r)) == sizeof(r) && valid(r)) rules[i] = r;
  }
  queue = xQueueCreate(16, sizeof(Job));
  ESP_ERROR_CHECK(queue && xTaskCreate(worker, "dial-actions", 8192, nullptr, 1, nullptr) == pdPASS
                  ? ESP_OK : ESP_ERR_NO_MEM);
}
}
