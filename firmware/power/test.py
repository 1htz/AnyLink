# ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。
"""Run native simulations. No board or USB access required."""
import os

from pathlib import Path

from build import NOTICE, ROOT, execute, generate, tool

SUITES = [
    ("scheduler", "scheduler", []),
    ("settings_store", "settings_store measurement_math ui_theme", []),
    ("update_service", "update_service", []),
    ("charge_trial_app", "app charge ui_theme ui_content feature_registry key_filter pin_mapping measurement_math",
     ["-DEL_CHARGE_GUARD_TEST=1", "-DEL_TRIAL_3S=1", "-DFEATURE_MASK=0x420", "-DEL_MENU_ORDER=7,2"]),
    ("keys", "key_filter", []),
    ("measurement", "measurement_math", []),
    ("power_service", "power_service", []),
    ("pd_policy", "usbpd_policy", ["-DUSBPD_POLICY_TEST"]),
    ("pd_state", "usbpd_sink usbpd_policy", []),
    ("charge", "charge charge_bench", []),
    ("charge_loop", "charge power_service usbpd_sink usbpd_policy", []),
    ("charge_sampling", "measurement measurement_math", ["-DFEATURE_MASK=0x420"]),
    ("charge_safety", "charge power_service usbpd_sink usbpd_policy key_filter measurement_math",
     ["-DEL_CHARGE_GUARD_TEST=1", "-DEL_TRIAL_3S=1", "-DFEATURE_MASK=0x420"]),
]


def test():
    print(NOTICE, flush=True)
    os.chdir(ROOT)
    cc = os.environ.get("HOST_CC", "cc")
    compiler = [cc, "cc"] if Path(cc).stem == "zig" else [cc]
    out = Path("build/tests")
    out.mkdir(parents=True, exist_ok=True)

    def run(name, modules, flags):
        exe = out / (name + (".exe" if os.name == "nt" else ""))
        sources = [f"src/{module}.c" for module in modules.split()]
        print(f"Testing {name}", flush=True)
        execute([*compiler, "-Isrc", *flags, f"tests/test_{name}.c", *sources, "-o", exe])
        execute([exe])

    for suite in SUITES:
        run(*suite)
    legacy = {"measurement", "settings_store", "charge_trial_app", "charge_sampling"}
    for name, modules, flags in SUITES:
        if name in legacy:
            run(name, modules, flags + ["-DBOARD_CURRENT_INPUT_OHM=5100u"])
    for mask in (0xC60, 0x420):
        generate(out / "ui_glyphs.h", tool("gcc"), mask)
        run("ui_raster", "ui_scene ui_content ui_theme feature_registry ui_skin_volcano",
            [f"-I{out}", "-DUI_RASTER_TEST", "-DEL_CHARGE_GUARD_TEST=1", f"-DFEATURE_MASK={mask}"])
    print(f"All {len(SUITES) + len(legacy) + 2} checks passed.")


if __name__ == "__main__":
    test()
