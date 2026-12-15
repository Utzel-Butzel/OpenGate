#include <BleSensor.h>
#include "Govee.h"

void setup() { BleSensor::begin({"Govee H5075", "govee-h5075", Govee::decode, true, false}); }

void loop() { BleSensor::poll(); }
