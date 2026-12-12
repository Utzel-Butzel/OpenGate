#pragma once
// The Arduino port ships a fixed 1 KiB control buffer. Composite audio devices
// with several stream modes can have multi-kilobyte configuration descriptors.
#if __has_include("original/include/arduino_config.h")
#include "original/include/arduino_config.h"
#undef CONFIG_CTRL_TRANSFER_DATA_MAX_BYTES
#define CONFIG_CTRL_TRANSFER_DATA_MAX_BYTES 4096
#endif
// Asynchronous microphones can send 47 or 49 samples in a USB millisecond.
// Preserve those packets instead of replacing them with a previous packet.
#undef CONFIG_UAC_MIC_PACKET_COMPENSATION
#define CONFIG_UAC_MIC_PACKET_COMPENSATION 0
