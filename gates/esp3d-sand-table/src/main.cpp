#include <core/esp3d.h>
#include <ImprovSettings.h>

Esp3D bridge;

void setup() {
  bridge.begin();
  Serial.begin(115200);
  GateImprov::begin(saveStationSettings, true, true, true);
}
void loop() {
  GateImprov::poll();
  bridge.handle();
}
