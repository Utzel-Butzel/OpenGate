#include <Arduino.h>
#include <OpenGateBase.h>

void setup() {
  OpenGateBase::begin("OpenGate Base", "OpenGate-Base", "opengate-local", [] {
    return "Board ready";
  });
}
void loop() {
  OpenGateBase::poll();
  delay(1);
}
