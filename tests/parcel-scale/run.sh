#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
src=gates/usb-parcel-scale/src
parser="gates/usb-parcel-scale/.pio/libdeps/opengate-s3/HID report parser/src"
if [ ! -f "$parser/hid_report_parser.cpp" ]; then
  echo 'Build the Gate first with npm run firmware -- usb-parcel-scale.' >&2
  exit 1
fi
binary=$(mktemp)
trap 'rm -f "$binary"' EXIT
"${CXX:-c++}" -std=c++17 -I"$parser" -I"$src" "$parser/hid_report_parser.cpp" \
  "$src/ScaleProtocol.cpp" tests/parcel-scale/protocol.cpp -o "$binary"
"$binary"
echo 'USB parcel scale protocol tests passed.'
