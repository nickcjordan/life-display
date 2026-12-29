#!/usr/bin/env python3
"""Extract and rename specific weather icons from WeatherIconBitmaps.h"""

import re

# Icons to keep with their new names (Category 1: Essential)
ESSENTIAL_ICONS = {
    'epd_bitmap_wi_day_sunny': 'icon_clear_day',
    'epd_bitmap_wi_night_clear': 'icon_clear_night',
    'epd_bitmap_wi_day_cloudy': 'icon_partly_cloudy_day',
    'epd_bitmap_wi_night_alt_cloudy': 'icon_partly_cloudy_night',
    'epd_bitmap_wi_cloudy': 'icon_cloudy',
    'epd_bitmap_wi_rain': 'icon_rain',
    'epd_bitmap_wi_thunderstorm': 'icon_thunderstorm',
    'epd_bitmap_wi_snow': 'icon_snow',
    'epd_bitmap_wi_fog': 'icon_fog',
}

# Icons to keep for current API data (wind, humidity, temp)
USEFUL_ICONS = [
    'epd_bitmap_wi_humidity',
    'epd_bitmap_wi_thermometer',
    'epd_bitmap_wi_hot',
    'epd_bitmap_wi_snowflake_cold',
    'epd_bitmap_wi_windy',
    'epd_bitmap_wi_strong_wind',
    'epd_bitmap_wi_direction_up',
    'epd_bitmap_wi_direction_down',
    'epd_bitmap_wi_direction_left',
    'epd_bitmap_wi_direction_right',
    'epd_bitmap_wi_direction_up_left',
    'epd_bitmap_wi_direction_up_right',
    'epd_bitmap_wi_direction_down_left',
    'epd_bitmap_wi_direction_down_right',
]

def extract_icons(input_file, output_file):
    with open(input_file, 'r', encoding='utf-8') as f:
        content = f.read()

    # Find all icon definitions
    pattern = r"(// '[^']+', 64x64px\nconst unsigned char epd_bitmap_wi_[a-z_0-9]+ \[\] PROGMEM = \{[^}]+\};)"
    matches = re.findall(pattern, content, re.MULTILINE)

    print(f"Found {len(matches)} total icons")

    # Header
    output_lines = [
        "// Weather icon bitmaps for e-ink display",
        "// Generated using http://javl.github.io/image2cpp/",
        "// Cleaned up to include only essential icons + icons for current API data",
        "",
        "#ifndef WEATHER_ICON_BITMAPS_H",
        "#define WEATHER_ICON_BITMAPS_H",
        "",
        "#include <Arduino.h>",
        "",
        "// Icon dimensions - all icons should be this size",
        "#define WEATHER_ICON_WIDTH  64",
        "#define WEATHER_ICON_HEIGHT 64",
        "",
        "// ============================================================================",
        "// ESSENTIAL WEATHER ICONS (Required for weather display)",
        "// ============================================================================",
        "",
    ]

    essential_found = 0
    useful_found = 0
    processed = set()

    # Extract essential icons (with renaming)
    for match in matches:
        for old_name, new_name in ESSENTIAL_ICONS.items():
            if f"const unsigned char {old_name} " in match and new_name not in processed:
                # Rename the icon
                renamed = match.replace(old_name, new_name)
                output_lines.append(renamed)
                output_lines.append("")
                essential_found += 1
                processed.add(new_name)
                print(f"[OK] Essential: {old_name} -> {new_name}")
                break

    # Add section for useful icons
    output_lines.extend([
        "// ============================================================================",
        "// ADDITIONAL ICONS (For current API data: wind, humidity, temperature)",
        "// ============================================================================",
        "",
    ])

    # Extract useful icons (keep original names)
    for match in matches:
        for icon_name in USEFUL_ICONS:
            if f"const unsigned char {icon_name} " in match and icon_name not in processed:
                output_lines.append(match)
                output_lines.append("")
                useful_found += 1
                processed.add(icon_name)
                print(f"[OK] Useful: {icon_name}")
                break

    # Footer
    output_lines.append("#endif")
    output_lines.append("")

    # Write output
    with open(output_file, 'w', encoding='utf-8') as f:
        f.write('\n'.join(output_lines))

    print(f"\n[SUCCESS] Extraction complete!")
    print(f"   Essential icons: {essential_found}/9")
    print(f"   Useful icons: {useful_found}/{len(USEFUL_ICONS)}")
    print(f"   Total kept: {essential_found + useful_found}")
    print(f"   Output: {output_file}")

if __name__ == '__main__':
    extract_icons(
        'src/views/WeatherIconBitmaps.h',
        'src/views/WeatherIconBitmaps_cleaned.h'
    )
