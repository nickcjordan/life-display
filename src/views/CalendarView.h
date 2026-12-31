// The calendar view: today's date in large figures, the days ahead worth
// knowing about, and six weeks starting with this month, with holidays,
// birthdays, anniversaries and moon phases marked.
//
// The date, and the birthdays and anniversaries, come from the API (which
// keeps them out of this public code). Holidays and the moon are worked out
// in util/Calendar.h. The screen changes once a day.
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

    static const int MAX_SPECIAL_DAYS = 60;
    static const int MAX_PER_DAY = 5;           // holidays and special days together

    // Each kind has its own mark, told apart by shape: a bar for a holiday,
    // a gift for a birthday and a heart for an anniversary.
    enum Kind { HOLIDAY, BIRTHDAY, ANNIVERSARY };

    struct Event {
        long day;
        Kind kind;
        String name;
    };

    // A birthday or anniversary, on the same date every year.
    struct SpecialDay {
        int month;
        int day;
        Kind kind;
        String label;
    };

    long today = 0;
    long gridStart = 0;                         // the Sunday in the top left cell
    uint8_t marks[CELLS];                       // a bit for each Kind on that day
    int moon[CELLS];                            // a Calendar::Moon
    Event todayEvents[MAX_PER_DAY];
    int todayCount = 0;
    SpecialDay specialDays[MAX_SPECIAL_DAYS];
    int specialDayCount = 0;
    uint32_t signature = 0;                     // of the date and the special days
    uint32_t renderedSignature = 0;             // the same, as last drawn
    Event events[MAX_EVENTS];
    int eventCount = 0;
    int nextMoon = 0;                           // the next phase, today's included
    long nextMoonDay = 0;

    bool dataFetched = false;                   // a fetch has succeeded; the date stays up after a failed one
    bool lastFetchOk = false;

    // Everything on one day, birthdays and anniversaries first. Returns how
    // many there are.
    int eventsOn(long day, Event out[MAX_PER_DAY]) {
        const Calendar::Date date = Calendar::dateOf(day);
        int count = 0;
        for (int i = 0; i < specialDayCount && count < MAX_PER_DAY; i++) {
            const SpecialDay& special = specialDays[i];
            if (special.month == date.month && special.day == date.day) out[count++] = {day, special.kind, special.label};
        }
        const char* names[Calendar::MAX_HOLIDAYS_PER_DAY];
        const int holidays = Calendar::holidaysOn(day, names);
        for (int i = 0; i < holidays && count < MAX_PER_DAY; i++) out[count++] = {day, HOLIDAY, String(names[i])};
        return count;
    }

    // Takes in the birthdays and anniversaries. The API sends null when it
    // could not read them; the ones already here are then kept.
    void readSpecialDays(JsonVariantConst list) {
        if (!list.is<JsonArrayConst>()) return;
        specialDayCount = 0;
        for (JsonObjectConst item : list.as<JsonArrayConst>()) {
            if (specialDayCount == MAX_SPECIAL_DAYS) break;
            const char* label = item["label"] | "";
            const Kind kind = strcmp(item["kind"] | "", "anniversary") == 0 ? ANNIVERSARY : BIRTHDAY;
            specialDays[specialDayCount++] = {item["month"] | 0, item["day"] | 0, kind, String(label)};
        }
    }

    // Works out everything on the screen from today's date.
    void lookAhead() {
        const Calendar::Date date = Calendar::dateOf(today);
        const long first = Calendar::dayNumber(date.year, date.month, 1);
        gridStart = first - Calendar::weekday(first);

        Event found[MAX_PER_DAY];
        for (int i = 0; i < CELLS; i++) {
            marks[i] = 0;
            const int count = eventsOn(gridStart + i, found);
            for (int j = 0; j < count; j++) marks[i] |= 1 << found[j].kind;
            moon[i] = Calendar::NO_PHASE;
        }

        todayCount = eventsOn(today, todayEvents);
        eventCount = 0;
        for (long day = today + 1; day < today + 366 && eventCount < MAX_EVENTS; day++) {
            const int count = eventsOn(day, found);
            for (int i = 0; i < count && eventCount < MAX_EVENTS; i++) events[eventCount++] = found[i];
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

    // A wrapped gift, 18 wide and 20 tall.
    void drawGift(EpdDisplay& display, int16_t x, int16_t y, uint16_t ink, uint16_t paper) {
        display.drawCircle(x + 5, y + 3, 3, ink);           // the bow
        display.drawCircle(x + 12, y + 3, 3, ink);
        display.fillRect(x, y + 6, 18, 5, ink);             // the lid
        display.fillRect(x + 1, y + 12, 16, 8, ink);        // the box
        display.fillRect(x + 8, y + 6, 2, 14, paper);       // the ribbon
    }

    // A heart, 18 wide and 17 tall.
    void drawHeart(EpdDisplay& display, int16_t x, int16_t y, uint16_t ink) {
        display.fillCircle(x + 4, y + 4, 4, ink);
        display.fillCircle(x + 13, y + 4, 4, ink);
        display.fillRect(x + 4, y + 2, 10, 5, ink);
        display.fillTriangle(x, y + 6, x + 17, y + 6, x + 8, y + 16, ink);
        display.fillTriangle(x, y + 6, x + 17, y + 6, x + 9, y + 16, ink);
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
            // One line if it fits, otherwise the first on a line of its own
            // and the rest below it
            String rest = "";
            for (int i = 1; i < todayCount; i++) rest += (i > 1 ? String(" & ") : String("")) + todayEvents[i].name;
            const String all = todayCount > 1 ? todayEvents[0].name + " & " + rest : todayEvents[0].name;
            const int16_t room = LEFT_WIDTH - 12;
            display.setFont(&FreeSansBold9pt7b);
            const bool twoLines = todayCount > 1 && textWidth(display, all) > room;
            display.fillRect(LEFT, twoLines ? 214 : 219, LEFT_WIDTH, twoLines ? 38 : 26, GxEPD_RED);
            display.setTextColor(GxEPD_WHITE);
            if (twoLines) {
                drawCenteredOn(display, fitText(display, todayEvents[0].name, room), center, 229);
                drawCenteredOn(display, fitText(display, rest, room), center, 246);
            } else {
                drawCenteredOn(display, fitText(display, all, room), center, 237);
            }
            display.setTextColor(GxEPD_BLACK);
        }
    }

    void drawComingUp(EpdDisplay& display) {
        display.setFont(&FreeSansBold12pt7b);
        drawText(display, "Coming up", LEFT, 273);
        display.fillRect(LEFT, 281, LEFT_WIDTH, 2, GxEPD_BLACK);

        int16_t top = 292;
        for (int i = 0; i < eventCount; i++) {
            if (events[i].kind == BIRTHDAY) drawGift(display, LEFT, top + 8, GxEPD_BLACK, GxEPD_WHITE);
            else if (events[i].kind == ANNIVERSARY) drawHeart(display, LEFT, top + 10, GxEPD_RED);
            else display.fillRect(LEFT + 6, top, 5, 36, GxEPD_RED);
            display.setFont(&FreeSansBold9pt7b);
            drawText(display, fitText(display, events[i].name, GRID_LEFT - LEFT - 32), LEFT + 26, top + 13);
            display.setFont(&FreeSans9pt7b);
            drawText(display, describe(events[i].day), LEFT + 26, top + 32);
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

            // Below the number, left to right: the moon, a gift for a
            // birthday, a heart for an anniversary, and a red bar for a
            // holiday in the space that is left
            int16_t left = x + 7;
            if (moon[i] != Calendar::NO_PHASE) {
                drawMoon(display, moon[i], x + 16, y + 53, 9, isToday);
                left += 23;
            }
            if (marks[i] & (1 << BIRTHDAY)) {
                drawGift(display, left, y + 43, isToday ? GxEPD_WHITE : GxEPD_BLACK, isToday ? GxEPD_BLACK : GxEPD_WHITE);
                left += 22;
            }
            if (marks[i] & (1 << ANNIVERSARY)) {
                drawHeart(display, left, y + 45, isToday ? GxEPD_WHITE : GxEPD_RED);
                left += 22;
            }
            const int16_t room = x + CELL_WIDTH - 7 - left;
            if ((marks[i] & (1 << HOLIDAY)) && room > 0) display.fillRect(left, y + 49, room, 8, GxEPD_RED);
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

        if (dataFetched) renderedSignature = signature;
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
        readSpecialDays(doc["specialDays"]);
        lookAhead();

        signature = hashText(HASH_SEED, String((int)today));
        for (int i = 0; i < specialDayCount; i++) {
            const SpecialDay& special = specialDays[i];
            signature = hashText(signature, String(special.month) + "-" + String(special.day) + " " + special.label);
        }
        dataFetched = true;
        lastFetchOk = true;
        Serial.println(String("Date: ") + String(local.tm_year + 1900) + "-" + String(local.tm_mon + 1) + "-" + String(local.tm_mday));
    }

    bool lastUpdateSucceeded() override {
        return lastFetchOk;
    }

    bool contentChanged() override {
        return signature != renderedSignature;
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
