#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
python3 tests/p2015/cups_fixture.py "$work/test.pwg"
python3 tests/p2015/cups_fixture.py "$work/test.urf"
"${CXX:-c++}" -std=c++17 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -Itests/p2015/shim -Ifirmware/P2015Print/src tests/p2015/test_mobile_print.cpp -o "$work/check"
"$work/check" "$work/test.pwg" "$work/test.urf"
"${CXX:-c++}" -std=c++17 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -Itests/p2015/shim -Ifirmware/OpenGate/src -Ifirmware/P2015Print/src \
  tests/p2015/test_discovery.cpp firmware/P2015Print/src/P2015Print.cpp -o "$work/discovery"
"$work/discovery"
