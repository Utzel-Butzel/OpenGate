#pragma once
#include <Arduino.h>
#define BRIDGE_LOG(...) Serial.printf(__VA_ARGS__)
#define BRIDGE_LOG_LN(msg) Serial.println(msg)
