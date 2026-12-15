#include <BleSensor.h>
#include "Decode.h"

void setup() { BleSensor::begin({"Mopeka Pro Check", "mopeka", mopeka, false, false}); }
void loop() { BleSensor::poll(); }
