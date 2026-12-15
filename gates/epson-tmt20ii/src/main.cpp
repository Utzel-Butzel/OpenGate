#include <PrinterNetwork.h>
#include <RawUsbPrinter.h>
#include <PrinterTextForm.h>

void setup() {
  PrinterTextForm::begin(PrinterTextForm::Format::Receipt, "Epson TM-T20II", "OpenGate-T20II");
  PrinterNetwork::offerHttpPrint();
  RawUsbPrinter::begin(0x04b8, 0x0e15);
}

void loop() {
  PrinterNetwork::poll();
}
