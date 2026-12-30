# Wiring

What the firmware expects, taken from `src/config/pins.h` and `src/main.cpp`. If a wire has moved while the board was in a drawer, this is what to check it against.

Earlier write-ups, since removed from the repo, described a single button on GPIO 34 and different display pins. This file matches the code.

## Parts

- Waveshare "e-Paper ESP32 Driver Board Rev 3" (ESP32-WROOM-32E). `image0 (7).jpeg` in the repo root is a photo of it.
- 7.5" 800×480 e-paper panel, white with black and red ink.
- Four momentary push buttons: on a breadboard for now, in the case's button bar later.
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

Each view has its own button. They are numbered left to right along the top of the case, as seen from the front.

| Button | GPIO | Other leg | Shows |
|--------|------|-----------|-------|
| 1 | 32 | GND | Home |
| 2 | 33 | GND | Weather |
| 3 | 4 | GND | News |
| 4 | 16 | GND | Time |

```
GPIO 32 ──── button 1 ──── GND
GPIO 33 ──── button 2 ──── GND
GPIO 4  ──── button 3 ──── GND
GPIO 16 ──── button 4 ──── GND
```

Pressing the button of the view already on screen turns the page on the news, and on the other views fetches fresh data and redraws.

A button pressed while the screen is redrawing (about 20 seconds) is not lost: the firmware acts on it when the redraw finishes. If several were pressed, the last one wins. Pressing the same view's button again during its own redraw does nothing.

The pins are set in `src/config/pins.h`, and what each button does is the `BUTTONS` list in `src/main.cpp`. A button that is not wired does nothing, so two buttons on 32 and 33 still work as Home and Weather.

Notes:

- A four-leg tactile button has two pairs of legs that are already joined inside. Wire across the button diagonally, or across the two legs that are not on the same side, so that pressing it is what closes the circuit.
- All the buttons can share one ground wire back to any GND pin on the board.
- If an external pull-up resistor to 3.3V from an earlier build is still on the breadboard, it is harmless and can stay.
- Find each pin by the number printed next to it on the board. GPIO 4 and GPIO 16 were chosen from the ESP32's free pins and have not been checked against this board's labels; if either is missing from the header, pick another free pin and change `pins.h` to match. Do not use the display's pins above, or 0, 2, 5, 12 or 34 to 39.

## Checking it

Open the serial monitor at 115200 baud and reset the board. During startup the firmware prints the state of each button pin:

```
Button 1 (GPIO 32, home): HIGH - not pressed
Button 2 (GPIO 33, weather): HIGH - not pressed
Button 3 (GPIO 4, news): HIGH - not pressed
Button 4 (GPIO 16, time): HIGH - not pressed
```

- `HIGH - not pressed` for all four means the wiring is plausible. A pin with no button on it also reads HIGH.
- `LOW - PRESSED!` with nothing pressed means that pin is shorted to ground: the button is wired across its joined legs, or a wire is in the wrong row. The firmware ignores that button until the pin goes high again.
- Each press is logged, for example `=== Button 3 pressed: showing news ===`.
- The firmware drives GPIO 2 high while a button press is being handled, which lights the LED on boards that have one on that pin.

## Power

USB-C only for now. Battery power is planned for later and will need deep sleep in the firmware first.
