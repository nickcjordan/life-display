# Panel notes

What has been measured about the display itself: the 7.5" three-ink panel (GDEW075Z08, UC8179 controller) driven by GxEPD2 1.6.9. These are results from this one panel on a desk, photographed with a webcam, on 2026-12-29. Treat the numbers as a guide, not a specification.

## Refresh time

A full refresh takes 18 to 19 seconds. About one in four takes 30 seconds instead, mostly among the first few refreshes after the board starts. What is on screen does not decide which it is, and the cause is not known. Ordinary screens come out right at either length. The driver's 20 second limit used to cut the long ones short, which is why `main.cpp` raises it (`DISPLAY_BUSY_TIMEOUT_MS`).

## Redrawing only part of the screen

The firmware always redraws the whole screen. Redrawing only the part that changed was tried and is not used. The reasons:

- **It saves no time.** A partial redraw takes 18.3 seconds whatever its size, the same as a full one. This panel has no fast partial update.
- **The stock driver damages the rest of the screen.** With GxEPD2 as shipped, one partial redraw fades black to pale grey and wipes red everywhere outside the redrawn rows.
- **The best setting still leaves a haze.** Sending the partial-window command with its scan bit set (the last byte of command `0x90` as 1 where GxEPD2 sends 0) and redrawing full-width bands keeps black and red outside the band intact. But the white outside the band gets slightly darker and pinker with every pass. One pass is hard to see; three passes are obvious. Only a full redraw clears it.
- **No controller setting removes the haze.** Every border option of command `0x50` was tried with both scan settings. The high-impedance border made no difference. The "border waveform" options tint the whole screen pink and never finish. The table below has the detail.

| Scan bit | Border setting (`0x50` first byte) | Result outside the redrawn band |
|---|---|---|
| 0 (stock) | `0x11` stock, `0x91`, `0xB1` | Black and red wiped to pale grey in one pass |
| 1 | `0x11` stock, `0x01`, `0x21` | Black and red kept; white picks up a faint haze each pass |
| 1 | `0x91` high impedance | Same haze as the stock border |
| 1 | `0x31`, `0xB1` border waveform | Even pink tint everywhere; the redraw runs until the driver's time limit and leaves the band half drawn |

So a partial redraw would trade a full-screen flash for a band-sized flash of the same length, plus a haze that needs a full redraw every few updates anyway. Trying it again would need a patched copy of the driver, since GxEPD2 has no setting for the scan bit.

## Shades by dithering

The panel shows only white, black or red at each pixel, but a fine pattern of two or three inks reads as a flat shade from normal viewing distance. `src/util/Shade.h` draws these patterns: a shade is a number of sixteenths of black and of red, with white as the rest, which gives 153 shades. They are drawn with an ordinary full refresh, and the simulator draws exactly the same pixels.

All 153 were drawn on the panel and measured. The results are in `docs/palette/`:

- `palette.json`: the measured colour of every shade, relative to the panel's own white and black.
- `palette.png`: those measured colours as a chart. Black parts grow downwards, red parts to the right.
- `photo-patches.jpg` and `photo-labelled.jpg`: the panel itself showing the shades.

What the measurements show:

- **Reds and pinks are dependable.** Within one session the same mix measured the same, to within 0.02 of the white-to-black range, on every chart and after every previous screen.
- **Greys are dependable to about 0.05** when the shaded areas are separate patches or stripes on a mostly white screen, which is how a dashboard would use them. Drawing over a previously black screen gives slightly darker greys than drawing over a white one.
- **The measurement itself is good to about 0.05.** Two complete runs with different camera settings differed by 0.045 on average and 0.075 at worst. `palette.json` is the second run.
- **Greys are not even steps.** Half black and half white reflects 35 to 40% of the light, not 50%, and the darkest quarter of the range is crowded together. Use the table, not the fraction.
- **Covering the whole screen in pattern weakens the black.** When every part of the screen was dithered and much of it red, the same grey patterns came out far lighter (half black measured about 70% where separate patches gave 35 to 40%) and changed with the previous screen. A photograph-like image dithered across the full screen would need its own measurements under those conditions. `FULL` in the calibration build draws that case. A later test did not repeat this: see Whole-screen pictures below.
- **Solid areas are unaffected.** Solid black and solid red measured the same everywhere.

Measured brightness of the greys (1.00 is the panel's white, 0.00 its black):

| Parts of ink out of 16 | 0 | 2 | 4 | 6 | 8 | 10 | 12 | 14 | 16 |
|---|---|---|---|---|---|---|---|---|---|
| Black on white (grey) | 0.99 | 0.83 | 0.71 | 0.51 | 0.34 | 0.22 | 0.11 | 0.04 | 0.00 |
| Red on white (pink): green light reflected | 0.99 | 0.84 | 0.72 | 0.52 | 0.37 | 0.23 | 0.11 | 0.04 | 0.01 |

The pink row gives the green light reflected, which is what makes a pink look lighter or darker; red ink reflects about 60% of the red light however much of it there is.

For anything that has to be read, tell shades apart by how light or dark they are, not by pink against grey: a pink and a grey of the same brightness are hard to tell apart for red-green colour-blind eyes. Pink is safe as decoration.

## Whole-screen pictures

The calibration build can receive a whole 800 x 480 picture over USB and draw it, and `tools/panel-calibration/show_image.py` turns any picture file into the three inks and sends it. Photos of the panel showing eight test pictures are in `docs/images/panel/`.

Six ways of turning tones into ink pixels were compared by drawing black-to-white and red-to-white ramps across the full screen with each and photographing them. The measurements are in `docs/palette/ramps.json`.

- **Every method gave smooth, in-order ramps**, and solid black reached full strength. The weak blacks seen on the edge-to-edge shade chart did not happen, including on a ramp that mixed black with a quarter red.
- **The previous screen made no difference.** Ramps drawn over a white screen and over a black screen measured within 0.01 of each other.
- **Blue-noise screening and error diffusion look smoothest.** Neither shows a repeating pattern. Error diffusion is a little sharper and suits photographs; blue noise is steadier in flat areas.
- **The 4 x 4 pattern in `Shade.h` shows steps** when black and red are mixed in one area, because it has only 16 levels. It is still the right choice for flat fills drawn by the firmware.
- **Round-dot screens work** and give a deliberate newspaper look, but mixed black and red on one dot screen reads less red than the same amounts scattered.
- **Tones are closer to even steps than the patch chart suggested.** Half black measured 0.43 to 0.47 in these ramps against 0.34 to 0.40 on the patch chart a day earlier. The camera settings differed between the two sessions, so part of that gap is the measurement.
- **A picture still takes one normal full refresh**, 19 to 31 seconds.

The tone curve in `show_image.py` uses these ramps. Applied at full strength it made drawn scenes look heavy in the photos, so the tool applies half of it by default; photographs looked right at full strength.

One upload in about twenty got no answer from the board after the picture was sent. The cause is not known; sending again worked.

## Measuring again

`tools/panel-calibration/` has the scripts and the instructions. The calibration build of the firmware (`pio run -e calibration`) draws the charts on command.
