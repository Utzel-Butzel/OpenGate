"""Generate two model-specific 12 mm laminated tape jobs. Python standard library only."""
import argparse
import struct
from pathlib import Path


def sample(model):
    # Brother Raster Command References v1.02, sections 2.3.5 and 4.
    pro = model == "p910bt"
    scale = 2 if pro else 1            # 360 or 180 dpi
    row_bytes = 70 if pro else 16      # 560 or 128 print head pins
    rows = 224 * scale
    job = bytearray(200 if pro else 100)
    job += b"\x1b@\x1bia\x01\x1bi!\x01"   # Initialize; raster mode; one-way transfer.
    job += b"\x1biz\x86\x01\x0c\x00"       # Check laminated tape type and 12 mm width.
    job += struct.pack("<IBB", rows, 2 if pro else 0, 0)
    job += b"\x1biM\x40\x1biK\x08"         # Auto-cut, feed at end of job.
    job += b"\x1bid" + struct.pack("<H", 14 * scale) + b"M\x00"
    edge = 32 * scale
    # Draw two outlined squares within the central strip of the installed tape.
    top = row_bytes * 4 - edge // 2
    for x in range(rows):
        line = bytearray(row_bytes)
        for start in (60 * scale, 132 * scale):
            if start <= x < start + edge:
                for y in range(edge):
                    if min(x - start, start + edge - 1 - x, y, edge - 1 - y) < 2 * scale:
                        pin = top + y
                        line[pin // 8] |= 0x80 >> (pin % 8)
        job += b"G" + struct.pack("<H", row_bytes) + line
    return job + b"\x1a"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    folder = parser.parse_args().directory
    folder.mkdir(exist_ok=True, parents=True)
    for model in ("p710bt", "p910bt"):
        (folder / f"{model}-12mm.bin").write_bytes(sample(model))
