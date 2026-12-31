// Abstract base class for all views
#ifndef VIEW_H
#define VIEW_H

#include <GxEPD2_3C.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include "../util/RefreshPolicy.h"

// The 7.5" three-colour panel, drawn in four pages to save RAM.
typedef GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4> EpdDisplay;

class View {
public:
    virtual ~View() {}

    // Pure virtual functions - must be implemented by derived classes
    virtual void render(EpdDisplay& display) = 0;
    virtual void update() = 0;
    virtual const char* getName() = 0;

    // Whether the most recent update() got fresh data. Views that fetch from
    // the network override this so a failed refresh can be retried sooner.
    virtual bool lastUpdateSucceeded() {
        return true;
    }

    // How often the view should be refreshed while it is on screen.
    // A full refresh of this three-colour panel takes about 15 seconds and
    // flashes, and the panel should not be refreshed more than once every
    // three minutes, so keep this well above that.
    virtual unsigned long refreshIntervalMs() {
        return 60UL * 60UL * 1000UL;
    }

    // Whether the last update() brought anything the screen does not already
    // show. Views that can tell override this, so that an automatic refresh
    // with nothing new does not flash the panel. The default says there is
    // always something new.
    virtual bool contentChanged() {
        return true;
    }

    // How old the screen may get before it is redrawn with nothing new to
    // show. Views that print no time of day can raise this.
    virtual unsigned long maxUnchangedMs() {
        return RefreshPolicy::MAX_UNCHANGED_SCREEN_AGE_MS;
    }

    // Called by the main loop after every update(), with millis() and the
    // wall clock (0 if unknown), to keep track of how old the data is.
    void recordUpdate(unsigned long nowMs, time_t wallClock) {
        updateAttempted = true;
        if (lastUpdateSucceeded()) {
            hasGoodData = true;
            lastGoodMs = nowMs;
            lastGoodTime = wallClock;
        }
    }

    // Whether the data on screen is out of date: the last fetch failed and
    // the last good one is at least two refresh intervals old.
    bool isStale(unsigned long nowMs) {
        return hasGoodData && !lastUpdateSucceeded() &&
               (unsigned long)(nowMs - lastGoodMs) >= RefreshPolicy::staleAfterMs(refreshIntervalMs());
    }

    // Wall-clock time of the last good fetch (0 if unknown).
    time_t lastGoodFetchTime() const {
        return lastGoodTime;
    }

    // Sets the notice the view draws when its data is out of date ("No update
    // since 3:32 PM"); an empty string clears it. Returns true if this
    // changed what the view will draw.
    bool setStaleNotice(const String& notice) {
        if (notice == staleNotice) return false;
        staleNotice = notice;
        return true;
    }

    // Optional lifecycle hooks
    virtual void onActivate() {
        // Called when view becomes active
    }

    virtual void onDeactivate() {
        // Called when switching away from this view
    }

protected:
    // Drawn by the view in place of its "updated at" text when not empty.
    String staleNotice;

    enum NoticeAlign { NOTICE_LEFT, NOTICE_CENTER, NOTICE_RIGHT };

    // Draws a notice as white bold text on a solid black box, so it stands
    // out by shape and contrast, not colour. anchorX is the box's left edge,
    // centre or right edge according to align; top is its top edge. Text
    // wider than maxWidth wraps onto a second line. Leaves the text colour
    // black.
    void drawNotice(EpdDisplay& display, const String& text, int16_t anchorX, int16_t top,
                    uint16_t maxWidth, NoticeAlign align) {
        const int16_t padX = 7;
        const int16_t lineHeight = 18;

        display.setFont(&FreeSansBold9pt7b);
        String lines[2];
        int lineCount = wrapToWidth(display, text, maxWidth - 2 * padX, lines, 2);

        int16_t widest = 0;
        for (int i = 0; i < lineCount; i++) {
            int16_t w = textWidth(display, lines[i]);
            if (w > widest) widest = w;
        }

        int16_t boxWidth = widest + 2 * padX;
        int16_t boxHeight = lineCount * lineHeight + 8;
        int16_t left = anchorX;
        if (align == NOTICE_CENTER) left = anchorX - boxWidth / 2;
        if (align == NOTICE_RIGHT) left = anchorX - boxWidth;

        display.fillRect(left, top, boxWidth, boxHeight, GxEPD_BLACK);
        display.setTextColor(GxEPD_WHITE);
        for (int i = 0; i < lineCount; i++) {
            display.setCursor(left + (boxWidth - textWidth(display, lines[i])) / 2, top + 17 + i * lineHeight);
            display.print(lines[i].c_str());
        }
        display.setTextColor(GxEPD_BLACK);
    }

    // Height of the band drawAlertBand draws.
    static const int16_t ALERT_BAND_HEIGHT = 21;

    // Draws an official weather alert as white bold text centred on a solid
    // black band, so it stands out by shape and contrast, not colour. Text
    // too wide for the band ends in "...". Leaves the text colour black.
    void drawAlertBand(EpdDisplay& display, const String& text, int16_t x, int16_t y, int16_t width) {
        display.fillRect(x, y, width, ALERT_BAND_HEIGHT, GxEPD_BLACK);
        display.setFont(&FreeSansBold9pt7b);
        display.setTextColor(GxEPD_WHITE);
        String shown = fitText(display, text, width - 16);
        display.setCursor(x + (width - (int16_t)textWidth(display, shown)) / 2, y + 15);
        display.print(shown.c_str());
        display.setTextColor(GxEPD_BLACK);
    }

    // What a view shows while it has no data at all: loadingText before the
    // first fetch, and a plain statement that data could not be fetched
    // after a failed one.
    void drawNoData(EpdDisplay& display, const char* loadingText) {
        display.setTextColor(GxEPD_BLACK);
        if (!updateAttempted) {
            display.setTextSize(2);
            drawCentered(display, loadingText, display.height() / 2);
            display.setTextSize(1);
            return;
        }

        display.setFont(&FreeSansBold12pt7b);
        drawCentered(display, "Can't get data right now", display.height() / 2 - 8);
        display.setFont(&FreeSans9pt7b);
        drawCentered(display, "Trying again every few minutes.", display.height() / 2 + 22);
        display.setFont();
    }

    // Adds text to a running FNV-1a hash. Views use it to tell whether fresh
    // data differs from what they last drew. Start from HASH_SEED.
    static const uint32_t HASH_SEED = 2166136261UL;
    static uint32_t hashText(uint32_t hash, const String& text) {
        for (const char* p = text.c_str(); *p; p++) {
            hash ^= (uint8_t)*p;
            hash *= 16777619UL;
        }
        // A separator, so "ab" + "c" and "a" + "bc" hash differently.
        hash ^= 0xFF;
        hash *= 16777619UL;
        return hash;
    }

    // Puts the display's text settings back to a known state. Call at the
    // start of every render: settings left by the previous view would
    // otherwise carry over. Wrapping is off because views place every line
    // themselves.
    void resetText(EpdDisplay& display) {
        display.setFont();
        display.setTextSize(1);
        display.setTextWrap(false);
    }

    // Width in pixels of text in the current font.
    uint16_t textWidth(EpdDisplay& display, const String& text) {
        int16_t x1, y1;
        uint16_t w, h;
        display.getTextBounds(text.c_str(), 0, 0, &x1, &y1, &w, &h);
        return w;
    }

    // Draws text centred horizontally with its baseline (or, for the
    // built-in font, its top) at y.
    void drawCentered(EpdDisplay& display, const char* text, int16_t y) {
        int16_t x1, y1;
        uint16_t w, h;
        display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
        int16_t x = (display.width() - w) / 2 - x1;
        display.setCursor(x, y);
        display.print(text);
    }

    // Draws a temperature centred on centerX, followed by a degree ring (the
    // fonts in use have no degree sign). Uses the current font; baselineY is
    // the text baseline, and the ring sits level with the top of the digits.
    void drawTemperature(EpdDisplay& display, int value, int16_t centerX, int16_t baselineY,
                         int16_t ringRadius, int16_t ringThickness, uint16_t color) {
        char text[8];
        snprintf(text, sizeof(text), "%d", value);

        int16_t x1, y1;
        uint16_t w, h;
        display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);

        const int16_t gap = 3;
        int16_t left = centerX - (w + gap + 2 * ringRadius) / 2;

        display.setTextColor(color);
        display.setCursor(left - x1, baselineY);
        display.print(text);

        int16_t ringX = left + w + gap + ringRadius;
        int16_t ringY = baselineY + y1 + ringRadius;
        for (int16_t t = 0; t < ringThickness; t++) {
            display.drawCircle(ringX, ringY, ringRadius - t, color);
        }
    }

    // Returns text shortened to end in "..." so that it is no wider than
    // maxWidth in the current font. Whole words are dropped; a word is only
    // cut if it is the first and does not fit by itself.
    String withEllipsis(EpdDisplay& display, String text, uint16_t maxWidth) {
        text.trim();
        while (text.length() > 0) {
            String candidate = text + "...";
            if (textWidth(display, candidate) <= maxWidth) return candidate;
            int space = text.lastIndexOf(' ');
            text = text.substring(0, space > 0 ? space : (int)text.length() - 1);
            text.trim();
        }
        return String("...");
    }

    // Returns text unchanged if it fits in maxWidth, otherwise shortened
    // with "...".
    String fitText(EpdDisplay& display, const String& text, uint16_t maxWidth) {
        if (textWidth(display, text) <= maxWidth) return text;
        return withEllipsis(display, text, maxWidth);
    }

    // Word-wraps text to maxWidth pixels in the current font. Fills lines[]
    // and returns how many were used. If the text needs more than maxLines,
    // the last line ends in "...".
    int wrapToWidth(EpdDisplay& display, String text, uint16_t maxWidth, String* lines, int maxLines) {
        text.trim();
        int count = 0;
        unsigned int pos = 0;

        while (pos < text.length() && count < maxLines) {
            while (pos < text.length() && text.charAt(pos) == ' ') pos++;
            if (pos >= text.length()) break;

            // Extend the line one word at a time while it still fits.
            unsigned int lineEnd = pos;
            unsigned int scan = pos;
            while (scan < text.length()) {
                int nextSpace = text.indexOf(' ', scan);
                unsigned int wordEnd = nextSpace < 0 ? text.length() : (unsigned int)nextSpace;
                if (textWidth(display, text.substring(pos, wordEnd)) > maxWidth) break;
                lineEnd = wordEnd;
                scan = wordEnd + 1;
            }

            // One word wider than the whole line: break it between characters.
            if (lineEnd == pos) {
                lineEnd = pos + 1;
                while (lineEnd < text.length() && text.charAt(lineEnd) != ' ' &&
                       textWidth(display, text.substring(pos, lineEnd + 1)) <= maxWidth) {
                    lineEnd++;
                }
            }

            lines[count++] = text.substring(pos, lineEnd);
            pos = lineEnd;
        }

        while (pos < text.length() && text.charAt(pos) == ' ') pos++;
        if (pos < text.length() && count > 0) {
            lines[count - 1] = withEllipsis(display, lines[count - 1], maxWidth);
        }
        return count;
    }

private:
    bool updateAttempted = false;   // update() has been called at least once
    bool hasGoodData = false;       // a fetch has succeeded at least once
    unsigned long lastGoodMs = 0;   // millis() at the last good fetch
    time_t lastGoodTime = 0;        // wall clock at the last good fetch
};

#endif
