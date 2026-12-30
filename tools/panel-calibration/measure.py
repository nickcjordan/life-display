"""Turn the photos from capture.py into the measured palette.

    python measure.py --shots shots --out ../../docs/palette

Writes palette.json (every shade's measured colour), palette.png (those colours drawn as a
chart) and flattened copies of the chart photos.

Every colour is expressed between the panel's own white (1.0) and black (0.0) in linear
light, using the photos of the all-white and all-black panel. That removes uneven lighting
and reflections, and means the numbers describe the panel, not the camera's exposure.
"""
import argparse
import json
import os

import cv2
import numpy as np

from panel import SCALE, find_panel, flatten, to_linear, to_srgb

parser = argparse.ArgumentParser()
parser.add_argument("--shots", required=True, help="folder written by capture.py")
parser.add_argument("--out", required=True, help="folder for the palette files")
args = parser.parse_args()
os.makedirs(args.out, exist_ok=True)


def photo(name):
    return cv2.imread(os.path.join(args.shots, name + ".jpg"))


transform, error = find_panel(photo("geometry"))
white = to_linear(flatten(photo("white"), transform))
black = to_linear(flatten(photo("black"), transform))


def relative(name):
    return (to_linear(flatten(photo(name), transform)) - black) / np.maximum(white - black, 1e-3)


def patch(image, black_parts, red_parts):
    # The middle 24 x 12 panel pixels of the 40 x 24 patch drawn by drawPatches16().
    x, y = 50 + red_parts * 44 + 10, 2 + black_parts * 28 + 8
    pixels = image[y * SCALE:(y + 12) * SCALE, x * SCALE:(x + 24) * SCALE].reshape(-1, 3)
    return pixels.mean(axis=0)[::-1]  # red, green, blue


runs = [relative("patches-after-white"), relative("patches-after-black")]
shades = []
for black_parts in range(17):
    for red_parts in range(17 - black_parts):
        readings = np.array([patch(run, black_parts, red_parts) for run in runs])
        colour = readings.mean(axis=0)
        shades.append({
            "black": black_parts,
            "red": red_parts,
            "white": 16 - black_parts - red_parts,
            "linear": [round(float(v), 3) for v in colour],
            "srgb": [int(round(float(v) * 255)) for v in to_srgb(colour)],
            # How far the two drawings of this patch disagree: a guide to how much to trust it.
            "spread": round(float(np.abs(readings[0] - readings[1]).max()), 3),
        })

with open(os.path.join(args.out, "palette.json"), "w") as f:
    json.dump({
        "about": "Measured colour of every dithered shade (see src/util/Shade.h) on the GDEW075Z08 panel. "
                 "black, red and white are parts out of 16. linear is red, green, blue in linear light where "
                 "1 is the panel's white and 0 its black; srgb is the same colour for drawing previews. "
                 "Measured as separate patches on a white screen: see docs/PANEL_NOTES.md for the limits.",
        "geometryErrorPanelPixels": round(error, 1),
        "shades": shades,
    }, f, indent=1)

# The palette as a chart of flat colours: black parts grow downwards, red parts to the right.
cell = 46
chart = np.full((17 * cell + 44, 17 * cell + 64, 3), 255, np.uint8)
for shade in shades:
    x, y = 54 + shade["red"] * cell, 34 + shade["black"] * cell
    cv2.rectangle(chart, (x, y), (x + cell - 4, y + cell - 4), tuple(reversed(shade["srgb"])), -1)
    cv2.rectangle(chart, (x, y), (x + cell - 4, y + cell - 4), (150, 150, 150), 1)
for parts in range(0, 17, 2):
    cv2.putText(chart, f"R{parts}", (54 + parts * cell + 4, 24), cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 0, 0), 1, cv2.LINE_AA)
    cv2.putText(chart, f"K{parts}", (8, 34 + parts * cell + 28), cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 0, 0), 1, cv2.LINE_AA)
cv2.imwrite(os.path.join(args.out, "palette.png"), chart)

for source, name in (("patches-after-white", "photo-patches"), ("labelled", "photo-labelled")):
    cv2.imwrite(os.path.join(args.out, name + ".jpg"), flatten(photo(source), transform), [cv2.IMWRITE_JPEG_QUALITY, 88])

worst = max(shades, key=lambda s: s["spread"])
print(f"{len(shades)} shades measured; panel found to within {error:.1f} panel pixels")
print(f"largest disagreement between the two drawings: {worst['spread']} at black {worst['black']}, red {worst['red']}")
print("greys:", [s["linear"][1] for s in shades if s["red"] == 0])
