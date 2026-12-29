# Wiring

What the firmware expects, taken from `src/config/pins.h` and `src/main.cpp`. If a wire has moved while the board was in a drawer, this is what to check it against.

Older write-ups in this repo (`PROJECT_SPEC.md`, `PHASE1_COMPLETE.md`, `README_ESP32.md`) describe a single button on GPIO 34 and different display pins. Those are out of date. This file matches the code.

## Parts

- Waveshare "e-Paper ESP32 Driver Board Rev 3" (ESP32-WROOM-32E). `image0 (7).jpeg` in the repo root is a photo of it.
- 7.5" 800×480 e-paper panel, white with black and red ink.
- Two momentary push buttons on a breadboard.
- USB-C cable for power and flashing.

## Display

The panel connects to the driver board with the flat ribbon cable only. There are no jumper wires for the display.

- Seat the ribbon fully in the board's connector and close the latch. A ribbon that has worked loose is the most likely fault after storage.
- The panel's blue stiffener tab faces up, as in the photo.
- The board routes the display to these ESP32 pins internally, so nothing else may be wired to them:

| Signal | GPIO |
|--------|------|
| CS | 15 |
| DC | 27 |
| RST | 26 |
| BUSY | 25 |
| MOSI (DIN) | 14 |
| SCLK (CLK) | 13 |

The board has a small two-position switch next to the EN button. The firmware does not control it, and nothing in this repo records which position was in use. Leave it as it is; compare with the photo if it may have been knocked.

## Buttons

Each button connects one GPIO to ground. The firmware turns on the ESP32's internal pull-up resistors, so no external resistors are needed.

| Button | GPIO | Other leg | What it does |
|--------|------|-----------|--------------|
| 1 | 32 | GND | Cycle to the next view (weather, time, news) |
| 2 | 33 | GND | Jump straight to the news view |

```
GPIO 32 ──── button 1 ──── GND
GPIO 33 ──── button 2 ──── GND
```

Notes:

- A four-leg tactile button has two pairs of legs that are already joined inside. Wire across the button diagonally, or across the two legs that are not on the same side, so that pressing it is what closes the circuit.
- Both buttons can share one ground wire back to any GND pin on the board.
- If an external pull-up resistor to 3.3V from an earlier build is still on the breadboard, it is harmless and can stay.

## Checking it

Open the serial monitor at 115200 baud and reset the board. During startup the firmware prints the state of each button pin:

```
Button 1 pin initial state: 1 (HIGH - not pressed)
Button 2 pin initial state: 1 (HIGH - not pressed)
```

- `HIGH - not pressed` for both means the wiring is plausible.
- `LOW - PRESSED!` with nothing pressed means that pin is shorted to ground: the button is wired across its joined legs, or a wire is in the wrong row. The firmware disables that button until the next reset.
- The firmware drives GPIO 2 high while a button press is being handled, which lights the LED on boards that have one on that pin.

## Power

USB-C only for now. Battery power is planned for later and will need deep sleep in the firmware first.
