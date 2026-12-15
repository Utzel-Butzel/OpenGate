#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c++ -std=c++17 -Wall -Wextra -Werror -I../../gates/ulanzi-d100h/src test.cpp -o "$tmp/dial"
"$tmp/dial"
