#pragma once
#include <DeviceOptions.h>
#include "UsbInstrument.h"

namespace UsbGate {
using namespace Bridge;
using Instrument::Kind;
inline bool online;
inline uint8_t step;
inline uint32_t next;
inline uint16_t vendor, product;
inline void (*resetProfile)();
inline void (*disconnectProfile)();
inline void (*service)();
inline bool accept(uint16_t vid, uint16_t pid) {
  return vendor == vid && product == pid;
}
inline void connected() {
  online = true;
  step = 0;
  next = millis();
  values = "{}";
  sequence = 0;
  state = "connected";
  if (resetProfile)
    resetProfile();
}
inline void offline(const char *reason) {
  online = false;
  state = reason;
  values = "{}";
  sequence = 0;
  if (disconnectProfile)
    disconnectProfile();
}
inline void tick() {
  if (!Instrument::writing() && service)
    service();
  if (online && !Instrument::reading())
    Instrument::read();
}
inline void hid(const uint8_t *bytes, size_t count, uint8_t id = 0) {
  const auto &port = Instrument::activePort();
  if (port.output)
    Instrument::write(bytes, count);
  else
    Instrument::control(0x21, 9, 0x200 | id, port.number, bytes, count);
}
inline bool ready() {
  if (!allowed())
    return false;
  if (online)
    return true;
  reply(409, "Connect the USB device first");
  return false;
}
inline void start(uint16_t vid, uint16_t pid, Kind kind, void (*input)(const uint8_t *, size_t),
                  void (*work)() = nullptr, void (*reset)() = nullptr, void (*lost)() = nullptr,
                  void (*controlData)(const uint8_t *, size_t) = nullptr, uint8_t iface = 255,
                  uint16_t maxOut = 64) {
  vendor = vid;
  product = pid;
  service = work;
  resetProfile = reset;
  disconnectProfile = lost;
  Instrument::begin({iface, kind == Kind::Serial || kind == Kind::Cdc || kind == Kind::Ptp, accept, connected,
                     input, tick, offline, maxOut, kind, controlData, uint16_t(controlData ? 2048 : 64)});
}
inline void update() {
  Instrument::poll();
  Bridge::poll();
}
} // namespace UsbGate
