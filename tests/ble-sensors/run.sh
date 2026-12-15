#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Set MBEDTLS_PREFIX for non-system installations of mbedTLS 3.
prefix=${MBEDTLS_PREFIX:-/usr}
if [ -z "${MBEDTLS_PREFIX:-}" ] && command -v brew >/dev/null; then
  prefix=$(brew --prefix mbedtls)
fi
c++ -std=c++17 -Wall -Wextra -Werror -I../../firmware/BleSensor/src -I"$prefix/include" \
  test.cpp -L"$prefix/lib" -lmbedcrypto -o "$tmp/sensors"
"$tmp/sensors"
