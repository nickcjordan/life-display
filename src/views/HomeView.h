// Home dashboard: the default screen. A picture of the house in the current
// weather with the conditions printed on its sky, the date, the next twelve
// hours, tomorrow and the top headlines, from /home and /weather/scene. On a
// birthday, anniversary or holiday the headlines make room for a red box.
#ifndef HOME_VIEW_H
#define HOME_VIEW_H

#include "View.h"
#include "EventMarks.h"
#include "WeatherIcons.h"
#include <ArduinoJson.h>
#include "../network/Api.h"
#include "../util/Calendar.h"
#include "../util/LocalTime.h"
#include "../util/ScenePicture.h"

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
    static const int MAX_HIGHLIGHTS = 2;
    static const int MAX_OCCASIONS = 3;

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

    // A birthday, anniversary or holiday that falls today
    struct Occasion {
        EventMarks::Kind kind;
        String label;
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
    int windSpeed;
    String highlights[MAX_HIGHLIGHTS];   // what matters today, most useful first
    int highlightCount = 0;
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

    Occasion occasions[MAX_OCCASIONS];  // usually none
    int occasionCount = 0;

    // The scene is a picture of the current weather, drawn by the API. It is
    // kept between fetches; hasScene says whether it matches the data above.
    uint8_t* sceneData = nullptr;
    bool hasScene = false;

    // Where the parts of the screen meet
    static const int16_t STRIP_TOP = ScenePicture::HEIGHT;
    static const int16_t STRIP_BOTTOM = STRIP_TOP + 38;
    static const int16_t HEADLINES_TOP = 308;
    static const int16_t BOX_LEFT = 608, BOX_WIDTH = 176;    // in line with tomorrow's weather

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

    // Top: the picture with the current conditions printed on its sky.
    // Without a picture, the same words on white beside a weather icon.
    void drawScene(EpdDisplay& display) {
        uint16_t ink = GxEPD_BLACK;
        if (hasScene) {
            display.drawBitmap(0, 0, ScenePicture::blackPlane(sceneData), ScenePicture::WIDTH, ScenePicture::HEIGHT, GxEPD_BLACK);
            display.drawBitmap(0, 0, ScenePicture::redPlane(sceneData), ScenePicture::WIDTH, ScenePicture::HEIGHT, GxEPD_RED);
            if (ScenePicture::whiteText(sceneData)) ink = GxEPD_WHITE;
        } else if (hasWeather) {
            WeatherIcons::drawIcon(display, icon.c_str(), 640, 50, 64);
        }
        display.setTextColor(ink);

        if (hasWeather) {
            char line[32];

            // The largest font in use, doubled, with a degree ring
            display.setFont(&FreeSansBold24pt7b);
            display.setTextSize(2);
            snprintf(line, sizeof(line), "%d", temperature);
            const int16_t left = 20;
            const int16_t ring = 9;
            int16_t tempWidth = textWidth(display, line);
            drawTemperature(display, temperature, left + (tempWidth + 3 + 2 * ring) / 2, 78, ring, 3, ink);
            display.setTextSize(1);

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
            snprintf(line, sizeof(line), "Low %d   High %d", low, high);
            display.setCursor(detailX, 76);
            display.print(line);
        } else {
            display.setFont(&FreeSans12pt7b);
            display.setCursor(20, 76);
            display.print("Weather is unavailable right now.");
        }

        // Top right: when the data was built, or since when it is out of date
        const int16_t rightEdge = 800 - 12;
        if (staleNotice.length() > 0) {
            drawNotice(display, staleNotice, rightEdge, 4, 200, NOTICE_RIGHT);
        } else {
            String updated = String("Updated ") + updatedAt;
            display.setFont(&FreeSans9pt7b);
            display.setCursor(rightEdge - textWidth(display, updated), 21);
            display.print(updated.c_str());
        }
        display.setTextColor(GxEPD_BLACK);
    }

    // Under the picture: the date and what matters today, white on black.
    void drawDateStrip(EpdDisplay& display) {
        display.fillRect(0, STRIP_TOP, 800, STRIP_BOTTOM - STRIP_TOP, GxEPD_BLACK);
        display.setTextColor(GxEPD_WHITE);

        display.setFont(&FreeSans18pt7b);
        display.setCursor(16, STRIP_TOP + 29);
        display.print((dayOfWeek + ", " + monthDay).c_str());

        if (hasWeather) {
            // An API that sends no highlights still gets two plain figures.
            String shown[MAX_HIGHLIGHTS] = {String("Wind ") + windSpeed + " mph", String("Rain today ") + rainChance + "%"};
            int count = MAX_HIGHLIGHTS;
            if (highlightCount > 0) {
                count = highlightCount;
                for (int i = 0; i < count; i++) shown[i] = highlights[i];
            }

            // From the right edge, the most useful one nearest the date. The
            // second is left out if both do not fit beside the date.
            const int16_t gap = 14;
            const int16_t room = 800 - 16 - display.getCursorX() - 20;
            display.setFont(&FreeSansBold9pt7b);
            int16_t width = textWidth(display, shown[0]);
            if (count > 1) {
                int16_t both = width + 2 * gap + textWidth(display, shown[1]);
                if (both <= room) width = both;
                else count = 1;
            }
            int16_t x = 800 - 16 - width;
            for (int i = 0; i < count; i++) {
                if (i > 0) display.drawFastVLine(x - gap, STRIP_TOP + 10, STRIP_BOTTOM - STRIP_TOP - 20, GxEPD_WHITE);
                display.setCursor(x, STRIP_TOP + 25);
                display.print(shown[i].c_str());
                x += textWidth(display, shown[i]) + 2 * gap;
            }
        }
        display.setTextColor(GxEPD_BLACK);
    }

    // Middle: six two-hour steps on the left, tomorrow on the right.
    void drawForecast(EpdDisplay& display, int16_t top) {
        if (!hasWeather) return;

        const int16_t columnWidth = 98;
        char line[32];

        for (int i = 0; i < hourCount; i++) {
            int16_t centerX = 16 + i * columnWidth + columnWidth / 2;

            display.setFont(&FreeSans9pt7b);
            display.setTextColor(GxEPD_BLACK);
            display.setCursor(centerX - textWidth(display, hours[i].time) / 2, top + 16);
            display.print(hours[i].time.c_str());

            WeatherIcons::drawIcon(display, hours[i].icon.c_str(), centerX - 18, top + 21, 36);

            display.setFont(&FreeSansBold12pt7b);
            drawTemperature(display, hours[i].temperature, centerX, top + 78, 4, 2, GxEPD_BLACK);

            // The % sign is what tells a rain chance from a temperature.
            if (hours[i].rainChance > 0) {
                display.setFont(&FreeSans9pt7b);
                snprintf(line, sizeof(line), "%d%%", hours[i].rainChance);
                display.setCursor(centerX - textWidth(display, line) / 2, top + 99);
                display.print(line);
            }
        }

        if (!hasTomorrow) return;

        const int16_t panelX = 622;
        const int16_t panelWidth = 800 - 16 - panelX;
        display.drawFastVLine(608, top + 4, 96, GxEPD_BLACK);

        display.setFont(&FreeSansBold9pt7b);
        display.setTextColor(GxEPD_BLACK);
        display.setCursor(panelX, top + 16);
        display.print("Tomorrow");

        WeatherIcons::drawIcon(display, tomorrowIcon.c_str(), panelX, top + 23, 36);

        display.setFont(&FreeSans12pt7b);
        snprintf(line, sizeof(line), "%d - %d", tomorrowLow, tomorrowHigh);
        display.setCursor(panelX + 48, top + 49);
        display.print(line);

        display.setFont(&FreeSans9pt7b);
        display.setCursor(panelX, top + 78);
        display.print(fitText(display, tomorrowCondition, panelWidth).c_str());

        if (tomorrowRainChance > 0) {
            snprintf(line, sizeof(line), "Rain %d%%", tomorrowRainChance);
            display.setCursor(panelX, top + 98);
            display.print(line);
        }
    }

    // What falls on the day the data was built: birthdays and anniversaries
    // from the API, then the holidays, which are worked out here.
    void findOccasions(JsonVariantConst special) {
        occasionCount = 0;
        for (JsonObjectConst item : special.as<JsonArrayConst>()) {
            if (occasionCount >= MAX_OCCASIONS) return;
            occasions[occasionCount++] = {EventMarks::kindFrom(item["kind"] | ""), text(item["label"])};
        }

        struct tm built;
        if (!LocalTime::fromIsoUtc(timestamp.c_str(), built)) return;
        const char* names[Calendar::MAX_HOLIDAYS_PER_DAY];
        const int holidays = Calendar::holidaysOn(
            Calendar::dayNumber(built.tm_year + 1900, built.tm_mon + 1, built.tm_mday), names);
        for (int i = 0; i < holidays && occasionCount < MAX_OCCASIONS; i++) {
            occasions[occasionCount++] = {EventMarks::HOLIDAY, String(names[i])};
        }
    }

    // Whether every word of the text fits on a line by itself.
    bool wordsFit(EpdDisplay& display, const String& text, int16_t width) {
        int start = 0;
        while (start < (int)text.length()) {
            int end = text.indexOf(' ', start);
            if (end < 0) end = text.length();
            if (textWidth(display, text.substring(start, end)) > width) return false;
            start = end + 1;
        }
        return true;
    }

    // Beside the headlines, only on a day with an occasion: a red box, with
    // one large picture above its name, or a row for each if there are more.
    void drawOccasions(EpdDisplay& display, int16_t top) {
        const int16_t bottom = 472;
        const int16_t height = bottom - top;
        const int16_t padding = 8;
        display.fillRoundRect(BOX_LEFT, top, BOX_WIDTH, height, 6, GxEPD_RED);
        display.setTextColor(GxEPD_WHITE);
        String lines[3];

        if (occasionCount == 1) {
            const Occasion& occasion = occasions[0];
            const int16_t room = BOX_WIDTH - 2 * padding;
            display.setFont(&FreeSansBold12pt7b);
            int16_t pitch = 25;
            if (!wordsFit(display, occasion.label, room)) {
                display.setFont(&FreeSansBold9pt7b);
                pitch = 20;
            }
            const int count = wrapToWidth(display, occasion.label, room, lines, 3);
            const int16_t scale = 2;
            const int16_t picture = 20 * scale;
            int16_t y = top + (height - picture - 10 - count * pitch) / 2;
            EventMarks::draw(display, occasion.kind, BOX_LEFT + (BOX_WIDTH - 18 * scale) / 2, y, GxEPD_WHITE, GxEPD_RED, scale);
            y += picture + 10;
            for (int i = 0; i < count; i++) {
                display.setCursor(BOX_LEFT + (BOX_WIDTH - (int16_t)textWidth(display, lines[i])) / 2, y + pitch - 7 + i * pitch);
                display.print(lines[i].c_str());
            }
        } else {
            const int16_t row = (height - 8) / occasionCount;
            const int16_t textX = BOX_LEFT + padding + 18 + 9;
            display.setFont(&FreeSansBold9pt7b);
            for (int i = 0; i < occasionCount; i++) {
                const int16_t middle = top + 4 + i * row + row / 2;
                EventMarks::draw(display, occasions[i].kind, BOX_LEFT + padding, middle - 10, GxEPD_WHITE, GxEPD_RED);
                const int count = wrapToWidth(display, occasions[i].label, BOX_LEFT + BOX_WIDTH - 6 - textX, lines, occasionCount > 2 ? 2 : 3);
                for (int j = 0; j < count; j++) {
                    display.setCursor(textX, middle + 6 - (count - 1) * 9 + j * 18);
                    display.print(lines[j].c_str());
                }
            }
        }
        display.setTextColor(GxEPD_BLACK);
    }

    // Bottom: up to three headlines, each with its source and time, left of
    // right. They share the space below top; titles get maxLines at most.
    void drawHeadlines(EpdDisplay& display, int16_t top, int16_t right, int maxLines) {
        display.setTextColor(GxEPD_BLACK);

        if (headlineCount == 0) {
            display.setFont(&FreeSans12pt7b);
            display.setCursor(16, top + 34);
            display.print("News is unavailable right now.");
            return;
        }

        const int16_t textX = 34;
        const int16_t textWidthMax = right - textX;
        const int16_t slotHeight = (480 - top) / MAX_HEADLINES;
        const int16_t linePitch = 17;

        for (int i = 0; i < headlineCount; i++) {
            display.setFont(&FreeSansBold9pt7b);
            String lines[2];
            int lineCount = wrapToWidth(display, headlines[i].title, textWidthMax, lines, maxLines);

            // Centred in its slot, so short headlines sit evenly too
            int16_t y = top + i * slotHeight + (slotHeight - (lineCount + 1) * linePitch) / 2;

            // A filled square marks the start of each headline.
            display.fillRect(16, y + 4, 9, 9, GxEPD_RED);

            for (int line = 0; line < lineCount; line++) {
                display.setCursor(textX, y + 13 + line * linePitch);
                display.print(lines[line].c_str());
            }

            String meta = headlines[i].source;
            String published = publishedLabel(headlines[i].publishedAt);
            if (published.length() > 0) {
                if (meta.length() > 0) meta += ", ";
                meta += published;
            }

            display.setFont(&FreeSans9pt7b);
            display.setCursor(textX, y + 13 + lineCount * linePitch);
            display.print(fitText(display, meta, textWidthMax).c_str());
        }
    }

public:
    HomeView() : hasWeather(false), temperature(0), feelsLike(0), high(0), low(0), rainChance(0), windSpeed(0),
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

            drawScene(display);
            drawDateStrip(display);

            // An official weather alert gets a band under the date. What is
            // below moves down, and headlines are cut to one line.
            int16_t shift = 0;
            if (hasWeather && alertText.length() > 0) {
                drawAlertBand(display, alertText, 16, STRIP_BOTTOM + 4, 768);
                shift = ALERT_BAND_HEIGHT + 5;
            }
            drawForecast(display, STRIP_BOTTOM + 7 + shift);
            drawRule(display, HEADLINES_TOP - 8 + shift);
            const bool box = occasionCount > 0;
            drawHeadlines(display, HEADLINES_TOP - 4 + shift, box ? BOX_LEFT - 16 : 800 - 16, shift > 0 ? 1 : 2);
            if (box) drawOccasions(display, HEADLINES_TOP + 2 + shift);

            display.setFont();
        } while (display.nextPage());

        if (dataFetched) renderedHash = contentHash;
    }

    void update() override {
        Serial.println("HomeView: Fetching home data...");

        // Without the picture the screen still works, so only the data
        // decides whether this update succeeded.
        JsonDocument doc;
        bool fetched = Api::connect();
        if (fetched) {
            fetched = Api::getJson("/home", doc);
            if (fetched) {
                hasScene = !doc["weather"].isNull() && fetchScene();
                if (!hasScene) Serial.println("No weather scene; drawing a plain header");
            }
            Api::disconnect();
        }
        if (!fetched) {
            lastFetchOk = false;
            return;
        }

        dayOfWeek = text(doc["date"]["dayOfWeek"]);
        monthDay = text(doc["date"]["monthDay"]);
        updatedAt = text(doc["time"]);
        timestamp = text(doc["timestamp"]);
        contentHash = text(doc["contentHash"]);
        findOccasions(doc["today"]);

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
            windSpeed = weather["windSpeed"] | 0;
            highlightCount = 0;
            for (JsonVariantConst highlight : weather["highlights"].as<JsonArrayConst>()) {
                if (highlightCount >= MAX_HIGHLIGHTS) break;
                highlights[highlightCount++] = text(highlight);
            }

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
