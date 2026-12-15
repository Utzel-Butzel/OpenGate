#include "jura/jura_controller.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <GateImprov.h>
#include <cJSON.h>
#include "Page.h"

namespace {
WebServer web(80);
class Monitor final : public esphome::jura_native::JuraController {
  bool connected = false;
  std::map<std::string, std::string> details;
  std::map<std::string, float> readings;

  void text(const std::string &key, const std::string &value) override {
    if (key == "profile" || key == "status" || key == "current_product" || key == "status_detail")
      details[key] = value;
  }
  void number(const std::string &key, float value) override {
    if (key == "total_products" || key.find("product_") == 0 || key.find("maintenance_count_") == 0) {
      if (std::isfinite(value))
        readings[key] = value;
      else
        readings.erase(key);
    }
  }
  void binary(const std::string &key, int value) override {
    if (key == "connected") {
      connected = value == 1;
      if (!connected) readings.clear();
    }
  }
  void profile_changed(bool) override { readings.clear(); }
  void recipe_changed() override {}
  uint32_t write_transport(const uint8_t *bytes, size_t count) override {
    Serial1.write(bytes, count);
    return millis();
  }

 public:
  void status() {
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "connected", connected);
    for (const auto &item : details) {
      if (item.first == "current_product" && !connected) continue;
      cJSON_AddStringToObject(root, item.first.c_str(), item.second.c_str());
    }
    auto add = [&](cJSON *group, const std::string &name, const std::string &key) {
      auto value = readings.find(key);
      if (connected && value != readings.end()) cJSON_AddNumberToObject(group, name.c_str(), value->second);
    };
    add(root, "total_products", "total_products");
    auto *drinks = cJSON_AddObjectToObject(root, "drinks");
    for (const auto &p : profile().products) add(drinks, p.name, "product_" + std::to_string(p.code));
    auto *maintenance = cJSON_AddObjectToObject(root, "maintenance");
    unsigned i = 0;
    for (const auto &name : profile().maintenance_counts)
      add(maintenance, name, "maintenance_count_" + std::to_string(i++));
    char *data = cJSON_PrintUnformatted(root);
    web.sendHeader("Cache-Control", "no-store");
    web.send(data ? 200 : 503, "application/json", data ? data : "{}");
    cJSON_free(data);
    cJSON_Delete(root);
  }
} machine;
}  // namespace

void setup() {
  Serial.begin(115200);
  Serial1.setRxBufferSize(2048);
  Serial1.begin(9600, SERIAL_8N1, 5, 4);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  machine.configure(false, false, false, 3000, "");
  machine.set_read_saved_recipes(false);
  machine.begin(millis());
  web.on("/", HTTP_GET, [] { web.send_P(200, "text/html; charset=utf-8", page); });
  web.on("/status", HTTP_GET, [] { machine.status(); });
  web.begin();
}

void loop() {
  static uint32_t lastRefresh = 0;
  while (Serial1.available()) machine.input(Serial1.read(), millis());
  machine.advance(millis());
  if (millis() - lastRefresh >= 60000) {
    machine.refresh();
    lastRefresh = millis();
  }
  GateImprov::poll();
  web.handleClient();
  delay(1);
}
