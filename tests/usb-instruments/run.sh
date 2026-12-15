#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c++ -std=c++17 -Wall -Wextra -Werror -I../../firmware/UsbInstrument/src test.cpp -o "$tmp/reports"
"$tmp/reports"
c++ -std=c++17 -Wall -Wextra -Werror peripherals.cpp -o "$tmp/peripherals"
"$tmp/peripherals"
c++ -std=c++17 -Wall -Wextra -Werror -I../../firmware/UsbInstrument/src bridges.cpp -o "$tmp/bridges"
"$tmp/bridges"
