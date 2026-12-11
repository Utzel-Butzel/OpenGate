#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
binary=$(mktemp)
trap 'rm -f "$binary"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -Igates/usb-gnss/src tests/gnss/protocol.cpp -o "$binary"
"$binary"
echo 'GNSS NMEA and USB descriptor tests passed.'
