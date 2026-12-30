"""Draw the calibration charts on the panel and photograph each one.

The board must be running the calibration build (pio run -e calibration -t upload) and a
webcam must see the whole panel, or at least everything but its bottom right corner.

    python capture.py --port COM7 --camera 1 --out shots

Writes geometry.jpg, black.jpg, white.jpg, patches-after-white.jpg, patches-after-black.jpg
and labelled.jpg into the output folder. measure.py turns those into the palette.

Focus, exposure and white balance are fixed for the whole run, so the photos can be
compared, and handed back to the camera's automatic control at the end.
"""
import argparse
import os
import sys
import time

import cv2
import numpy as np
import serial

from panel import SCALE, find_panel, flatten

parser = argparse.ArgumentParser()
parser.add_argument("--port", required=True, help="serial port of the board, for example COM7")
parser.add_argument("--camera", type=int, default=0, help="camera number")
parser.add_argument("--out", required=True, help="folder for the photos")
args = parser.parse_args()
os.makedirs(args.out, exist_ok=True)

# ---- board -----------------------------------------------------------------
board = serial.Serial()
board.port, board.baudrate, board.timeout = args.port, 115200, 0.2
board.dtr = False
board.rts = False
board.open()
board.rts = True  # pulse reset
time.sleep(0.15)
board.rts = False


def wait_for(token, seconds):
    text, end = b"", time.time() + seconds
    while time.time() < end:
        text += board.read(4096)
        for line in text.decode("utf-8", errors="replace").splitlines():
            if line.startswith(token):
                return line
    return None


def draw(command):
    board.reset_input_buffer()
    board.write((command + "\n").encode())
    reply = wait_for("DONE", 120)
    if reply is None:
        sys.exit(f"the board did not finish {command}")
    print(reply)
    time.sleep(1.0)


if not wait_for("CALIBRATION READY", 20):
    sys.exit("the board did not report CALIBRATION READY; is the calibration build flashed?")

# ---- camera ----------------------------------------------------------------
backend = cv2.CAP_DSHOW if os.name == "nt" else cv2.CAP_ANY
camera = cv2.VideoCapture(args.camera, backend)
camera.set(cv2.CAP_PROP_FOURCC, cv2.VideoWriter_fourcc(*"MJPG"))
camera.set(cv2.CAP_PROP_FRAME_WIDTH, 1920)
camera.set(cv2.CAP_PROP_FRAME_HEIGHT, 1080)


def frames(seconds):
    got, end = [], time.time() + seconds
    while time.time() < end:
        ok, frame = camera.read()
        if ok and frame is not None:
            got.append(frame)
    if not got:
        sys.exit("the camera gave no frames; is another program using it?")
    return got


def restore_camera():
    camera.set(cv2.CAP_PROP_AUTOFOCUS, 1)
    camera.set(cv2.CAP_PROP_AUTO_WB, 1)
    camera.set(cv2.CAP_PROP_AUTO_EXPOSURE, 0.75)  # DirectShow's value for "automatic"
    frames(1.0)
    camera.release()


def shoot(name):
    # Averaging a few frames removes most of the sensor noise.
    average = np.mean(np.stack(frames(4.0)[-8:]).astype("float32"), axis=0).astype("uint8")
    cv2.imwrite(os.path.join(args.out, name + ".jpg"), average, [cv2.IMWRITE_JPEG_QUALITY, 95])
    print("photo:", name)
    return average


try:
    draw("G")
    # Fix the white balance where automatic control settled, then find the sharpest focus on
    # the panel itself (the camera's autofocus tends to drift to whatever is behind it).
    frames(3.0)
    camera.set(cv2.CAP_PROP_AUTO_WB, 0)
    camera.set(cv2.CAP_PROP_WB_TEMPERATURE, camera.get(cv2.CAP_PROP_WB_TEMPERATURE))
    transform, _ = find_panel(frames(0.5)[-1])
    camera.set(cv2.CAP_PROP_AUTOFOCUS, 0)
    best = (-1.0, 0)
    for focus in range(0, 131, 5):
        camera.set(cv2.CAP_PROP_FOCUS, focus)
        flat = cv2.cvtColor(flatten(frames(0.7)[-1], transform), cv2.COLOR_BGR2GRAY)
        sharpness = cv2.Laplacian(flat[:300 * SCALE], cv2.CV_64F).var()
        best = max(best, (sharpness, focus))
    camera.set(cv2.CAP_PROP_FOCUS, best[1])
    # The longest exposure that keeps the panel's white well below the top of the scale.
    chosen = None
    for exposure in range(-9, 0):
        camera.set(cv2.CAP_PROP_EXPOSURE, exposure)
        flat = flatten(frames(1.5)[-1], transform)
        white = flat[160 * SCALE:192 * SCALE, 300 * SCALE:740 * SCALE]
        if np.percentile(white, 99.9) > 200:
            break
        chosen = exposure
    if chosen is None:
        sys.exit("the panel is too bright for the camera even at its shortest exposure")
    camera.set(cv2.CAP_PROP_EXPOSURE, chosen)
    print(f"camera fixed at focus {best[1]}, exposure {chosen}")
    frames(1.5)

    shoot("geometry")
    draw("K")
    shoot("black")
    draw("W")
    shoot("white")
    draw("T16")
    shoot("patches-after-white")
    draw("K")
    draw("T16")
    shoot("patches-after-black")
    draw("W")
    draw("P8")
    shoot("labelled")
finally:
    restore_camera()
    board.close()
