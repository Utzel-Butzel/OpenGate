#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
binary=$(mktemp)
trap 'rm -f "$binary"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -Igates/usb-rfid-nfc/src \
  -Ifirmware/OpenGate/src tests/rfid-nfc/protocol.cpp -o "$binary"
"$binary"
echo 'USB RFID and NFC protocol tests passed.'
