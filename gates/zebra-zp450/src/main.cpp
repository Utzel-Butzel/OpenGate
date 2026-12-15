#include <PrinterNetwork.h>
#include <RawUsbPrinter.h>
#include <PrinterTextForm.h>

void setup() {
  PrinterTextForm::begin(PrinterTextForm::Format::ZebraLabel, "Zebra ZP450", "OpenGate-ZP450");
  PrinterNetwork::offerHttpPrint();
  RawUsbPrinter::begin(0x0a5f, 0x008c);
}

void loop() {
  PrinterNetwork::poll();
}
