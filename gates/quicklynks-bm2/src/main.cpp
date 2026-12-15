#include <BleSensor.h>
#include "BM2.h"

void setup() { BleSensor::begin({"QUICKLYNKS BM2", "quicklynks-bm2", BM2::decode, false, true}); }

void loop() { BleSensor::poll(); }
