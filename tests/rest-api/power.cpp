#include <WebServer.h>
#define PROGMEM
#define IRAM_ATTR
constexpr int LOW = 0, HIGH = 1, INPUT_PULLUP = 2, OUTPUT = 3, FALLING = 4;
constexpr int WIFI_STA = 1, WL_CONNECTED = 3;
int level = -1, oc = HIGH;
void (*fallingEdge)();
void pinMode(int pin, int mode) {
  assert((pin == 4 && mode == OUTPUT) || (pin == 5 && mode == INPUT_PULLUP));
}
void attachInterrupt(int pin, void (*handler)(), int mode) {
  assert(pin == 5 && mode == FALLING);
  fallingEdge = handler;
}
void digitalWrite(int pin, int value) { assert(pin == 4); level = value; }
int digitalRead(int pin) { assert(pin == 5); return oc; }
void delay(int) {}
struct { void begin(int) { assert(level == LOW); } } Serial;
struct {
  int connection = WL_CONNECTED;
  void persistent(bool) {}
  void mode(int) {}
  int status() { return connection; }
} WiFi;
namespace GateImprov { void begin(void *, bool, bool, bool) {} void poll() {} }
#include "main.cpp"

int main() {
  setup();
  assert(level == LOW);
  assert(!web.routes.count({HTTP_GET, "/api/power/on"}));
  assert(!web.routes.count({HTTP_GET, "/api/power/off"}));
  auto read = web.routes.at({HTTP_GET, "/status"});
  auto on = web.routes.at({HTTP_POST, "/api/power/on"});
  auto off = web.routes.at({HTTP_POST, "/api/power/off"});
  read();
  assert(web.body == R"({"enabled":false,"fault":false})");
  assert(web.headers.at("Cache-Control") == "no-store");
  on();
  assert(web.code == 403 && level == LOW);
  web.auth = "1";
  on(); on(); read();
  assert(level == HIGH && web.code == 200);
  assert(web.body == R"({"enabled":true,"fault":false})");
  web.auth = "0";
  off();
  assert(web.code == 403 && level == HIGH);
  web.auth = "1";
  off(); off();
  assert(web.code == 200 && level == LOW);

  on();
  fallingEdge(); // Short fault pulse ends before polling.
  loop();
  assert(level == LOW);
  on();
  assert(web.code == 409 && web.body == R"({"enabled":false,"fault":true})");
  oc = LOW;
  off(); on();
  assert(web.code == 409 && level == LOW);
  oc = HIGH;
  on();
  assert(web.code == 409 && level == LOW);
  off(); on();
  assert(web.code == 200 && level == HIGH);

  WiFi.connection = 0;
  loop();
  assert(level == LOW);
  on();
  assert(web.code == 409 && level == LOW);
  WiFi.connection = WL_CONNECTED;
  loop(); read();
  assert(level == LOW && web.body == R"({"enabled":false,"fault":false})");
}
