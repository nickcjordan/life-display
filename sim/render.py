#!/usr/bin/env python3
"""Render the firmware's screens to PNG files on a computer, without the board.

    python sim/render.py            # sample data from sim/fixtures
    python sim/render.py --live     # today's data from the real API

Builds sim/main.cpp against the firmware's own view code and the same
Adafruit GFX and ArduinoJson libraries the firmware uses, runs it, and writes
one PNG per screen to sim/out/.

Needs the firmware's libraries, so run `pio run -e esp32dev` once first, and a
C++ compiler: g++ or clang++ on PATH (or $CXX), or Visual Studio's C++ tools
on Windows.
"""
import argparse
import glob
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import urllib.request
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIBDEPS = os.path.join(ROOT, ".pio", "libdeps", "esp32dev")
BUILD = os.path.join(ROOT, ".pio", "sim")
SECRETS = os.path.join(ROOT, "src", "config", "secrets.h")
ENDPOINTS = ("home", "weather", "time", "news")

# Same JSON number settings as platformio.ini, so values parse identically.
DEFINES = [
    "ARDUINO=10819",
    "ARDUINOJSON_USE_LONG_LONG=0",
    "ARDUINOJSON_USE_DOUBLE=0",
    "ARDUINOJSON_ENABLE_ARDUINO_STRING=1",
    "ARDUINOJSON_ENABLE_ARDUINO_STREAM=0",
    "ARDUINOJSON_ENABLE_ARDUINO_PRINT=0",
    "ARDUINOJSON_ENABLE_PROGMEM=0",
    "ARDUINOJSON_ENABLE_STD_STRING=0",
    "ARDUINOJSON_ENABLE_STD_STREAM=0",
    "_CRT_SECURE_NO_WARNINGS",
    "_CRT_NONSTDC_NO_WARNINGS",
]


def fail(message):
    sys.exit("render.py: " + message)


def library_version(path):
    try:
        with open(os.path.join(path, "library.properties"), encoding="utf-8") as f:
            match = re.search(r"^version=(\S+)", f.read(), re.M)
            return match.group(1) if match else "?"
    except OSError:
        return "?"


def find_gfx():
    """The Adafruit GFX copy the firmware was actually linked against."""
    built = glob.glob(os.path.join(ROOT, ".pio", "build", "esp32dev", "lib*", "Adafruit GFX Library*"))
    candidates = [os.path.join(LIBDEPS, os.path.basename(p)) for p in built if os.path.isdir(p)]
    candidates += sorted(glob.glob(os.path.join(LIBDEPS, "Adafruit GFX Library*")))
    for path in candidates:
        if os.path.isfile(os.path.join(path, "Adafruit_GFX.cpp")):
            return path
    fail("Adafruit GFX not found. Run `pio run -e esp32dev` first.")


def msvc_environment():
    """(environment, path to cl.exe) for Visual Studio's C++ tools, or None."""
    vswhere = os.path.join(
        os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"),
        "Microsoft Visual Studio", "Installer", "vswhere.exe")
    if not os.path.isfile(vswhere):
        return None
    install = subprocess.run(
        [vswhere, "-products", "*", "-latest", "-property", "installationPath"],
        capture_output=True, text=True).stdout.strip()
    vcvars = os.path.join(install, "VC", "Auxiliary", "Build", "vcvars64.bat")
    if not os.path.isfile(vcvars):
        return None
    dump = subprocess.run('"{}" >nul 2>&1 && set'.format(vcvars), capture_output=True, text=True, shell=True).stdout
    env = dict(line.split("=", 1) for line in dump.splitlines() if "=" in line)
    cl = shutil.which("cl", path=env.get("PATH") or env.get("Path"))
    return (env, cl) if cl else None


def build(gfx, arduinojson):
    os.makedirs(BUILD, exist_ok=True)
    exe = os.path.join(BUILD, "sim.exe" if os.name == "nt" else "sim")
    includes = [os.path.join(ROOT, "sim", "shims"), gfx, arduinojson, os.path.join(ROOT, "src")]
    sources = [os.path.join(ROOT, "sim", "main.cpp"), os.path.join(gfx, "Adafruit_GFX.cpp")]

    compiler = os.environ.get("CXX") or shutil.which("g++") or shutil.which("clang++")
    if compiler:
        command = [compiler, "-std=c++17", "-O1", "-w"]
        command += ["-D" + d for d in DEFINES] + ["-I" + i for i in includes]
        command += sources + ["-o", exe]
        env = None
    else:
        msvc = msvc_environment() if os.name == "nt" else None
        if msvc is None:
            fail("no C++ compiler found. Install g++ or clang++, or set CXX.")
        env, cl = msvc
        command = [cl, "/nologo", "/std:c++17", "/EHsc", "/O1", "/w"]
        command += ["/D" + d for d in DEFINES] + ["/I" + i for i in includes]
        command += sources + ["/Fe:" + exe, "/Fo:" + BUILD + os.sep]

    result = subprocess.run(command, env=env, capture_output=True, text=True)
    if result.returncode != 0:
        sys.stderr.write(result.stdout + result.stderr)
        fail("the simulator did not compile")
    return exe


def fetch_live(target):
    """Download today's API responses, using the URL and key in secrets.h."""
    with open(SECRETS, encoding="utf-8") as f:
        text = f.read()
    values = dict(re.findall(r'#define\s+(API_BASE_URL|API_KEY)\s+"([^"]*)"', text))
    if len(values) != 2:
        fail("API_BASE_URL and API_KEY not found in src/config/secrets.h")
    os.makedirs(target, exist_ok=True)
    for name in ENDPOINTS:
        request = urllib.request.Request(
            values["API_BASE_URL"].rstrip("/") + "/" + name,
            headers={"x-api-key": values["API_KEY"], "User-Agent": "life-display-sim/1.0"})
        with urllib.request.urlopen(request, timeout=30) as response:
            body = response.read()
        json.loads(body)  # fail early on a non-JSON answer
        with open(os.path.join(target, name + ".json"), "wb") as f:
            f.write(body)
    # The weather scene is raw bytes, sent as such only when asked for.
    request = urllib.request.Request(
        values["API_BASE_URL"].rstrip("/") + "/weather/scene",
        headers={"x-api-key": values["API_KEY"], "User-Agent": "life-display-sim/1.0", "Accept": "application/octet-stream"})
    with urllib.request.urlopen(request, timeout=30) as response:
        with open(os.path.join(target, "scene.bin"), "wb") as f:
            f.write(response.read())


def ppm_to_png(ppm_path, png_path):
    with open(ppm_path, "rb") as f:
        data = f.read()
    header = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", data)
    width, height = int(header.group(1)), int(header.group(2))
    pixels = data[header.end():]
    stride = width * 3
    rows = b"".join(b"\x00" + pixels[y * stride:(y + 1) * stride] for y in range(height))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    with open(png_path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(rows, 9)))
        f.write(chunk(b"IEND", b""))


def main():
    parser = argparse.ArgumentParser(description="Render the firmware's screens to PNG files.")
    parser.add_argument("--live", action="store_true", help="use today's data from the real API (needs src/config/secrets.h)")
    parser.add_argument("--fixtures", default=os.path.join(ROOT, "sim", "fixtures"), help="folder with home.json, weather.json, scene.bin, time.json and news.json")
    parser.add_argument("--out", default=os.path.join(ROOT, "sim", "out"), help="folder for the PNG files")
    parser.add_argument("--quiet", action="store_true", help="hide the views' serial output")
    args = parser.parse_args()

    if not os.path.isfile(SECRETS):
        fail("src/config/secrets.h is missing. Copy src/config/secrets.h.template to it, or run scripts/gen-secrets.ps1.")
    arduinojson = os.path.join(LIBDEPS, "ArduinoJson", "src")
    if not os.path.isdir(arduinojson):
        fail("ArduinoJson not found. Run `pio run -e esp32dev` first.")
    gfx = find_gfx()

    fixtures = os.path.abspath(args.fixtures)
    if args.live:
        fixtures = os.path.join(BUILD, "live")
        fetch_live(fixtures)

    exe = build(gfx, arduinojson)

    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)
    for stale in glob.glob(os.path.join(out, "*.p[np][gm]")):
        os.remove(stale)

    run = subprocess.run([exe, fixtures, out], capture_output=True, text=True)
    if not args.quiet:
        sys.stdout.write(run.stdout)
    sys.stderr.write(run.stderr)

    images = []
    for ppm in sorted(glob.glob(os.path.join(out, "*.ppm"))):
        png = ppm[:-4] + ".png"
        ppm_to_png(ppm, png)
        os.remove(ppm)
        images.append(png)

    print("Adafruit GFX {}, data: {}".format(library_version(gfx), "live API" if args.live else os.path.relpath(fixtures, ROOT)))
    for image in images:
        print("wrote " + os.path.relpath(image, ROOT))
    if run.returncode != 0 or not images:
        fail("at least one screen had no data or was not written")


if __name__ == "__main__":
    main()
