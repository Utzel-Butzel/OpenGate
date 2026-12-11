#pragma once
#include <hid_report_parser.h>

namespace Scale {
struct Reading {
  uint8_t status = 0, unit = 0;
  int exponent = 0;
  int64_t mantissa = 0;
};
enum class Result { Ignore, Invalid, Status, Weight };

class Decoder : private hid::DescriptorParser::EventHandler {
public:
  bool configure(const uint8_t *descriptor, size_t length, unsigned packetSize);
  Result decode(const uint8_t *data, size_t length, Reading &out) const;

private:
  struct Bits {
    uint16_t offset = 0;
    uint8_t bits = 0;
    bool signedValue = false;
    int64_t read(const uint8_t *data) const;
  };
  struct Selector {
    Bits field;
    int32_t minimum = 0;
    uint8_t choices[12]{};
    uint8_t count = 0;
    uint8_t read(const uint8_t *data, uint8_t limit) const;
  };
  struct Report {
    uint8_t id = 0;
    uint16_t bits = 0;
    Selector status, unit;
    Bits exponent, weight;
    bool complete() const { return status.field.bits && unit.field.bits && exponent.bits && weight.bits; }
  };
  Report reports[16]{};
  unsigned count = 0;
  uint32_t scaleDepth = 0;
  bool numbered = false;
  Report *report(uint8_t id);
  int BeginCollection(uint8_t type, uint16_t page, uint16_t usage, uint32_t depth) override;
  int EndCollection(uint32_t depth) override;
  int Padding(hid::ReportType type, uint8_t id, uint32_t bits) override;
  int Field(const hid::DescriptorParser::FieldParams &params) override;
};
const char *stateName(unsigned status);
const char *unitName(unsigned unit);
}
