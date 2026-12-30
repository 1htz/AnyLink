# ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。
"""Cross-compile an ANILINK V2 power application without accessing USB."""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from tools.glyphs import generate

NOTICE = "ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。"
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
ROOT = Path(__file__).resolve().parent
PROFILES = {"power": (0xC60, "3,2,7"), "trial-3s": (0x420, "7,2")}


def execute(args):
    result = subprocess.run(args, creationflags=NO_WINDOW, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, encoding="utf8", errors="replace")
    if result.stdout:
        print(result.stdout.rstrip())
    result.check_returncode()


def tool(name):
    prefix = "riscv-none-embed-" + name
    root = os.getenv("WCH_GCC_ROOT")
    path = shutil.which(prefix, path=str(Path(root) / "bin") if root else None)
    if not path:
        raise SystemExit(f"Missing {prefix}. Set WCH_GCC_ROOT or PATH.")
    return path


def build(profile, index, r2=4700):
    if r2 not in (4700, 5100):
        raise ValueError("Unsupported R2")
    gcc = tool("gcc")
    mask, menu = PROFILES[profile]
    out = Path("build") / (f"{profile}-{index}" + ("-5100" if r2 == 5100 else ""))
    out.mkdir(exist_ok=True, parents=True)
    # A failed rebuild must not leave a previous image looking current.
    for artifact in ("manifest.json", "power.bin", "power.hex", "power.elf", "power.map"):
        (out / artifact).unlink(missing_ok=True)
    generate(out / "ui_glyphs.h", gcc, mask)
    flags = [
        "-march=rv32imac", "-mabi=ilp32", "-mcmodel=medany", "-msmall-data-limit=8",
        "-ffunction-sections", "-fdata-sections", "-fno-common", "-fstack-usage",
        "-Os", "-g3", "--specs=nano.specs", "-DCH32X035", "-DSDI_PRINT=0",
        f"-DBOARD_CURRENT_INPUT_OHM={r2}u", f"-DEL_USB_DEVICE_INDEX={index}", f"-DFEATURE_MASK={mask}u", f"-DEL_MENU_ORDER={menu}",
        "-DEL_HID_APPLICATION=1", "-flto", "-msave-restore", "-fno-inline-functions-called-once",
        "-DDEMO_UI=1", f"-I{out}", "-Isrc", "-Ivendor/wch/Core", "-Ivendor/wch/Peripheral/inc"
    ]
    if profile == "trial-3s":
        flags += ["-DEL_TRIAL_3S=1", "-DEL_RESTRICTED_HID2=1"]
    sources = sorted(Path("src").glob("*.c"))
    if not mask & 0x800:
        sources.remove(Path("src/debug_mailbox.c"))
    wch = Path("vendor/wch")
    sources.append(wch / "Core/core_riscv.c")
    sources.extend(wch / f"Peripheral/src/ch32x035_{name}.c"
                   for name in ("rcc", "gpio", "misc", "iwdg", "adc", "opa", "flash"))
    sources.append(wch / "Startup/startup_ch32x035.S")

    def compile_one(src):
        obj = out / (src.stem + ".o")
        # WCH GCC 8 LTO may bind a weak startup alias instead of the ISR.
        extra = ["-fno-lto"] if 'interrupt("WCH' in src.read_text(encoding="utf8") else []
        execute([gcc, *flags, *extra, "-Wall", "-Wextra", "-Werror",
                        "-Wno-unused-parameter", "-std=gnu11", "-c", src, "-o", obj])
        return obj

    with ThreadPoolExecutor(4) as pool:
        objects = list(pool.map(compile_one, sources))
    elf = out / "power.elf"
    execute([gcc, *flags, "-nostartfiles", "-Wl,--gc-sections", "-Wl,--print-memory-usage",
                    f"-Wl,-Map={out / 'power.map'}", "-TLink.ld", *objects, "-Wl,--start-group",
                    "-lc", "-lgcc", "-lnosys", "-Wl,--end-group", "-o", elf])
    for fmt, ext in (("binary", "bin"), ("ihex", "hex")):
        execute([tool("objcopy"), "-O", fmt, elf, elf.with_suffix("." + ext)])
    data = elf.with_suffix(".bin").read_bytes()
    if not 0 < len(data) <= 55552:
        raise ValueError("Application exceeds the HID partition")
    manifest = dict(notice=NOTICE, profile=profile, r2_ohm=r2, r3_ohm=100000, feature_mask=hex(mask), usb_serial=f"ELPIOC000{index}",
                    app_start="0x1a00", bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf8")
    print(out, len(data), "bytes", manifest["sha256"])


if __name__ == "__main__":
    os.chdir(ROOT)
    print(NOTICE, flush=True)
    parser = argparse.ArgumentParser(description=__doc__, epilog=NOTICE)
    parser.add_argument("--profile", choices=PROFILES, default="power")
    parser.add_argument("--device-index", type=int, choices=(1, 2), default=1)
    parser.add_argument("--r2-ohm", type=int, choices=(4700, 5100), default=4700)
    args = parser.parse_args()
    build(args.profile, args.device_index, args.r2_ohm)
