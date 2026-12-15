#include "../../gates/elgato-stream-deck-mk2/src/Deck.h"
#include "../../gates/usb-file-server/src/Path.h"
#include "../../gates/victron-smartshunt/src/Shunt.h"
#include "../../gates/jura-e8/src/jura/jura_profiles.h"
#include "../../gates/jura-e8/src/jura/jura_cipher.h"
#include <cassert>
#include <cstdio>

int main() {
  uint16_t held = 0;
  uint8_t report[19] = {1, 0, 15, 0, 1};
  report[18] = 1;
  for (size_t n = 0; n < sizeof(report); ++n) assert(!Deck::presses(report, n, held));
  assert(Deck::presses(report, 19, held) == 0x4001);
  assert(!Deck::presses(report, 19, held));
  report[4] = 0;
  assert(!Deck::presses(report, 19, held));
  report[4] = 1;
  assert(Deck::presses(report, 19, held) == 1);
  report[1] = 2;
  assert(!Deck::presses(report, 19, held) && held == 0x4001);
  uint8_t image[1017] = {}, page[1024] = {};
  image[1016] = 123;
  assert(Deck::report(page, 14, 0, image, sizeof(image)) == 1016);
  assert(page[0] == 2 && page[1] == 7 && page[2] == 14 && !page[3] && page[4] == 248 && page[5] == 3);
  assert(Deck::report(page, 14, 1, image + 1016, 1) == 1);
  assert(page[3] == 1 && page[4] == 1 && page[5] == 0 && page[6] == 1 && page[8] == 123 && !page[9]);

  for (const char *ok : {"/", "/notes 1.txt", "/Photos/1.jpg", "/A&B"}) assert(Files::valid(ok, strlen(ok)));
  for (const char *bad : {"", "relative", "/../file", "/./file", "/a//b", "/a/.. ", "/a\\b", "/C:", "/\n"})
    assert(!Files::valid(bad, strlen(bad)));
  assert(!Files::valid("/x\0y", 4));
  assert(!Files::valid("/", 241));

  // SmartShunt 500 A public test vector from keshavdv/victron-ble.
  Shunt::Packet pkt{};
  uint8_t ad[25], plain[15];
  assert(Shunt::hex("e102100289a302b040af925d09a4d89aa0128bdef48c6298a9", ad, 25));
  for (size_t n = 0; n < 25; ++n) assert(!Shunt::unpack(ad, n, pkt));
  assert(Shunt::unpack(ad, 25, pkt) && pkt.payload[0] == 0xb0 && pkt.payload[1] == 0x40 &&
         pkt.payload[2] == 0xaf);
  ad[6] = 1;
  assert(!Shunt::unpack(ad, 25, pkt));
  assert(Shunt::hex("AA:bb:CC:dd:EE:ff", pkt.mac, 6, true));
  assert(!Shunt::hex("AA:bb:CC:dd:EE:f", pkt.mac, 6, true));
  assert(!Shunt::hex("AA:bb:CC:dd:EE:yy", pkt.mac, 6, true));
  assert(Shunt::hex("ffffe50400000000030000f40140df", plain, 15));
  Shunt::Reading r;
  assert(Shunt::decode(plain, r) && r.soc == 500 && r.consumed == 500 && r.current == 0 && r.voltage == 1253);
  plain[8] = 0x63;
  plain[9] = 0xf0;
  plain[10] = 0xff;
  assert(Shunt::decode(plain, r) && r.current == -1000);
  plain[14] = 0xff;
  assert(!Shunt::decode(plain, r));

  esphome::jura_native::Profiles profiles;
  assert(profiles.select("EF533M V02.09") && profiles.ef == "EF533");
  assert(!profiles.products.empty() && !profiles.maintenance_counts.empty());
  std::string decoded;
  using namespace jura_protocol::atproto;
  const auto wire = build_frame("@TF:\r\n", 0x2a);
  assert(decode_frame(wire, decoded) && decoded == "@TF:");
  assert(!decode_frame(wire.substr(0, wire.size() - 3), decoded));
  puts("Stream Deck reports, file paths, SmartShunt records and E8 protocol passed");
}
