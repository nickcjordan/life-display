# Weather Icons - Quick Start Guide

## Current Status

Your weather display currently uses **primitive geometric shapes** for icons. These work but are basic.

For better-looking icons, follow this guide to add **bitmap icons**.

## Quick Start (5 minutes per icon)

### Step 1: Download Icon Images

**Recommended: Weather Icons Font**
- Go to https://erikflowers.github.io/weather-icons/
- Download the icon set or use individual SVGs
- You need these 9 icons:
  - `wi-day-sunny.svg` → clear-day
  - `wi-night-clear.svg` → clear-night
  - `wi-day-cloudy.svg` → partly-cloudy-day
  - `wi-night-alt-cloudy.svg` → partly-cloudy-night
  - `wi-cloudy.svg` → cloudy
  - `wi-rain.svg` → rain
  - `wi-thunderstorm.svg` → thunderstorm
  - `wi-snow.svg` → snow
  - `wi-fog.svg` → fog

**Alternative: Use Simple Icons**
- https://feathericons.com/ (search: sun, cloud, etc.)
- https://materialdesignicons.com/ (search: weather)

### Step 2: Convert Each Icon

For **each icon**:

1. **Go to http://javl.github.io/image2cpp/**

2. **Upload your icon** (PNG, JPG, SVG)

3. **Configure settings**:
   - Canvas size: `64 x 64`
   - Background color: `White`
   - Invert image colors: ✓ (if needed - preview will show)
   - Brightness/Threshold: Adjust until clean black/white
   - Scaling: `Scale to fit, keeping aspect ratio`
   - Center: ✓ both horizontally and vertically
   - Draw mode: `Horizontal - 1 bit per pixel`

4. **Generate code**:
   - Click "Generate code" button
   - Copy the byte array (looks like `0x00, 0xFF, 0x3C, ...`)

5. **Paste into WeatherIconBitmaps.h**:
   - Find the matching icon array (e.g., `icon_clear_day`)
   - Replace the placeholder bytes with your copied array

### Step 3: Enable Bitmap Icons

Once you've added all 9 icons to [WeatherIconBitmaps.h](src/views/WeatherIconBitmaps.h):

1. Open [WeatherIcons.h](src/views/WeatherIcons.h)
2. Change line 11 from:
   ```cpp
   #define USE_BITMAP_ICONS false
   ```
   to:
   ```cpp
   #define USE_BITMAP_ICONS true
   ```

3. Build and upload to ESP32!

## Example: Converting the Sun Icon

Let's walk through converting a sun icon:

1. **Get the icon**:
   - Download a sun icon (64x64 PNG)
   - Or screenshot one from a weather icon set

2. **Open image2cpp** (http://javl.github.io/image2cpp/)

3. **Upload and configure**:
   ```
   Canvas: 64x64
   Background: White
   Invert: Yes (if sun appears white in preview)
   Threshold: 128 (adjust as needed)
   Center: Both checked
   Draw mode: Horizontal - 1 bit per pixel
   ```

4. **Copy generated code** (example output):
   ```cpp
   const unsigned char epd_bitmap_sun [] PROGMEM = {
     0xff, 0xff, 0xff, 0xe7, 0xe7, 0xff, 0xff, 0xff,
     0xff, 0xff, 0xff, 0xe7, 0xe7, 0xff, 0xff, 0xff,
     // ... many more lines
     0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
   };
   ```

5. **Update WeatherIconBitmaps.h**:
   ```cpp
   // Before:
   const unsigned char icon_clear_day[] PROGMEM = {
     0x00, 0x00  // Placeholder
   };

   // After:
   const unsigned char icon_clear_day[] PROGMEM = {
     0xff, 0xff, 0xff, 0xe7, 0xe7, 0xff, 0xff, 0xff,
     0xff, 0xff, 0xff, 0xe7, 0xe7, 0xff, 0xff, 0xff,
     // ... paste ALL the bytes from image2cpp
     0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
   };
   ```

## Files You'll Modify

1. **[src/views/WeatherIconBitmaps.h](src/views/WeatherIconBitmaps.h)**
   - Paste your converted icon byte arrays here
   - One array per icon (9 total)

2. **[src/views/WeatherIcons.h](src/views/WeatherIcons.h)**
   - Change `USE_BITMAP_ICONS` from `false` to `true`
   - That's it!

## Testing

After adding icons:

1. **Build the project**:
   ```bash
   pio run -e esp32dev
   ```

2. **Check for errors**:
   - If you see "array size mismatch", make sure each icon is exactly 512 bytes
   - 64x64 pixels = 4096 bits = 512 bytes

3. **Upload and test**:
   ```bash
   pio run -e esp32dev --target upload
   ```

## Tips

### Icon Quality
- **Keep it simple**: E-ink works best with simple, high-contrast icons
- **Test the threshold**: Adjust brightness/threshold in image2cpp to get clean edges
- **Preview first**: Always check the preview in image2cpp before generating

### Icon Size
- **Main weather icon**: 64x64 works well
- **Forecast icons**: Could create 40x40 versions for smaller size
- **All icons same size**: Easier to manage (use 64x64 for all)

### Fallback Behavior
- If an icon bitmap is not found, the code automatically falls back to primitive shapes
- This means you can add icons gradually (one at a time)
- The display will always show something

## Current vs. Bitmap Icons

### Current (Primitive Shapes)
- ✓ Works immediately, no setup needed
- ✓ Small code size
- ✗ Basic appearance
- ✗ Limited detail

### Bitmap Icons
- ✓ Professional appearance
- ✓ High detail possible
- ✓ Match your API's weather conditions exactly
- ✗ Requires 5-10 minutes setup per icon
- ✗ Slightly larger code size (~4.5 KB for 9 icons)

## Icon Mapping

Your API returns these icon names:

| API Icon Name | Bitmap Variable | Weather Condition |
|---------------|----------------|-------------------|
| `clear-day` | `icon_clear_day` | Sunny |
| `clear-night` | `icon_clear_night` | Clear night |
| `partly-cloudy-day` | `icon_partly_cloudy_day` | Partly cloudy (day) |
| `partly-cloudy-night` | `icon_partly_cloudy_night` | Partly cloudy (night) |
| `cloudy` | `icon_cloudy` | Overcast |
| `rain` | `icon_rain` | Rainy |
| `thunderstorm` | `icon_thunderstorm` | Thunderstorm |
| `snow` | `icon_snow` | Snowy |
| `fog` | `icon_fog` | Foggy |

## Need Help?

### Common Issues

**"Array size mismatch" error**
- Each 64x64 icon should be exactly 512 bytes
- Check image2cpp settings: Canvas = 64x64, 1 bit per pixel

**Icons appear inverted (white instead of black)**
- In image2cpp, check "Invert image colors"

**Icons look pixelated**
- Use higher quality source images
- Adjust threshold in image2cpp for cleaner edges

**Icons too large/small on display**
- Icons are drawn at actual size (64x64 pixels)
- To resize, use different canvas size in image2cpp

## Alternative: Keep Primitive Icons

If you prefer to stick with the current primitive geometric icons:
- No action needed - they already work!
- The code will continue using primitive shapes
- You can always add bitmaps later

Both approaches work fine - bitmaps just look more polished.
