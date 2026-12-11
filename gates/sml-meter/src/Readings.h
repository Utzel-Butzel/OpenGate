#pragma once
#include "parser/sml.h"
#include <cmath>
#include <cstring>

struct Readings {
    double importedKwh = NAN;
    double exportedKwh = NAN;
    double activeWatts = NAN;
};

// Publish only after the transport CRC for the whole frame has passed.
class MeterReader {
    SmlParser parser;
    Readings pending;
public:
    bool feed(unsigned char byte, Readings &complete) {
        const auto state = parser.smlState(byte);
        if (state == SML_START || state == SML_VERSION || state == SML_UNEXPECTED ||
            state == SML_CHECKSUM_ERROR) pending = {};
        if (state == SML_FINAL) {
            complete = pending;
            return std::isfinite(complete.importedKwh) || std::isfinite(complete.exportedKwh)
                || std::isfinite(complete.activeWatts);
        }
        sml_obis_entry_t entry{};
        if (state != SML_LISTEND || !parser.smlOBISEntry(entry)) return false;
        if (entry.type != SML_DATA_SIGNED_INT && entry.type != SML_DATA_UNSIGNED_INT) return false;
        const double scaled = entry.value * std::pow(10.0, entry.scaler);
        const unsigned char imported[] = {1, 0, 1, 8, 0, 255};
        const unsigned char exported[] = {1, 0, 2, 8, 0, 255};
        const unsigned char power[] = {1, 0, 16, 7, 0, 255};
        if (entry.unit == SML_WATT_HOUR && !memcmp(entry.obis, imported, 6))
            pending.importedKwh = scaled / 1000.0;
        if (entry.unit == SML_WATT_HOUR && !memcmp(entry.obis, exported, 6))
            pending.exportedKwh = scaled / 1000.0;
        if (entry.unit == SML_WATT && !memcmp(entry.obis, power, 6))
            pending.activeWatts = scaled;
        return false;
    }
};
