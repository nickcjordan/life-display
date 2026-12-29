# Weather Icon Guide for E-Ink Display

## Overview

For the best-looking weather icons on your e-ink display, you should use **bitmap images** converted to byte arrays. This gives you professional-looking icons instead of primitive shapes.

## Method 1: Online Bitmap Converter (Recommended)

### Step 1: Get Icon Images

**Option A: Use Free Icon Sets**
- [Feather Icons](https://feathericons.com/) - Simple, clean weather icons
- [Weather Icons](https://erikflowers.github.io/weather-icons/) - Comprehensive weather icon set
- [Material Design Icons](https://materialdesignicons.com/) - Search for "weather"
- [Font Awesome](https://fontawesome.com/search?q=weather&o=r) - Weather icons

**Option B: Create Your Own**
- Use any graphics editor (Figma, Inkscape, GIMP, Photoshop)
- Create simple black & white icons
- Recommended size: 64x64 or 80x80 pixels
- Export as PNG

### Step 2: Convert to Monochrome Bitmap

Use an online tool like:
- **[image2cpp](http://javl.github.io/image2cpp/)** (Recommended)
- **[LCD Image Converter](https://lcd-image-converter.riuson.com/)**

#### Using image2cpp:

1. Go to http://javl.github.io/image2cpp/
2. Upload your icon image (PNG, JPG, etc.)
3. Configure settings:
   - **Canvas size**: Match your icon (e.g., 64x64)
   - **Background color**: White
   - **Invert image colors**: Check if needed (depends on your source)
   - **Brightness/Threshold**: Adjust to get clean black/white
   - **Scaling**: Resize if needed
   - **Center horizontally/vertically**: Check both
   - **Draw mode**: Horizontal - 1 bit per pixel
4. Preview looks good? Click **Generate code**
5. Copy the byte array

### Step 3: Create Icon Header File

Create a file `src/views/WeatherIconBitmaps.h`:

```cpp
#ifndef WEATHER_ICON_BITMAPS_H
#define WEATHER_ICON_BITMAPS_H

#include <Arduino.h>

// Icon dimensions (all icons should be same size)
#define ICON_WIDTH  64
#define ICON_HEIGHT 64

// Sun icon (64x64)
const unsigned char icon_sun[] PROGMEM = {
  // Paste your byte array here from image2cpp
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  // ... rest of bytes
};

// Cloud icon (64x64)
const unsigned char icon_cloud[] PROGMEM = {
  // Paste your byte array here
};

// Rain icon (64x64)
const unsigned char icon_rain[] PROGMEM = {
  // Paste your byte array here
};

// Add more icons...

#endif
```

### Step 4: Update WeatherIcons.h to Use Bitmaps

```cpp
#include "WeatherIconBitmaps.h"

class WeatherIcons {
public:
    static void drawIcon(GxEPD2_3C<...>& display,
                        const char* iconName,
                        int16_t x, int16_t y,
                        int16_t size = 64) {

        String icon = String(iconName);
        const unsigned char* bitmap = nullptr;

        // Map API icon names to bitmaps
        if (icon == "clear-day") {
            bitmap = icon_sun;
        }
        else if (icon == "cloudy") {
            bitmap = icon_cloud;
        }
        else if (icon == "rain") {
            bitmap = icon_rain;
        }
        // ... more mappings

        if (bitmap != nullptr) {
            // Draw the bitmap at the specified position
            display.drawBitmap(x, y, bitmap, ICON_WIDTH, ICON_HEIGHT, GxEPD_BLACK);
        } else {
            // Fallback to primitive drawing
            drawUnknown(display, x, y, size);
        }
    }

    // Keep the primitive drawing functions as fallbacks
    // ...
};
```

## Method 2: Use Existing Icon Library (Advanced)

### Adafruit GFX Font Approach

Some icon fonts are available as Adafruit GFX fonts:

```cpp
#include <Fonts/FreeSans9pt7b.h>  // Example font

// In your draw function:
display.setFont(&FreeSans9pt7b);
display.setCursor(x, y);
display.print("\x01");  // Character code for specific icon
```

However, **this is less flexible** than bitmaps for weather icons.

## Method 3: Generate Bitmaps Programmatically

You can use Python to batch-convert icons:

```python
from PIL import Image
import numpy as np

def image_to_cpp_array(image_path, array_name):
    img = Image.open(image_path).convert('1')  # Convert to 1-bit
    pixels = np.array(img)

    # Convert to byte array
    byte_array = []
    for y in range(pixels.shape[0]):
        for x in range(0, pixels.shape[1], 8):
            byte = 0
            for bit in range(8):
                if x + bit < pixels.shape[1]:
                    if pixels[y, x + bit] == 0:  # Black pixel
                        byte |= (1 << (7 - bit))
            byte_array.append(byte)

    # Generate C array
    output = f"const unsigned char {array_name}[] PROGMEM = {{\n"
    for i in range(0, len(byte_array), 8):
        output += "  " + ", ".join(f"0x{b:02x}" for b in byte_array[i:i+8]) + ",\n"
    output += "};\n"

    return output

# Use it:
print(image_to_cpp_array("sun.png", "icon_sun"))
```

## Recommended Icon Set

I recommend using **Weather Icons** or creating simple custom icons:

### Weather Icons You'll Need:
1. `clear-day` - Sun
2. `clear-night` - Moon/Stars
3. `partly-cloudy-day` - Sun with cloud
4. `partly-cloudy-night` - Moon with cloud
5. `cloudy` - Cloud
6. `rain` - Cloud with rain
7. `thunderstorm` - Cloud with lightning
8. `snow` - Cloud with snow
9. `fog` - Fog lines

### Suggested Sizes:
- **Main icon** (current weather): 64x64 or 80x80
- **Forecast icons**: 32x32 or 40x40

## Quick Start Template

Here's a complete example with one icon:

```cpp
// WeatherIconBitmaps.h
#ifndef WEATHER_ICON_BITMAPS_H
#define WEATHER_ICON_BITMAPS_H

#include <Arduino.h>

#define ICON_WIDTH  64
#define ICON_HEIGHT 64

// Sun icon (example - you'll generate this from image2cpp)
const unsigned char icon_sun[] PROGMEM = {
  0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
  0xff, 0xff, 0xff, 0xe7, 0xe7, 0xff, 0xff, 0xff,
  // ... 504 more bytes (64x64 = 4096 bits = 512 bytes total)
  0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
};

#endif
```

## Storage Considerations

**Program Memory Usage:**
- Each 64x64 icon = 512 bytes
- 9 icons × 512 bytes = ~4.5 KB
- ESP32 has 4MB flash, so this is negligible

**Tip:** Use `PROGMEM` to store icons in flash memory instead of RAM.

## Next Steps

1. **Choose your icons** (download from icon set or create)
2. **Convert to bitmaps** using image2cpp
3. **Create WeatherIconBitmaps.h** with all your icons
4. **Update WeatherIcons.h** to use `drawBitmap()`
5. **Test on display**

Would you like me to:
- Create a template WeatherIconBitmaps.h file?
- Show you exactly how to use drawBitmap() with the GxEPD2 library?
- Generate some sample bitmap arrays for common weather icons?
