// UI Icons for weather display boxes
// References icons from the icons folder files
// Icons are used in the detail boxes (thermometer, humidity, wind, etc.)

#ifndef WEATHER_ICONS_UI_H
#define WEATHER_ICONS_UI_H

#include <Arduino.h>
#include "../icons/all_icons_36x36.h"

// Icon dimensions for UI icons
#define UI_ICON_WIDTH  36
#define UI_ICON_HEIGHT 36

// ============================================================================
// UI ICON ALIASES - Map friendly names to actual icon data
// ============================================================================

// Thermometer icon for temperature box
#define ui_icon_thermometer epd_bitmap_wi_36_thermometer

// Humidity icon for humidity box
#define ui_icon_humidity epd_bitmap_wi_36_humidity

// Wind icon for wind box
#define ui_icon_wind epd_bitmap_wi_36_strong_wind

// Sun icon for UV index box
#define ui_icon_sun epd_bitmap_wi_36_day_sunny

// Raindrop icon for rain chance box
#define ui_icon_raindrop epd_bitmap_wi_36_raindrop

// Sunrise icon for sunrise/sunset box
#define ui_icon_sunrise epd_bitmap_wi_36_sunrise

// Sunset icon for sunrise/sunset box
#define ui_icon_sunset epd_bitmap_wi_36_sunset

// ============================================================================
// MOON PHASE ICON ALIASES
// ============================================================================

// New moon (dark)
#define ui_icon_moon_new epd_bitmap_wi_36_moon_new

// First quarter (right half lit)
#define ui_icon_moon_first_quarter epd_bitmap_wi_36_moon_first_quarter

// Full moon (fully lit)
#define ui_icon_moon_full epd_bitmap_wi_36_moon_full

// Third quarter (left half lit)
#define ui_icon_moon_third_quarter epd_bitmap_wi_36_moon_third_quarter

// Waxing crescent
#define ui_icon_moon_waxing_crescent epd_bitmap_wi_36_moon_waxing_crescent_3

// Waning crescent
#define ui_icon_moon_waning_crescent epd_bitmap_wi_36_moon_waning_crescent_3

// Waxing gibbous
#define ui_icon_moon_waxing_gibbous epd_bitmap_wi_36_moon_waxing_gibbous_3

// Waning gibbous
#define ui_icon_moon_waning_gibbous epd_bitmap_wi_36_moon_waning_gibbous_3

#endif
