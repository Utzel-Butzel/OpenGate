#include <cassert>
#include <cmath>
#include <cstdio>
#include "../../gates/govee-h5075/src/Govee.h"
#include "../../gates/quicklynks-bm2/src/BM2.h"
#include "../../gates/ruuvitag/src/Ruuvi.h"
#include "../../gates/tilt-hydrometer/src/Tilt.h"

using namespace BleSensor;

Packet packet(const char *hex) {
  Packet p{};
  for (; *hex; hex += 2) {
    unsigned byte;
    assert(p.length < sizeof(p.bytes) && hex[1] && sscanf(hex, "%2x", &byte) == 1);
    p.bytes[p.length++] = byte;
  }
  return p;
}

void check(const Reading &r, const char *key, float expected) {
  for (int i = 0; i < r.count; i++) {
    if (strcmp(r.fields[i].key, key)) continue;
    assert(std::fabs(r.fields[i].value - expected) < 0.00005f);
    return;
  }
  assert(false && "Missing field");
}

int main() {
  // Official RAWv2 example with a flags AD structure before the manufacturer data.
  Packet tag = packet("0201061bff99040512FC5394C37C0004FFFC040CAC364200CDCBB8334C884F");
  Reading r{};
  assert(decodePacket(tag, Ruuvi::decode, r) && r.count == 10);
  check(r, "temperature_C", 24.3);
  check(r, "humidity_percent", 53.49);
  check(r, "pressure_Pa", 100044);
  check(r, "y_mg", -4);
  check(r, "battery_mV", 2977);
  check(r, "tx_dBm", 4);
  check(r, "sequence", 205);
  r = {};
  assert(!decodePacket(packet("1bff9904058000FFFFFFFF800080008000FFFFFFFFFFFFFFFFFFFFFF"), Ruuvi::decode, r));
  for (int n = 0; n < tag.length; n++) {
    Packet shortPacket = tag;
    shortPacket.length = n;
    assert(!decodePacket(shortPacket, Ruuvi::decode, r));
  }

  // Name follows two manufacturer records, as in an active scan.
  Packet govee = packet("03ff4c0009ff88ec00034db264000d09475648353037355f44424638");
  assert(decodePacket(govee, Govee::decode, r));
  check(r, "temperature_C", 21.6);
  check(r, "humidity_percent", 49.8);
  check(r, "battery_percent", 100);
  r = {};
  govee.bytes[9] = 0x80;
  govee.bytes[10] = 0xd0;
  govee.bytes[11] = 0x98;
  assert(decodePacket(govee, Govee::decode, r));
  check(r, "temperature_C", -5.3);
  check(r, "humidity_percent", 40);
  r = {};
  govee.bytes[12] |= 0x80;
  assert(decodePacket(govee, Govee::decode, r) && r.count == 2);
  check(r, "sensor_error", 1);
  r = {};
  govee.bytes[22] = '2';
  assert(!decodePacket(govee, Govee::decode, r));
  govee.length = 14;
  assert(!decodePacket(govee, Govee::decode, r));

  Packet tilt = packet("1aff4c000215a495bb10c5b14b44b5121370f02d74de004403e8c5");
  assert(decodePacket(tilt, Tilt::decode, r) && !strcmp(r.color, "Red"));
  check(r, "specific_gravity", 1);
  check(r, "temperature_C", 20);
  r = {};
  tilt.bytes[9] = 0x80;
  tilt.bytes[22] = 2;
  tilt.bytes[23] = 0xa8;
  tilt.bytes[24] = 0x27;
  tilt.bytes[25] = 0x11;
  assert(decodePacket(tilt, Tilt::decode, r) && !strcmp(r.color, "Pink"));
  check(r, "specific_gravity", 1.0001);
  check(r, "temperature_F", 68);
  r = {};
  tilt.bytes[9] = 0x81;
  assert(!decodePacket(tilt, Tilt::decode, r));
  tilt.bytes[9] = 0x10;
  tilt.bytes[22] = 3;
  tilt.bytes[23] = 0xe7;
  assert(!decodePacket(tilt, Tilt::decode, r));

  // Synthetic AES-CBC vector generated independently with OpenSSL, 12.67 V and 87%.
  Packet meter = packet("11ff20927b54403cb7150e5a26a75d6154fc");
  meter.received = UINT32_MAX - 2000;
  assert(meter.mac.parse("aa:BB:cc:dd:ee:ff"));
  Receiver receiver{};
  Profile bm2{"BM2", "test", BM2::decode, false, true};
  auto &slot = receiver.sensors[7];
  receiver.receive(bm2, meter);
  for (auto &s : receiver.sensors) assert(!s.fresh);
  assert(!receiver.target.parse("AA:BB:CC:DD:EE:GG"));
  assert(!receiver.target.parse("AA:BB:CC:DD:EE"));
  assert(receiver.target.parse("AA:BB:CC:DD:EE:00"));
  receiver.filtered = true;
  receiver.receive(bm2, meter);
  for (auto &s : receiver.sensors) assert(!s.fresh);
  assert(receiver.target.parse("AA:BB:CC:DD:EE:FF"));
  receiver.receive(bm2, meter);
  assert(slot.fresh);
  check(slot.reading, "voltage_V", 12.67);
  check(slot.reading, "charge_percent", 87);
  receiver.expire(meter.received + 59999);
  assert(slot.fresh);
  receiver.expire(meter.received + 60000);
  assert(!slot.fresh);

  Profile ruuvi{"RuuviTag", "test", Ruuvi::decode, false, false};
  receiver = {};
  for (int i = 0; i < 9; i++) {
    tag.mac.bytes[0] = i;
    receiver.receive(ruuvi, tag);
  }
  for (auto &s : receiver.sensors) assert(s.fresh && s.mac.bytes[0] < 8);
  tag.mac.bytes[0] = 1;
  tag.received = 5000;
  receiver.receive(ruuvi, tag);
  receiver.expire(60000);
  for (auto &s : receiver.sensors) assert(s.fresh == (s.mac == tag.mac));
  puts("BLE decoder, address filter, capacity and expiry tests passed.");
}
