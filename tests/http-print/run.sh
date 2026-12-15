#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -Itests/http-print -Itests/p2015/shim -Ifirmware/OpenGate/src \
  tests/http-print/protocol.cpp firmware/OpenGate/src/HttpPrint.cpp -o "$work/check"
"$work/check"
