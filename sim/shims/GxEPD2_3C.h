// Stand-in for the GxEPD2 three-colour display class.
//
// Drawing goes through the real Adafruit GFX library, so text, fonts, lines
// and bitmaps are computed by the same code as on the device. This class
// models what GxEPD2_3C does with each pixel (GxEPD2 1.6.9, GxEPD2_3C.h):
//   - white, black and red are kept; yellow becomes red; any other colour
//     becomes white, as on the real three-colour panel
//   - the screen is drawn in pages: the drawing code runs once per page and
//     only that page's rows are kept
// It does not model the panel itself: refresh time, ghosting, or how the inks
// look in real light.
#ifndef SIM_GXEPD2_3C_H
#define SIM_GXEPD2_3C_H

#include <Adafruit_GFX.h>
#include <vector>

#define GxEPD_BLACK 0x0000
#define GxEPD_WHITE 0xFFFF
#define GxEPD_DARKGREY 0x7BEF
#define GxEPD_LIGHTGREY 0xC618
#define GxEPD_RED 0xF800
#define GxEPD_YELLOW 0xFFE0
#define GxEPD_COLORED GxEPD_RED
#define GxEPD_BLUE 0x001F
#define GxEPD_GREEN 0x07E0
#define GxEPD_ORANGE 0xFC00

// 7.5" 800x480 black/white/red panel (GDEW075Z08).
class GxEPD2_750c_Z08 {
public:
    static const uint16_t WIDTH = 800;
    static const uint16_t WIDTH_VISIBLE = WIDTH;
    static const uint16_t HEIGHT = 480;
};

namespace sim {
enum Ink : uint8_t { White = 0, Black = 1, Red = 2 };
}

template <typename GxEPD2_Type, const uint16_t page_height>
class GxEPD2_3C : public Adafruit_GFX {
public:
    GxEPD2_3C()
        : Adafruit_GFX(GxEPD2_Type::WIDTH_VISIBLE, GxEPD2_Type::HEIGHT),
          page_((size_t)GxEPD2_Type::WIDTH * page_height, sim::White),
          panel_((size_t)GxEPD2_Type::WIDTH * GxEPD2_Type::HEIGHT, sim::White) {
        _page_height = page_height;
        _pages = (HEIGHT / _page_height) + ((HEIGHT % _page_height) > 0);
        _current_page = 0;
    }

    void setFullWindow() {}

    void drawPixel(int16_t x, int16_t y, uint16_t color) override {
        if ((x < 0) || (x >= width()) || (y < 0) || (y >= height())) return;
        switch (getRotation()) {
            case 1: { int16_t t = x; x = y; y = t; x = WIDTH - x - 1; break; }
            case 2: x = WIDTH - x - 1; y = HEIGHT - y - 1; break;
            case 3: { int16_t t = x; x = y; y = t; y = HEIGHT - y - 1; break; }
        }
        y -= _current_page * _page_height;
        if ((y < 0) || (y >= int16_t(_page_height))) return;
        page_[(size_t)y * WIDTH + x] = inkFor(color);
    }

    void fillScreen(uint16_t color) override {
        std::fill(page_.begin(), page_.end(), inkFor(color));
    }

    void firstPage() {
        fillScreen(GxEPD_WHITE);
        _current_page = 0;
    }

    bool nextPage() {
        uint16_t page_ys = _current_page * _page_height;
        uint16_t rows = std::min<uint16_t>(_page_height, HEIGHT - page_ys);
        std::copy(page_.begin(), page_.begin() + (size_t)rows * WIDTH, panel_.begin() + (size_t)page_ys * WIDTH);
        _current_page++;
        if (_current_page == int16_t(_pages)) {
            _current_page = 0;
            return false;
        }
        fillScreen(GxEPD_WHITE);
        return true;
    }

    // What the panel shows after the last full refresh: one Ink per pixel.
    const std::vector<uint8_t>& panel() const { return panel_; }

private:
    static uint8_t inkFor(uint16_t color) {
        if (color == GxEPD_BLACK) return sim::Black;
        if ((color == GxEPD_RED) || (color == GxEPD_YELLOW)) return sim::Red;
        return sim::White;
    }

    std::vector<uint8_t> page_;
    std::vector<uint8_t> panel_;
    uint16_t _page_height;
    uint16_t _pages;
    int16_t _current_page;
};

#endif
