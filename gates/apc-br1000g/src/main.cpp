// HID driver and device quirks from Driftah9/esp32-s3-nut-node (see README.md).
#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFiManager.h>
#include <GateImprov.h>
#include "hid/ups_state.h"
#include "hid/ups_usb_hid.h"

namespace {
WiFiManager wifi;
WiFiServer server(3493);
struct Session {
    WiFiClient socket;
    char line[160];
    size_t used = 0;
    uint32_t lastByte = 0;
};
Session clients[4];

void reply(WiFiClient &out, const char *line) {
    if (!strcmp(line, "VER")) { out.print("OpenGate NUT 0.1.0\n"); return; }
    if (!strcmp(line, "NETVER") || !strcmp(line, "PROTVER")) { out.print("1.2\n"); return; }
    if (!strcmp(line, "LIST UPS")) {
        out.print("BEGIN LIST UPS\nUPS ups \"APC Back-UPS BR1000G\"\nEND LIST UPS\n");
        return;
    }
    if (!strcmp(line, "LOGOUT")) { out.print("OK Goodbye\n"); out.stop(); return; }
    if (!strcmp(line, "STARTTLS")) { out.print("ERR FEATURE-NOT-CONFIGURED\n"); return; }
    const bool list = !strcmp(line, "LIST VAR ups");
    const char prefix[] = "GET VAR ups ";
    if (!list && strncmp(line, prefix, sizeof(prefix) - 1)) {
        out.print("ERR UNKNOWN-COMMAND\n");
        return;
    }
    ups_state_t state{};
    ups_state_snapshot(&state);
    if (!state.valid) { out.print("ERR DATA-STALE\n"); return; }

    bool found = false;
    auto variable = [&](const char *name, const String &value) {
        if (list || !strcmp(name, line + sizeof(prefix) - 1)) {
            out.printf("VAR ups %s \"%s\"\n", name, value.c_str());
            found = true;
        }
    };
    if (list) out.print("BEGIN LIST VAR ups\n");
    variable("device.type", "ups");
    variable("ups.mfr", "APC");
    variable("ups.model", "Back-UPS Pro (USB 051d:0002)");
    if (state.ups_status[0] && strcmp(state.ups_status, "WAIT"))
        variable("ups.status", state.ups_status);
    if (state.battery_charge_valid) variable("battery.charge", String(state.battery_charge));
    if (state.battery_runtime_valid) variable("battery.runtime", String(state.battery_runtime_s));
    if (list) out.print("END LIST VAR ups\n");
    else if (!found) out.print("ERR VAR-NOT-SUPPORTED\n");
}

void serviceClients() {
    WiFiClient incoming = server.available();
    for (auto &client : clients) {
        if (!client.socket.connected()) {
            if (!incoming) continue;
            client.socket = incoming;
            incoming = WiFiClient();
            client.used = 0;
            client.lastByte = millis();
        }
        for (int n = 0; n < 128 && client.socket.available(); ++n) {
            int c = client.socket.read();
            client.lastByte = millis();
            if (c == '\n') {
                client.line[client.used] = '\0';
                reply(client.socket, client.line);
                client.used = 0;
            } else if (c != '\r') {
                if (c < 32 || c > 126 || client.used == sizeof(client.line) - 1) {
                    client.socket.stop();
                    break;
                }
                client.line[client.used++] = c;
            }
        }
        if (millis() - client.lastByte > 120000) client.socket.stop();
    }
    if (incoming) incoming.stop();
}
}

void setup() {
    Serial.begin(115200);
    ups_state_init(nullptr);
    ups_usb_hid_start();
    wifi.setWebServerCallback([] {
        wifi.server->on("/api/status", HTTP_GET, [] {
            ups_state_t state{};
            ups_state_snapshot(&state);
            String json = String("{\"valid\":") + (state.valid ? "true" : "false") +
                ",\"battery_pct\":" + (state.valid && state.battery_charge_valid ? String(state.battery_charge) : String("null")) +
                ",\"runtime_s\":" + (state.valid && state.battery_runtime_valid ? String(state.battery_runtime_s) : String("null")) + "}";
            wifi.server->sendHeader("Cache-Control", "no-store");
            wifi.server->send(200, "application/json", json);
        });
    });
    wifi.setConfigPortalBlocking(false);
    wifi.setConnectTimeout(8);
    wifi.autoConnect("OpenGate-UPS", "opengate-local");
    GateImprov::begin(GateImprov::saveStation, false, true);
    server.begin();
}
void loop() {
    GateImprov::poll();
    if (!GateImprov::busy()) wifi.process();
    static bool advertised = false;
    if (!advertised && WiFi.status() == WL_CONNECTED) {
        advertised = MDNS.begin("opengate-ups");
        if (advertised) MDNS.addService("nut", "tcp", 3493);
    }
    serviceClients();
    delay(1);
}
