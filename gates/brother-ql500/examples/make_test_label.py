"""Generate one Brother QL test job for 62 mm continuous tape.

Python 3.11, brother_ql==0.9.4, Pillow==9.5.0
Usage: python make_test_label.py path/to/job.bin [QL-500|QL-550|QL-560|QL-570|QL-700|QL-800]
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw
from brother_ql.conversion import convert
from brother_ql.raster import BrotherQLRaster

model = sys.argv[2] if len(sys.argv) > 2 else "QL-500"
if model not in {"QL-500", "QL-550", "QL-560", "QL-570", "QL-700", "QL-800"}:
    raise SystemExit("Unknown QL model")

# Work at a quarter scale with the bundled bitmap font for reproducible text.
label = Image.new("L", (174, 84), "white")
draw = ImageDraw.Draw(label)
draw.rectangle((3, 3, 170, 80), outline="black")
draw.text((12, 14), f"OpenGate / {model}", fill="black")
draw.line((12, 34, 160, 34), fill="black")
draw.text((12, 44), "62 mm continuous", fill="black")
draw.text((12, 59), "USB print test", fill="black")
image = label.resize((696, 336), Image.Resampling.NEAREST)
job = convert(BrotherQLRaster(model), [image], label="62", cut=model != "QL-500")
Path(sys.argv[1]).write_bytes(job)
