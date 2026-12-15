#include <BleSensor.h>
#include "Tilt.h"

void setup() { BleSensor::begin({"Tilt Hydrometer", "tilt-hydrometer", Tilt::decode, false, false}); }

void loop() { BleSensor::poll(); }
