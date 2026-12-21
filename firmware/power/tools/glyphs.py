# ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。
"""Build the Volcano glyph and icon tables from the enabled UI text."""
import gzip
import json
import re
import subprocess
from pathlib import Path

NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)


def generate(output, gcc, mask):
    codes = set(map(ord, "0123456789.VAkHzm% /-+_?"))
    for name in ("ui_content", "ui_theme", "ui_skin_volcano"):
        text = subprocess.check_output([
            gcc, "-E", "-P", "-Isrc", "-DEL_CHARGE_GUARD_TEST=1",
            f"-DFEATURE_MASK={mask}", f"src/{name}.c"
        ], creationflags=NO_WINDOW).decode("utf8")
        for literal in re.findall(r'"([^"\n]*)"', text):
            if not literal.endswith(".h"):
                codes.update(ord(c) for c in literal if ord(c) >= 32)

    font = {}
    with gzip.open("vendor/fonts/unifont-16.0.04/unifont-16.0.04.hex.gz", "rt") as lines:
        for line in lines:
            key, data = line.split(":")
            if int(key, 16) in codes:
                font[int(key, 16)] = bytes.fromhex(data)

    blob = bytearray()
    glyphs, icons = [], []
    # Low two bits of an aligned offset encode 8x16, 16x16, icon or absent.
    for code in sorted(codes):
        data = font[code]
        if len(data) not in (16, 32):
            raise ValueError(f"Unsupported glyph U+{code:04X}")
        glyphs.append((code, len(blob) | (len(data) == 32)))
        blob.extend(data)
    art = json.loads(Path("tools/icons.json").read_text())
    for menu in range(12):
        if menu in (2, 7) or (menu == 3 and mask & 0x40):
            icons.append((menu, len(blob) | 2))
            blob.extend(art[str(menu)])
        else:
            icons.append((menu, 3))
    if len(blob) >= 65536:
        raise ValueError("Bitmap offsets overflow uint16_t")

    with output.open("w", encoding="ascii") as out:
        out.write("""/* EL Pixel 16, see vendor/fonts for license and source. */
#include <stdint.h>
typedef struct {uint16_t code,packed;} ui_glyph_t;
static unsigned glyph_w(const ui_glyph_t *g){unsigned k=g->packed&3u;return k==3?0:8u<<k;}
static unsigned glyph_h(const ui_glyph_t *g){unsigned k=g->packed&3u;return k==3?0:k==2?32u:16u;}
static unsigned glyph_bpp(const ui_glyph_t *g){unsigned k=g->packed&3u;return k==3?0:k==2?2u:1u;}
static unsigned glyph_offset(const ui_glyph_t *g){return g->packed&~3u;}
static const uint8_t ui_bitmap_data[]={
""")
        for i in range(0, len(blob), 32):
            print(",".join(map(str, blob[i:i+32])) + ",", file=out)
        print("};", file=out)
        for name, table in [("ui_font_1", glyphs), ("ui_icons", icons)]:
            print("static const ui_glyph_t " + name + "[]={", file=out)
            for key, packed in table:
                print("{%d,%d}," % (key, packed), file=out)
            print("};", file=out)
        print("static const ui_glyph_t *const ui_fonts[6]={0,ui_font_1,0,0,0,0};", file=out)
        print(f"#define UI_FONT_COUNT {len(glyphs)}u", file=out)
