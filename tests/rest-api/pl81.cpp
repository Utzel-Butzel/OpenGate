#include <WebServer.h>
#include <UsbInstrument.h>
#include <cstdio>
#define PROGMEM
constexpr int WIFI_STA = 1;
struct { void begin(int) {} } Serial;
struct { void persistent(bool) {} void mode(int) {} } WiFi;
namespace GateImprov { void begin(void *, bool, bool, bool) {} void poll() {} }
uint32_t now;
uint32_t millis() { return now; }
void delay(int);
#include "main.cpp"

// Captured dial report and command from m-rk/neewer-usb-control.
constexpr Frame dial{0x3a, 2, 3, 1, 50, 9, 0, 0x7b};
constexpr Frame dim{0x3a, 2, 3, 1, 10, 9, 0, 0x53};
enum Reply { Echo, Different, Disconnect, Silent };
Reply reply = Echo;
int writes, controls;
Instrument::Driver driver;
Frame last{};
void delay(int ms) {
  now += ms;
  driver.tick();
}

namespace Instrument {
void begin(const Driver &d) { driver = d; }
bool reading() { return false; }
bool writing() { return false; }
void read() {}
void control(uint8_t type, uint8_t request, uint16_t value, uint16_t index, const uint8_t *, uint8_t) {
  assert(type == 0x40);
  if (controls == 1) assert(request == 0x9a && value == 0x1312 && index == 0xcc83);
  ++controls;
}
void write(const uint8_t *bytes, size_t count) {
  assert(count == last.size());
  ++writes;
  memcpy(last.data(), bytes, count);
  if (reply == Echo) driver.input(bytes, count);
  if (reply == Different) driver.input(dial.data(), dial.size());
  if (reply == Disconnect) driver.offline("Disconnected");
}
}

int main() {
  setup();
  assert(driver.serial && driver.iface == 0 && driver.accept(0x1a86, 0x7523));
  assert(!driver.accept(0x1a86, 0x5523) && !driver.accept(0x0403, 0x7523));
  auto get = web.routes.at({HTTP_GET, "/status"});
  auto post = [](int code) {
    web.code = 0;
    web.routes.at({HTTP_POST, "/api/light"})();
    assert(web.code == code && web.type == "application/json");
  };
  assert(!web.routes.count({HTTP_GET, "/api/light"}));
  web.fields = {{"brightness", "10"}, {"kelvin", "4950"}};
  web.auth = "1";
  post(503);
  driver.connected();
  for (int i = 0; i < 5; ++i) driver.tick();
  assert(controls == 4 && !writes);
  for (auto bad : {encode({101, 9}), encode({1, 19}), Frame{0x3a, 2, 3, 1, 10, 9, 0, 0x52}})
    driver.input(bad.data(), bad.size());
  driver.input(dial.data(), 3);
  post(503);
  driver.input(dial.data() + 3, 5);
  get();
  assert(web.body == R"({"state":"Ready","ready":true,"brightness":50,"kelvin":4950})");

  web.auth = "";
  post(403);
  web.auth = "1";
  for (const char *bad : {"", "-1", "101", "1.5", "10x", "99999999999"}) {
    web.fields["brightness"] = bad;
    post(400);
  }
  web.fields["brightness"] = "10";
  for (const char *bad : {"2899", "7001", "0", "4950K"}) {
    web.fields["kelvin"] = bad;
    post(400);
  }
  web.fields["kelvin"] = "4950";
  assert(!writes);
  post(200);
  assert(writes == 1 && last == dim);
  assert(web.body == R"({"state":"Ready","ready":true,"brightness":10,"kelvin":4950})");
  reply = Silent;
  post(504);  // Old values already match. Require a new report.
  reply = Different;
  post(504);
  assert(writes == 3 && panel.reported.brightness == 50);

  reply = Echo;
  web.fields = {{"brightness", "0"}, {"kelvin", "2900"}};
  post(200);
  assert(last[4] == 0 && last[5] == 0);
  web.fields = {{"brightness", "100"}, {"kelvin", "7000"}};
  post(200);
  assert(last[4] == 100 && last[5] == 18);
  web.fields = {{"brightness", "58"}, {"kelvin", "5000"}};
  post(200);
  assert(last[4] == 0x3a && last[5] == 9 && panel.reported.kelvin() == 4950);

  reply = Disconnect;
  post(503);
  get();
  assert(web.body == R"({"state":"Disconnected","ready":false,"brightness":null,"kelvin":null})");
  driver.connected();
  for (int i = 0; i < 10; ++i) driver.tick();
  post(503);
  assert(writes == 7);
}
