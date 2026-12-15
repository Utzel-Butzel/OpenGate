#pragma once
#include <HTTPClient.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <WebServer.h>
#include <atomic>
#include "Input.h"

namespace Actions {
struct Rule {
  char trigger[16], target[161], payload[161];
  char broker[16], user[49], password[65];
};
constexpr int count = 8;
Rule rules[count]{};
Preferences storage;
bool writable;
struct Job {
  uint32_t session, time;
  Rule rule;
};
QueueHandle_t queue;
std::atomic<uint32_t> session{0};
std::atomic<const char *> result{"No actions yet"};
std::atomic<unsigned> missed{0};

inline bool local(IPAddress ip) {
  return ip[0] == 10 || (ip[0] == 192 && ip[1] == 168) ||
         (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31);
}
bool valid(const Rule &r) {
  if (!r.target[0] || !Input::knownTrigger(r.trigger)) return false;
  String target(r.target);
  IPAddress ip;
  if (r.broker[0]) {
    return ip.fromString(r.broker) && ip.toString() == r.broker && local(ip) &&
           target.indexOf('+') < 0 && target.indexOf('#') < 0;
  }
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
  return ip.fromString(host) && ip.toString() == host && local(ip);
}

template<size_t N>
bool field(WebServer &web, const char *name, char (&dest)[N]) {
  String value = web.arg(name);
  if (value.length() >= N || value.length() != strlen(value.c_str()) ||
      value.indexOf('\r') >= 0 || value.indexOf('\n') >= 0) return false;
  value.toCharArray(dest, N);
  return true;
}
void save(WebServer &web) {
  String slot = web.arg("slot");
  if (slot.length() != 1 || slot[0] < '1' || slot[0] > '0' + count)
    return web.send(400, "text/plain", "Invalid slot");
  int i = slot[0] - '1';
  Rule r{};
  if (web.arg("clear") != "1") {
    if (!field(web, "trigger", r.trigger) || !field(web, "target", r.target) ||
        !field(web, "payload", r.payload) || !field(web, "broker", r.broker) ||
        !field(web, "user", r.user) || !field(web, "password", r.password) || !valid(r))
      return web.send(400, "text/plain", "Check trigger, field lengths and private IPv4 address.");
    if (!r.broker[0]) {
      memset(r.user, 0, sizeof(r.user));
      memset(r.password, 0, sizeof(r.password));
    }
  }
  if (!writable || storage.putBytes(slot.c_str(), &r, sizeof(r)) != sizeof(r))
    return web.send(500, "text/plain", "Could not save rule");
  rules[i] = r;
  web.send(200, "application/json", "{\"saved\":true}");
}

void trigger(const char *key, uint32_t time, uint32_t active) {
  for (auto &rule : rules) {
    if (strcmp(rule.trigger, key)) continue;
    Job job{active, time, rule};
    if (!xQueueSend(queue, &job, 0)) ++missed;
  }
}

// Never block the USB reader or live stream on a slow automation endpoint.
void worker(void *) {
  Job job;
  for (;;) {
    if (!xQueueReceive(queue, &job, portMAX_DELAY)) continue;
    auto current = [&] {
      return session == job.session && millis() - job.time < 3000 && WiFi.status() == WL_CONNECTED;
    };
    if (!current()) { ++missed; continue; }
    auto &r = job.rule;
    WiFiClient client;
    const char *status = "Webhook failed";
    if (r.broker[0]) {
      IPAddress ip;
      ip.fromString(r.broker);
      PubSubClient mqtt(ip, 1883, client);
      mqtt.setSocketTimeout(2);
      String id = "hid-" + WiFi.macAddress();
      bool ok = mqtt.setBufferSize(512) &&
                mqtt.connect(id.c_str(), r.user[0] ? r.user : nullptr, r.user[0] ? r.password : nullptr) &&
                current() && mqtt.publish(r.target, r.payload);
      mqtt.disconnect();
      status = ok ? "MQTT published" : "MQTT failed";
    } else {
      HTTPClient http;
      http.setConnectTimeout(1200);
      http.setTimeout(1500);
      if (http.begin(client, r.target) && current()) {
        http.addHeader("Content-Type", "text/plain");
        int code = http.POST(String(r.payload));
        if (code >= 200 && code < 300) status = "Webhook delivered";
        http.end();
      }
    }
    if (session == job.session) result = status;
  }
}
void begin() {
  writable = storage.begin("og-hid", false);
  for (int i = 0; writable && i < count; ++i) {
    String slot(i + 1);
    Rule r{};
    if (storage.getBytesLength(slot.c_str()) == sizeof(r) &&
        storage.getBytes(slot.c_str(), &r, sizeof(r)) == sizeof(r) &&
        !r.trigger[15] && !r.target[160] && !r.payload[160] && !r.broker[15] &&
        !r.user[48] && !r.password[64] && valid(r)) rules[i] = r;
  }
  queue = xQueueCreate(8, sizeof(Job));
  ESP_ERROR_CHECK(queue && xTaskCreate(worker, "hid-actions", 8192, nullptr, 1, nullptr) == pdPASS
                  ? ESP_OK : ESP_ERR_NO_MEM);
}
}
