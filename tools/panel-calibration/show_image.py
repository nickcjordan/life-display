"""Turn any picture into the panel's three inks and show it on the panel.

    python show_image.py picture.jpg                     convert, send to the board on COM7, draw
    python show_image.py picture.jpg --no-send --out p.png   only write the converted picture

The board must be running the calibration build (pio run -e calibration --target upload).

How the conversion works
  1. The picture is fitted to 800 x 480 and split into two amounts per pixel: how much black
     ink and how much red ink it should get, with white as the rest. Red ink is used only
     where the picture itself is red; every other colour becomes a grey.
  2. A tone curve, measured on the real panel (docs/palette/ramps.json), raises or lowers the
     ink amounts so the panel shows the tone that was meant.
  3. The amounts become single ink pixels, either with a blue-noise screen (even tones, no
     visible pattern), error diffusion (sharper, best for photographs) or round dots (a
     deliberate newspaper look).
A picture that is already 800 x 480 in pure white, black and red is sent unchanged.
"""
import argparse
import json
import os
import sys
import time

import cv2
import numpy as np

W, H = 800, 480
WHITE, BLACK, RED = 0, 1, 2
HERE = os.path.dirname(os.path.abspath(__file__))
RAMPS = os.path.join(HERE, "..", "..", "docs", "palette", "ramps.json")


def to_linear(v):
    return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)


# ---- screens: threshold arrays with values spread evenly over 0..1 ----------------------------

def _tile(ranks):
    t = (ranks + 0.5) / ranks.size
    return np.tile(t, (H // ranks.shape[0] + 1, W // ranks.shape[1] + 1))[:H, :W]


def blue_noise_screen(size=64, seed=1):
    """A void-and-cluster screen: every tone is an even scatter of pixels with no repeating pattern."""
    rng = np.random.default_rng(seed)
    fy, fx = np.meshgrid(np.fft.fftfreq(size), np.fft.fftfreq(size), indexing="ij")
    kernel = np.exp(-2 * (np.pi * 1.5) ** 2 * (fx ** 2 + fy ** 2))

    def energy(pattern):
        return np.real(np.fft.ifft2(np.fft.fft2(pattern.astype(float)) * kernel))

    n = size * size
    start = np.zeros(n, bool)
    start[rng.choice(n, n // 10, replace=False)] = True
    start = start.reshape(size, size)
    while True:                                        # spread the starting pixels out evenly
        tightest = np.argmax(np.where(start, energy(start), -np.inf))
        start.flat[tightest] = False
        emptiest = np.argmin(np.where(start, np.inf, energy(start)))
        start.flat[emptiest] = True
        if emptiest == tightest:
            break
    ranks = np.zeros((size, size), int)
    ones = int(start.sum())
    p = start.copy()
    for rank in range(ones - 1, -1, -1):               # remove from the tightest cluster
        i = np.argmax(np.where(p, energy(p), -np.inf))
        p.flat[i] = False
        ranks.flat[i] = rank
    p = start.copy()
    for rank in range(ones, n):                        # add to the largest void
        i = np.argmin(np.where(p, np.inf, energy(p)))
        p.flat[i] = True
        ranks.flat[i] = rank
    return _tile(ranks)


def dot_screen(period=8):
    """Round dots on a 45 degree grid, period pixels apart."""
    y, x = np.mgrid[0:H, 0:W].astype("float64")
    spot = np.cos((x + y) * np.pi / period) + np.cos((x - y) * np.pi / period)
    ranks = (-spot).argsort(axis=None, kind="stable").argsort().reshape(spot.shape)
    return (ranks + 0.5) / spot.size


def screen_inks(black, red, threshold):
    inks = np.zeros((H, W), np.uint8)
    inks[threshold < black + red] = RED
    inks[threshold < black] = BLACK
    return inks


def diffuse_inks(black, red):
    """Floyd-Steinberg error diffusion over both ink amounts, alternating direction each row."""
    inks = np.zeros((H, W), np.uint8)
    kk, rr = black.astype(float).tolist(), red.astype(float).tolist()
    for y in range(H):
        rowk, rowr = kk[y], rr[y]
        nextk = kk[y + 1] if y + 1 < H else None
        nextr = rr[y + 1] if y + 1 < H else None
        step = 1 if y % 2 == 0 else -1
        out = inks[y]
        for x in (range(W) if step == 1 else range(W - 1, -1, -1)):
            a, b = rowk[x], rowr[x]
            white = 1.0 - a - b
            if a >= b and a >= white:
                out[x] = BLACK
                a -= 1.0
            elif b >= white:
                out[x] = RED
                b -= 1.0
            ahead, behind = x + step, x - step
            if 0 <= ahead < W:
                rowk[ahead] += a * 0.4375
                rowr[ahead] += b * 0.4375
                if nextk is not None:
                    nextk[ahead] += a * 0.0625
                    nextr[ahead] += b * 0.0625
            if nextk is not None:
                nextk[x] += a * 0.3125
                nextr[x] += b * 0.3125
                if 0 <= behind < W:
                    nextk[behind] += a * 0.1875
                    nextr[behind] += b * 0.1875
    return inks


# ---- picture to ink amounts ------------------------------------------------------------------

def fit(picture):
    """Scales and crops the picture to fill 800 x 480."""
    h, w = picture.shape[:2]
    scale = max(W / w, H / h)
    resized = cv2.resize(picture, (max(W, round(w * scale)), max(H, round(h * scale))), interpolation=cv2.INTER_AREA)
    y0, x0 = (resized.shape[0] - H) // 2, (resized.shape[1] - W) // 2
    return resized[y0:y0 + H, x0:x0 + W]


def ink_amounts(picture):
    """Black and red ink amounts (0..1) for a BGR picture of 800 x 480."""
    linear = to_linear(picture.astype("float64") / 255.0)
    b, g, r = linear[..., 0], linear[..., 1], linear[..., 2]
    light = 0.2126 * r + 0.7152 * g + 0.0722 * b
    low, high = np.percentile(light, 1), np.percentile(light, 99.5)
    light = np.clip((light - low) / max(high - low, 1e-3), 0, 1)
    redness = np.clip((r - 1.25 * np.maximum(g, b)) / np.maximum(r, 1e-3), 0, 1) * np.clip((r - 0.02) / 0.1, 0, 1)
    red = np.clip(redness * 1.6, 0, 1)
    # light is in linear light; the tone curve below expects amounts as they look, so undo that here
    looks = np.where(light <= 0.0031308, light * 12.92, 1.055 * light ** (1 / 2.4) - 0.055)
    white = np.clip(looks - 0.14 * red, 0, 1 - red)
    return 1 - white - red, red


def tone_curve(method, strength):
    """Returns a function (black, red) -> corrected amounts, from the ramps measured on the panel."""
    ramps = json.load(open(RAMPS))
    name = {"blue": "blue", "diffuse": "diffuse", "dots": "dots8"}[method]
    levels = np.arange(17) / 16.0
    grey = np.array(ramps["k-after-white"][name]).mean(axis=1)
    pink = np.array(ramps["r-after-white"][name])[:, 1]
    grey = np.minimum.accumulate(np.clip(grey / grey[0], 0, 1))
    pink = np.minimum.accumulate(np.clip(pink / pink[0], 0, 1))

    def correct(black, red):
        k = np.interp(np.clip(to_linear(1 - black), grey[-1], 1), grey[::-1], levels[::-1])
        r = np.interp(np.clip(to_linear(1 - red), pink[-1], 1), pink[::-1], levels[::-1])
        k = black + strength * (k - black)
        r = red + strength * (r - red)
        k = np.where(black >= 0.995, 1.0, np.where(black <= 0.004, 0.0, k))
        r = np.where(red >= 0.995, 1.0, np.where(red <= 0.004, 0.0, r))
        return k, np.minimum(r, 1 - k)
    return correct


def already_inks(picture):
    """The ink image if the picture is 800 x 480 in pure white, black and red; otherwise None."""
    if picture.shape[:2] != (H, W):
        return None
    b, g, r = [picture[..., i].astype(int) for i in range(3)]
    white = (b > 250) & (g > 250) & (r > 250)
    black = (b < 5) & (g < 5) & (r < 5)
    red = (b < 5) & (g < 5) & (r > 250)
    if not (white | black | red).all():
        return None
    return np.where(black, BLACK, np.where(red, RED, WHITE)).astype(np.uint8)


def convert(picture, method="blue", strength=0.5):
    ready = already_inks(picture)
    if ready is not None:
        return ready
    black, red = ink_amounts(fit(picture))
    black, red = tone_curve(method, strength)(black, red)
    if method == "diffuse":
        return diffuse_inks(black, red)
    return screen_inks(black, red, blue_noise_screen() if method == "blue" else dot_screen())


def as_picture(inks):
    out = np.full((H, W, 3), 255, np.uint8)
    out[inks == BLACK] = (0, 0, 0)
    out[inks == RED] = (0, 0, 255)
    return out


# ---- sending ---------------------------------------------------------------------------------

def send(inks, port):
    import serial
    board = serial.Serial()
    board.port, board.baudrate, board.timeout = port, 115200, 0.2
    board.dtr = False
    board.rts = False
    board.open()
    pending = b""

    def wait(token, seconds):
        nonlocal pending
        end = time.time() + seconds
        while True:
            while b"\n" in pending:
                line, pending = pending.split(b"\n", 1)
                line = line.decode("utf-8", errors="replace").strip().lstrip("\x00")
                if line.startswith(token) or line.startswith("ERROR"):
                    return line
            if time.time() > end:
                return None
            pending += board.read(4096)

    try:
        board.rts = True                               # reset the board
        time.sleep(0.15)
        board.rts = False
        if not wait("CALIBRATION READY", 20):
            sys.exit("The board did not answer. Is the calibration build on it?")
        data = np.packbits(inks == BLACK, axis=1).tobytes() + np.packbits(inks == RED, axis=1).tobytes()
        board.write(b"IMG\n")
        if not (wait("READY", 10) or "").startswith("READY"):
            sys.exit("The board did not accept the image command.")
        for at in range(0, len(data), 1000):
            board.write(data[at:at + 1000])
            if not (wait("OK", 5) or "").startswith("OK"):
                sys.exit(f"The board stopped answering at byte {at}.")
        if wait("SUM", 5) != f"SUM {sum(data)}":
            board.write(b"NO\n")
            sys.exit("The image arrived damaged; nothing was drawn.")
        board.write(b"GO\n")
        reply = wait("DONE", 120)
        if reply is None or reply.startswith("ERROR"):
            sys.exit(f"The board did not finish drawing: {reply}")
        return reply
    finally:
        board.close()


def main():
    parser = argparse.ArgumentParser(description="Show a picture on the panel in its three inks.")
    parser.add_argument("picture")
    parser.add_argument("--method", choices=["blue", "diffuse", "dots"], default="blue")
    parser.add_argument("--strength", type=float, default=0.5, help="how much of the measured tone curve to apply, 0 to 1")
    parser.add_argument("--port", default="COM7")
    parser.add_argument("--out", help="also write the converted picture here (PNG)")
    parser.add_argument("--no-send", action="store_true")
    args = parser.parse_args()
    picture = cv2.imread(args.picture)
    if picture is None:
        sys.exit(f"Could not read {args.picture}")
    inks = convert(picture, args.method, args.strength)
    shares = [round(float((inks == ink).mean()) * 100) for ink in (WHITE, BLACK, RED)]
    print(f"white {shares[0]}%, black {shares[1]}%, red {shares[2]}%")
    if args.out:
        cv2.imwrite(args.out, as_picture(inks))
    if not args.no_send:
        print(send(inks, args.port))


if __name__ == "__main__":
    main()
