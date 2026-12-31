// The news view: a front page with every story on one screen.
//
// Stories are grouped by topic into up to four sections. Each section leads
// with a headline and the start of its story, and the rest follow as
// headlines alone. Four sections of three stories fill the screen. Headlines
// come first: the start of the story is shown only where they leave room.
#ifndef NEWS_VIEW_H
#define NEWS_VIEW_H

#include "View.h"
#include <ArduinoJson.h>
#include "../network/Api.h"
#include "../util/LocalTime.h"

#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>

class NewsView : public View {
private:
    static const int MAX_ARTICLES = 12;
    static const int MAX_SECTIONS = 4;
    static const int TITLE_LINES = 3;

    struct Article {
        String title;
        String description;
        String source;
        String topic;
        String publishedAt;
    };

    Article articles[MAX_ARTICLES];
    int articleCount = 0;
    String sections[MAX_SECTIONS];      // topics, in the order they first appear
    int sectionCount = 0;
    String timestamp;

    bool dataFetched = false;           // a fetch has succeeded; old data stays up after a failed one
    bool lastFetchOk = false;

    // Hash of the articles held, and of the articles last drawn. Equal means
    // a redraw would show the same news.
    uint32_t dataSignature = 0;
    uint32_t renderedSignature = 0;

    // The time a story came out if that was today, otherwise the date.
    String published(const String& iso) {
        struct tm at, today;
        if (!LocalTime::fromIsoUtc(iso.c_str(), at)) return String("");
        char text[16];
        bool sameDay = LocalTime::fromIsoUtc(timestamp.c_str(), today) &&
                       at.tm_yday == today.tm_yday && at.tm_year == today.tm_year;
        if (sameDay) LocalTime::formatClock(at, true, text, sizeof(text));
        else LocalTime::formatMonthDay(at, text, sizeof(text));
        return String(text);
    }

    void drawText(EpdDisplay& display, const String& text, int16_t left, int16_t baseline) {
        display.setCursor(left, baseline);
        display.print(text.c_str());
    }

    // Draws text so that its last inked pixel is at the right edge given.
    void drawRight(EpdDisplay& display, const String& text, int16_t right, int16_t baseline) {
        int16_t x, y;
        uint16_t w, h;
        display.getTextBounds(text.c_str(), 0, 0, &x, &y, &w, &h);
        drawText(display, text, right - x - w, baseline);
    }

    static const int16_t MASTHEAD = 36;

    void drawMasthead(EpdDisplay& display) {
        display.fillRect(0, 0, 800, MASTHEAD, GxEPD_BLACK);
        display.setTextColor(GxEPD_WHITE);
        display.setFont(&FreeSansBold18pt7b);
        drawText(display, "News", 12, 29);

        display.setFont(&FreeSansBold9pt7b);
        if (staleNotice.length() > 0) {
            // Out of date: black on white here, to stand out from the strip
            int16_t w = textWidth(display, staleNotice);
            display.fillRect(788 - w - 14, 6, w + 14, 24, GxEPD_WHITE);
            display.setTextColor(GxEPD_BLACK);
            drawText(display, staleNotice, 788 - w - 7, 23);
        } else {
            struct tm at;
            if (LocalTime::fromIsoUtc(timestamp.c_str(), at)) {
                static const char* const days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
                char date[16], clock[16];
                LocalTime::formatMonthDay(at, date, sizeof(date));
                LocalTime::formatClock(at, true, clock, sizeof(clock));
                String text = String(days[at.tm_wday % 7]) + ", " + date + "    Updated " + clock;
                drawRight(display, text, 788, 24);
            }
        }
        display.setTextColor(GxEPD_BLACK);
    }

    // Draws one section in the box from (left, top), width by height.
    void drawSection(EpdDisplay& display, const String& topic, int16_t left, int16_t top, int16_t width, int16_t height) {
        const int16_t bottom = top + height;
        int16_t y = top + 22;           // where the next line's space begins
        bool lead = true;

        for (int i = 0; i < articleCount; i++) {
            const Article& story = articles[i];
            if (story.topic != topic) continue;

            if (lead) {
                // Topic on a red tab, then the outlet, and the time at the right
                display.setFont(&FreeSansBold9pt7b);
                int16_t tab = textWidth(display, topic) + 16;
                display.fillRect(left, top, tab, 22, GxEPD_RED);
                display.fillRect(left, top + 20, width, 2, GxEPD_RED);
                display.setTextColor(GxEPD_WHITE);
                drawText(display, topic, left + 8, top + 15);
                display.setTextColor(GxEPD_BLACK);
                display.setFont(&FreeSans9pt7b);
                const String when = published(story.publishedAt);
                int16_t whenWidth = textWidth(display, when);
                drawRight(display, when, left + width, top + 14);
                drawText(display, fitText(display, story.source, width - tab - whenWidth - 20), left + tab + 8, top + 14);

                display.setFont(&FreeSansBold9pt7b);
                String lines[TITLE_LINES];
                int count = wrapToWidth(display, story.title, width, lines, TITLE_LINES);
                for (int line = 0; line < count; line++) {
                    y += 18;
                    drawText(display, lines[line], left, y);
                }

                // The start of the story, leaving room for the headlines below
                int16_t reserved = heightBelow(display, i, topic, width);
                display.setFont(&FreeSans9pt7b);
                int room = (bottom - reserved - y - 6) / 18;
                String text[6];
                if (room > 6) room = 6;
                if (room > 1) {     // one line is too little to say anything
                    count = wrapToWidth(display, story.description, width, text, room);
                    y += 4;
                    for (int line = 0; line < count; line++) {
                        y += 18;
                        drawText(display, text[line], left, y);
                    }
                }
                lead = false;
                continue;
            }

            // A headline alone, under a thin rule
            display.setFont(&FreeSansBold9pt7b);
            String lines[TITLE_LINES];
            int count = wrapToWidth(display, story.title, width, lines, TITLE_LINES);
            if (y + 12 + count * 18 > bottom) break;
            y += 11;
            display.drawFastHLine(left, y, width, GxEPD_BLACK);
            y += 1;
            for (int line = 0; line < count; line++) {
                y += 18;
                drawText(display, lines[line], left, y);
            }
        }
    }

    // Height of the headlines that follow the lead story of a section.
    int16_t heightBelow(EpdDisplay& display, int lead, const String& topic, int16_t width) {
        display.setFont(&FreeSansBold9pt7b);
        int16_t height = 0;
        for (int i = lead + 1; i < articleCount; i++) {
            if (articles[i].topic != topic) continue;
            String lines[TITLE_LINES];
            height += 12 + wrapToWidth(display, articles[i].title, width, lines, TITLE_LINES) * 18;
        }
        return height;
    }

public:
    void render(EpdDisplay& display) override {
        display.setFullWindow();
        display.firstPage();
        do {
            display.fillScreen(GxEPD_WHITE);
            resetText(display);
            if (!dataFetched) {
                drawNoData(display, "Loading news...");
                continue;
            }

            drawMasthead(display);

            // Two rows of two. With fewer sections, the last ones are wider
            // or taller, so that no space is left empty.
            const int16_t top = MASTHEAD + 10, bottom = 476, gap = 12;
            const int rows = sectionCount > 2 ? 2 : 1;
            const int16_t height = (bottom - top - (rows - 1) * gap) / rows;
            for (int i = 0; i < sectionCount; i++) {
                int row = rows == 1 ? 0 : i / 2;
                bool alone = sectionCount == 1 || (sectionCount == 3 && i == 2);
                int16_t left = i % 2 == 0 ? 12 : 412;
                drawSection(display, sections[i], left, top + row * (height + gap), alone ? 776 : 376, height);
            }
            display.setFont();
        } while (display.nextPage());

        if (dataFetched) renderedSignature = dataSignature;
    }

    void update() override {
        Serial.println("NewsView: Fetching news data...");

        JsonDocument doc;
        if (!Api::fetchJson("/news", doc)) {
            lastFetchOk = false;
            return;
        }

        timestamp = doc["timestamp"].as<String>();
        articleCount = 0;
        sectionCount = 0;
        uint32_t signature = HASH_SEED;
        for (JsonObjectConst item : doc["articles"].as<JsonArrayConst>()) {
            if (articleCount >= MAX_ARTICLES) break;
            Article& story = articles[articleCount];
            story.title = item["title"].as<String>();
            story.description = item["description"].as<String>();
            story.source = item["source"].as<String>();
            story.topic = item["topic"].as<String>();
            story.publishedAt = item["publishedAt"].as<String>();

            int section = 0;
            while (section < sectionCount && sections[section] != story.topic) section++;
            if (section == MAX_SECTIONS) continue;
            if (section == sectionCount) sections[sectionCount++] = story.topic;
            articleCount++;

            signature = hashText(signature, story.title);
            signature = hashText(signature, story.description);
            signature = hashText(signature, story.source);
            signature = hashText(signature, story.publishedAt);
        }
        dataSignature = signature;

        dataFetched = true;
        lastFetchOk = true;
        Serial.println(String("News data parsed: ") + articleCount + " stories, " + sectionCount + " sections");
    }

    bool lastUpdateSucceeded() override {
        return lastFetchOk;
    }

    bool contentChanged() override {
        return dataSignature != renderedSignature;
    }

    unsigned long refreshIntervalMs() override {
        return 60UL * 60UL * 1000UL;
    }

    const char* getName() override {
        return "news";
    }

    void onActivate() override {
        Serial.println("NewsView activated");
    }
};

#endif
