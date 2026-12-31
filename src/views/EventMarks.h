// The small pictures that stand for a kind of day: a gift for a birthday, a
// heart for an anniversary and a calendar page for a holiday. Told apart by
// shape, so they also work in one colour.
#ifndef EVENT_MARKS_H
#define EVENT_MARKS_H

#include "View.h"

namespace EventMarks {

enum Kind { HOLIDAY, BIRTHDAY, ANNIVERSARY };

// The kind the API means. It only sends birthdays and anniversaries.
inline Kind kindFrom(const char* name) {
    return strcmp(name, "anniversary") == 0 ? ANNIVERSARY : BIRTHDAY;
}

// A wrapped gift, 18 wide and 20 tall, times the scale.
inline void drawGift(EpdDisplay& display, int16_t x, int16_t y, uint16_t ink, uint16_t paper, int16_t s = 1) {
    for (int16_t t = 0; t < s; t++) {                                   // the bow
        display.drawCircle(x + 5 * s, y + 3 * s, 3 * s - t, ink);
        display.drawCircle(x + 13 * s - 1, y + 3 * s, 3 * s - t, ink);
    }
    display.fillRect(x, y + 6 * s, 18 * s, 5 * s, ink);                 // the lid
    display.fillRect(x + s, y + 12 * s, 16 * s, 8 * s, ink);            // the box
    display.fillRect(x + 8 * s, y + 6 * s, 2 * s, 14 * s, paper);       // the ribbon
}

// A heart, 18 wide and 17 tall, times the scale.
inline void drawHeart(EpdDisplay& display, int16_t x, int16_t y, uint16_t ink, int16_t s = 1) {
    const int16_t right = x + 18 * s - 1;
    display.fillCircle(x + 4 * s, y + 4 * s, 4 * s, ink);
    display.fillCircle(right - 4 * s, y + 4 * s, 4 * s, ink);
    display.fillRect(x + 4 * s, y + 2 * s, 10 * s, 5 * s, ink);
    display.fillTriangle(x, y + 6 * s, right, y + 6 * s, x + 9 * s - 1, y + 17 * s - 1, ink);
    display.fillTriangle(x, y + 6 * s, right, y + 6 * s, x + 9 * s, y + 17 * s - 1, ink);
}

// A page of a wall calendar, 18 wide and 19 tall, times the scale.
inline void drawPage(EpdDisplay& display, int16_t x, int16_t y, uint16_t ink, uint16_t paper, int16_t s = 1) {
    display.fillRect(x + 4 * s, y, 2 * s, 4 * s, ink);                  // the rings
    display.fillRect(x + 12 * s, y, 2 * s, 4 * s, ink);
    display.fillRect(x, y + 2 * s, 18 * s, 17 * s, ink);
    display.fillRect(x + 2 * s, y + 7 * s, 14 * s, 10 * s, paper);
    for (int row = 0; row < 2; row++) {                                 // the days
        for (int column = 0; column < 3; column++) {
            display.fillRect(x + (4 + column * 4) * s, y + (9 + row * 4) * s, 2 * s, 2 * s, ink);
        }
    }
}

// Whichever fits the kind, in a space 18 wide and 20 tall, times the scale.
inline void draw(EpdDisplay& display, Kind kind, int16_t x, int16_t y, uint16_t ink, uint16_t paper, int16_t s = 1) {
    if (kind == BIRTHDAY) drawGift(display, x, y, ink, paper, s);
    else if (kind == ANNIVERSARY) drawHeart(display, x, y + 2 * s, ink, s);
    else drawPage(display, x, y, ink, paper, s);
}

}

#endif
