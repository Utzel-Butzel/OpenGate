#include "PrinterNetwork.h"
#include "HttpPrint.h"
#include "OpenGateBase.h"
#include "RawUsbPrinter.h"
#include <ESPmDNS.h>
#include <GateImprov.h>
#include <WebServer.h>
#include <WiFi.h>

namespace PrinterNetwork {
namespace {
char host[48], token[17];
String links;
bool supportsHttpPrint;
constexpr char setupLink[] = "<p><a href='/network'>Wi-Fi and printer address</a> &middot; "
                             "<a href='/printer-id'>USB printer identity</a></p>";

bool onSetupNetwork(WebServer &http) {
  return http.client().localIP() == WiFi.softAPIP() &&
         http.hostHeader() == WiFi.softAPIP().toString();
}

void printSettings(String &page, bool setup) {
  page += F("<h2>HTTP printing</h2>");
  if (!*HttpPrint::model()) {
    page += F("<p>Connect a USB printer to configure HTTP printing for its model.</p>");
    return;
  }
  const auto &settings = HttpPrint::settings();
  page += F("<p>USB model <code>");
  page += HttpPrint::model();
  page += F("</code> &middot; ");
  page += HttpPrint::listening() ? "Enabled" : (*settings.key ? "Listener unavailable" : "Off");
  page += F("</p>");
  if (*settings.key) {
    page += F("<p>POST <code>http://");
    page += host;
    page += F(".local:8080/api/print/raw</code></p>");
  }
  if (!setup) {
    page += F("<p>Join the setup Wi-Fi and open http://192.168.4.1/network to manage access.</p>");
    return;
  }
  page += F("<p>Use a trusted network. HTTP sends printer-ready bytes and the key without encryption. "
            "Devices with the same USB model ID share this setting.</p>");
  if (*settings.key) {
    page += F("<p>Send this key as <code>X-OpenGate-Key</code></p><code>");
    page += settings.key;
    page += F("</code>");
  }
  page += F("<form method='post'><input type='hidden' name='token' value='");
  page += token;
  page += F("'><input type='hidden' name='model' value='");
  page += HttpPrint::model();
  page += F("'><p><label>Allowed web app origin <input name='origin' maxlength='160' "
            "placeholder='https://app.example.org' value='");
  page += settings.origin;
  page += F("'></label><br>Use HTTPS or local development on localhost. Leave blank for scripts only.</p>"
            "<button name='printing' value='on'>");
  page += *settings.key ? "Save and replace key" : "Enable HTTP printing";
  page += F("</button>");
  if (*settings.key)
    page += F(" <button name='printing' value='off'>Disable and revoke key</button>");
  page += F("</form>");
}

void networkPage() {
  WebServer &http = OpenGateBase::server();
  String page = F("<!doctype html><meta name='viewport' content='width=device-width'><h1>Printer network</h1><p>");
  page += host;
  page += F(".local &middot; RAW TCP port 9100</p><p>Home Wi-Fi: ");
  page += WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String("disconnected");
  page += "</p>";
  if (onSetupNetwork(http)) {
    page += F("<form method='post'><label>Wi-Fi name <input name='ssid' maxlength='32' required></label> "
              "<label>Password <input type='password' name='password' maxlength='64'></label> "
              "<button>Connect</button><input type='hidden' name='token' value='");
    page += token;
    page += F("'></form><form method='post'><input type='hidden' name='forget' value='1'>"
              "<input type='hidden' name='token' value='");
    page += token;
    page += F("'><button>Forget home Wi-Fi</button></form>");
  } else page += F("<p>To change Wi-Fi, join the Gate’s access point and open http://192.168.4.1/network.</p>");
  if (supportsHttpPrint) printSettings(page, onSetupNetwork(http));
  page += F("<p><a href='/'>Device status</a></p>");
  http.sendHeader("X-Frame-Options", "DENY");
  http.sendHeader("Referrer-Policy", "no-referrer");
  http.sendHeader("Cache-Control", "no-store");
  http.send(200, "text/html; charset=utf-8", page);
}

void configure() {
  WebServer &http = OpenGateBase::server();
  if (!onSetupNetwork(http) || http.arg("token") != token) {
    http.send(403, "text/plain", "Use the setup form on the Gate access point.");
    return;
  }
  if (http.hasArg("printing")) {
    if (!supportsHttpPrint || !*HttpPrint::model() || http.arg("model") != HttpPrint::model()) {
      http.send(409, "text/plain", "Printer changed. Reload the setup page.");
      return;
    }
    const String action = http.arg("printing");
    String origin = action == "off" ? String("") : http.arg("origin");
    origin.trim();
    origin.toLowerCase();
    if (origin.endsWith("/")) origin.remove(origin.length() - 1);
    if (origin.startsWith("https://") && origin.endsWith(":443")) origin.remove(origin.length() - 4);
    if (origin.startsWith("http://") && origin.endsWith(":80")) origin.remove(origin.length() - 3);
    if ((action != "on" && action != "off") || !HttpPrint::validOrigin(origin.c_str())) {
      http.send(400, "text/plain", "Use an origin like https://app.example.org without a path.");
      return;
    }
    if (!HttpPrint::configure(action == "on", origin.c_str())) {
      http.send(503, "text/plain", "Could not apply HTTP printing settings.");
      return;
    }
  } else if (http.hasArg("forget")) {
    if (!GateImprov::forget()) {
      http.send(500, "text/plain", "Could not clear Wi-Fi settings.");
      return;
    }
  } else {
    String ssid = http.arg("ssid"), pass = http.arg("password");
    if (ssid.isEmpty() || ssid.length() > 32 || pass.length() > 64 ||
        (pass.length() && pass.length() < 8)) {
      http.send(400, "text/plain", "Check SSID and Wi-Fi password length.");
      return;
    }
    GateImprov::Credentials candidate{};
    ssid.toCharArray(candidate.ssid, sizeof(candidate.ssid));
    pass.toCharArray(candidate.password, sizeof(candidate.password));
    if (!GateImprov::connect(candidate)) {
      http.send(503, "text/plain", "Wi-Fi setup is busy or storage is unavailable.");
      return;
    }
  }
  http.sendHeader("Location", "/network");
  http.send(303);
}
}

void offerHttpPrint() { supportsHttpPrint = true; }
const char *hostname() { return host; }

void begin(const char *name, const char *ssid, const char *password, const char *controls) {
  WiFi.persistent(false);
  links = controls;
  links += setupLink;
  OpenGateBase::begin(name, ssid, password, RawUsbPrinter::status, links.c_str());
  uint8_t mac[6];
  WiFi.softAPmacAddress(mac);
  snprintf(host, sizeof(host), "%s-%02x%02x%02x", ssid, mac[3], mac[4], mac[5]);
  for (char *p = host; *p; ++p) *p = tolower(*p);
  snprintf(token, sizeof(token), "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
  WebServer &http = OpenGateBase::server();
  http.on("/network", HTTP_GET, networkPage);
  http.on("/network", HTTP_POST, configure);
  http.on("/printer-id", HTTP_GET, [] {
    OpenGateBase::server().send(200, "text/plain; charset=utf-8", RawUsbPrinter::deviceId());
  });
  if (MDNS.begin(host)) {
    MDNS.setInstanceName(String(name) + " (" + host + ")");
    MDNS.addService("http", "tcp", 80);
    MDNS.addService("pdl-datastream", "tcp", 9100);
    MDNS.addServiceTxt("pdl-datastream", "tcp", "txtvers", "1");
    MDNS.addServiceTxt("pdl-datastream", "tcp", "ty", name);
    MDNS.addServiceTxt("pdl-datastream", "tcp", "qtotal", "1");
  }
}

void poll() {
  RawUsbPrinter::poll();
  if (supportsHttpPrint) HttpPrint::poll();
  OpenGateBase::poll();
}
}
