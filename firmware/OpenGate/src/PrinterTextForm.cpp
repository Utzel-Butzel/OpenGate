#include "PrinterTextForm.h"
#include "OpenGateBase.h"
#include "PrinterNetwork.h"
#include "RawUsbPrinter.h"
#include <WebServer.h>

namespace PrinterTextForm {
namespace {
constexpr char receiptForm[] =
  "<form method='post' action='/print'><label>Receipt text (ASCII, up to 480 characters)<br>"
  "<textarea name='text' rows='6' cols='36' maxlength='480' required></textarea></label>"
  "<p><button>Print and cut receipt</button></p></form>";
constexpr char zebraForm[] =
  "<form method='post' action='/print'><label>Text for one 4 &times; 6 inch label "
  "<input name='text' maxlength='28' required></label><button>Print label</button></form>";
constexpr char tscForm[] =
  "<form method='post' action='/print'><label>Text for one 50 &times; 25 mm label (3 mm gap) "
  "<input name='text' maxlength='28' required></label><button>Print label</button></form>";

void printText(WebServer &http, Format format, bool api) {
  auto error = [&](int code, const char *message) {
    if (api) http.send(code, "application/json", String("{\"error\":\"") + message + "\"}");
    else http.send(code, "text/plain", message);
  };
  if (api && http.header("X-OpenGate") != "1") {
    error(403, "Expected X-OpenGate: 1");
    return;
  }
  String text = http.arg("text");
  bool receipt = format == Format::Receipt;
  if (receipt) {
    text.replace("\r\n", "\n");
    text.replace("\r", "\n");
  }
  if (text.isEmpty() || text.length() > (receipt ? 480 : 28)) {
    error(400, receipt ? "Expected 1 to 480 characters." : "Expected 1 to 28 characters.");
    return;
  }
  for (size_t i = 0; i < text.length(); ++i) {
    uint8_t c = text[i];
    if (receipt && c == '\n') continue;
    if (c < 32 || c > 126 || (format == Format::ZebraLabel && (c == '^' || c == '~')) ||
        (format == Format::TscLabel && (c == '"' || c == '\\'))) {
      error(400, "Use printable ASCII text without printer command characters.");
      return;
    }
  }

  String job;
  if (!job.reserve(text.length() + 100)) {
    error(503, "Insufficient memory for this job.");
    return;
  }
  if (receipt) {
    job = "\x1b@";
    job += text;
    job += "\n\x1dVA";  // GS V 65 0 feeds to the cutter and cuts.
    job.concat(char(0));
  } else if (format == Format::ZebraLabel) {
    job = "^XA^PW812^LL1218^FO40,50^A0N,36,24^FD";
    job += text;
    job += "^FS^XZ";
  } else {
    job = "SIZE 50 mm,25 mm\r\nGAP 3 mm,0 mm\r\nDIRECTION 1\r\nCLS\r\nTEXT 24,32,\"2\",0,1,1,\"";
    job += text;
    job += "\"\r\nPRINT 1,1\r\n";
  }

  using RawUsbPrinter::SubmitResult;
  switch (RawUsbPrinter::submitJob(reinterpret_cast<const uint8_t *>(job.c_str()), job.length())) {
    case SubmitResult::Accepted:
      if (api) http.send(202, "application/json", "{\"accepted\":true}");
      else {
        http.sendHeader("Location", "/submitted");
        http.send(303);
      }
      break;
    case SubmitResult::Busy:
      error(409, "A print job is active. Wait for it to finish.");
      break;
    case SubmitResult::TooLarge:
      error(413, "Print job too large.");
      break;
    default:
      error(503, api ? "Printer unavailable." : RawUsbPrinter::status());
  }
}
}

void begin(Format format, const char *gateName, const char *ssid) {
  const char *form = format == Format::Receipt ? receiptForm :
                     format == Format::ZebraLabel ? zebraForm : tscForm;
  PrinterNetwork::begin(gateName, ssid, "opengate-local", form);
  WebServer &http = OpenGateBase::server();
  const char *headers[] = {"X-OpenGate"};
  http.collectHeaders(headers, 1);
  http.on("/print", HTTP_POST, [format] { printText(OpenGateBase::server(), format, false); });
  http.on("/api/print", HTTP_POST, [format] { printText(OpenGateBase::server(), format, true); });
  http.on("/submitted", HTTP_GET, [] {
    OpenGateBase::server().send(200, "text/html",
      "<p>Job submitted to USB. Check the paper output.</p><a href='/'>Back to printer</a>");
  });
}
}
