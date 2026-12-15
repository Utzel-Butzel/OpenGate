// Single-meter OpenGate profile. Parser and protocol references in README.md.
#include <Arduino.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <WiFiManager.h>
#include <GateImprov.h>
#include "Readings.h"

namespace {
WiFiManager wifi;
WiFiManagerParameter hostField("broker", "MQTT broker hostname or IPv4 address", "", 100);
WiFiManagerParameter userField("user", "MQTT username (optional)", "", 64);
WiFiManagerParameter passwordField("mqpass", "MQTT password (re-enter when saving)", "", 96, "type='password'");
struct Broker {
    char host[101];
    char user[65];
    char password[97];
};
Broker broker{};
Preferences settings;
WiFiClient socket;
PubSubClient mqtt(socket);
MeterReader meter;
String clientId, topic;
uint32_t lastAttempt;
bool bootWasPressed = false;

void saveBroker() {
    // Leaving broker settings blank preserves them when changing only Wi-Fi.
    if (!hostField.getValue()[0]) return;
    Broker candidate{};
    strlcpy(candidate.host, hostField.getValue(), sizeof(candidate.host));
    strlcpy(candidate.user, userField.getValue(), sizeof(candidate.user));
    strlcpy(candidate.password, passwordField.getValue(), sizeof(candidate.password));
    if (settings.putBytes("broker", &candidate, sizeof(candidate)) == sizeof(candidate)) {
        mqtt.disconnect();
        broker = candidate;
        mqtt.setServer(broker.host, 1883);
        hostField.setValue("", 100);
        userField.setValue("", 64);
        passwordField.setValue("", 96);
    }
}
void publish(const Readings &reading) {
    if (!mqtt.connected()) return;
    auto number = [](double n) { return std::isfinite(n) ? String(n, 4) : String("null"); };
    String json = "{\"import_kwh\":" + number(reading.importedKwh) +
        ",\"export_kwh\":" + number(reading.exportedKwh) +
        ",\"active_w\":" + number(reading.activeWatts) + "}";
    mqtt.publish(topic.c_str(), json.c_str(), false);
}
}
void setup() {
    Serial.begin(115200);
    Serial1.setRxBufferSize(8192);
    Serial1.begin(9600, SERIAL_8N1, 4, -1);
    pinMode(0, INPUT_PULLUP);
    settings.begin("og-sml", false);
    if (settings.getBytesLength("broker") == sizeof(broker))
        settings.getBytes("broker", &broker, sizeof(broker));

    wifi.addParameter(&hostField);
    wifi.addParameter(&userField);
    wifi.addParameter(&passwordField);
    wifi.setSaveParamsCallback(saveBroker);
    wifi.setWebServerCallback([] {
        wifi.server->on("/api/status", HTTP_GET, [] {
            String json = String("{\"wifi_connected\":") + (WiFi.status() == WL_CONNECTED ? "true" : "false") +
                ",\"broker_configured\":" + (broker.host[0] ? "true" : "false") +
                ",\"mqtt_connected\":" + (mqtt.connected() ? "true" : "false") + "}";
            wifi.server->sendHeader("Cache-Control", "no-store");
            wifi.server->send(200, "application/json", json);
        });
    });
    wifi.setConfigPortalBlocking(false);
    wifi.setConnectTimeout(5);
    wifi.autoConnect("OpenGate-SML", "opengate-local");
    GateImprov::begin(GateImprov::saveStation, false, true);
    clientId = "opengate-sml-" + WiFi.macAddress();
    clientId.replace(":", "");
    topic = clientId + "/readings";
    Serial.println(topic);
    mqtt.setServer(broker.host, 1883);
    mqtt.setSocketTimeout(1);

}
void loop() {
    GateImprov::poll();
    if (!GateImprov::busy()) wifi.process();
    bool pressed = digitalRead(0) == LOW;
    if (pressed && !bootWasPressed && !wifi.getConfigPortalActive())
        wifi.startConfigPortal("OpenGate-SML", "opengate-local");
    bootWasPressed = pressed;
    if (WiFi.status() == WL_CONNECTED && broker.host[0] && !mqtt.connected() &&
        millis() - lastAttempt >= 5000) {
        lastAttempt = millis();
        mqtt.connect(clientId.c_str(), broker.user[0] ? broker.user : nullptr, broker.password);
    }
    mqtt.loop();
    Readings reading;
    while (Serial1.available()) {
        if (meter.feed(Serial1.read(), reading)) publish(reading);
    }
    delay(1);
}
