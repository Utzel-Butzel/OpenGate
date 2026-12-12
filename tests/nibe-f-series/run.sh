#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
src=../../gates/nibe-f-series/components/nibegw
c++ -std=c++17 -I. -I"$src" test.cpp "$src/NibeGw.cpp" -o "$tmp/nibegw"
"$tmp/nibegw"
