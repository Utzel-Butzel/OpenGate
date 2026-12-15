#include <PrinterNetwork.h>
#include <P2015Print.h>
#include <OpenGateBase.h>
#include <WebServer.h>
#include <WiFi.h>
#include "ApplePrintProfile.h"
#include <RawUsbPrinter.h>
namespace {
char macSuffix[13];

void downloadProfile() {
  char profile[1600];
  const int length = applePrintProfile(profile, sizeof(profile), PrinterNetwork::hostname(), macSuffix);
  auto &http = OpenGateBase::server();
  if (length < 0 || size_t(length) >= sizeof(profile)) {
    http.send(500, "text/plain", "Could not generate the printer profile.");
    return;
  }
  http.sendHeader("Content-Disposition", "attachment; filename=OpenGate-P2015.mobileconfig");
  http.send(200, "application/x-apple-aspen-config", profile);
}
}

void setup() {
  PrinterNetwork::begin("HP LaserJet P2015", "OpenGate-P2015", "opengate-local",
                        "<p>IPP port 631 &middot; /ipp/print &middot; A4 monochrome</p>"
                        "<p><a href='/printer.mobileconfig'>Optional Apple printer profile</a></p>");
  PrinterNetwork::offerHttpPrint();
  RawUsbPrinter::begin(0x03f0, 0x3817);
  P2015Print::begin(false);
  uint8_t mac[6];
  WiFi.softAPmacAddress(mac);
  snprintf(macSuffix, sizeof(macSuffix), "%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  OpenGateBase::server().on("/printer.mobileconfig", HTTP_GET, downloadProfile);
}

void loop() {
  PrinterNetwork::poll();
  P2015Print::poll();
}
