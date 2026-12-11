#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -Itests/p2015/shim -Ifirmware/OpenGate/src -Igates/usb-print-bridge/src \
  tests/lpd/protocol.cpp gates/usb-print-bridge/src/LpdServer.cpp -o "$work/check"
"$work/check"
