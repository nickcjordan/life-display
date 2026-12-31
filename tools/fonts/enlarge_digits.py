#!/usr/bin/env python3
"""Makes src/fonts/BigDigits.h: the digits of FreeSansBold24pt7b, enlarged.

    python tools/fonts/enlarge_digits.py

Adafruit GFX's largest font is 24 pt, and its own text scaling turns every
pixel into a block. This enlarges the digits and smooths their outlines
instead. Needs opencv-python and numpy, and the firmware's libraries (run
`pio run -e esp32dev` once first).
"""
import os
import re

import cv2
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FONT = os.path.join(ROOT, ".pio", "libdeps", "esp32dev", "Adafruit GFX Library", "Fonts", "FreeSansBold24pt7b.h")
OUT = os.path.join(ROOT, "src", "fonts", "BigDigits.h")
SCALE = 3.5     # GFX stores a glyph's height above the baseline in a signed byte, so 127 px at most

source = open(FONT, encoding="utf-8").read()
bitmap_text, glyph_text = source.split("Glyphs[]")
bits = [int(v, 16) for v in re.findall(r"0x[0-9A-Fa-f]{2}\b", bitmap_text)]
glyphs = [tuple(map(int, g)) for g in re.findall(r"\{\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(-?\d+),\s*(-?\d+)\s*\}", glyph_text)]

data, table = [], []
for code in range(ord("0"), ord("9") + 1):
    offset, w, h, advance, dx, dy = glyphs[code - 0x20]
    small = np.zeros((h + 16, w + 16), np.float32)
    for i in range(w * h):
        if bits[offset + i // 8] & (0x80 >> (i % 8)):
            small[8 + i // w, 8 + i % w] = 1
    fine = cv2.resize(small, None, fx=14, fy=14, interpolation=cv2.INTER_NEAREST)
    fine = (cv2.GaussianBlur(fine, (0, 0), 14 * 1.7) > 0.5).astype(np.float32)
    big = cv2.resize(fine, (round(small.shape[1] * SCALE), round(small.shape[0] * SCALE)), interpolation=cv2.INTER_AREA) > 0.45
    ys, xs = np.where(big)
    left, top = xs.min(), ys.min()
    big = big[top:ys.max() + 1, left:xs.max() + 1]
    table.append((len(data), big.shape[1], big.shape[0], round(advance * SCALE),
                  round((dx - 8) * SCALE) + int(left), round((dy - 8) * SCALE) + int(top)))
    data += np.packbits(big.flatten()).tolist()

assert all(w < 256 and h < 256 and y >= -128 for _, w, h, _, _, y in table)
with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    f.write("// The digits 0 to 9, about 120 px tall. Generated from Adafruit GFX's\n"
            "// FreeSansBold24pt7b by tools/fonts/enlarge_digits.py; do not edit.\n"
            "#ifndef BIG_DIGITS_H\n#define BIG_DIGITS_H\n\n#include <Adafruit_GFX.h>\n\n"
            "const uint8_t BigDigitsBitmaps[] PROGMEM = {\n")
    for i in range(0, len(data), 16):
        f.write("    " + ", ".join("0x%02X" % b for b in data[i:i + 16]) + ",\n")
    f.write("};\n\nconst GFXglyph BigDigitsGlyphs[] PROGMEM = {\n")
    for digit, row in enumerate(table):
        f.write("    {%d, %d, %d, %d, %d, %d},  // %d\n" % (*row, digit))
    f.write("};\n\nconst GFXfont BigDigits PROGMEM = {(uint8_t*)BigDigitsBitmaps, (GFXglyph*)BigDigitsGlyphs, '0', '9', 130};\n\n#endif\n")
print("wrote", os.path.relpath(OUT, ROOT), len(data), "bytes of bitmap;", table)
