#include <BleSensor.h>
#include "Decode.h"

void setup() { BleSensor::begin({"Aranet4", "aranet4", aranet, false, false}); }
void loop() { BleSensor::poll(); }
