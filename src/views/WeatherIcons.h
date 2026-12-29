// Weather icon drawing functions for e-ink display
// Uses bitmap icons from the icons folder
#ifndef WEATHER_ICONS_H
#define WEATHER_ICONS_H

#include <GxEPD2_3C.h>
#include "../icons/all_icons_24x24.h"
#include "../icons/all_icons_36x36.h"
#include "../icons/all_icons_64x64.h"

// Icon dimension constants
#define WEATHER_ICON_SMALL_WIDTH  24
#define WEATHER_ICON_SMALL_HEIGHT 24
#define WEATHER_ICON_MEDIUM_WIDTH  36
#define WEATHER_ICON_MEDIUM_HEIGHT 36
#define WEATHER_ICON_LARGE_WIDTH  64
#define WEATHER_ICON_LARGE_HEIGHT 64

class WeatherIcons {
public:
    // Draw weather icon based on icon string from API
    static void drawIcon(GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4>& display,
                        const char* iconName, int16_t x, int16_t y, int16_t size = 64) {

        String icon = String(iconName);

        // Use small 24x24 bitmaps for sizes 20-28px
        if (size >= 20 && size <= 28) {
            drawSmallBitmapIcon(display, icon.c_str(), x, y);
        }
        // Use medium 36x36 bitmaps for sizes 32-40px
        else if (size >= 32 && size <= 40) {
            drawMediumBitmapIcon(display, icon.c_str(), x, y);
        }
        // Use large 64x64 bitmaps for sizes 48px+
        else {
            drawLargeBitmapIcon(display, icon.c_str(), x, y);
        }
    }

private:
    // Draw small 24x24 bitmap icon
    static void drawSmallBitmapIcon(GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4>& display,
                                    const char* iconName, int16_t x, int16_t y) {
        const unsigned char* bitmap = getSmallBitmap(iconName);
        if (bitmap != nullptr) {
            display.drawBitmap(x, y, bitmap, WEATHER_ICON_SMALL_WIDTH, WEATHER_ICON_SMALL_HEIGHT, GxEPD_WHITE, GxEPD_BLACK);
        }
    }

    // Draw medium 36x36 bitmap icon
    static void drawMediumBitmapIcon(GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4>& display,
                                     const char* iconName, int16_t x, int16_t y) {
        const unsigned char* bitmap = getMediumBitmap(iconName);
        if (bitmap != nullptr) {
            display.drawBitmap(x, y, bitmap, WEATHER_ICON_MEDIUM_WIDTH, WEATHER_ICON_MEDIUM_HEIGHT, GxEPD_WHITE, GxEPD_BLACK);
        }
    }

    // Draw large 64x64 bitmap icon
    static void drawLargeBitmapIcon(GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4>& display,
                                    const char* iconName, int16_t x, int16_t y) {
        const unsigned char* bitmap = getLargeBitmap(iconName);
        if (bitmap != nullptr) {
            display.drawBitmap(x, y, bitmap, WEATHER_ICON_LARGE_WIDTH, WEATHER_ICON_LARGE_HEIGHT, GxEPD_WHITE, GxEPD_BLACK);
        }
    }

    // Get small 24x24 bitmap for icon name
    static const unsigned char* getSmallBitmap(const char* iconName) {
        String icon = String(iconName);

        // Clear day
        if (icon == "clear-day" || icon == "sunny") {
            return epd_bitmap_wi_24_day_sunny;
        }
        // Clear night
        else if (icon == "clear-night") {
            return epd_bitmap_wi_24_night_clear;
        }
        // Partly cloudy day
        else if (icon == "partly-cloudy-day") {
            return epd_bitmap_wi_24_day_cloudy;
        }
        // Partly cloudy night
        else if (icon == "partly-cloudy-night") {
            return epd_bitmap_wi_24_night_alt_partly_cloudy;
        }
        // Cloudy / Overcast
        else if (icon == "cloudy" || icon == "overcast") {
            return epd_bitmap_wi_24_cloudy;
        }
        // Rain
        else if (icon == "rain" || icon == "light-rain" || icon == "moderate-rain" || icon == "heavy-rain") {
            return epd_bitmap_wi_24_rain;
        }
        // Showers
        else if (icon == "showers") {
            return epd_bitmap_wi_24_showers;
        }
        // Thunderstorm
        else if (icon == "thunderstorm" || icon == "storm") {
            return epd_bitmap_wi_24_thunderstorm;
        }
        // Snow
        else if (icon == "snow" || icon == "light-snow" || icon == "heavy-snow") {
            return epd_bitmap_wi_24_snow;
        }
        // Fog / Mist
        else if (icon == "fog" || icon == "mist") {
            return epd_bitmap_wi_24_fog;
        }
        // Sleet
        else if (icon == "sleet") {
            return epd_bitmap_wi_24_sleet;
        }
        // Wind
        else if (icon == "wind" || icon == "windy") {
            return epd_bitmap_wi_24_strong_wind;
        }

        // Default fallback
        return epd_bitmap_wi_24_na;
    }

    // Get medium 36x36 bitmap for icon name
    static const unsigned char* getMediumBitmap(const char* iconName) {
        String icon = String(iconName);

        // Clear day
        if (icon == "clear-day" || icon == "sunny") {
            return epd_bitmap_wi_36_day_sunny;
        }
        // Clear night
        else if (icon == "clear-night") {
            return epd_bitmap_wi_36_night_clear;
        }
        // Partly cloudy day
        else if (icon == "partly-cloudy-day") {
            return epd_bitmap_wi_36_day_cloudy;
        }
        // Partly cloudy night
        else if (icon == "partly-cloudy-night") {
            return epd_bitmap_wi_36_night_alt_partly_cloudy;
        }
        // Cloudy / Overcast
        else if (icon == "cloudy" || icon == "overcast") {
            return epd_bitmap_wi_36_cloudy;
        }
        // Rain
        else if (icon == "rain" || icon == "light-rain" || icon == "moderate-rain" || icon == "heavy-rain") {
            return epd_bitmap_wi_36_rain;
        }
        // Showers
        else if (icon == "showers") {
            return epd_bitmap_wi_36_showers;
        }
        // Thunderstorm
        else if (icon == "thunderstorm" || icon == "storm") {
            return epd_bitmap_wi_36_thunderstorm;
        }
        // Snow
        else if (icon == "snow" || icon == "light-snow" || icon == "heavy-snow") {
            return epd_bitmap_wi_36_snow;
        }
        // Fog / Mist
        else if (icon == "fog" || icon == "mist") {
            return epd_bitmap_wi_36_fog;
        }
        // Sleet
        else if (icon == "sleet") {
            return epd_bitmap_wi_36_sleet;
        }
        // Wind
        else if (icon == "wind" || icon == "windy") {
            return epd_bitmap_wi_36_strong_wind;
        }

        // Default fallback
        return epd_bitmap_wi_36_na;
    }

    // Get large 64x64 bitmap for icon name
    static const unsigned char* getLargeBitmap(const char* iconName) {
        String icon = String(iconName);

        // Clear day
        if (icon == "clear-day" || icon == "sunny") {
            return epd_bitmap_wi_64_day_sunny;
        }
        // Clear night
        else if (icon == "clear-night") {
            return epd_bitmap_wi_64_night_clear;
        }
        // Partly cloudy day
        else if (icon == "partly-cloudy-day") {
            return epd_bitmap_wi_64_day_cloudy;
        }
        // Partly cloudy night
        else if (icon == "partly-cloudy-night") {
            return epd_bitmap_wi_64_night_alt_partly_cloudy;
        }
        // Cloudy / Overcast
        else if (icon == "cloudy" || icon == "overcast") {
            return epd_bitmap_wi_64_cloudy;
        }
        // Rain
        else if (icon == "rain" || icon == "light-rain" || icon == "moderate-rain" || icon == "heavy-rain") {
            return epd_bitmap_wi_64_rain;
        }
        // Showers
        else if (icon == "showers") {
            return epd_bitmap_wi_64_showers;
        }
        // Thunderstorm
        else if (icon == "thunderstorm" || icon == "storm") {
            return epd_bitmap_wi_64_thunderstorm;
        }
        // Snow
        else if (icon == "snow" || icon == "light-snow" || icon == "heavy-snow") {
            return epd_bitmap_wi_64_snow;
        }
        // Fog / Mist
        else if (icon == "fog" || icon == "mist") {
            return epd_bitmap_wi_64_fog;
        }
        // Sleet
        else if (icon == "sleet") {
            return epd_bitmap_wi_64_sleet;
        }
        // Wind
        else if (icon == "wind" || icon == "windy") {
            return epd_bitmap_wi_64_strong_wind;
        }

        // Default fallback
        return epd_bitmap_wi_64_na;
    }
};

#endif
