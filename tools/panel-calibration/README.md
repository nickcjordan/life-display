# Panel calibration

Measures what the dithered shades in `src/util/Shade.h` really look like on the panel, by drawing charts on it and photographing them with a webcam. The results are in `docs/palette/`, and what they mean is in `docs/PANEL_NOTES.md`.

## What you need

- The board connected by USB.
- A webcam that sees the panel from the front. The bottom right corner may be out of view; nothing there is measured. Close any other program that is using the camera.
- Steady light with no strong reflection on the panel, and nothing moved during the run.
- Python with `opencv-python`, `numpy` and `pyserial`. PlatformIO's own Python works once `opencv-python` is installed into it.

## Steps

1. Flash the calibration build. The board then does nothing but draw charts on command.

   ```powershell
   pio run -e calibration -t upload
   ```

2. Draw and photograph the charts. This takes about five minutes and the panel flashes throughout.

   ```powershell
   python tools/panel-calibration/capture.py --port COM7 --camera 1 --out shots
   ```

3. Turn the photos into the palette.

   ```powershell
   python tools/panel-calibration/measure.py --shots shots --out docs/palette
   ```

4. Flash the normal firmware back.

   ```powershell
   pio run -t upload
   ```

## How it works

`capture.py` fixes the camera's focus, exposure and white balance, photographs a chart with three red blocks at known positions, then the panel all black, all white, and the shade charts. `measure.py` finds the red blocks to work out where the panel is in the photos, flattens each photo to the panel's own shape, and expresses every shade between the all-white and all-black photos. That removes uneven lighting and reflections.

The shade chart is drawn twice, once after a white screen and once after a black one, because the previous screen changes greys slightly. The palette is the average, and `spread` in `palette.json` is how far the two disagreed.

The camera is not a colour-measuring instrument. The numbers are good for comparing shades with each other and for drawing previews, not as absolute colours.
