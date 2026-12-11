#include "ScaleHost.h"
#include <cassert>
#include <cstring>
#include <initializer_list>
using namespace Scale;

// POS scale with a numbered weight report, array selectors and a status-only report.
static const uint8_t pos[] = {
  0x05,0x8d, 0x09,0x01, 0xa1,0x01, 0x85,0x03, 0x95,0x01, 0x75,0x08,
  0x15,0x01, 0x25,0x08, 0x19,0x71, 0x29,0x78, 0x81,0x00,
  0x25,0x0c, 0x19,0x51, 0x29,0x5c, 0x81,0x00,
  0x15,0x81, 0x25,0x7f, 0x09,0x41, 0x81,0x02,
  0x15,0x00, 0x26,0xff,0xff, 0x75,0x10, 0x09,0x40, 0x81,0x02,
  0x85,0x04, 0x75,0x08, 0x15,0x01, 0x25,0x08, 0x19,0x71, 0x29,0x78, 0x81,0x00, 0xc0
};
// Unnumbered layout. Status in a nibble, non-contiguous units, 24-bit
// weight before exponent. A feature item consumes no input bits.
static const uint8_t alternate[] = {
  0x05,0x8d, 0x09,0x20, 0xa1,0x01, 0x95,1, 0x75,4, 0x15,1, 0x25,8,
  0x19,0x71, 0x29,0x78, 0x81,0, 0x15,0, 0x25,1,
  0x09,0x52, 0x09,0x5b, 0x81,0, 0x75,8, 0x09,0x40, 0xb1,2,
  0x75,24, 0x27,0xff,0xff,0xff,0, 0x09,0x40, 0x81,2,
  0x75,8, 0x15,0x81, 0x25,0x7f, 0x09,0x41, 0x81,2, 0xc0
};

int main() {
  Decoder decoder;
  assert(decoder.configure(pos,sizeof(pos),8));
  Reading reading;
  Sample sample;
  auto send = [&](std::initializer_list<uint8_t> bytes, int64_t now = 100) {
    auto result = decoder.decode(bytes.begin(), bytes.size(), reading);
    sample.accept(result, reading, now);
    return result;
  };
  // Published USB scale examples: github.com/sanmai/usb-scale-reader/example/tests
  assert(send({3,4,2,0,0x6e,3}) == Result::Weight);
  assert(reading.mantissa == 878 && reading.exponent == 0 && !strcmp(unitName(reading.unit),"g"));
  assert(send({3,4,11,0xff,0x4e,0}) == Result::Weight);
  assert(reading.mantissa == 78 && reading.exponent == -1 && !strcmp(unitName(reading.unit),"oz"));
  assert(send({3,2,2,0,0,0}) == Result::Weight && reading.mantissa == 0);
  assert(send({4,2}, 500) == Result::Status && sample.reportedUs == 100);
  sample.expire(10000100);
  assert(!sample.hasWeight && !strcmp(sample.state,"stale"));
  assert(send({4,4}) == Result::Status && !sample.hasWeight);
  for (uint8_t status : {1,3,5,6,7,8}) {
    send({3,4,2,0,42,0});
    assert(sample.hasWeight);
    assert(send({4,status}) == Result::Status && !sample.hasWeight);
  }
  assert(send({3,4,2,0,42,0}) == Result::Weight);
  assert(send({1,3,2,9,0,2}) == Result::Ignore && sample.hasWeight);
  assert(send({3,4,2}) == Result::Invalid && !sample.hasWeight);
  assert(send({3,4,0,0,42,0}) == Result::Invalid);
  assert(send({3,2,2,0,1,0}) == Result::Invalid);
  assert(send({3,9,2,0,1,0}) == Result::Invalid);
  assert(decoder.configure(alternate,sizeof(alternate),8));
  assert(send({0x14,0x68,0x01,0x02,0xfe}) == Result::Weight);
  assert(reading.mantissa == 0x020168 && reading.unit == 11 && reading.exponent == -2);
  assert(send({0x04,1,0,0,2}) == Result::Weight && reading.unit == 2 && reading.exponent == 2);
  assert(!decoder.configure(alternate,sizeof(alternate)-1,8));
  uint8_t nonScale[sizeof(pos)];
  memcpy(nonScale,pos,sizeof(pos));
  nonScale[1] = 1;
  assert(!decoder.configure(nonScale,sizeof(nonScale),8));
  assert(!decoder.configure(pos,sizeof(pos),4));
}
