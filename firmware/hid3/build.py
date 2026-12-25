"""Build the ANILINK V2 HID.3 loader. No USB access or device writes."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent
POWER = ROOT.parent / "power"
WCH = POWER / "vendor/wch"
OUT = ROOT / "build"
REFERENCE = "494165cfac0c896b95db31c6d04aa669551fd85b259e376407b735b87cb49ad8"


def tool(name):
    root = os.getenv("WCH_GCC_ROOT")
    path = shutil.which("riscv-none-embed-" + name, path=str(Path(root) / "bin") if root else None)
    if not path:
        raise SystemExit("Set WCH_GCC_ROOT or add the WCH RISC-V toolchain to PATH.")
    return path


def startup():
    # Stay in machine mode through the jump to the app reset stub. The fast
    # USB handler must not resolve to the default trap under GCC 8 LTO.
    text = (WCH / "Startup/startup_ch32x035.S").read_text(encoding="utf8")
    for old, new in [
        ("csrw mepc, t0", "jr t0"),
        ("    .weak   USBFS_IRQHandler           /* USBFS Break */", ""),
        ("USBFS_IRQHandler:\n", ""),
    ]:
        if text.count(old) != 1:
            raise ValueError("Unexpected WCH startup file: " + old)
        text = text.replace(old, new)
    src = OUT / "startup.S"
    src.write_text(text, encoding="utf8")
    return src


def build():
    OUT.mkdir(exist_ok=True)
    for ext in ("elf", "map", "bin", "hex"):
        (OUT / ("boot." + ext)).unlink(missing_ok=True)
    gcc, objcopy = tool("gcc"), tool("objcopy")
    src = POWER / "src"
    flags = [
        "-march=rv32imac", "-mabi=ilp32", "-Os", "-flto",
        "-ffunction-sections", "-fdata-sections", "--specs=nano.specs", "-nostartfiles",
        "-DCH32X035", "-DEL_HID_LOADER=1",
        "-msave-restore", "-DEL_USB_DEVICE_INDEX=1",
        f"-I{ROOT}", f"-I{src}", f"-I{WCH / 'Peripheral/inc'}", f"-I{WCH / 'Core'}",
    ]
    sources = [ROOT / "boot.c", ROOT / "hash.c", src / "usb.c", src / "usb_desc.c",
               src / "system_ch32x035.c", startup()]
    sources.extend(WCH / "Peripheral/src" / f"ch32x035_{name}.c" for name in ("gpio", "rcc", "flash"))
    elf = OUT / "boot.elf"
    subprocess.run([gcc, *flags, *sources, "-Wl,--gc-sections", "-Wl,-Map=build/boot.map",
                    "-Tboot.ld", "-o", elf], cwd=ROOT, check=True)
    for fmt, ext in (("binary", "bin"), ("ihex", "hex")):
        subprocess.run([objcopy, "-O", fmt, elf, OUT / ("boot." + ext)], check=True)
    data = (OUT / "boot.bin").read_bytes()
    if not 0 < len(data) <= 0x1A00 or "ELPIOC0001".encode("utf-16le") not in data:
        raise ValueError("Invalid loader size or USB serial")
    digest = hashlib.sha256(data).hexdigest()
    print("HID.3", len(data), "bytes", digest)
    return digest


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="require the original R7 HID.3 SHA-256")
    args = parser.parse_args()
    if build() == REFERENCE:
        print("Matches R7 reference")
    elif args.check:
        raise SystemExit("Loader differs from R7 reference")
    else:
        print("Custom build, differs from R7 reference")
