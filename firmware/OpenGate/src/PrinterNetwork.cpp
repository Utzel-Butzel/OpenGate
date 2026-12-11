#include "PrinterNetwork.h"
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
constexpr char setupLink[] = "<p><a href='/network'>Wi-Fi and printer address</a> &middot; "
                             "<a href='/printer-id'>USB printer identity</a></p>";

bool onSetupNetwork(WebServer &http) {
  return http.client().localIP() == WiFi.softAPIP() &&
         http.hostHeader() == WiFi.softAPIP().toString();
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
  page += F("<p><a href='/'>Device status</a></p>");
  http.sendHeader("Cache-Control", "no-store");
  http.send(200, "text/html; charset=utf-8", page);
}

void configure() {
  WebServer &http = OpenGateBase::server();
  if (!onSetupNetwork(http) || http.arg("token") != token) {
    http.send(403, "text/plain", "Use the setup form on the Gate access point.");
    return;
  }
  if (http.hasArg("forget")) {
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
  OpenGateBase::poll();
}
}
