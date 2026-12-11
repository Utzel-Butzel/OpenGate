#include "ScaleProtocol.h"

namespace Scale {
constexpr uint16_t scalePage = 0x8d;
constexpr uint16_t weightUsage = 0x40, exponentUsage = 0x41, unitUsage = 0x50, statusUsage = 0x70;

const char *stateName(unsigned code) {
  static const char *names[] = {"invalid_report", "fault", "zero", "moving", "stable",
                                "under_zero", "overload", "calibration_required", "zero_required"};
  return code < 9 ? names[code] : names[0];
}
const char *unitName(unsigned code) {
  static const char *names[] = {nullptr, "mg", "g", "kg", "ct", "tael", "gr", "dwt",
                                "t", "avoir_ton", "oz_t", "oz", "lb"};
  return code < 13 ? names[code] : nullptr;
}

int64_t Decoder::Bits::read(const uint8_t *data) const {
  int64_t value = 0;
  for (unsigned i = 0; i < bits; ++i) {
    unsigned bit = offset + i;
    if (data[bit / 8] & (1u << (bit % 8))) value |= int64_t(1) << i;
  }
  if (signedValue && (value & (int64_t(1) << (bits - 1)))) value -= int64_t(1) << bits;
  return value;
}

uint8_t Decoder::Selector::read(const uint8_t *data, uint8_t limit) const {
  int64_t value = field.read(data);
  if (count) {
    int64_t index = value - minimum;
    return index >= 0 && index < count ? choices[index] : 0;
  }
  return value >= 1 && value <= limit ? value : 0;
}

Decoder::Report *Decoder::report(uint8_t id) {
  for (unsigned i = 0; i < count; ++i) if (reports[i].id == id) return &reports[i];
  if (count == 16) return nullptr;
  auto &item = reports[count++];
  item = Report{};
  item.id = id;
  numbered |= id != 0;
  return &item;
}

int Decoder::BeginCollection(uint8_t type, uint16_t page, uint16_t, uint32_t depth) {
  if (!scaleDepth && type == hid::COLLECTION_TYPE_APPLICATION && page == scalePage)
    scaleDepth = depth;
  return 0;
}
int Decoder::EndCollection(uint32_t depth) {
  if (depth == scaleDepth) scaleDepth = 0;
  return 0;
}

int Decoder::Padding(hid::ReportType type, uint8_t id, uint32_t bits) {
  if (type != hid::ReportType::input) return 0;
  auto *r = report(id);
  if (!r || bits > 512u - r->bits) return 1;
  r->bits += bits;
  return 0;
}

int Decoder::Field(const hid::DescriptorParser::FieldParams &p) {
  if (p.report_type != hid::ReportType::input) return 0;
  const auto &g = *p.globals;
  if (Padding(p.report_type, g.report_id, p.bit_size)) return 1;
  auto &r = *report(g.report_id);
  if (!scaleDepth || g.report_size > 32 || (p.flags & hid::FLAG_FIELD_RELATIVE)) return 0;
  uint16_t offset = r.bits - p.bit_size;
  const auto &first = p.usage_ranges[0];
  const bool variable = p.flags & hid::FLAG_FIELD_VARIABLE;
  // POS selectors are arrays. Translate their logical index using the usages
  // actually advertised (e.g. a scale with just gram and ounce choices).
  if (!variable && g.report_count == 1 && first.usage_page == scalePage) {
    bool isStatus = first.usage_min >= 0x71 && first.usage_min <= 0x78;
    bool isUnit = first.usage_min >= 0x51 && first.usage_min <= 0x5c;
    if (isStatus || isUnit) {
      auto &selector = isStatus ? r.status : r.unit;
      if (selector.field.bits) return 1;
      selector.field.offset = offset;
      selector.field.bits = g.report_size;
      selector.minimum = g.logical_min;
      unsigned base = isStatus ? statusUsage : unitUsage;
      for (unsigned j = 0; j < p.num_usage_ranges; ++j) {
        const auto &range = p.usage_ranges[j];
        if (range.usage_page != scalePage || range.usage_min <= base ||
            range.usage_max > base + (isStatus ? 8 : 12)) return 1;
        for (unsigned u = range.usage_min; u <= range.usage_max; ++u) {
          if (selector.count == sizeof(selector.choices)) return 1;
          selector.choices[selector.count++] = u - base;
        }
      }
      return 0;
    }
  }
  unsigned index = 0;
  for (unsigned j = 0; j < p.num_usage_ranges && index < g.report_count; ++j) {
    const auto &range = p.usage_ranges[j];
    for (unsigned u = range.usage_min; u <= range.usage_max && index < g.report_count; ++u, ++index) {
      if (range.usage_page != scalePage) continue;
      Bits *field = nullptr;
      if (u == weightUsage) field = &r.weight;
      if (u == exponentUsage) field = &r.exponent;
      if (u == statusUsage) field = &r.status.field;
      if (u == unitUsage) field = &r.unit.field;
      if (!field) continue;
      if (field->bits) return 1;
      field->bits = g.report_size;
      field->offset = offset + index * g.report_size;
      field->signedValue = u == exponentUsage || g.logical_min < 0;
    }
  }
  return 0;
}

bool Decoder::configure(const uint8_t *descriptor, size_t length, unsigned packetSize) {
  count = scaleDepth = 0;
  numbered = false;
  hid::DescriptorParser parser;
  if (parser.Parse(descriptor, length, this)) { count = 0; return false; }
  for (unsigned i = 0; i < count; ++i) {
    auto &r = reports[i];
    if (r.complete() && (r.bits + 7u) / 8 + numbered <= packetSize) return true;
  }
  count = 0;
  return false;
}

Result Decoder::decode(const uint8_t *data, size_t length, Reading &out) const {
  out = Reading{};
  if (!length) return Result::Invalid;
  uint8_t id = 0;
  if (numbered) { id = *data++; --length; }
  for (unsigned i = 0; i < count; ++i) {
    const auto &r = reports[i];
    if (r.id != id || !r.status.field.bits) continue;
    if (length * 8 < r.bits) return Result::Invalid;
    out.status = r.status.read(data, 8);
    if (!out.status) return Result::Invalid;
    if (!r.complete() || (out.status != 2 && out.status != 4)) return Result::Status;
    out.unit = r.unit.read(data, 12);
    int64_t exponent = r.exponent.read(data);
    out.mantissa = r.weight.read(data);
    if (!out.unit || exponent < -127 || exponent > 127 ||
        (out.status == 2 && out.mantissa != 0)) return Result::Invalid;
    out.exponent = exponent;
    return Result::Weight;
  }
  return Result::Ignore;
}
}
