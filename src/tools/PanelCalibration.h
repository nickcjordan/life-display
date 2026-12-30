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
//   IMG    a whole-screen image sent by the PC (tools/panel-calibration/show_image.py).
//          After "READY" the PC sends 96000 bytes in pieces of IMAGE_CHUNK, waiting
//          for "OK" after each: first a plane with one bit per pixel that is 1 where
//          the pixel is black, then the same for red. Rows run top to bottom, the
//          leftmost pixel is the highest bit. The board answers "SUM <number>" (the
//          sum of all bytes) and draws when the PC replies "GO".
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

const size_t IMAGE_PLANE_BYTES = 800 * 480 / 8;
const size_t IMAGE_CHUNK = 1000;

// Reads exactly count bytes, giving up if none arrive for three seconds.
inline bool readBytesExactly(uint8_t* into, size_t count) {
    size_t got = 0;
    unsigned long last = millis();
    while (got < count) {
        int n = Serial.available();
        if (n > 0) {
            got += Serial.readBytes(into + got, min((size_t)n, count - got));
            last = millis();
        } else if (millis() - last > 3000) {
            return false;
        }
    }
    return true;
}

inline void receiveAndDrawImage(EpdDisplay& display) {
    static uint8_t* blackPlane = (uint8_t*)malloc(IMAGE_PLANE_BYTES);
    static uint8_t* redPlane = (uint8_t*)malloc(IMAGE_PLANE_BYTES);
    if (!blackPlane || !redPlane) {
        Serial.println("ERROR no memory for an image");
        return;
    }
    Serial.printf("READY %u\n", (unsigned)(2 * IMAGE_PLANE_BYTES));
    uint32_t sum = 0;
    for (uint8_t* plane : {blackPlane, redPlane}) {
        for (size_t at = 0; at < IMAGE_PLANE_BYTES; at += IMAGE_CHUNK) {
            size_t count = min(IMAGE_CHUNK, IMAGE_PLANE_BYTES - at);
            if (!readBytesExactly(plane + at, count)) {
                Serial.println("ERROR the image stopped arriving");
                return;
            }
            for (size_t i = 0; i < count; i++) sum += plane[at + i];
            Serial.println("OK");
        }
    }
    Serial.printf("SUM %u\n", (unsigned)sum);
    String reply = Serial.readStringUntil('\n');
    reply.trim();
    if (reply != "GO") {
        Serial.println("ERROR image not confirmed");
        return;
    }

    unsigned long start = millis();
    display.setFullWindow();
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);
        for (int16_t y = 0; y < 480; y++) {
            const uint8_t* blackRow = blackPlane + y * 100;
            const uint8_t* redRow = redPlane + y * 100;
            for (int16_t x = 0; x < 800; x++) {
                uint8_t bit = 0x80 >> (x & 7);
                if (redRow[x >> 3] & bit) display.drawPixel(x, y, GxEPD_RED);
                else if (blackRow[x >> 3] & bit) display.drawPixel(x, y, GxEPD_BLACK);
            }
        }
    } while (display.nextPage());
    Serial.printf("DONE IMG %lu ms\n", millis() - start);
}

// Never returns: the board does nothing but draw charts until it is reflashed.
inline void run(EpdDisplay& display) {
    // A bigger receive buffer, so image data is not lost while it is copied out.
    Serial.flush();
    Serial.end();
    Serial.setRxBufferSize(4096);
    Serial.begin(115200);
    Serial.setTimeout(5000);
    delay(50);
    Serial.println();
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
                if (line == "IMG") {
                    receiveAndDrawImage(display);
                } else if (draw(display, line)) {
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
