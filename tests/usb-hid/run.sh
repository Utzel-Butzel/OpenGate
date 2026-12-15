#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
parser="gates/usb-hid/.pio/libdeps/opengate-s3/HID report parser/src"
if [ ! -f "$parser/hid_report_parser.cpp" ]; then
  echo 'Build the Gate first with npm run firmware -- usb-hid.' >&2
  exit 1
fi
binary=$(mktemp)
trap 'rm -f "$binary"' EXIT
"${CXX:-c++}" -std=c++17 -I"$parser" -Igates/usb-hid/src "$parser/hid_report_parser.cpp" \
  tests/usb-hid/protocol.cpp -o "$binary"
"$binary"
echo 'USB keyboard and mouse tests passed.'
