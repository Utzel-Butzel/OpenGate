#include "LpdServer.h"
#include <PrinterNetwork.h>
#include <P2015Print.h>
#include <RawUsbPrinter.h>

void setup() {
  PrinterNetwork::begin("USB Print Bridge", "OpenGate-Print", "print-local",
                        "<p>Windows LPR: TCP 515, queue <b>lp</b>, LPR byte counting enabled.</p>"
                        "<p>Connect an HP LaserJet P2015 for AirPrint and IPP Everywhere.</p>");
  PrinterNetwork::offerHttpPrint();
  RawUsbPrinter::begin();
  LpdServer::begin();
  P2015Print::begin(true);
}
void loop() {
  PrinterNetwork::poll();
  P2015Print::poll();
  LpdServer::poll();
}
