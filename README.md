# Life Display

Firmware for an always-on e-ink dashboard: an ESP32 driving a 7.5" 800×480 white/black/red e-paper panel. Its default screen is a home dashboard (a picture of the house in the current weather, the date, the next twelve hours, tomorrow and the top headlines, from `GET /home` and `GET /weather/scene`); it also has full weather, news and calendar views.

The data comes from a small AWS backend in the companion repo, `life-display-api`. The ESP32 never talks to third-party services directly.

## Views

| View | Shows | Endpoint |
|------|-------|----------|
| Weather | The current conditions with a wind dial, the sun's path and the moon; a 24-hour chart of temperature, chance of rain and gusts with the night shaded; seven days on one temperature scale; and a band for an official weather alert | `GET /weather` |
| Calendar | Today's date in large figures, the next holidays and moon phase, and six weeks with holidays and moon phases marked. Only the date is fetched; the rest is worked out on the device | `GET /time` |
| News | Up to twelve stories from chosen outlets on one screen, grouped by topic | `GET /news` |

Each view has its own button: home, weather, news, calendar, left to right. Pressing the button of the view already on screen refreshes it.

## Hardware

- Waveshare e-Paper ESP32 Driver Board Rev 3 (ESP32-WROOM-32E)
- 7.5" three-colour e-paper panel (driven as `GxEPD2_750c_Z08`)
- Four push buttons on GPIO 32, 33, 4 and 16

See [docs/WIRING.md](docs/WIRING.md) for the wiring and how to check it.

## Building and flashing

Needs [PlatformIO](https://platformio.org/) and, for the secrets step, the AWS CLI.

```powershell
.\scripts\gen-secrets.ps1
pio run
pio run --target upload
pio device monitor
```

`gen-secrets.ps1` writes `src/config/secrets.h` (WiFi credentials, API URL, API key) from AWS SSM Parameter Store. That file is git-ignored and can be regenerated at any time. To build without AWS access, copy `src/config/secrets.h.template` to `src/config/secrets.h` and fill it in.

If `pio` is not on your PATH, it is at `~\.platformio\penv\Scripts\pio.exe`.

## CI

Every pull request and every push to `main` runs the unit tests, compiles the firmware (normal and calibration builds) and renders the screens in GitHub Actions (`.github/workflows/ci.yml`), using the template's placeholder secrets. `main` requires that build to pass. There is no automatic deploy: firmware reaches the device over USB.

## Layout

```
src/main.cpp          setup, what each button does, main loop
src/config/           pins, settings (quiet hours), secrets
src/views/            one header per view, plus the view router
src/input/            reading the buttons
src/network/          fetching JSON from the API over WiFi
src/util/             local time conversion, the device clock, the redraw rules, dithered shades
src/tools/            calibration mode, only in the calibration build
src/fonts/            large digits for the calendar, made by tools/fonts
src/icons/            weather and UI icon bitmaps (24, 36 and 64 px)
test/                 host-side unit tests
sim/                  screen simulator: draws the views to PNG files
scripts/              gen-secrets.ps1
tools/                panel calibration with a webcam, and the large digits' generator
docs/                 wiring, panel notes, the measured shade palette
```

## Refresh and time

The view on screen fetches fresh data by itself: home and weather every 30 minutes, news and the calendar every hour. A full refresh of this panel takes about 20 seconds and flashes, so the screen is redrawn only when there is something new to show:

- **Nothing changed:** if the fresh data is the same as what is on screen, the screen is left alone. Home, news and the calendar can tell; weather always redraws. An unchanged screen is still redrawn after two hours, or after a day for the calendar.
- **Quiet hours:** from 11 PM to 6 AM nothing is fetched or redrawn. The buttons still work. Change the hours in `src/config/settings.h`; set both to the same hour to turn this off.
- **Failed fetch:** a request that gets no answer, or a gateway error, is tried up to three times in a row. If it still fails, the screen keeps what it was showing and the device tries again 5 minutes later. Once the data is two refresh intervals old, the screen is redrawn once with a "No update since 2:01 PM" notice in a black box, which clears on the next good fetch.
- **No data at all:** a view that has never managed to fetch says "Can't get data right now".

The device has no clock chip and makes no time request. Every API response carries the server's time; `src/util/Clock.h` sets the clock from it and counts on from there.

Timestamps from the API are UTC. `src/util/LocalTime.h` converts them to US Central time, daylight saving included. To use another timezone, change `LOCAL_TIMEZONE` there to that zone's POSIX TZ rule.

## Screen simulator

`sim/` draws the screens on a computer, without the board, and writes them as PNG files:

```powershell
python sim/render.py
python sim/render.py --live
```

The first uses the sample data in `sim/fixtures`; `--live` fetches today's data from the real API using `src/config/secrets.h`. Images land in `sim/out/`. Run `pio run -e esp32dev` once first, because the simulator compiles against the libraries that build downloads. It needs a C++ compiler: g++ or clang++, or Visual Studio's C++ tools on Windows. PlatformIO's own Python works if none is on your PATH: `~\.platformio\penv\Scripts\python.exe`.

What is real and what is a stand-in:

- **Real:** the view code in `src/views`, the Adafruit GFX library (the same version the firmware links) and ArduinoJson. Text, fonts, lines and icons are computed by the same code as on the device.
- **Stand-in:** WiFi, the HTTP client, and the display class. The display stand-in follows GxEPD2's rules for each pixel: black, white and red are kept, other colours become white, and the screen is drawn in four pages.
- **Not modelled:** the panel itself. Refresh time, ghosting, and how the inks look in real light only show on the hardware.

Besides the normal screens, it draws each view with its out-of-date notice (`home-stale.png` and so on), the no-data screen (`no-data.png`), home and weather with a weather alert in force (`home-alert.png`, `weather-alert.png`, from `sim/fixtures/alert`), the home view at night (`home-night.png`), and the plain header it falls back to when the picture cannot be fetched (`home-no-scene.png`).

CI renders the sample screens on every pull request and attaches them to the run as the `screens` artifact.

## Tests

```powershell
pio test -e native
```

These run on the computer, not the board, and need a C++ compiler on it. CI runs them on every pull request.

## Known gaps

- No deep sleep, so it is USB-powered only for now.

## More

- `DEV_CONTEXT.md`: history and non-obvious background
- `docs/PANEL_NOTES.md`: what has been measured about the panel: refresh time, why partial redraws are not used, and the 153 dithered shades in `src/util/Shade.h`
- `tools/panel-calibration/README.md`: how to measure the shades again with a webcam, and how to show any picture on the panel
- `docs/ICON_GUIDE.md` and `docs/IMAGE2CPP_TROUBLESHOOTING.md`: older notes on converting icon images to bitmap arrays. The icons in use are in `src/icons`.
