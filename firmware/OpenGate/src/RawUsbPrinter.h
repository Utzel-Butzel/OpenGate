#pragma once
#include <stdint.h>
#include <stddef.h>

namespace RawUsbPrinter {
struct Model {
  uint16_t vendor, product;
  const char *connectedStatus;
  // For an identified device whose documented transport is bulk OUT on interface zero.
  bool useInterfaceZero;
  uint8_t requiredOutputEndpoint; // Zero accepts the first matching bulk OUT endpoint.
};
// The caller owns this table for the lifetime of the firmware.
void beginModels(const Model *models, size_t count);
// With both IDs zero, accept standard USB Printer Class devices.
void begin(uint16_t vendorId = 0, uint16_t productId = 0);
void poll();
const Model *connectedModel();
// Nonzero attachment generation for this USB VID/PID on a claimed interface.
uint32_t connectionFor(uint16_t vendor, uint16_t product);
const char *status();
const char *deviceId();
const char *stateReason();
bool availableForJob();
// Called on the USB polling loop. A raster job owns the endpoint until release.
void reserveForRaster(bool active);
bool writeRaster(const uint8_t *bytes, size_t length);
bool flushRaster();
enum class SubmitResult { Accepted, Busy, Unavailable, TooLarge };
// Submit a complete, bounded job from the same loop that calls poll().
SubmitResult submitJob(const uint8_t *bytes, size_t length);
}
