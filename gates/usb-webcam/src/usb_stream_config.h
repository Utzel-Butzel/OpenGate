#pragma once
// The Arduino port ships a fixed 1 KiB control buffer. Composite webcams
// with several frame modes can have multi-kilobyte configuration descriptors.
#if __has_include("original/include/arduino_config.h")
#include "original/include/arduino_config.h"
#undef CONFIG_CTRL_TRANSFER_DATA_MAX_BYTES
#define CONFIG_CTRL_TRANSFER_DATA_MAX_BYTES 4096
#endif
