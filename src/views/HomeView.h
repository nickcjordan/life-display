// Home dashboard: the default screen. The date, current weather, the next
// twelve hours, tomorrow and the top headlines, from one request to /home.
#ifndef HOME_VIEW_H
#define HOME_VIEW_H

#include "View.h"
#include "WeatherIcons.h"
#include <ArduinoJson.h>
#include "../network/Api.h"
#include "../util/LocalTime.h"

#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

class HomeView : public View {
private:
    static const int MAX_HOURS = 6;
    static const int MAX_HEADLINES = 3;

    struct Hour {
        String time;
        int temperature;
        String icon;
        int rainChance;
    };

    struct Headline {
        String title;
        String source;
        String publishedAt;
    };

    // Date and when the data was built
    String dayOfWeek;
    String monthDay;
    String updatedAt;   // local time, e.g. "3:07 PM"
    String timestamp;   // the same moment, ISO 8601 UTC

    // The API's hash of everything this screen shows, and the hash of what
    // was last drawn. Equal means a redraw would change nothing.
    String contentHash;
    String renderedHash;

    // Current weather. hasWeather is false when the API had none to give.
    bool hasWeather;
    String condition;
    String icon;
    int temperature;
    int feelsLike;
    int high;
    int low;
    int rainChance;
    String alertText;   // an official weather alert, ready to draw; empty if none

    Hour hours[MAX_HOURS];
    int hourCount;

    bool hasTomorrow;
    String tomorrowCondition;
    String tomorrowIcon;
    int tomorrowHigh;
    int tomorrowLow;
    int tomorrowRainChance;

    Headline headlines[MAX_HEADLINES];
    int headlineCount;

    bool dataFetched;   // true once any fetch has succeeded; old data stays on screen after a failed refresh
    bool lastFetchOk;   // result of the most recent fetch

    // A JSON string, or "" if the value is missing or null.
    static String text(JsonVariantConst value) {
        const char* s = value.as<const char*>();
        return s ? String(s) : String();
    }

    // "12:16 AM" if the article was published on the day the data was
    // built, otherwise its date ("Dec 28").
    String publishedLabel(const String& publishedAt) {
        struct tm published;
        if (!LocalTime::fromIsoUtc(publishedAt.c_str(), published)) return String();

        struct tm built;
        bool sameDay = LocalTime::fromIsoUtc(timestamp.c_str(), built) &&
                       built.tm_year == published.tm_year && built.tm_yday == published.tm_yday;

        char label[16];
        if (sameDay) {
            LocalTime::formatClock(published, true, label, sizeof(label));
        } else {
            LocalTime::formatMonthDay(published, label, sizeof(label));
        }
        return String(label);
    }

    void drawRule(EpdDisplay& display, int16_t y) {
        display.fillRect(16, y, 768, 2, GxEPD_BLACK);
    }

    // Top right: icon, large temperature, and a column of details.
    void drawCurrentWeather(EpdDisplay& display) {
        if (!hasWeather) {
            display.setFont(&FreeSans12pt7b);
            display.setTextColor(GxEPD_BLACK);
            display.setCursor(360, 76);
            display.print("Weather is unavailable right now.");
            return;
        }

        WeatherIcons::drawIcon(display, icon.c_str(), 346, 34, 64);

        // The largest font in use, doubled
        display.setFont(&FreeSansBold24pt7b);
        display.setTextSize(2);
        drawTemperature(display, temperature, 510, 100, 9, 3, GxEPD_BLACK);
        display.setTextSize(1);

        const int16_t detailX = 622;
        const int16_t detailWidth = 800 - 16 - detailX;
        char line[32];

        // The condition on one larger line if it fits, otherwise on two
        // smaller ones ("thunderstorm with heavy rain").
        display.setTextColor(GxEPD_BLACK);
        display.setFont(&FreeSans12pt7b);
        if (textWidth(display, condition) <= detailWidth) {
            display.setCursor(detailX, 44);
            display.print(condition.c_str());
            display.setFont(&FreeSans9pt7b);
        } else {
            display.setFont(&FreeSans9pt7b);
            String conditionLines[2];
            int conditionLineCount = wrapToWidth(display, condition, detailWidth, conditionLines, 2);
            for (int i = 0; i < conditionLineCount; i++) {
                display.setCursor(detailX, 30 + i * 18);
                display.print(conditionLines[i].c_str());
            }
        }

        snprintf(line, sizeof(line), "Feels like %d", feelsLike);
        display.setCursor(detailX, 70);
        display.print(line);

        snprintf(line, sizeof(line), "Low %d  High %d", low, high);
        display.setCursor(detailX, 92);
        display.print(line);

        snprintf(line, sizeof(line), "Rain today %d%%", rainChance);
        display.setCursor(detailX, 114);
        display.print(line);
    }

    // Middle: six two-hour steps on the left, tomorrow on the right. top is
    // normally 0; it moves the strip down when an alert band sits above it.
    void drawForecast(EpdDisplay& display, int16_t top) {
        if (!hasWeather) return;

        const int16_t columnWidth = 98;
        char line[32];

        for (int i = 0; i < hourCount; i++) {
            int16_t centerX = 16 + i * columnWidth + columnWidth / 2;

            display.setFont(&FreeSans9pt7b);
            display.setTextColor(GxEPD_BLACK);
            display.setCursor(centerX - textWidth(display, hours[i].time) / 2, top + 166);
            display.print(hours[i].time.c_str());

            WeatherIcons::drawIcon(display, hours[i].icon.c_str(), centerX - 18, top + 172, 36);

            display.setFont(&FreeSansBold12pt7b);
            drawTemperature(display, hours[i].temperature, centerX, top + 234, 4, 2, GxEPD_BLACK);

            // The % sign is what tells a rain chance from a temperature.
            if (hours[i].rainChance > 0) {
                display.setFont(&FreeSans9pt7b);
                snprintf(line, sizeof(line), "%d%%", hours[i].rainChance);
                display.setCursor(centerX - textWidth(display, line) / 2, top + 258);
                display.print(line);
            }
        }

        if (!hasTomorrow) return;

        const int16_t panelX = 622;
        const int16_t panelWidth = 800 - 16 - panelX;
        display.drawFastVLine(608, top + 152, 108 - top, GxEPD_BLACK);

        display.setFont(&FreeSansBold9pt7b);
        display.setTextColor(GxEPD_BLACK);
        display.setCursor(panelX, top + 166);
        display.print("Tomorrow");

        WeatherIcons::drawIcon(display, tomorrowIcon.c_str(), panelX, top + 174, 36);

        display.setFont(&FreeSans12pt7b);
        snprintf(line, sizeof(line), "%d - %d", tomorrowLow, tomorrowHigh);
        display.setCursor(panelX + 48, top + 200);
        display.print(line);

        display.setFont(&FreeSans9pt7b);
        display.setCursor(panelX, top + 234);
        display.print(fitText(display, tomorrowCondition, panelWidth).c_str());

        if (tomorrowRainChance > 0) {
            snprintf(line, sizeof(line), "Rain %d%%", tomorrowRainChance);
            display.setCursor(panelX, top + 256);
            display.print(line);
        }
    }

    // Bottom: up to three headlines, each with its source and time.
    void drawHeadlines(EpdDisplay& display) {
        display.setTextColor(GxEPD_BLACK);

        if (headlineCount == 0) {
            display.setFont(&FreeSans12pt7b);
            display.setCursor(16, 310);
            display.print("News is unavailable right now.");
            return;
        }

        const int16_t textX = 36;
        const int16_t textWidthMax = 800 - 16 - textX;
        const int16_t slotHeight = 65;
        const int16_t linePitch = 22;

        for (int i = 0; i < headlineCount; i++) {
            int16_t top = 282 + i * slotHeight;

            // A filled square marks the start of each headline.
            display.fillRect(16, top + 7, 10, 10, GxEPD_RED);

            display.setFont(&FreeSansBold12pt7b);
            String lines[2];
            int lineCount = wrapToWidth(display, headlines[i].title, textWidthMax, lines, 2);
            for (int line = 0; line < lineCount; line++) {
                display.setCursor(textX, top + 18 + line * linePitch);
                display.print(lines[line].c_str());
            }

            String meta = headlines[i].source;
            String published = publishedLabel(headlines[i].publishedAt);
            if (published.length() > 0) {
                if (meta.length() > 0) meta += ", ";
                meta += published;
            }

            display.setFont(&FreeSans9pt7b);
            display.setCursor(textX, top + 14 + lineCount * linePitch);
            display.print(fitText(display, meta, textWidthMax).c_str());
        }
    }

public:
    HomeView() : hasWeather(false), temperature(0), feelsLike(0), high(0), low(0), rainChance(0),
                 hourCount(0), hasTomorrow(false), tomorrowHigh(0), tomorrowLow(0), tomorrowRainChance(0),
                 headlineCount(0), dataFetched(false), lastFetchOk(false) {}

    void render(EpdDisplay& display) override {
        display.setFullWindow();
        display.firstPage();
        do {
            display.fillScreen(GxEPD_WHITE);
            resetText(display);

            if (!dataFetched) {
                drawNoData(display, "Loading...");
                continue;
            }

            // Top left: the date
            display.setTextColor(GxEPD_BLACK);
            display.setFont(&FreeSansBold24pt7b);
            display.setCursor(16, 54);
            display.print(dayOfWeek.c_str());

            display.setFont(&FreeSans18pt7b);
            display.setCursor(16, 94);
            display.print(monthDay.c_str());

            // When the screen was last drawn or, if the data is out of
            // date, a notice saying since when.
            if (staleNotice.length() > 0) {
                drawNotice(display, staleNotice, 16, 103, 300, NOTICE_LEFT);
            } else {
                display.setFont(&FreeSans9pt7b);
                display.setCursor(16, 124);
                display.print((String("Updated ") + updatedAt).c_str());
            }

            drawCurrentWeather(display);

            // An official weather alert takes the place of the rule under
            // the top band.
            // The forecast strip moves down a little to make room for it.
            int16_t forecastTop = 0;
            if (hasWeather && alertText.length() > 0) {
                drawAlertBand(display, alertText, 16, 133, 768);
                forecastTop = 6;
            } else {
                drawRule(display, 140);
            }
            drawForecast(display, forecastTop);
            drawRule(display, 270);
            drawHeadlines(display);

            display.setFont();
        } while (display.nextPage());

        if (dataFetched) renderedHash = contentHash;
    }

    void update() override {
        Serial.println("HomeView: Fetching home data...");

        JsonDocument doc;
        if (!Api::fetchJson("/home", doc)) {
            lastFetchOk = false;
            return;
        }

        dayOfWeek = text(doc["date"]["dayOfWeek"]);
        monthDay = text(doc["date"]["monthDay"]);
        updatedAt = text(doc["time"]);
        timestamp = text(doc["timestamp"]);
        contentHash = text(doc["contentHash"]);

        JsonObjectConst weather = doc["weather"];
        hasWeather = !weather.isNull();
        hourCount = 0;
        hasTomorrow = false;

        if (hasWeather) {
            condition = text(weather["condition"]);
            icon = text(weather["icon"]);
            temperature = weather["temperature"] | 0;
            feelsLike = weather["feelsLike"] | 0;
            high = weather["high"] | 0;
            low = weather["low"] | 0;
            rainChance = weather["rainChance"] | 0;

            alertText = "";
            JsonObjectConst alert = weather["alert"];
            if (!alert.isNull()) {
                alertText = String("WEATHER ALERT: ") + text(alert["event"]) + " " + text(alert["until"]);
            }

            for (JsonObjectConst hour : weather["hours"].as<JsonArrayConst>()) {
                if (hourCount >= MAX_HOURS) break;
                hours[hourCount].time = text(hour["time"]);
                hours[hourCount].temperature = hour["temperature"] | 0;
                hours[hourCount].icon = text(hour["icon"]);
                hours[hourCount].rainChance = hour["rainChance"] | 0;
                hourCount++;
            }

            JsonObjectConst tomorrow = weather["tomorrow"];
            hasTomorrow = !tomorrow.isNull();
            if (hasTomorrow) {
                tomorrowCondition = text(tomorrow["condition"]);
                tomorrowIcon = text(tomorrow["icon"]);
                tomorrowHigh = tomorrow["high"] | 0;
                tomorrowLow = tomorrow["low"] | 0;
                tomorrowRainChance = tomorrow["rainChance"] | 0;
            }
        }

        headlineCount = 0;
        for (JsonObjectConst headline : doc["headlines"].as<JsonArrayConst>()) {
            if (headlineCount >= MAX_HEADLINES) break;
            headlines[headlineCount].title = text(headline["title"]);
            headlines[headlineCount].source = text(headline["source"]);
            headlines[headlineCount].publishedAt = text(headline["publishedAt"]);
            headlineCount++;
        }

        dataFetched = true;
        lastFetchOk = true;
        Serial.print("Home data parsed: ");
        Serial.print(dayOfWeek);
        Serial.print(", weather ");
        Serial.print(hasWeather ? "yes" : "no");
        Serial.print(", headlines ");
        Serial.println(headlineCount);
    }

    bool lastUpdateSucceeded() override {
        return lastFetchOk;
    }

    bool contentChanged() override {
        return contentHash.length() == 0 || contentHash != renderedHash;
    }

    unsigned long refreshIntervalMs() override {
        return 30UL * 60UL * 1000UL;
    }

    const char* getName() override {
        return "home";
    }
};

#endif
