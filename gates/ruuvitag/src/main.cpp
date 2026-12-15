#include <BleSensor.h>
#include "Ruuvi.h"

void setup() { BleSensor::begin({"RuuviTag", "ruuvitag", Ruuvi::decode, false, false}); }

void loop() { BleSensor::poll(); }
