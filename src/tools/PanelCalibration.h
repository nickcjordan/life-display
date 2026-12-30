// Calibration mode: draws test charts on command, so the panel can be
// photographed and measured. Only compiled into the "calibration" build
// (pio run -e calibration); the normal firmware does not contain it.
//
// A script on the PC (tools/panel-calibration/capture.py) sends one command
// per line over serial and waits for the "DONE" line:
//   G      three red blocks, black blocks and text: used to find the panel in a photo
//   W K R  the whole screen in one ink
//   T16    all 153 dithered shades as separate patches on white
//   P8     the 45 shades in eighths, larger and labelled, for looking at
//   GREYS  the 17 greys as tall stripes
//   FULL   all 153 shades edge to edge with no white between them
// See docs/PANEL_NOTES.md for what these found.
#ifndef PANEL_CALIBRATION_H
#define PANEL_CALIBRATION_H

#ifdef PANEL_CALIBRATION

#include <Arduino.h>
#include "views/View.h"
#include "util/Shade.h"

namespace PanelCalibration {

inline void shade(EpdDisplay& display, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t black, uint8_t red) {
    Shade::fillRect(display, x, y, w, h, {black, red}, GxEPD_WHITE, GxEPD_BLACK, GxEPD_RED);
}

// tools/panel-calibration/measure.py finds the panel from the three red
// blocks drawn here; their positions are repeated in that script.
inline void drawZone(EpdDisplay& display, int16_t top, const char* label) {
    display.setFont(&FreeSansBold12pt7b);
    display.setTextColor(GxEPD_BLACK);
    display.setCursor(40, top + 34);
    display.print(label);
    display.fillRect(40, top + 60, 110, 90, GxEPD_BLACK);
    display.fillRect(170, top + 60, 110, 90, GxEPD_RED);
    display.setFont(&FreeSans9pt7b);
    display.setCursor(300, top + 80);
    display.print("The quick brown fox jumps over the lazy dog");
    display.setCursor(300, top + 104);
    display.print("0123456789 +-/ 57 degrees, 40% rain");
    display.drawFastHLine(300, top + 120, 440, GxEPD_BLACK);
    display.setTextColor(GxEPD_RED);
    display.setCursor(300, top + 144);
    display.print("Red text line for the camera");
    display.setTextColor(GxEPD_BLACK);
}

inline void drawGeometry(EpdDisplay& display) {
    display.fillScreen(GxEPD_WHITE);
    drawZone(display, 0, "TOP ZONE");
    drawZone(display, 300, "BOTTOM ZONE");
    display.setFont(&FreeSansBold12pt7b);
    display.setCursor(40, 248);
    display.print("MIDDLE");
    display.fillRect(540, 214, 110, 52, GxEPD_BLACK);
    display.fillRect(670, 214, 110, 52, GxEPD_RED);
}

// Black parts grow downwards, red parts grow to the right.
inline void drawPatches16(EpdDisplay& display) {
    display.fillScreen(GxEPD_WHITE);
    for (int black = 0; black <= 16; black++) {
        for (int red = 0; red + black <= 16; red++) {
            shade(display, 50 + red * 44 + 2, 2 + black * 28 + 2, 40, 24, black, red);
        }
    }
}

inline void drawLabelled8(EpdDisplay& display) {
    const int16_t left = 44, top = 30, cellW = 84, cellH = 50;
    display.fillScreen(GxEPD_WHITE);
    display.setFont(&FreeSans9pt7b);
    display.setTextColor(GxEPD_BLACK);
    for (int i = 0; i <= 8; i++) {
        display.setCursor(left + i * cellW + 14, 20);
        display.printf("R %d/8", i);
        display.setCursor(2, top + i * cellH + 30);
        display.printf("K%d/8", i);
    }
    for (int black = 0; black <= 8; black++) {
        for (int red = 0; red + black <= 8; red++) {
            int16_t x = left + red * cellW, y = top + black * cellH;
            shade(display, x + 2, y + 2, cellW - 4, cellH - 4, black * 2, red * 2);
            display.drawRect(x + 2, y + 2, cellW - 4, cellH - 4, GxEPD_BLACK);
        }
    }
}

inline void drawGreys(EpdDisplay& display) {
    display.fillScreen(GxEPD_WHITE);
    for (int black = 0; black <= 16; black++) {
        shade(display, black * 47, 0, 47, 240, black, 0);
    }
}

inline void drawFull16(EpdDisplay& display) {
    display.fillScreen(GxEPD_WHITE);
    for (uint16_t n = 0; n < Shade::COUNT; n++) {
        Shade::Mix mix = Shade::nth(n);
        shade(display, (n % 17) * 47, (n / 17) * 53, 47, 53, mix.black, mix.red);
    }
}

inline bool draw(EpdDisplay& display, const String& command) {
    void (*chart)(EpdDisplay&) = nullptr;
    uint16_t flat = GxEPD_WHITE;
    if (command == "G") chart = drawGeometry;
    else if (command == "T16") chart = drawPatches16;
    else if (command == "P8") chart = drawLabelled8;
    else if (command == "GREYS") chart = drawGreys;
    else if (command == "FULL") chart = drawFull16;
    else if (command == "K") flat = GxEPD_BLACK;
    else if (command == "R") flat = GxEPD_RED;
    else if (command != "W") return false;

    display.setFullWindow();
    display.firstPage();
    do {
        if (chart) chart(display);
        else display.fillScreen(flat);
    } while (display.nextPage());
    return true;
}

// Never returns: the board does nothing but draw charts until it is reflashed.
inline void run(EpdDisplay& display) {
    Serial.println("CALIBRATION READY");
    String line;
    while (true) {
        while (Serial.available()) {
            char c = (char)Serial.read();
            if (c != '\n' && c != '\r') {
                line += c;
                continue;
            }
            line.trim();
            if (line.length() > 0) {
                unsigned long start = millis();
                if (draw(display, line)) {
                    Serial.printf("DONE %s %lu ms\n", line.c_str(), millis() - start);
                } else {
                    Serial.printf("UNKNOWN %s\n", line.c_str());
                }
            }
            line = "";
        }
        delay(20);
    }
}

} // namespace PanelCalibration

#endif // PANEL_CALIBRATION
#endif
