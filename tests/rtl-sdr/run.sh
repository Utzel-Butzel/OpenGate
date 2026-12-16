#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
binary=$(mktemp)
trap 'rm -f "$binary"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -Igates/rtl-sdr/components/rtl_radio -Ifirmware/ESPHome/usbip tests/rtl-sdr/protocol.cpp -o "$binary"
"$binary"
echo 'RTL-SDR RTL-TCP, USB ID and Full-Speed packet tests passed.'
node tests/rtl-sdr/spectrum.mjs
