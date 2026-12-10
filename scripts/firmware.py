"""Compile trusted Gates and package the ESP32-S3 download manifests."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
pio = shutil.which("pio") or str(Path.home() / ".platformio/penv/bin/pio")
core = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
boot_app = core / "packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"

def package(folder):
    gate = json.loads((folder / "gate.json").read_text())
    subprocess.run([pio, "run", "--project-dir", str(folder)], check=True)
    build = folder / ".pio/build/opengate-s3"
    destination = root / "public/firmware" / gate["id"] / gate["version"]
    destination.mkdir(parents=True, exist_ok=True)
    parts = []
    for offset, binary in [(0, build / "bootloader.bin"), (0x8000, build / "partitions.bin"),
                           (0xe000, boot_app), (0x10000, build / "firmware.bin")]:
        shutil.copyfile(binary, destination / binary.name)
        parts.append({"path": binary.name, "offset": offset})
    manifest = {"name": gate["name"], "version": gate["version"],
                "builds": [{"chipFamily": "ESP32-S3", "parts": parts}]}
    (destination / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")

for folder in sorted((root / "gates").iterdir()):
    if folder.is_dir() and (len(sys.argv) == 1 or folder.name in sys.argv[1:]):
        package(folder)
