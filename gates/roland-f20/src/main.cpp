// DevKitC-1 port of guitarbeat/esp32-midi-bridge. See README.md and LICENSE.
#include "config/NetworkConfig.h"
#include "network/RtpMidiSession.h"
#include "transports/ble/BleMidiPeripheral.h"
#include "transports/usb/UsbMidiHost.h"

namespace {
UsbMidiHost piano;
BleMidiPeripheral bluetooth;
RtpMidiSession network;

void sendToPiano(const uint8_t *message, size_t length) {
    if (piano.canSend()) piano.sendMidi(message, length);
}
}

void setup() {
    Serial.begin(115200);
    bluetooth.setReceiveCallback(sendToPiano);
    network.setReceiveCallback(sendToPiano);
    piano.setReceiveCallback([](const uint8_t *message, size_t length) {
        if (bluetooth.canSend()) bluetooth.sendMidi(message, length);
        network.sendRawMidi(message, length);
    });
    bluetooth.begin("OpenGate-F20");
    network.begin("OpenGate-F20");
    ESP_ERROR_CHECK(piano.begin() ? ESP_OK : ESP_FAIL);
}

void loop() {
    piano.task();
    bluetooth.task();
    network.task();
    delay(1);
}
