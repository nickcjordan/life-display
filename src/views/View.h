// Abstract base class for all views
#ifndef VIEW_H
#define VIEW_H

#include <GxEPD2_3C.h>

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

    // Optional lifecycle hooks
    virtual void onActivate() {
        // Called when view becomes active
    }

    virtual void onDeactivate() {
        // Called when switching away from this view
    }

protected:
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
    // maxWidth in the current font.
    String withEllipsis(EpdDisplay& display, String text, uint16_t maxWidth) {
        while (text.length() > 0) {
            text.trim();
            String candidate = text + "...";
            if (textWidth(display, candidate) <= maxWidth) return candidate;
            text = text.substring(0, text.length() - 1);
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
};

#endif
