#include <WebServer.h>
#include <OpenGateBase.h>
#include <PrinterNetwork.h>
#include <PrinterTextForm.h>
#include <RawUsbPrinter.h>

constexpr int HIGH = 1, LOW = 0, INPUT_PULLUP = 2;
int pin = HIGH;
unsigned now = 0;
unsigned millis() { return now; }
int digitalRead(int) { return pin; }
void pinMode(int, int) {}
void delay(int ms) { now += ms; }
struct { void begin(int) {} } Serial;
struct { void softAP(const char *, const char *) {} } WiFi;
namespace GateImprov { void begin() {} void poll() {} }
#include "main.cpp"

WebServer printer;
WebServer &OpenGateBase::server() { return printer; }
void PrinterNetwork::begin(const char *, const char *, const char *, const char *) {}
using RawUsbPrinter::SubmitResult;
SubmitResult result;
int submissions;
std::string job;
SubmitResult RawUsbPrinter::submitJob(const uint8_t *bytes, size_t n) {
  ++submissions;
  job.assign(reinterpret_cast<const char *>(bytes), n);
  return result;
}
const char *RawUsbPrinter::status() { return "Offline"; }

void counterTest() {
  setup();
  assert(!web.routes.count({HTTP_POST, "/count"}));
  auto read = web.routes.at({HTTP_GET, "/count"});
  read();
  assert(web.body == R"({"count":0})");
  for (int i = 0; i < 5; ++i) {
    pin = LOW;
    loop(); delay(35); loop(); delay(120); loop();
    pin = HIGH;
    loop(); delay(35); loop();
  }
  read();
  read();
  assert(web.code == 200 && web.type == "application/json");
  assert(web.headers.at("Cache-Control") == "no-store");
  assert(web.body == R"({"count":5})" && count == 5);
}

using PrinterTextForm::Format;
void printerTest(Format format, const char *invalid) {
  PrinterTextForm::begin(format, "printer", "test");
  assert(!printer.routes.count({HTTP_GET, "/api/print"}));
  auto check = [](int code) {
    printer.code = 0;
    printer.routes.at({HTTP_POST, "/api/print"})();
    assert(printer.type == "application/json" && printer.code == code);
    if (code != 202) assert(printer.body.find("\"error\"") != String::npos);
  };
  submissions = 0;
  printer.auth = "";
  printer.form = "test";
  check(403);
  printer.auth = "1";
  printer.form = "";
  check(400);
  printer.form = String(format == Format::Receipt ? 481 : 29, 'x');
  check(400);
  printer.form = invalid;
  check(400);
  assert(submissions == 0);

  printer.form = "hello";
  result = SubmitResult::Accepted;
  check(202);
  assert(submissions == 1 && job.find("hello") != std::string::npos);
  assert(printer.body == R"({"accepted":true})");
  result = SubmitResult::Busy;
  check(409);
  result = SubmitResult::Unavailable;
  check(503);
  result = SubmitResult::TooLarge;
  check(413);

  // The original browser form still redirects after a successful submission.
  result = SubmitResult::Accepted;
  printer.auth = "";
  printer.routes.at({HTTP_POST, "/print"})();
  assert(printer.code == 303 && printer.headers.at("Location") == "/submitted");
}

int main() {
  counterTest();
  printerTest(Format::Receipt, "\x1b");
  printerTest(Format::ZebraLabel, "^");
  printerTest(Format::TscLabel, "\"");
}
