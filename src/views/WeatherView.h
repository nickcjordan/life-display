// The weather view: everything known about the weather, mostly as charts.
//
//   top     the conditions now, then wind, sun, moon and a few figures
//   middle  the next 24 hours: temperature, chance of rain, gusts
//   bottom  the next seven days on one temperature scale
#ifndef WEATHER_VIEW_H
#define WEATHER_VIEW_H

#include "View.h"
#include "WeatherIcons.h"
#include <ArduinoJson.h>
#include <math.h>
#include "../network/Api.h"
#include "../util/LocalTime.h"

#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

class WeatherView : public View {
private:
    static const int MAX_HOURS = 24;
    static const int MAX_DAYS = 8;      // today and the seven after it

    struct Hour {
        time_t at;
        int temperature;
        int rainChance;
        int gust;
        String icon;
    };

    struct Day {
        String name;
        String icon;
        int high;
        int low;
        int rainChance;
        time_t sunrise, sunset;
        time_t moonrise, moonset;       // 0 on a day without one
    };

    Hour hours[MAX_HOURS];
    int hourCount = 0;
    Day days[MAX_DAYS];
    int dayCount = 0;

    time_t now = 0;                     // when the data was made
    String madeAt;                      // the same, ready to draw: "2:45 PM"
    int temperature = 0;
    int feelsLike = 0;
    String condition;
    String icon;
    int humidity = 0;
    int dewPoint = 0;
    int pressure = 0;                   // hPa
    int windSpeed = 0;
    int windGust = 0;
    int windDirection = 0;              // degrees it blows from
    float uvPeak = 0;                   // the day's highest
    float moonPhase = 0;                // 0 new, 0.5 full, 1 new again
    String alertText;                   // an official alert, ready to draw; empty if none

    bool dataFetched = false;           // a fetch has succeeded; old data stays up after a failed one
    bool lastFetchOk = false;

    // ---- Text helpers

    void drawTextCentered(EpdDisplay& display, const String& text, int16_t centerX, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        display.getTextBounds(text.c_str(), 0, 0, &x1, &y1, &w, &h);
        display.setCursor(centerX - w / 2 - x1, baseline);
        display.print(text.c_str());
    }

    void drawTextRight(EpdDisplay& display, const String& text, int16_t right, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        display.getTextBounds(text.c_str(), 0, 0, &x1, &y1, &w, &h);
        display.setCursor(right - w - x1, baseline);
        display.print(text.c_str());
    }

    void drawTextLeft(EpdDisplay& display, const String& text, int16_t left, int16_t baseline) {
        display.setCursor(left, baseline);
        display.print(text.c_str());
    }

    static String clock(time_t at, bool amPm) {
        struct tm local;
        char text[16];
        localtime_r(&at, &local);
        LocalTime::formatClock(local, amPm, text, sizeof(text));
        return String(text);
    }

    // "4 PM"
    static String hourName(int hour) {
        int twelve = hour % 12;
        return String(twelve == 0 ? 12 : twelve) + (hour < 12 ? " AM" : " PM");
    }

    static int localHour(time_t at) {
        struct tm local;
        localtime_r(&at, &local);
        return local.tm_hour;
    }

    static String compassPoint(int degrees) {
        static const char* const points[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
        return String(points[((degrees + 22) / 45) % 8]);
    }

    static const char* uvLevel(float uv) {
        if (uv < 2.5f) return " low";
        if (uv < 5.5f) return "";
        return " high";
    }

    static const char* moonName(float phase) {
        static const char* const names[] = {"New moon", "Waxing crescent", "First quarter", "Waxing gibbous",
                                            "Full moon", "Waning gibbous", "Third quarter", "Waning crescent"};
        return names[(int)(phase * 8 + 0.5f) % 8];
    }

    // How dark it is, from 0 by day to 1 at night, changing smoothly over the
    // three hours around sunrise and sunset.
    float darkness(time_t at) const {
        const float half = 90 * 60;
        float light = 0;
        for (int i = 0; i < dayCount; i++) {
            float up = ((float)(at - days[i].sunrise) + half) / (2 * half);
            float down = ((float)(days[i].sunset - at) + half) / (2 * half);
            float here = up < down ? up : down;
            if (here > light) light = here;
        }
        if (light >= 1) return 0;
        light = light * light * (3 - 2 * light);
        return 1 - light;
    }

    // An even scatter of values from 0 to 1. A pixel is inked where its value
    // is below the wanted shade, which gives greys without visible rows.
    static float ditherThreshold(int16_t x, int16_t y) {
        float n = 0.06711056f * x + 0.00583715f * y;
        n = 52.9829189f * (n - floorf(n));
        return n - floorf(n);
    }

    // ---- The top row

    void drawNow(EpdDisplay& display) {
        display.setFont(&FreeSansBold24pt7b);
        display.setTextSize(2);
        drawTemperature(display, temperature, 92, 78, 9, 3, GxEPD_BLACK);
        display.setTextSize(1);
        WeatherIcons::drawIcon(display, icon.c_str(), 180, 12, 64);

        display.setFont(&FreeSansBold12pt7b);
        String words = condition;
        if (words.length() > 0) words = String((char)toupper(words.charAt(0))) + words.substring(1);
        if (textWidth(display, words) > 236) display.setFont(&FreeSansBold9pt7b);
        drawTextLeft(display, fitText(display, words, 248), 16, 107);

        display.setFont(&FreeSans9pt7b);
        String range = String("Feels ") + feelsLike;
        if (dayCount > 0) range = range + "   Low " + days[0].low + "  High " + days[0].high;
        drawTextLeft(display, range, 16, 132);
    }

    // A dial with the speed inside and a pointer on the rim where the wind
    // comes from.
    void drawWind(EpdDisplay& display, int16_t cx) {
        const int16_t cy = 50, r = 37;
        display.drawCircle(cx, cy, r, GxEPD_BLACK);
        display.drawCircle(cx, cy, r - 1, GxEPD_BLACK);
        for (int i = 0; i < 8; i++) {
            float a = i * PI / 4;
            int16_t inner = i % 2 ? r - 4 : r - 7;
            display.drawLine(cx + lroundf(sinf(a) * inner), cy - lroundf(cosf(a) * inner),
                             cx + lroundf(sinf(a) * r), cy - lroundf(cosf(a) * r), GxEPD_BLACK);
        }

        if (windSpeed > 0) {
            float a = windDirection * PI / 180;
            float dx = sinf(a), dy = -cosf(a);
            int16_t tipX = cx + lroundf(dx * (r - 13)), tipY = cy + lroundf(dy * (r - 13));
            int16_t backX = cx + lroundf(dx * (r + 7)), backY = cy + lroundf(dy * (r + 7));
            int16_t sideX = lroundf(-dy * 9), sideY = lroundf(dx * 9);
            display.fillTriangle(tipX, tipY, backX + sideX, backY + sideY, backX - sideX, backY - sideY, GxEPD_RED);
        }

        display.setFont(&FreeSansBold12pt7b);
        drawTextCentered(display, String(windSpeed), cx, cy + 9);
        display.setFont(&FreeSans9pt7b);
        drawTextCentered(display, windSpeed > 0 ? String("mph from ") + compassPoint(windDirection) : String("Calm"), cx, 110);
        if (windGust > windSpeed) drawTextCentered(display, String("Gusts ") + windGust, cx, 132);
    }

    // The sun's path from sunrise to sunset, with the sun where it is now.
    void drawSun(EpdDisplay& display, int16_t cx) {
        if (dayCount == 0) return;
        const int16_t horizon = 84, rx = 48, ry = 62;
        const Day& today = days[0];
        for (int i = 0; i <= 48; i++) {
            float a = PI * i / 48;
            display.fillRect(cx - lroundf(cosf(a) * rx), horizon - lroundf(sinf(a) * ry), 2, 2, GxEPD_BLACK);
        }
        display.fillRect(cx - rx - 8, horizon, 2 * rx + 17, 2, GxEPD_BLACK);

        if (now >= today.sunrise && now < today.sunset) {
            float a = PI * (float)(now - today.sunrise) / (float)(today.sunset - today.sunrise);
            int16_t x = cx - lroundf(cosf(a) * rx), y = horizon - lroundf(sinf(a) * ry);
            display.fillCircle(x, y, 12, GxEPD_WHITE);
            display.fillCircle(x, y, 9, GxEPD_RED);
        }

        display.setFont(&FreeSans9pt7b);
        drawTextCentered(display, clock(today.sunrise, false), cx - 32, 110);
        drawTextCentered(display, clock(today.sunset, false), cx + 32, 110);
        int minutes = (today.sunset - today.sunrise) / 60;
        drawTextCentered(display, String(minutes / 60) + " h " + (minutes % 60) + " min", cx, 132);
        display.setFont(&FreeSansBold9pt7b);
        drawTextCentered(display, "Sun", cx, 72);
    }

    // The moon as it looks tonight, and when it next rises or sets.
    void drawMoon(EpdDisplay& display, int16_t cx) {
        const int16_t cy = 50, r = 34;
        const float terminator = cosf(2 * PI * moonPhase);
        for (int16_t y = -r; y <= r; y++) {
            float half = sqrtf((float)(r * r - y * y));
            // The dark side is on the left while the moon grows, then on the right.
            int16_t left = lroundf(moonPhase < 0.5f ? -half : -half * terminator);
            int16_t right = lroundf(moonPhase < 0.5f ? half * terminator : half);
            if (right > left) display.drawFastHLine(cx + left, cy + y, right - left, GxEPD_BLACK);
        }
        display.drawCircle(cx, cy, r, GxEPD_BLACK);
        display.drawCircle(cx, cy, r + 1, GxEPD_BLACK);

        display.setFont(&FreeSans9pt7b);
        drawTextCentered(display, moonName(moonPhase), cx, 110);

        time_t next = 0;
        bool rises = false;
        for (int i = 0; i < dayCount; i++) {
            if (days[i].moonrise > now && (next == 0 || days[i].moonrise < next)) { next = days[i].moonrise; rises = true; }
            if (days[i].moonset > now && (next == 0 || days[i].moonset < next)) { next = days[i].moonset; rises = false; }
        }
        if (next != 0) drawTextCentered(display, String(rises ? "Up " : "Sets ") + clock(next, true), cx, 132);
    }

    void drawFigure(EpdDisplay& display, const char* label, const String& value, int16_t baseline) {
        display.setFont(&FreeSans9pt7b);
        drawTextLeft(display, label, 652, baseline);
        display.setFont(&FreeSansBold9pt7b);
        drawTextRight(display, value, 786, baseline);
    }

    void drawFigures(EpdDisplay& display) {
        char inches[8];
        snprintf(inches, sizeof(inches), "%.2f", pressure * 0.02953f);
        drawFigure(display, "Humidity", String(humidity) + "%", 26);
        drawFigure(display, "Dew point", String(dewPoint), 49);
        drawFigure(display, "UV peak", String((int)lroundf(uvPeak)) + uvLevel(uvPeak), 72);
        drawFigure(display, "Pressure", inches, 95);

        if (staleNotice.length() > 0) {
            drawNotice(display, staleNotice, 788, 104, 150, NOTICE_RIGHT);
        } else {
            display.setFont(&FreeSans9pt7b);
            drawTextRight(display, String("As of ") + madeAt, 786, 132);
        }
    }

    // ---- The next 24 hours

    static const int16_t PLOT_LEFT = 62;
    static const int16_t HOUR_WIDTH = 30;

    int16_t hourX(int i) const { return PLOT_LEFT + i * HOUR_WIDTH + HOUR_WIDTH / 2; }

    // Text on a white patch, so the night shading does not run through it.
    void drawPatchText(EpdDisplay& display, const String& text, int16_t centerX, int16_t baseline) {
        int16_t w = textWidth(display, text);
        display.fillRect(centerX - w / 2 - 3, baseline - 15, w + 6, 18, GxEPD_WHITE);
        drawTextCentered(display, text, centerX, baseline);
    }

    void drawHours(EpdDisplay& display) {
        if (hourCount < 2) return;
        const int16_t top = 170, curveTop = 236, curveBottom = 274;
        const int16_t rainBase = 312, rainHeight = 30, shadeBottom = 308;
        const int16_t gustLine = 331, hourLine = 352;
        const int16_t right = PLOT_LEFT + hourCount * HOUR_WIDTH;

        int low = hours[0].temperature, high = low;
        for (int i = 1; i < hourCount; i++) {
            if (hours[i].temperature < low) low = hours[i].temperature;
            if (hours[i].temperature > high) high = hours[i].temperature;
        }
        // A nearly steady temperature is drawn nearly flat.
        const int span = high - low < 12 ? 12 : high - low;
        auto tempY = [&](int t) { return (int16_t)(curveBottom - (t - low) * (curveBottom - curveTop) / span); };

        // Night is a soft shade under the temperature line. It comes in at
        // dusk, goes at dawn, and fades out downwards, above the rain.
        for (int16_t x = PLOT_LEFT; x < right; x++) {
            float hour = (float)(x - hourX(0)) / HOUR_WIDTH;
            float dark = darkness(hours[0].at + (time_t)(hour * 3600));
            if (dark <= 0) continue;
            int i = hour < 0 ? 0 : (int)hour;
            if (i > hourCount - 2) i = hourCount - 2;
            float along = hour - i;
            if (along < 0) along = 0;
            if (along > 1) along = 1;
            float from = tempY(hours[i].temperature), to = tempY(hours[i + 1].temperature);
            int16_t line = (int16_t)(from + (to - from) * along) + 3;
            for (int16_t y = line; y < shadeBottom; y++) {
                float shade = 0.42f * (shadeBottom - y) / (shadeBottom - line);
                if (ditherThreshold(x, y) < shade * dark) display.drawPixel(x, y, GxEPD_BLACK);
            }
        }

        for (int i = 0; i + 1 < hourCount; i++) {
            for (int16_t d = -1; d <= 2; d++) {
                display.drawLine(hourX(i), tempY(hours[i].temperature) + d,
                                 hourX(i + 1), tempY(hours[i + 1].temperature) + d, GxEPD_RED);
            }
        }

        // Rain: a bar for each hour, as tall as the chance of it
        display.drawFastHLine(PLOT_LEFT, rainBase, right - PLOT_LEFT, GxEPD_BLACK);
        int wettest = 0;
        bool snow = false;
        for (int i = 0; i < hourCount; i++) {
            int chance = hours[i].rainChance;
            if (chance > wettest) {
                wettest = chance;
                snow = hours[i].icon == "snow";
            }
            if (chance < 5) continue;
            int16_t height = chance * rainHeight / 100;
            if (height < 2) height = 2;
            display.fillRect(hourX(i) - HOUR_WIDTH / 2 + 2, rainBase - height, HOUR_WIDTH - 4, height, GxEPD_BLACK);
        }

        display.setTextColor(GxEPD_BLACK);
        display.setFont(&FreeSansBold9pt7b);
        drawTextLeft(display, snow ? "Snow" : "Rain", 8, rainBase - 2);
        drawTextLeft(display, "Gusts", 8, gustLine);

        // Every third hour is labelled; the first label is a full column in.
        for (int i = 1; i < hourCount; i += 3) {
            const int16_t x = hourX(i);
            WeatherIcons::drawIcon(display, hours[i].icon.c_str(), x - 18, top, 36);

            const int16_t y = tempY(hours[i].temperature);
            display.fillCircle(x, y, 4, GxEPD_RED);
            display.setFont(&FreeSansBold9pt7b);
            drawPatchText(display, String(hours[i].temperature), x, y - 9);

            display.setFont(&FreeSans9pt7b);
            drawTextCentered(display, String(hours[i].gust), x, gustLine);
            drawTextCentered(display, hourName(localHour(hours[i].at)), x, hourLine);
        }

        display.setFont(&FreeSans9pt7b);
        if (wettest < 5) {
            drawPatchText(display, "None expected", PLOT_LEFT + 62, rainBase - 4);
        } else {
            // The chance, above the tallest bar of each wet spell
            for (int i = 0; i < hourCount; i++) {
                int chance = hours[i].rainChance;
                if (chance < 20) continue;
                bool peak = true;
                for (int j = i - 4; j <= i + 4; j++) {
                    if (j < 0 || j >= hourCount || j == i) continue;
                    if (hours[j].rainChance > chance || (hours[j].rainChance == chance && j < i)) peak = false;
                }
                if (!peak) continue;
                String text = String(chance) + "%";
                int16_t barTop = rainBase - chance * rainHeight / 100;
                int16_t x = hourX(i), half = textWidth(display, text) / 2 + 3;
                if (x < PLOT_LEFT + half) x = PLOT_LEFT + half;
                if (x > right - half) x = right - half;
                if (chance >= 60) {
                    // Tall enough to hold it: white on the bars, on a black patch
                    display.fillRect(x - half, barTop, 2 * half, rainBase - barTop, GxEPD_BLACK);
                    display.setTextColor(GxEPD_WHITE);
                    drawTextCentered(display, text, x, rainBase - 3);
                    display.setTextColor(GxEPD_BLACK);
                } else {
                    drawPatchText(display, text, x, barTop - 3);
                }
            }
        }
    }

    // ---- The week

    void drawWeek(EpdDisplay& display) {
        if (dayCount < 2) return;
        const int16_t top = 364, barTop = 389, barBottom = 456;
        const int16_t columnWidth = 112, left = 8;
        display.fillRect(8, top - 2, 784, 2, GxEPD_BLACK);

        int low = days[1].low, high = days[1].high;
        for (int i = 2; i < dayCount; i++) {
            if (days[i].low < low) low = days[i].low;
            if (days[i].high > high) high = days[i].high;
        }
        const int span = high - low < 10 ? 10 : high - low;
        auto tempY = [&](int t) { return (int16_t)(barBottom - (t - low) * (barBottom - barTop) / span); };

        for (int i = 1; i < dayCount; i++) {
            const int16_t x = left + (i - 1) * columnWidth;
            if (i > 1) display.drawFastVLine(x, top + 8, 100, GxEPD_BLACK);

            const int16_t iconX = x + 34;
            display.setTextColor(GxEPD_BLACK);
            display.setFont(&FreeSansBold9pt7b);
            drawTextCentered(display, days[i].name.substring(0, 3), iconX, top + 20);
            WeatherIcons::drawIcon(display, days[i].icon.c_str(), iconX - 18, top + 28, 36);
            if (days[i].rainChance >= 5) {
                display.setFont(days[i].rainChance >= 50 ? &FreeSansBold9pt7b : &FreeSans9pt7b);
                drawTextCentered(display, String(days[i].rainChance) + "%", iconX, top + 84);
            }

            // From the low up to the high, on one scale for the whole week
            const int16_t barX = x + 86;
            const int16_t yHigh = tempY(days[i].high), yLow = tempY(days[i].low);
            display.fillRoundRect(barX - 5, yHigh, 10, yLow - yHigh + 1 < 8 ? 8 : yLow - yHigh + 1, 4, GxEPD_RED);
            display.setFont(&FreeSansBold9pt7b);
            drawTextCentered(display, String(days[i].high), barX, yHigh - 5);
            display.setFont(&FreeSans9pt7b);
            drawTextCentered(display, String(days[i].low), barX, yLow + 17);
        }
    }

    static time_t epoch(JsonVariantConst iso) {
        time_t at = 0;
        LocalTime::epochFromIsoUtc(iso.as<const char*>(), at);
        return at;
    }

public:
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

            display.setTextColor(GxEPD_BLACK);
            drawNow(display);
            drawWind(display, 322);
            drawSun(display, 444);
            drawMoon(display, 572);
            drawFigures(display);

            if (alertText.length() > 0) drawAlertBand(display, alertText, 8, 146, 784);
            else display.fillRect(8, 154, 784, 2, GxEPD_BLACK);

            drawHours(display);
            drawWeek(display);
            display.setFont();
        } while (display.nextPage());
    }

    void update() override {
        Serial.println("WeatherView: Fetching weather data...");

        JsonDocument doc;
        if (!Api::fetchJson("/weather", doc)) {
            lastFetchOk = false;
            return;
        }

        alertText = "";
        const char* alertEvent = doc["alerts"][0]["event"].as<const char*>();
        const char* alertUntil = doc["alerts"][0]["until"].as<const char*>();
        if (alertEvent != nullptr) {
            alertText = String("WEATHER ALERT: ") + alertEvent;
            if (alertUntil != nullptr) alertText = alertText + " " + alertUntil;
        }

        now = epoch(doc["timestamp"]);
        JsonObjectConst current = doc["current"];
        madeAt = current["time"].as<String>();
        temperature = current["temperature"].as<int>();
        feelsLike = current["feelsLike"].as<int>();
        condition = current["condition"].as<String>();
        icon = current["icon"].as<String>();
        humidity = current["humidity"].as<int>();
        dewPoint = current["dewPoint"].as<int>();
        pressure = current["pressure"].as<int>();
        windSpeed = current["windSpeed"].as<int>();
        windGust = current["windGust"].as<int>();
        windDirection = current["windDirection"].as<int>();

        hourCount = 0;
        for (JsonObjectConst hour : doc["hourly"].as<JsonArrayConst>()) {
            if (hourCount >= MAX_HOURS) break;
            Hour& h = hours[hourCount++];
            h.at = epoch(hour["timestamp"]);
            h.temperature = hour["temperature"].as<int>();
            h.rainChance = hour["precipitationProbability"].as<int>();
            h.gust = hour["windGust"].as<int>();
            h.icon = hour["icon"].as<String>();
        }

        dayCount = 0;
        for (JsonObjectConst day : doc["daily"].as<JsonArrayConst>()) {
            if (dayCount >= MAX_DAYS) break;
            if (dayCount == 0) {
                uvPeak = day["uvIndex"].as<float>();
                moonPhase = day["moonPhase"].as<float>();
            }
            Day& d = days[dayCount++];
            d.name = day["dayOfWeek"].as<String>();
            d.icon = day["icon"].as<String>();
            d.high = day["high"].as<int>();
            d.low = day["low"].as<int>();
            d.rainChance = day["precipitationProbability"].as<int>();
            d.sunrise = epoch(day["sunrise"]);
            d.sunset = epoch(day["sunset"]);
            d.moonrise = epoch(day["moonrise"]);
            d.moonset = epoch(day["moonset"]);
        }

        dataFetched = true;
        lastFetchOk = true;
        Serial.println(String("Weather data parsed: ") + hourCount + " hours, " + dayCount + " days");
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
