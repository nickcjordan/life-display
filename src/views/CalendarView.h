// The calendar view: today's date in large figures, the days ahead worth
// knowing about, and six weeks starting with this month, with holidays and
// moon phases marked.
//
// Only the date comes from the network; everything else is worked out in
// util/Calendar.h. The screen changes once a day.
#ifndef CALENDAR_VIEW_H
#define CALENDAR_VIEW_H

#include "View.h"
#include <ArduinoJson.h>
#include "../fonts/BigDigits.h"
#include "../network/Api.h"
#include "../util/Calendar.h"
#include "../util/LocalTime.h"

#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>

class CalendarView : public View {
private:
    static const int WEEKS = 6;
    static const int CELLS = WEEKS * 7;
    static const int MAX_EVENTS = 3;

    static const int16_t STRIP = 36;            // black strip across the top
    static const int16_t LEFT = 12, LEFT_WIDTH = 236;
    static const int16_t GRID_LEFT = 270, GRID_TOP = 64, CELL_WIDTH = 74, CELL_HEIGHT = 69;

    struct Event {
        long day;
        const char* name;
    };

    long today = 0;
    long renderedDay = 0;                       // the date last drawn
    long gridStart = 0;                         // the Sunday in the top left cell
    bool holiday[CELLS];
    int moon[CELLS];                            // a Calendar::Moon
    const char* todayNames[Calendar::MAX_HOLIDAYS_PER_DAY];
    int todayCount = 0;
    Event events[MAX_EVENTS];
    int eventCount = 0;
    int nextMoon = 0;                           // the next phase, today's included
    long nextMoonDay = 0;

    bool dataFetched = false;                   // a fetch has succeeded; the date stays up after a failed one
    bool lastFetchOk = false;

    // Works out everything on the screen from today's date.
    void lookAhead() {
        const Calendar::Date date = Calendar::dateOf(today);
        const long first = Calendar::dayNumber(date.year, date.month, 1);
        gridStart = first - Calendar::weekday(first);

        const char* names[Calendar::MAX_HOLIDAYS_PER_DAY];
        for (int i = 0; i < CELLS; i++) {
            holiday[i] = Calendar::holidaysOn(gridStart + i, names) > 0;
            moon[i] = Calendar::NO_PHASE;
        }

        todayCount = Calendar::holidaysOn(today, todayNames);
        eventCount = 0;
        for (long day = today + 1; day < today + 366 && eventCount < MAX_EVENTS; day++) {
            int count = Calendar::holidaysOn(day, names);
            for (int i = 0; i < count && eventCount < MAX_EVENTS; i++) events[eventCount++] = {day, names[i]};
        }

        nextMoonDay = 0;
        for (long quarter = Calendar::quarterBefore(gridStart); ; quarter++) {
            time_t at = Calendar::moonPhaseTime(quarter);
            struct tm local;
            if (localtime_r(&at, &local) == nullptr) break;
            long day = Calendar::dayNumber(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
            int phase = (int)(quarter & 3);
            if (day >= gridStart && day < gridStart + CELLS) moon[day - gridStart] = phase;
            if (day >= today && nextMoonDay == 0) {
                nextMoonDay = day;
                nextMoon = phase;
            }
            if (day >= gridStart + CELLS) break;
        }
    }

    void drawText(EpdDisplay& display, const String& text, int16_t left, int16_t baseline) {
        display.setCursor(left, baseline);
        display.print(text.c_str());
    }

    void drawCenteredOn(EpdDisplay& display, const String& text, int16_t centerX, int16_t baseline) {
        int16_t x, y;
        uint16_t w, h;
        display.getTextBounds(text.c_str(), 0, 0, &x, &y, &w, &h);
        drawText(display, text, centerX - w / 2 - x, baseline);
    }

    // A moon phase: the dark part is black, the lit part white. On a black
    // background the outline is white.
    void drawMoon(EpdDisplay& display, int phase, int16_t cx, int16_t cy, int16_t radius, bool onBlack) {
        display.fillCircle(cx, cy, radius, GxEPD_WHITE);
        for (int16_t dy = -radius; dy <= radius; dy++) {
            int16_t half = (int16_t)sqrtf((float)(radius * radius - dy * dy));
            bool leftDark = phase == Calendar::NEW_MOON || phase == Calendar::FIRST_QUARTER;
            bool rightDark = phase == Calendar::NEW_MOON || phase == Calendar::LAST_QUARTER;
            if (leftDark) display.drawFastHLine(cx - half, cy + dy, half + 1, GxEPD_BLACK);
            if (rightDark) display.drawFastHLine(cx, cy + dy, half + 1, GxEPD_BLACK);
        }
        display.drawCircle(cx, cy, radius, onBlack ? GxEPD_WHITE : GxEPD_BLACK);
        if (!onBlack) display.drawCircle(cx, cy, radius - 1, GxEPD_BLACK);
    }

    // "Fri, Jan 1, in 2 days"
    String describe(long day) {
        const Calendar::Date date = Calendar::dateOf(day);
        const long away = day - today;
        String text = String(Calendar::weekdayName(Calendar::weekday(day))).substring(0, 3) + ", " +
                      String(Calendar::monthName(date.month)).substring(0, 3) + " " + String(date.day);
        if (away == 0) return text + ", today";
        if (away == 1) return text + ", tomorrow";
        return text + ", in " + String((int)away) + " days";
    }

    void drawStrip(EpdDisplay& display, const Calendar::Date& date) {
        display.fillRect(0, 0, 800, STRIP, GxEPD_BLACK);
        display.setTextColor(GxEPD_WHITE);
        display.setFont(&FreeSansBold18pt7b);
        drawText(display, String(Calendar::monthName(date.month)) + " " + String(date.year), LEFT, 28);
        if (staleNotice.length() > 0) {
            // Out of date: black on white here, to stand out from the strip
            display.setFont(&FreeSansBold9pt7b);
            int16_t w = textWidth(display, staleNotice);
            display.fillRect(788 - w - 14, 6, w + 14, 24, GxEPD_WHITE);
            display.setTextColor(GxEPD_BLACK);
            drawText(display, staleNotice, 788 - w - 7, 23);
        }
        display.setTextColor(GxEPD_BLACK);
    }

    void drawToday(EpdDisplay& display, const Calendar::Date& date) {
        const int16_t center = LEFT + LEFT_WIDTH / 2;
        display.setFont(&FreeSansBold18pt7b);
        drawCenteredOn(display, Calendar::weekdayName(Calendar::weekday(today)), center, 74);
        display.setFont(&BigDigits);
        drawCenteredOn(display, String(date.day), center, 207);

        if (todayCount > 0) {
            String name = todayNames[0];
            for (int i = 1; i < todayCount; i++) name += String(" & ") + todayNames[i];
            display.fillRect(LEFT, 219, LEFT_WIDTH, 26, GxEPD_RED);
            display.setFont(todayCount > 1 ? &FreeSans9pt7b : &FreeSansBold9pt7b);     // two names need the room
            display.setTextColor(GxEPD_WHITE);
            drawCenteredOn(display, fitText(display, name, LEFT_WIDTH - 12), center, 237);
            display.setTextColor(GxEPD_BLACK);
        }
    }

    void drawComingUp(EpdDisplay& display) {
        display.setFont(&FreeSansBold12pt7b);
        drawText(display, "Coming up", LEFT, 273);
        display.fillRect(LEFT, 281, LEFT_WIDTH, 2, GxEPD_BLACK);

        int16_t top = 292;
        for (int i = 0; i < eventCount; i++) {
            display.fillRect(LEFT, top, 5, 36, GxEPD_RED);
            display.setFont(&FreeSansBold9pt7b);
            drawText(display, events[i].name, LEFT + 14, top + 13);
            display.setFont(&FreeSans9pt7b);
            drawText(display, describe(events[i].day), LEFT + 14, top + 32);
            top += 47;
        }

        if (nextMoonDay > 0) {
            drawMoon(display, nextMoon, LEFT + 15, 454, 15, false);
            display.setFont(&FreeSansBold9pt7b);
            drawText(display, Calendar::moonName(nextMoon), LEFT + 40, 450);
            display.setFont(&FreeSans9pt7b);
            drawText(display, describe(nextMoonDay), LEFT + 40, 469);
        }
    }

    void drawGrid(EpdDisplay& display, const Calendar::Date& date) {
        display.setFont(&FreeSansBold9pt7b);
        for (int column = 0; column < 7; column++) {
            drawCenteredOn(display, String(Calendar::weekdayName(column)).substring(0, 3),
                           GRID_LEFT + column * CELL_WIDTH + CELL_WIDTH / 2, 56);
        }

        for (int i = 0; i < CELLS; i++) {
            const Calendar::Date cell = Calendar::dateOf(gridStart + i);
            const bool isToday = gridStart + i == today;
            const int16_t x = GRID_LEFT + (i % 7) * CELL_WIDTH;
            const int16_t y = GRID_TOP + (i / 7) * CELL_HEIGHT;

            display.drawFastHLine(x, y, CELL_WIDTH, GxEPD_BLACK);
            if (isToday) display.fillRect(x, y, CELL_WIDTH, CELL_HEIGHT, GxEPD_BLACK);

            // This month in large bold figures, the days either side small
            display.setTextColor(isToday ? GxEPD_WHITE : GxEPD_BLACK);
            if (cell.month == date.month) {
                display.setFont(&FreeSansBold18pt7b);
                drawText(display, String(cell.day), x + 6, y + 34);
            } else {
                display.setFont(&FreeSans9pt7b);
                String label = String(cell.day);
                if (cell.day == 1) label = String(Calendar::monthName(cell.month)).substring(0, 3) + " 1";
                drawText(display, label, x + 7, y + 21);
            }
            display.setTextColor(GxEPD_BLACK);

            // Below the number: the moon, then a red bar for a holiday
            const bool hasMoon = moon[i] != Calendar::NO_PHASE;
            if (hasMoon) drawMoon(display, moon[i], x + 16, y + 53, 9, isToday);
            if (holiday[i]) {
                const int16_t inset = hasMoon ? 32 : 7;
                display.fillRect(x + inset, y + 49, CELL_WIDTH - inset - 7, 8, GxEPD_RED);
            }
        }
    }

public:
    void render(EpdDisplay& display) override {
        display.setFullWindow();
        display.firstPage();
        do {
            display.fillScreen(GxEPD_WHITE);
            resetText(display);
            if (!dataFetched) {
                drawNoData(display, "Loading the date...");
                continue;
            }
            const Calendar::Date date = Calendar::dateOf(today);
            drawStrip(display, date);
            drawToday(display, date);
            drawComingUp(display);
            drawGrid(display, date);
            display.setFont();
        } while (display.nextPage());

        if (dataFetched) renderedDay = today;
    }

    void update() override {
        Serial.println("CalendarView: Fetching the date...");

        JsonDocument doc;
        struct tm local;
        if (!Api::fetchJson("/time", doc) || !LocalTime::fromIsoUtc(doc["timestamp"] | "", local)) {
            lastFetchOk = false;
            return;
        }

        today = Calendar::dayNumber(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
        lookAhead();
        dataFetched = true;
        lastFetchOk = true;
        Serial.println(String("Date: ") + String(local.tm_year + 1900) + "-" + String(local.tm_mon + 1) + "-" + String(local.tm_mday));
    }

    bool lastUpdateSucceeded() override {
        return lastFetchOk;
    }

    bool contentChanged() override {
        return today != renderedDay;
    }

    // Nothing on this screen ages during the day.
    unsigned long maxUnchangedMs() override {
        return 24UL * 60UL * 60UL * 1000UL;
    }

    unsigned long refreshIntervalMs() override {
        return 60UL * 60UL * 1000UL;
    }

    const char* getName() override {
        return "calendar";
    }

    void onActivate() override {
        Serial.println("CalendarView activated");
    }
};

#endif
