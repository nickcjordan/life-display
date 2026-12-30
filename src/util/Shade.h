// Dithered shades for the three-ink panel.
//
// The panel can only show white, black or red at each pixel. A fine, regular
// pattern of two or three inks reads as a flat shade from normal viewing
// distance: black and white give greys, red and white give pinks, red and
// black give dark reds. A shade is a Mix: how many sixteenths of the area are
// black and how many are red, with white taking the rest. That gives 153
// different shades.
#ifndef SHADE_H
#define SHADE_H

#include <stdint.h>

namespace Shade {

enum Ink : uint8_t { WHITE, BLACK, RED };

// Parts out of 16. black + red must not exceed 16; white is what is left.
struct Mix {
    uint8_t black;
    uint8_t red;
};

const uint8_t PARTS = 16;

// The order in which the 16 pixels of each 4x4 tile are switched on as a
// shade gets stronger (a Bayer matrix). It spreads the inked pixels as evenly
// as possible, so no shade shows stripes or clumps.
const uint8_t ORDER[4][4] = {
    {0, 8, 2, 10},
    {12, 4, 14, 6},
    {3, 11, 1, 9},
    {15, 7, 13, 5},
};

// Which ink the pixel at (x, y) gets for this shade. Screen coordinates are
// used directly, so two areas of the same shade join without a seam.
inline Ink inkAt(Mix mix, int16_t x, int16_t y) {
    uint8_t rank = ORDER[y & 3][x & 3];
    if (rank < mix.black) return BLACK;
    if (rank < mix.black + mix.red) return RED;
    return WHITE;
}

// Fills a rectangle with a shade. white, black and red are the display's
// colour values for the three inks (GxEPD_WHITE and so on).
template <typename Display>
void fillRect(Display& display, int16_t x, int16_t y, int16_t w, int16_t h, Mix mix,
              uint16_t white, uint16_t black, uint16_t red) {
    for (int16_t py = y; py < y + h; py++) {
        for (int16_t px = x; px < x + w; px++) {
            Ink ink = inkAt(mix, px, py);
            display.drawPixel(px, py, ink == BLACK ? black : (ink == RED ? red : white));
        }
    }
}

// The number of different shades, and the n-th of them (0-based), in order of
// black parts and then red parts. Used to draw the whole palette.
const uint16_t COUNT = 153;

inline Mix nth(uint16_t n) {
    for (uint8_t black = 0; black <= PARTS; black++) {
        uint8_t reds = PARTS - black + 1;
        if (n < reds) return {black, (uint8_t)n};
        n -= reds;
    }
    return {0, 0};
}

} // namespace Shade

#endif
