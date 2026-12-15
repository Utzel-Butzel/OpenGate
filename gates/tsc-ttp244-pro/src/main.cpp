#include <PrinterNetwork.h>
#include <RawUsbPrinter.h>
#include <PrinterTextForm.h>

void setup() {
  PrinterTextForm::begin(PrinterTextForm::Format::TscLabel, "TSC TTP-244 Pro", "OpenGate-TTP244");
  static constexpr RawUsbPrinter::Model printer = {0x1203, 0x0172, "TTP-244 Pro connected", true};
  PrinterNetwork::offerHttpPrint();
  RawUsbPrinter::beginModels(&printer, 1);
}

void loop() {
  PrinterNetwork::poll();
}
