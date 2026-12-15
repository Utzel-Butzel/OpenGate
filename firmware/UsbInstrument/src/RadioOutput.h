#pragma once
#include "UsbGate.h"
#include <BLEDevice.h>
#include <BLE2902.h>
#include <BLESecurity.h>
#include <atomic>
namespace RadioOutput {
inline BLEServer *server;
inline BLECharacteristic *output;
inline std::atomic<bool> restart{false};
class Events : public BLEServerCallbacks {
  void onDisconnect(BLEServer *) override {
    GateImprov::bleDisconnected();
    restart = true;
  }
};
inline void init(const char *name) {
  BLEDevice::init(name);
  static BLESecurity security;
  security.setAuthenticationMode(ESP_LE_AUTH_BOND);
  security.setCapability(ESP_IO_CAP_NONE);
  server = BLEDevice::createServer();
  static Events events;
  server->setCallbacks(&events);
  GateImprov::attachBle(server);
}
inline void advertise(BLEUUID uuid, uint16_t appearance) {
  auto *adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(uuid);
  adv->setAppearance(appearance);
  adv->setScanResponse(true);
  adv->start();
}
inline void transmit(uint8_t *p, size_t n) {
  output->setValue(p, n);
  if (server->getConnectedCount())
    output->notify();
}
inline void pump() {
  UsbGate::update();
  if (restart.exchange(false))
    BLEDevice::startAdvertising();
}
} // namespace RadioOutput
