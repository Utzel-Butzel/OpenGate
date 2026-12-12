#pragma once
#include "NibeGw.h"

// The slave checksum also accepts write commands. Allow only a single
// two-byte register lookup, regardless of which client sent the datagram.
inline bool isRegisterRead(NibeGw &gw, int address, int token, const uint8_t *data, size_t len) {
  return address == MODBUS40 && token == READ_TOKEN && len == 6 &&
         data[1] == READ_TOKEN && data[2] == 2 && gw.checkSlaveData(data, len) == PACKET_OK;
}
