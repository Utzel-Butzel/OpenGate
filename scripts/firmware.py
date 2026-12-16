"""Compile trusted Gates and package the ESP32-S3 download manifests."""
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zipfile

root = Path(__file__).resolve().parents[1]
pio = shutil.which("pio") or str(Path.home() / ".platformio/penv/bin/pio")
core = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))

def filesystem_offset(partitions, image):
    with partitions.open("rb") as table:
        for entry in iter(lambda: table.read(32), b""):
            magic, kind, subtype, offset, size = struct.unpack_from("<HBBII", entry)
            if magic == 0x50AA and kind == 1 and subtype == 0x82:
                if image.stat().st_size != size:
                    raise ValueError(f"{image} does not match the filesystem partition size")
                return offset
    raise ValueError(f"No filesystem partition in {partitions}")

def build_platformio(folder):
    subprocess.run([pio, "run", "--project-dir", str(folder)], check=True)
    settings = subprocess.check_output([pio, "project", "config", "--project-dir", str(folder), "--json-output"])
    options = dict(dict(json.loads(settings)).get("platformio", []))
    packages = Path(options.get("packages_dir", os.environ.get("PLATFORMIO_PACKAGES_DIR", core / "packages")))
    boot_app = packages / "framework-arduinoespressif32/tools/partitions/boot_app0.bin"
    build = folder / ".pio/build/opengate-s3"
    binaries = [(0, build / "bootloader.bin"), (0x8000, build / "partitions.bin"),
                (0xe000, boot_app), (0x10000, build / "firmware.bin")]
    if (folder / "data").is_dir():
        subprocess.run([pio, "run", "--project-dir", str(folder), "-t", "buildfs"], check=True)
        image = build / "littlefs.bin"
        binaries.append((filesystem_offset(build / "partitions.bin", image), image))
    sources = [folder / "platformio.ini", *folder.glob("src/**/*"),
               *folder.glob("examples/**/*"), *folder.glob("data/**/*")]
    sources.extend(folder / name for name in ("README.md", "LICENSE"))
    sources.extend((folder / "licenses").glob("*"))
    config = (folder / "platformio.ini").read_text()
    for library in ("OpenGate", "ESP3D", "Improv", "P2015Print", "UsbInstrument", "FtdiBridge", "BleSensor", "DeviceBridge"):
        if f"../../firmware/{library}" in config or (library == "Improv" and "../../firmware/ESP3D" in config):
            sources.extend((root / "firmware" / library).rglob("*"))
    return binaries, sources

def build_esphome(folder):
    executable = shutil.which("esphome")
    if not executable:
        sys.exit(f"Install {folder / 'requirements.txt'} in an active virtual environment to build this Gate.")
    subprocess.run([executable, "compile", "esphome.yaml"], cwd=folder, check=True)
    storage = json.loads((folder / ".esphome/storage/esphome.yaml.json").read_text())
    factory = Path(storage["firmware_bin_path"]).with_suffix(".factory.bin")
    sources = [folder / file for file in ("esphome.yaml", "requirements.txt", "LICENSE", "README.md")]
    sources.extend((folder / "licenses").glob("*"))
    config = (folder / "esphome.yaml").read_text()
    shared = root / "firmware/ESPHome"
    if "airusb.yaml" in config:
        sources.append(shared / "airusb.yaml")
        sources.extend((shared / "usbip").glob("*.py"))
        sources.extend((shared / "usbip").glob("*.h"))
        sources.extend((shared / "usbip").glob("*.cpp"))
        config += (shared / "airusb.yaml").read_text()
    if "opengate_improv:" in config:
        sources.append(root / "firmware/Improv/src/ImprovProtocol.h")
        sources.extend((root / "firmware/ESPHome/opengate_improv").glob("*.py"))
        sources.extend((root / "firmware/ESPHome/opengate_improv").glob("*.h"))
    for extension in ("*.py", "*.h", "*.c", "*.cpp"):
        sources.extend((folder / "components").rglob(extension))
    return [(0, factory)], sources

def package(folder):
    gate = json.loads((folder / "gate.json").read_text())
    if (folder / "esphome.yaml").is_file():
        binaries, sources = build_esphome(folder)
    else:
        binaries, sources = build_platformio(folder)
    for example in gate.get("examples", []):
        sources.append(root / "public/examples" / Path(example["file"]).name)
    destination = root / "public/firmware" / gate["id"] / gate["version"]
    destination.mkdir(parents=True, exist_ok=True)
    parts = []
    for offset, binary in binaries:
        shutil.copyfile(binary, destination / binary.name)
        parts.append({"path": binary.name, "offset": offset})
    manifest = {"name": gate["name"], "version": gate["version"],
                "builds": [{"chipFamily": "ESP32-S3", "parts": parts}]}
    if gate.get("improv"):
        manifest["new_install_improv_wait_time"] = 20
    (destination / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    # Keep the source link usable for builds that exist only in the local flasher.
    with zipfile.ZipFile(destination / "source.zip", "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted([root / "LICENSE", root / "LICENSING.md", folder / "gate.json", *sources]):
            if path.is_file():
                archive.write(path, path.relative_to(root))

for folder in sorted((root / "gates").iterdir()):
    if folder.is_dir() and (len(sys.argv) == 1 or folder.name in sys.argv[1:]):
        package(folder)
