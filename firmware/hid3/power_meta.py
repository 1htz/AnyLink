"""Generate the HID.3 metadata page for the local power-1 research build only.

No device access. Do not use the experimental power application for charging.
"""
import hashlib
import json
import struct
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

from build import OUT, POWER, tool

APP_START = 0x1A00
META_START = 0xF300
PAGE = 256


def metadata(data, manifest):
    digest = hashlib.sha256(data).digest()
    if (manifest["profile"] != "power" or manifest["usb_serial"] != "ELPIOC0001"
            or int(manifest["app_start"], 0) != APP_START):
        raise ValueError("Expected the default power-1 HID.3 build")
    if not 256 <= len(data) <= META_START - APP_START:
        raise ValueError("Application outside HID.3 size limits")
    if manifest["bytes"] != len(data) or manifest["sha256"] != digest.hex():
        raise ValueError("Application does not match manifest.json. Rebuild first.")
    return struct.pack("<II32s", 0x414E494D, len(data), digest).ljust(PAGE, b"\xff")


def main():
    source = POWER / "build/power-1"
    OUT.mkdir(exist_ok=True)
    target = OUT / "power-meta.hex"
    target.unlink(missing_ok=True)
    manifest = json.loads((source / "manifest.json").read_text(encoding="utf8"))
    page = metadata((source / "power.bin").read_bytes(), manifest)
    with TemporaryDirectory(dir=OUT) as temp:
        raw = Path(temp) / "page.bin"
        ihex = Path(temp) / "page.hex"
        raw.write_bytes(page)
        subprocess.run([tool("objcopy"), "-I", "binary", "-O", "ihex",
                        "--change-section-address", f".data={hex(META_START)}", raw, ihex], check=True)
        ihex.replace(target)
    print("Metadata only:", target, "0xF300..0xF3FF", manifest["sha256"])


if __name__ == "__main__":
    main()
