#pragma once

namespace PrinterTextForm {
enum class Format { Receipt, ZebraLabel, TscLabel };
void begin(Format format, const char *gateName, const char *ssid);
}
