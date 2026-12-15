#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c++ -std=c++17 -Wall -Wextra -Werror -I../../firmware/DeviceBridge/src \
  -I../../firmware/BleSensor/src test.cpp -o "$tmp/bridge"
"$tmp/bridge"
