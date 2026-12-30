// Weather view with API integration
#ifndef WEATHER_VIEW_H
#define WEATHER_VIEW_H

#include "View.h"
#include "WeatherIcons.h"
#include "WeatherIconsUI.h"
#include <ArduinoJson.h>
#include "../network/Api.h"
#include "../util/LocalTime.h"
#include "../util/ScenePicture.h"

// Include smooth fonts for better typography
#include <Fonts/FreeSansBold24pt7b.h>  // Large temperature
#include <Fonts/FreeSans12pt7b.h>      // Condition text
#include <Fonts/FreeSans9pt7b.h>       // Labels and small text
#include <Fonts/FreeSansBold9pt7b.h>   // Day names
#include <Fonts/FreeSansBold12pt7b.h>  // Condition on the scene

class WeatherView : public View {
private:
    // Current weather data
    String location;
    int temperature;
    int feelsLike;
    String condition;
    String icon;
    int humidity;
    int windSpeed;
    int windGust;
    int windDirection;
    float uvIndex;
    String sunrise;
    String sunset;
    String currentTime;
    String alertText;   // an official weather alert, ready to draw; empty if none

    // Hourly forecast (store next 12 hours for display)
    struct HourlyForecast {
        String time;
        int temperature;
        String icon;
        int precipitation;
    };
    HourlyForecast hourly[12];
    int hourlyCount;

    // Daily forecast (store up to 8 days - today + 7 future days)
    struct DailyForecast {
        String date;
        String dayOfWeek;
        int high;
        int low;
        String condition;
        String icon;
        int precipitation;
        float moonPhase;  // 0 = new moon, 0.5 = full moon, 1 = new moon again
    };
    DailyForecast daily[8];
    int dailyCount;

    bool dataFetched;   // true once any fetch has succeeded; old data stays on screen after a failed refresh
    bool lastFetchOk;   // result of the most recent fetch

    // Helper function to convert wind direction degrees to compass direction
    String getWindDirection(int degrees) {
        const char* directions[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
        int index = ((degrees + 22) / 45) % 8;
        return String(directions[index]);
    }

    // Formats a UTC ISO timestamp as local time.
    // Input: "2026-01-19T13:28:38.000Z" -> Output: "7:28", or "7:28 AM" with includeAmPm
    String formatTime(String utcTime, bool includeAmPm = false) {
        struct tm local;
        if (!LocalTime::fromIsoUtc(utcTime.c_str(), local)) return utcTime;

        char timeStr[16];
        LocalTime::formatClock(local, includeAmPm, timeStr, sizeof(timeStr));
        return String(timeStr);
    }

    // Helper function to shorten time for graph x-axis
    // Input: "1:00 AM" -> Output: "1 AM"
    String shortenTime(String time) {
        // Find the colon and extract just the hour
        int colonIdx = time.indexOf(':');
        if (colonIdx == -1) return time;

        String hour = time.substring(0, colonIdx);
        // Find AM/PM
        int spaceIdx = time.lastIndexOf(' ');
        if (spaceIdx == -1) return time;

        String ampm = time.substring(spaceIdx + 1);
        return hour + " " + ampm;
    }

    // Helper struct for moon phase info
    struct MoonPhaseInfo {
        const char* name;
        const unsigned char* icon;
    };

    // Helper function to get moon phase name and icon
    // moonPhase: 0 = new moon, 0.25 = first quarter, 0.5 = full moon, 0.75 = third quarter, 1 = new moon
    // isWaxing: true if moon is getting fuller (today's phase < tomorrow's phase, or crossing from ~1 to ~0)
    MoonPhaseInfo getMoonPhaseInfo(float moonPhase, bool isWaxing) {
        MoonPhaseInfo info;

        // Normalize phase to 0-1 range
        if (moonPhase < 0) moonPhase = 0;
        if (moonPhase > 1) moonPhase = 1;

        // Determine phase based on value
        // New Moon: ~0 or ~1
        if (moonPhase < 0.0625 || moonPhase >= 0.9375) {
            info.name = "New Moon";
            info.icon = ui_icon_moon_new;
        }
        // Waxing Crescent: 0.0625 - 0.1875
        else if (moonPhase < 0.1875) {
            info.name = "Waxing Crescent";
            info.icon = ui_icon_moon_waxing_crescent;
        }
        // First Quarter: 0.1875 - 0.3125
        else if (moonPhase < 0.3125) {
            info.name = "First Quarter";
            info.icon = ui_icon_moon_first_quarter;
        }
        // Waxing Gibbous: 0.3125 - 0.4375
        else if (moonPhase < 0.4375) {
            info.name = "Waxing Gibbous";
            info.icon = ui_icon_moon_waxing_gibbous;
        }
        // Full Moon: 0.4375 - 0.5625
        else if (moonPhase < 0.5625) {
            info.name = "Full Moon";
            info.icon = ui_icon_moon_full;
        }
        // Waning Gibbous: 0.5625 - 0.6875
        else if (moonPhase < 0.6875) {
            info.name = "Waning Gibbous";
            info.icon = ui_icon_moon_waning_gibbous;
        }
        // Third Quarter: 0.6875 - 0.8125
        else if (moonPhase < 0.8125) {
            info.name = "Third Quarter";
            info.icon = ui_icon_moon_third_quarter;
        }
        // Waning Crescent: 0.8125 - 0.9375
        else {
            info.name = "Waning Crescent";
            info.icon = ui_icon_moon_waning_crescent;
        }

        return info;
    }

    // The scene is a picture of the current weather, drawn by the API. It is
    // kept between fetches; hasScene says whether it matches the data above.
    uint8_t* sceneData = nullptr;
    bool hasScene = false;

    static const int16_t STRIP_BOTTOM = ScenePicture::HEIGHT + 32;

    // Fetches the scene for the weather just fetched. Needs WiFi on.
    bool fetchScene() {
        if (sceneData == nullptr) sceneData = (uint8_t*)malloc(ScenePicture::TOTAL_BYTES);
        if (sceneData == nullptr) {
            Serial.println("Not enough memory for the weather scene");
            return false;
        }
        return Api::getBytes("/weather/scene", sceneData, ScenePicture::TOTAL_BYTES) &&
               ScenePicture::isValid(sceneData, ScenePicture::TOTAL_BYTES);
    }

    static const char* uvLevelName(float uv) {
        if (uv < 3) return "Low";
        if (uv < 6) return "Moderate";
        if (uv < 8) return "High";
        if (uv < 11) return "Very High";
        return "Extreme";
    }

    // The top of the screen when there is a scene: the picture, the current
    // conditions printed on the sky, and a black strip of figures under it.
    void drawSceneHeader(EpdDisplay& display) {
        display.drawBitmap(0, 0, ScenePicture::blackPlane(sceneData), ScenePicture::WIDTH, ScenePicture::HEIGHT, GxEPD_BLACK);
        display.drawBitmap(0, 0, ScenePicture::redPlane(sceneData), ScenePicture::WIDTH, ScenePicture::HEIGHT, GxEPD_RED);

        const uint16_t ink = ScenePicture::whiteText(sceneData) ? GxEPD_WHITE : GxEPD_BLACK;
        char line[32];

        // The largest font in use, doubled, with a degree ring
        display.setTextColor(ink);
        display.setFont(&FreeSansBold24pt7b);
        display.setTextSize(2);
        snprintf(line, sizeof(line), "%d", temperature);
        const int16_t left = 20;
        const int16_t ring = 9;
        int16_t tempWidth = textWidth(display, line);
        drawTemperature(display, temperature, left + (tempWidth + 3 + 2 * ring) / 2, 78, ring, 3, ink);
        display.setTextSize(1);

        // The condition, how it feels, and today's range
        const int16_t detailX = left + tempWidth + 3 + 2 * ring + 14;
        String label = condition;
        if (label.length() > 0) label = String((char)toupper(label.charAt(0))) + label.substring(1);
        display.setFont(&FreeSansBold12pt7b);
        display.setCursor(detailX, 28);
        display.print(fitText(display, label, 520 - detailX).c_str());

        display.setFont(&FreeSans9pt7b);
        snprintf(line, sizeof(line), "Feels like %d", feelsLike);
        display.setCursor(detailX, 53);
        display.print(line);
        if (dailyCount > 0) {
            snprintf(line, sizeof(line), "Low %d   High %d", daily[0].low, daily[0].high);
            display.setCursor(detailX, 76);
            display.print(line);
        }

        // Top right: when this was measured, or since when it is out of date
        const int16_t rightEdge = 800 - 12;
        if (staleNotice.length() > 0) {
            drawNotice(display, staleNotice, rightEdge, 4, 200, NOTICE_RIGHT);
        } else {
            String asOf = fitText(display, String("As of ") + currentTime + "  " + location, 230);
            display.setCursor(rightEdge - textWidth(display, asOf), 21);
            display.print(asOf.c_str());
        }

        drawFigureStrip(display);
    }

    // Six figures in white on a black strip, the space between them shared
    // out evenly.
    void drawFigureStrip(EpdDisplay& display) {
        const int COUNT = 6;
        int rainChance = (hourlyCount > 0) ? hourly[0].precipitation : 0;
        char uv[24];
        snprintf(uv, sizeof(uv), "UV %.0f %s", uvIndex, uvLevelName(uvIndex));
        const String figures[COUNT] = {
            String("Sunrise ") + formatTime(sunrise),
            String("Sunset ") + formatTime(sunset),
            String("Humidity ") + humidity + "%",
            String("Wind ") + windSpeed + " mph " + getWindDirection(windDirection),
            String(uv),
            String("Rain ") + rainChance + "%",
        };

        const int16_t top = ScenePicture::HEIGHT;
        const int16_t height = STRIP_BOTTOM - top;
        display.fillRect(0, top, 800, height, GxEPD_BLACK);
        display.setFont(&FreeSansBold9pt7b);
        display.setTextColor(GxEPD_WHITE);

        int16_t widths[COUNT];
        int16_t total = 0;
        for (int i = 0; i < COUNT; i++) {
            widths[i] = textWidth(display, figures[i]);
            total += widths[i];
        }
        const int16_t gap = (800 - total) / COUNT;
        int16_t x = gap / 2;
        for (int i = 0; i < COUNT; i++) {
            display.setCursor(x, top + 21);
            display.print(figures[i].c_str());
            x += widths[i] + gap;
            if (i < COUNT - 1) display.drawFastVLine(x - gap / 2, top + 8, height - 16, GxEPD_WHITE);
        }
        display.setTextColor(GxEPD_BLACK);
    }

    // The top of the screen without a scene: 5 equal-width columns.
    // Column 1: Current Conditions (full height) - time, location, icon, condition
    // Column 2: Temperature (full height) - thermometer, temp, feels like, high/low
    // Column 3: Top = Sunrise/Sunset, Bottom = UV Index
    // Column 4: Top = Humidity, Bottom = Rain Chance
    // Column 5: Top = Wind, Bottom = Moon Phase
    void drawTileHeader(EpdDisplay& display) {
        int16_t x1, y1;
        uint16_t w, h;
        char detailsStr[64];

        // Layout constants
        int16_t cornerRadius = 8;
        int16_t boxSpacing = 6;
        int16_t margin = 8;

        // === TOP SECTION: 5 equal-width columns ===
        int16_t topY = margin;
        int16_t topHeight = 160;  // Full height for columns 1-2, split for columns 3-5
        int16_t totalWidth = 800 - (2 * margin);
        int16_t colWidth = (totalWidth - (4 * boxSpacing)) / 5;  // ~154px each

        // For columns 3-5: each has 2 rows
        int16_t smallBoxHeight = (topHeight - boxSpacing) / 2;  // ~77px each

        // === COLUMN 1: Current Conditions (full height, no border) ===
        int16_t col1X = margin;

        if (staleNotice.length() > 0) {
            // The data is out of date: a notice saying since when takes
            // the place of the two lines below.
            drawNotice(display, staleNotice, col1X + colWidth / 2, topY + 4, colWidth, NOTICE_CENTER);
            display.setFont(&FreeSans9pt7b);
        } else {
            // When the data on screen was measured, so its age is visible
            display.setFont(&FreeSans9pt7b);
            display.setTextColor(GxEPD_BLACK);
            String asOf = String("As of ") + currentTime;
            display.getTextBounds(asOf.c_str(), 0, 0, &x1, &y1, &w, &h);
            display.setCursor(col1X + (colWidth - w) / 2, topY + 20);
            display.print(asOf.c_str());

            // Location below it
            String shortLocation = fitText(display, location, colWidth - 4);
            display.getTextBounds(shortLocation.c_str(), 0, 0, &x1, &y1, &w, &h);
            display.setCursor(col1X + (colWidth - w) / 2, topY + 41);
            display.print(shortLocation.c_str());
        }

        // Weather icon (centered, 64x64)
        int16_t iconX = col1X + (colWidth - 64) / 2;
        WeatherIcons::drawIcon(display, icon.c_str(), iconX, topY + 48, 64);

        // Condition text below icon
        display.setFont(&FreeSans9pt7b);
        display.setTextColor(GxEPD_BLACK);
        String shortCondition = fitText(display, condition, colWidth - 4);
        display.getTextBounds(shortCondition.c_str(), 0, 0, &x1, &y1, &w, &h);
        display.setCursor(col1X + (colWidth - w) / 2, topY + 145);
        display.print(shortCondition.c_str());

        // === COLUMN 2: Temperature (full height, no border) ===
        int16_t col2X = col1X + colWidth + boxSpacing;

        // Draw thermometer icon (36x36)
        display.drawBitmap(col2X + (colWidth - 36) / 2, topY + 10, ui_icon_thermometer, UI_ICON_WIDTH, UI_ICON_HEIGHT, GxEPD_WHITE, GxEPD_BLACK);

        // Large temperature
        display.setFont(&FreeSansBold24pt7b);
        display.setTextColor(GxEPD_BLACK);
        drawTemperature(display, temperature, col2X + colWidth / 2, topY + 90, 6, 2, GxEPD_BLACK);

        // Feels like below
        display.setFont(&FreeSans9pt7b);
        display.setTextColor(GxEPD_BLACK);
        snprintf(detailsStr, sizeof(detailsStr), "Feels like %d", feelsLike);
        display.getTextBounds(detailsStr, 0, 0, &x1, &y1, &w, &h);
        display.setCursor(col2X + (colWidth - w) / 2, topY + 120);
        display.print(detailsStr);

        // Today's low and high below that
        if (dailyCount > 0) {
            snprintf(detailsStr, sizeof(detailsStr), "Low %d  High %d", daily[0].low, daily[0].high);
            display.getTextBounds(detailsStr, 0, 0, &x1, &y1, &w, &h);
            display.setCursor(col2X + (colWidth - w) / 2, topY + 145);
            display.print(detailsStr);
        }

        // === COLUMN 3: Top = Sunrise/Sunset, Bottom = UV Index ===
        int16_t col3X = col2X + colWidth + boxSpacing;

        // Top box: Sunrise/Sunset - icons side by side with times centered below each
        display.drawRoundRect(col3X, topY, colWidth, smallBoxHeight, cornerRadius, GxEPD_RED);

        // Sunrise icon on left side (centered in left half)
        int16_t leftHalfCenterX = col3X + colWidth / 4;
        int16_t rightHalfCenterX = col3X + (3 * colWidth) / 4;
        int16_t sunIconY = topY + 8;

        display.drawBitmap(leftHalfCenterX - UI_ICON_WIDTH / 2, sunIconY, ui_icon_sunrise, UI_ICON_WIDTH, UI_ICON_HEIGHT, GxEPD_WHITE, GxEPD_BLACK);

        // Sunrise time centered below sunrise icon (larger font, no AM/PM)
        display.setFont(&FreeSans9pt7b);
        display.setTextColor(GxEPD_BLACK);
        String sunriseFormatted = formatTime(sunrise, false);
        display.getTextBounds(sunriseFormatted.c_str(), 0, 0, &x1, &y1, &w, &h);
        display.setCursor(leftHalfCenterX - w / 2, sunIconY + UI_ICON_HEIGHT + 18);
        display.print(sunriseFormatted.c_str());

        // Sunset icon on right side (centered in right half)
        display.drawBitmap(rightHalfCenterX - UI_ICON_WIDTH / 2, sunIconY, ui_icon_sunset, UI_ICON_WIDTH, UI_ICON_HEIGHT, GxEPD_WHITE, GxEPD_BLACK);

        // Sunset time centered below sunset icon (larger font, no AM/PM)
        String sunsetFormatted = formatTime(sunset, false);
        display.getTextBounds(sunsetFormatted.c_str(), 0, 0, &x1, &y1, &w, &h);
        display.setCursor(rightHalfCenterX - w / 2, sunIconY + UI_ICON_HEIGHT + 18);
        display.print(sunsetFormatted.c_str());

        // Bottom box: UV Index - icon on left, value centered on right
        int16_t col3BottomY = topY + smallBoxHeight + boxSpacing;
        display.drawRoundRect(col3X, col3BottomY, colWidth, smallBoxHeight, cornerRadius, GxEPD_RED);

        // UV Sun icon (left side, vertically centered)
        int16_t uvIconX = col3X + 12;
        display.drawBitmap(uvIconX, col3BottomY + (smallBoxHeight - 36) / 2, ui_icon_sun, UI_ICON_WIDTH, UI_ICON_HEIGHT, GxEPD_WHITE, GxEPD_BLACK);

        // UV Index value and level (right side, centered in remaining space)
        const char* uvLevel = uvLevelName(uvIndex);

        int16_t textAreaX = uvIconX + UI_ICON_WIDTH + 4;
        int16_t textAreaWidth = col3X + colWidth - textAreaX - 8;
        int16_t textCenterX = textAreaX + textAreaWidth / 2;

        display.setFont(&FreeSans12pt7b);
        display.setTextColor(GxEPD_BLACK);
        snprintf(detailsStr, sizeof(detailsStr), "UV %.0f", uvIndex);
        display.getTextBounds(detailsStr, 0, 0, &x1, &y1, &w, &h);
        display.setCursor(textCenterX - w / 2, col3BottomY + 32);
        display.print(detailsStr);

        display.setFont(&FreeSans9pt7b);
        display.getTextBounds(uvLevel, 0, 0, &x1, &y1, &w, &h);
        display.setCursor(textCenterX - w / 2, col3BottomY + 55);
        display.print(uvLevel);

        // === COLUMN 4: Top = Humidity, Bottom = Rain Chance ===
        int16_t col4X = col3X + colWidth + boxSpacing;

        // Top box: Humidity - icon on left, value centered on right
        display.drawRoundRect(col4X, topY, colWidth, smallBoxHeight, cornerRadius, GxEPD_RED);

        // Humidity icon (left side, vertically centered)
        int16_t humIconX = col4X + 12;
        display.drawBitmap(humIconX, topY + (smallBoxHeight - 36) / 2, ui_icon_humidity, UI_ICON_WIDTH, UI_ICON_HEIGHT, GxEPD_WHITE, GxEPD_BLACK);

        // Humidity value (right side, centered in remaining space)
        int16_t humTextAreaX = humIconX + UI_ICON_WIDTH + 4;
        int16_t humTextAreaWidth = col4X + colWidth - humTextAreaX - 8;
        int16_t humTextCenterX = humTextAreaX + humTextAreaWidth / 2;

        display.setFont(&FreeSans12pt7b);
        display.setTextColor(GxEPD_BLACK);
        snprintf(detailsStr, sizeof(detailsStr), "%d%%", humidity);
        display.getTextBounds(detailsStr, 0, 0, &x1, &y1, &w, &h);
        display.setCursor(humTextCenterX - w / 2, topY + 32);
        display.print(detailsStr);

        display.setFont(&FreeSans9pt7b);
        display.getTextBounds("Humidity", 0, 0, &x1, &y1, &w, &h);
        display.setCursor(humTextCenterX - w / 2, topY + 55);
        display.print("Humidity");

        // Bottom box: Rain Chance - icon on left, value centered on right
        int16_t col4BottomY = topY + smallBoxHeight + boxSpacing;
        display.drawRoundRect(col4X, col4BottomY, colWidth, smallBoxHeight, cornerRadius, GxEPD_RED);

        // Raindrop icon (left side, vertically centered)
        int16_t rainIconX = col4X + 12;
        display.drawBitmap(rainIconX, col4BottomY + (smallBoxHeight - 36) / 2, ui_icon_raindrop, UI_ICON_WIDTH, UI_ICON_HEIGHT, GxEPD_WHITE, GxEPD_BLACK);

        // Rain chance value (right side, centered in remaining space)
        int16_t rainTextAreaX = rainIconX + UI_ICON_WIDTH + 4;
        int16_t rainTextAreaWidth = col4X + colWidth - rainTextAreaX - 8;
        int16_t rainTextCenterX = rainTextAreaX + rainTextAreaWidth / 2;

        display.setFont(&FreeSans12pt7b);
        display.setTextColor(GxEPD_BLACK);
        int rainChance = (hourlyCount > 0) ? hourly[0].precipitation : 0;
        snprintf(detailsStr, sizeof(detailsStr), "%d%%", rainChance);
        display.getTextBounds(detailsStr, 0, 0, &x1, &y1, &w, &h);
        display.setCursor(rainTextCenterX - w / 2, col4BottomY + 32);
        display.print(detailsStr);

        display.setFont(&FreeSans9pt7b);
        display.getTextBounds("Rain", 0, 0, &x1, &y1, &w, &h);
        display.setCursor(rainTextCenterX - w / 2, col4BottomY + 55);
        display.print("Rain");

        // === COLUMN 5: Top = Wind, Bottom = Moon Phase ===
        int16_t col5X = col4X + colWidth + boxSpacing;

        // Top box: Wind - icon on left, value centered on right
        display.drawRoundRect(col5X, topY, colWidth, smallBoxHeight, cornerRadius, GxEPD_RED);

        // Wind icon (left side, vertically centered)
        int16_t windIconX = col5X + 12;
        display.drawBitmap(windIconX, topY + (smallBoxHeight - 36) / 2, ui_icon_wind, UI_ICON_WIDTH, UI_ICON_HEIGHT, GxEPD_WHITE, GxEPD_BLACK);

        // Wind value (right side, centered in remaining space)
        int16_t windTextAreaX = windIconX + UI_ICON_WIDTH + 4;
        int16_t windTextAreaWidth = col5X + colWidth - windTextAreaX - 8;
        int16_t windTextCenterX = windTextAreaX + windTextAreaWidth / 2;

        display.setFont(&FreeSans12pt7b);
        display.setTextColor(GxEPD_BLACK);
        String windDir = getWindDirection(windDirection);
        snprintf(detailsStr, sizeof(detailsStr), "%d", windSpeed);
        display.getTextBounds(detailsStr, 0, 0, &x1, &y1, &w, &h);
        display.setCursor(windTextCenterX - w / 2, topY + 28);
        display.print(detailsStr);

        display.setFont(&FreeSans9pt7b);
        snprintf(detailsStr, sizeof(detailsStr), "%s mph", windDir.c_str());
        display.getTextBounds(detailsStr, 0, 0, &x1, &y1, &w, &h);
        display.setCursor(windTextCenterX - w / 2, topY + 48);
        display.print(detailsStr);

        if (windGust > windSpeed) {
            snprintf(detailsStr, sizeof(detailsStr), "Gust %d", windGust);
            display.getTextBounds(detailsStr, 0, 0, &x1, &y1, &w, &h);
            display.setCursor(windTextCenterX - w / 2, topY + 68);
            display.print(detailsStr);
        }

        // Bottom box: Moon Phase - icon on left, text centered on right
        int16_t col5BottomY = topY + smallBoxHeight + boxSpacing;
        display.drawRoundRect(col5X, col5BottomY, colWidth, smallBoxHeight, cornerRadius, GxEPD_RED);

        // Get moon phase info from today's data (daily[0])
        MoonPhaseInfo moonInfo;
        if (dailyCount >= 2) {
            // Determine if waxing by comparing today to tomorrow
            bool isWaxing;
            float todayPhase = daily[0].moonPhase;
            float tomorrowPhase = daily[1].moonPhase;
            if (todayPhase > 0.9 && tomorrowPhase < 0.1) {
                isWaxing = true;  // Crossing from end to start of cycle
            } else if (todayPhase < 0.1 && tomorrowPhase > 0.9) {
                isWaxing = false;
            } else {
                isWaxing = tomorrowPhase > todayPhase;
            }
            moonInfo = getMoonPhaseInfo(todayPhase, isWaxing);
        } else if (dailyCount >= 1) {
            moonInfo = getMoonPhaseInfo(daily[0].moonPhase, daily[0].moonPhase < 0.5);
        } else {
            moonInfo.name = "Unknown";
            moonInfo.icon = ui_icon_moon_first_quarter;
        }

        // Draw moon icon (left side, vertically centered)
        int16_t moonIconX = col5X + 12;
        display.drawBitmap(moonIconX, col5BottomY + (smallBoxHeight - 36) / 2, moonInfo.icon, UI_ICON_WIDTH, UI_ICON_HEIGHT, GxEPD_WHITE, GxEPD_BLACK);

        // Moon phase text (right side, centered in remaining space)
        int16_t moonTextAreaX = moonIconX + UI_ICON_WIDTH + 4;
        int16_t moonTextAreaWidth = col5X + colWidth - moonTextAreaX - 8;
        int16_t moonTextCenterX = moonTextAreaX + moonTextAreaWidth / 2;

        // Use abbreviated phase names to fit
        const char* shortPhase = moonInfo.name;
        if (strcmp(moonInfo.name, "Waxing Crescent") == 0) shortPhase = "Wax Cres";
        else if (strcmp(moonInfo.name, "Waning Crescent") == 0) shortPhase = "Wan Cres";
        else if (strcmp(moonInfo.name, "Waxing Gibbous") == 0) shortPhase = "Wax Gibb";
        else if (strcmp(moonInfo.name, "Waning Gibbous") == 0) shortPhase = "Wan Gibb";
        else if (strcmp(moonInfo.name, "First Quarter") == 0) shortPhase = "1st Qtr";
        else if (strcmp(moonInfo.name, "Third Quarter") == 0) shortPhase = "3rd Qtr";

        display.setFont(&FreeSans9pt7b);
        display.setTextColor(GxEPD_BLACK);
        display.getTextBounds("Moon", 0, 0, &x1, &y1, &w, &h);
        display.setCursor(moonTextCenterX - w / 2, col5BottomY + 32);
        display.print("Moon");

        display.getTextBounds(shortPhase, 0, 0, &x1, &y1, &w, &h);
        display.setCursor(moonTextCenterX - w / 2, col5BottomY + 55);
        display.print(shortPhase);
    }

public:
    WeatherView() : dataFetched(false), lastFetchOk(false), dailyCount(0), hourlyCount(0), temperature(0),
                    feelsLike(0), humidity(0), windSpeed(0), windGust(0), windDirection(0),
                    uvIndex(0.0) {}

    void render(EpdDisplay& display) override {
        display.setFullWindow();
        display.firstPage();
        do {
            display.fillScreen(GxEPD_WHITE);
            resetText(display);

            if (!dataFetched) {
                drawNoData(display, "Loading weather data...");
                continue;
            }

            // Display: 800x480
            // Top: the weather scene with the current conditions on it and a
            // strip of figures below, or plain tiles when there is no scene.
            // Middle: Hourly graph
            // Bottom: 7-day forecast
            if (hasScene) drawSceneHeader(display);
            else drawTileHeader(display);

            int16_t x1, y1;
            uint16_t w, h;
            char detailsStr[64];

            // Layout constants
            int16_t cornerRadius = 8;
            int16_t boxSpacing = 6;
            int16_t margin = 8;

            // === 12-HOUR FORECAST WITH TEMPERATURE GRAPH ===
            int16_t topSectionBottom = 168;
            int16_t forecastY = 385;  // 7-day forecast Y position (moved down for padding)

            if (hourlyCount > 0) {
                // Graph area dimensions
                int16_t graphStartX = 20;
                int16_t graphPadding = 20;  // Padding between graph bottom and forecast
                int16_t availableSpace = forecastY - topSectionBottom - boxSpacing - graphPadding;
                int16_t graphHeight = availableSpace - 10;
                int16_t graphStartY = topSectionBottom + boxSpacing + 5;

                // The scene header reaches a little lower than the tiles do.
                if (hasScene && alertText.length() == 0) {
                    graphStartY += 4;
                    graphHeight -= 4;
                }

                // An official weather alert gets a band across the top of
                // this section, and the graph gives up that much height.
                if (alertText.length() > 0) {
                    // Under the scene's black strip it leaves a white gap,
                    // so the two do not run together.
                    int16_t alertY = hasScene ? STRIP_BOTTOM + 3 : topSectionBottom + 5;
                    int16_t used = alertY + ALERT_BAND_HEIGHT + 2 - (topSectionBottom + 5);
                    drawAlertBand(display, alertText, margin, alertY, 800 - 2 * margin);
                    graphStartY += used;
                    graphHeight -= used;
                }
                int16_t graphWidth = 760;  // 800 - 40px margins
                int16_t columnWidth = graphWidth / 12;  // ~63px per hour

                // Below the temperature curve, from the top down: each
                // hour's temperature, then a row of rain bars standing on a
                // base line, then the hour labels.
                int16_t graphBottomPadding = 72;
                int16_t rainBaseY = graphStartY + graphHeight - 12;
                const int16_t rainBarMaxHeight = 18;
                const int16_t rainBarWidth = 28;
                display.drawFastHLine(graphStartX, rainBaseY, graphWidth, GxEPD_BLACK);

                // Find min and max temperatures for scaling
                int minTemp = hourly[0].temperature;
                int maxTemp = hourly[0].temperature;
                for (int i = 1; i < hourlyCount && i < 12; i++) {
                    if (hourly[i].temperature < minTemp) minTemp = hourly[i].temperature;
                    if (hourly[i].temperature > maxTemp) maxTemp = hourly[i].temperature;
                }

                // Add padding to the temperature range for visual clarity
                int tempRange = maxTemp - minTemp;
                if (tempRange < 10) {
                    minTemp -= 5;
                    maxTemp += 5;
                    tempRange = maxTemp - minTemp;
                }

                // Draw the graph - first pass: lines only
                // Temp graph area: from graphStartY + 42 (icon space at top for 36px icons) to graphStartY + graphHeight - graphBottomPadding
                int16_t graphTopMargin = 42;  // Space for 36px icons above max temp point
                int16_t graphableHeight = graphHeight - graphTopMargin - graphBottomPadding;

                for (int i = 0; i < hourlyCount - 1 && i < 11; i++) {
                    int16_t colX = graphStartX + (i * columnWidth);
                    int16_t centerX = colX + columnWidth / 2;

                    int16_t tempY = graphStartY + graphTopMargin + graphableHeight -
                                    ((hourly[i].temperature - minTemp) * graphableHeight) / tempRange;

                    int16_t nextColX = graphStartX + ((i + 1) * columnWidth);
                    int16_t nextCenterX = nextColX + columnWidth / 2;
                    int16_t nextTempY = graphStartY + graphTopMargin + graphableHeight -
                                        ((hourly[i + 1].temperature - minTemp) * graphableHeight) / tempRange;

                    // Draw line connecting temperature points (red line)
                    display.drawLine(centerX, tempY, nextCenterX, nextTempY, GxEPD_RED);
                }

                // Second pass: draw all other elements
                for (int i = 0; i < hourlyCount && i < 12; i++) {
                    int16_t colX = graphStartX + (i * columnWidth);
                    int16_t centerX = colX + columnWidth / 2;

                    // Map temperature to Y position
                    int16_t tempY = graphStartY + graphTopMargin + graphableHeight -
                                    ((hourly[i].temperature - minTemp) * graphableHeight) / tempRange;

                    // Draw temperature dot (red to match line)
                    display.fillCircle(centerX, tempY, 3, GxEPD_RED);

                    // Draw weather icon above the temperature point (36x36)
                    int16_t hourIconX = centerX - 18;  // 36x36 icon, centered
                    int16_t hourIconY = tempY - 40;
                    WeatherIcons::drawIcon(display, hourly[i].icon.c_str(), hourIconX, hourIconY, 36);

                    // Draw temperature value below the point (larger text)
                    display.setFont(&FreeSans9pt7b);
                    display.setTextColor(GxEPD_BLACK);
                    drawTemperature(display, hourly[i].temperature, centerX, tempY + 18, 3, 1, GxEPD_BLACK);

                    // Chance of rain or snow: a bar whose height is the
                    // chance, with the figure above it. No bar means none.
                    display.setFont(&FreeSans9pt7b);
                    display.setTextColor(GxEPD_BLACK);
                    if (hourly[i].precipitation > 0) {
                        int16_t barHeight = (hourly[i].precipitation * rainBarMaxHeight) / 100;
                        if (barHeight < 2) barHeight = 2;
                        display.fillRect(centerX - rainBarWidth / 2, rainBaseY - barHeight, rainBarWidth, barHeight, GxEPD_BLACK);

                        snprintf(detailsStr, sizeof(detailsStr), "%d%%", hourly[i].precipitation);
                        display.getTextBounds(detailsStr, 0, 0, &x1, &y1, &w, &h);
                        display.setCursor(centerX - w/2, rainBaseY - barHeight - 3);
                        display.print(detailsStr);
                    }

                    // Hour along the bottom ("1 AM")
                    String shortTime = shortenTime(hourly[i].time);
                    display.getTextBounds(shortTime.c_str(), 0, 0, &x1, &y1, &w, &h);
                    display.setCursor(centerX - w/2 - x1, graphStartY + graphHeight + 4);
                    display.print(shortTime.c_str());
                }
            }

            // === 7-DAY FORECAST (starting from tomorrow) ===
            if (dailyCount > 1) {
                int16_t forecastBoxSpacing = 4;
                int16_t forecastTotalWidth = 800 - 20;  // 10px margin each side
                int16_t forecastBoxWidth = (forecastTotalWidth - (6 * forecastBoxSpacing)) / 7;  // ~110px each
                int16_t forecastBoxHeight = 95;
                int16_t startX = 10;

                // The coldest low and warmest high of the days shown. Each
                // day's bar is placed on this scale, so the bars line up
                // from card to card.
                int weekLow = daily[1].low;
                int weekHigh = daily[1].high;
                for (int i = 2; i < dailyCount && i < 8; i++) {
                    if (daily[i].low < weekLow) weekLow = daily[i].low;
                    if (daily[i].high > weekHigh) weekHigh = daily[i].high;
                }
                int weekSpan = weekHigh - weekLow;
                if (weekSpan < 1) weekSpan = 1;

                // Start from index 1 (tomorrow)
                for (int i = 1; i < dailyCount && i < 8; i++) {
                    int16_t boxIndex = i - 1;
                    int16_t boxX = startX + (boxIndex * (forecastBoxWidth + forecastBoxSpacing));

                    // Draw rounded red box for each day
                    display.drawRoundRect(boxX, forecastY, forecastBoxWidth, forecastBoxHeight, cornerRadius, GxEPD_RED);

                    // Day of week, bold
                    display.setFont(&FreeSansBold9pt7b);
                    display.setTextColor(GxEPD_BLACK);
                    String dayShort = daily[i].dayOfWeek.substring(0, 3);
                    display.getTextBounds(dayShort.c_str(), 0, 0, &x1, &y1, &w, &h);
                    display.setCursor(boxX + (forecastBoxWidth - w) / 2 - x1, forecastY + 17);
                    display.print(dayShort.c_str());

                    // Weather icon (centered, use medium 36x36)
                    int16_t dayIconX = boxX + (forecastBoxWidth - 36) / 2;
                    WeatherIcons::drawIcon(display, daily[i].icon.c_str(), dayIconX, forecastY + 19, 36);

                    // Low on the left, high on the right, and between them a
                    // range bar: a thin track for the week's range with a
                    // thick bar from this day's low to its high.
                    display.setFont(&FreeSans9pt7b);
                    display.setTextColor(GxEPD_BLACK);
                    const int16_t tempBaseline = forecastY + 70;
                    char lowStr[8], highStr[8];
                    snprintf(lowStr, sizeof(lowStr), "%d", daily[i].low);
                    snprintf(highStr, sizeof(highStr), "%d", daily[i].high);
                    int16_t lowWidth = textWidth(display, lowStr);
                    int16_t highWidth = textWidth(display, highStr);

                    display.setCursor(boxX + 8, tempBaseline);
                    display.print(lowStr);
                    display.setCursor(boxX + forecastBoxWidth - 8 - highWidth, tempBaseline);
                    display.print(highStr);

                    int16_t trackX = boxX + 8 + lowWidth + 6;
                    int16_t trackWidth = (boxX + forecastBoxWidth - 8 - highWidth - 6) - trackX;
                    int16_t trackY = tempBaseline - 6;
                    display.drawFastHLine(trackX, trackY, trackWidth, GxEPD_BLACK);
                    int16_t barStart = trackX + ((daily[i].low - weekLow) * trackWidth) / weekSpan;
                    int16_t barEnd = trackX + ((daily[i].high - weekLow) * trackWidth) / weekSpan;
                    if (barEnd - barStart < 3) barEnd = barStart + 3;
                    display.fillRect(barStart, trackY - 2, barEnd - barStart, 5, GxEPD_BLACK);

                    // Chance of rain or snow, if any
                    if (daily[i].precipitation > 0) {
                        snprintf(detailsStr, sizeof(detailsStr), "%d%%", daily[i].precipitation);
                        display.getTextBounds(detailsStr, 0, 0, &x1, &y1, &w, &h);
                        display.setCursor(boxX + (forecastBoxWidth - w) / 2, forecastY + 88);
                        display.print(detailsStr);
                    }
                    display.setFont();
                }
            }

        } while (display.nextPage());
    }

    void update() override {
        Serial.println("WeatherView: Fetching weather data...");

        // Without the scene the screen still works, so only the data decides
        // whether this update succeeded.
        JsonDocument doc;
        bool fetched = Api::connect();
        if (fetched) {
            fetched = Api::getJson("/weather", doc);
            if (fetched) {
                hasScene = fetchScene();
                if (!hasScene) Serial.println("No weather scene; drawing the plain header");
            }
            Api::disconnect();
        }
        if (!fetched) {
            lastFetchOk = false;
            return;
        }

        // An official weather alert, if one is in force
        alertText = "";
        const char* alertEvent = doc["alerts"][0]["event"].as<const char*>();
        const char* alertUntil = doc["alerts"][0]["until"].as<const char*>();
        if (alertEvent != nullptr) {
            alertText = String("WEATHER ALERT: ") + alertEvent;
            if (alertUntil != nullptr) alertText = alertText + " " + alertUntil;
        }

        // Parse current weather
        location = doc["location"].as<String>();
        temperature = doc["current"]["temperature"].as<int>();
        feelsLike = doc["current"]["feelsLike"].as<int>();
        condition = doc["current"]["condition"].as<String>();
        icon = doc["current"]["icon"].as<String>();
        humidity = doc["current"]["humidity"].as<int>();
        windSpeed = doc["current"]["windSpeed"].as<int>();
        windGust = doc["current"]["windGust"].as<int>();
        windDirection = doc["current"]["windDirection"].as<int>();
        uvIndex = doc["current"]["uvIndex"].as<float>();
        sunrise = doc["current"]["sunrise"].as<String>();
        sunset = doc["current"]["sunset"].as<String>();
        currentTime = doc["current"]["time"].as<String>();

        // Parse hourly forecast (get next 12 hours)
        JsonArray hourlyArray = doc["hourly"];
        hourlyCount = 0;
        for (JsonObject hour : hourlyArray) {
            if (hourlyCount >= 12) break;

            hourly[hourlyCount].time = hour["time"].as<String>();
            hourly[hourlyCount].temperature = hour["temperature"].as<int>();
            hourly[hourlyCount].icon = hour["icon"].as<String>();
            hourly[hourlyCount].precipitation = hour["precipitationProbability"].as<int>();
            hourlyCount++;
        }

        // Parse daily forecast (get up to 8 days - today + 7 future)
        JsonArray dailyArray = doc["daily"];
        dailyCount = 0;
        for (JsonObject day : dailyArray) {
            if (dailyCount >= 8) break;

            daily[dailyCount].date = day["date"].as<String>();
            daily[dailyCount].dayOfWeek = day["dayOfWeek"].as<String>();
            daily[dailyCount].high = day["high"].as<int>();
            daily[dailyCount].low = day["low"].as<int>();
            daily[dailyCount].condition = day["condition"].as<String>();
            daily[dailyCount].icon = day["icon"].as<String>();
            daily[dailyCount].precipitation = day["precipitationProbability"].as<int>();
            daily[dailyCount].moonPhase = day["moonPhase"].as<float>();
            dailyCount++;
        }

        dataFetched = true;
        lastFetchOk = true;
        Serial.println("Weather data parsed successfully!");
        Serial.print("Location: "); Serial.println(location);
        Serial.print("Temperature: "); Serial.println(temperature);
        Serial.print("Condition: "); Serial.println(condition);
    }

    bool lastUpdateSucceeded() override {
        return lastFetchOk;
    }

    unsigned long refreshIntervalMs() override {
        return 30UL * 60UL * 1000UL;
    }

    const char* getName() override {
        return "weather";
    }

    void onActivate() override {
        Serial.println("WeatherView activated");
    }
};

#endif
