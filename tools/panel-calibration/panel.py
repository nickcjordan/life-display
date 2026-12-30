"""Shared by capture.py and measure.py: find the panel in a photo and flatten it."""
import cv2
import numpy as np

SCALE = 2  # flattened photos are 1600 x 960: two photo pixels for each panel pixel

# The three red blocks of the geometry chart (command G), in panel pixels: x0, y0, x1, y1.
# They are drawn by drawGeometry() in src/tools/PanelCalibration.h.
RED_BLOCKS = [(170, 60, 280, 150), (670, 214, 780, 266), (170, 360, 280, 450)]


def find_panel(photo):
    """Returns the transform from photo pixels to flattened panel pixels, and its worst error in panel pixels."""
    hsv = cv2.cvtColor(photo, cv2.COLOR_BGR2HSV)
    red = cv2.inRange(hsv, (0, 110, 90), (10, 255, 255)) | cv2.inRange(hsv, (170, 110, 90), (180, 255, 255))
    red = cv2.morphologyEx(red, cv2.MORPH_OPEN, np.ones((5, 5), np.uint8))
    contours, _ = cv2.findContours(red, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    quads = []
    for contour in sorted(contours, key=cv2.contourArea, reverse=True)[:3]:
        approx = cv2.approxPolyDP(contour, 0.03 * cv2.arcLength(contour, True), True)
        if len(approx) != 4:
            approx = cv2.boxPoints(cv2.minAreaRect(contour)).reshape(-1, 1, 2)
        pts = approx.reshape(4, 2).astype("float32")
        total, diff = pts.sum(axis=1), pts[:, 0] - pts[:, 1]
        quads.append(np.array([pts[total.argmin()], pts[diff.argmax()], pts[total.argmax()], pts[diff.argmin()]]))
    if len(quads) != 3:
        raise SystemExit(f"found {len(quads)} red blocks in the geometry photo, expected 3")
    quads.sort(key=lambda q: q[:, 1].mean())  # top, middle, bottom as they appear in the photo
    src = np.concatenate(quads)
    dst = np.concatenate([np.array([[x0, y0], [x1, y0], [x1, y1], [x0, y1]], dtype="float32") * SCALE
                          for x0, y0, x1, y1 in RED_BLOCKS])
    transform, _ = cv2.findHomography(src, dst)
    error = np.abs(cv2.perspectiveTransform(src.reshape(-1, 1, 2), transform).reshape(-1, 2) - dst).max()
    return transform, float(error) / SCALE


def flatten(photo, transform):
    return cv2.warpPerspective(photo, transform, (800 * SCALE, 480 * SCALE))


def to_linear(image_8bit):
    v = image_8bit.astype("float32") / 255.0
    return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)


def to_srgb(linear):
    v = np.clip(linear, 0, 1)
    return np.where(v <= 0.0031308, v * 12.92, 1.055 * v ** (1 / 2.4) - 0.055)
