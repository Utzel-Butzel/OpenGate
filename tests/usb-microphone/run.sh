#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c++ -std=c++11 -Wall -Werror wave.cpp -o "$tmp/wave"
"$tmp/wave" > "$tmp/headers"
python3 - "$tmp/headers" <<'PY'
import io, sys, wave
with open(sys.argv[1], 'rb') as headers:
    for channels in (1, 2):
        data = bytes(480000 * channels * 2)
        with wave.open(io.BytesIO(headers.read(44) + data)) as audio:
            assert audio.getparams()[:4] == (channels, 2, 48000, 480000)
            assert audio.readframes(480000) == data
print("WAV headers verified for mono and stereo")
PY
