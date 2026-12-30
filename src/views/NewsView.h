// News view with API integration
#ifndef NEWS_VIEW_H
#define NEWS_VIEW_H

#include "View.h"
#include <ArduinoJson.h>
#include "../network/Api.h"
#include "../util/LocalTime.h"

// Include smooth fonts for better typography
#include <Fonts/FreeSansBold24pt7b.h>  // Header
#include <Fonts/FreeSans18pt7b.h>      // Titles
#include <Fonts/FreeSans12pt7b.h>      // Headlines
#include <Fonts/FreeSans9pt7b.h>       // Description/source
#include <Fonts/FreeSansBold9pt7b.h>   // Headlines

class NewsView : public View {
private:
    // News article data structure
    struct NewsArticle {
        String title;
        String description;
        String source;
        String publishedAt;
    };

    // Store up to 20 articles (API may return variable count)
    static const int MAX_ARTICLES = 20;
    NewsArticle articles[MAX_ARTICLES];
    int articleCount;
    String timestamp;
    bool dataFetched;   // true once any fetch has succeeded; old data stays on screen after a failed refresh
    bool lastFetchOk;   // result of the most recent fetch

    // Pagination state
    int currentPage;
    int articlesPerPage;

    // Auto-cycling timer
    unsigned long lastPageChange;

    // Hash of the articles held, and of the articles last drawn. Equal means
    // a redraw would show the same news.
    uint32_t dataSignature;
    uint32_t renderedSignature;
    unsigned long pageChangeInterval;

    // Formats a UTC ISO timestamp as a local date and time.
    // Input: "2026-01-31T06:31:20Z" -> Output: "Jan 31" and "12:31 AM"
    void formatDateTime(String isoTime, String& dateOut, String& timeOut) {
        struct tm local;
        if (!LocalTime::fromIsoUtc(isoTime.c_str(), local)) {
            dateOut = "";
            timeOut = "";
            return;
        }

        char dateStr[16];
        LocalTime::formatMonthDay(local, dateStr, sizeof(dateStr));
        dateOut = String(dateStr);

        char timeStr[16];
        LocalTime::formatClock(local, true, timeStr, sizeof(timeStr));
        timeOut = String(timeStr);
    }

    // Helper to format timestamp for header
    // Input: "2026-01-31T18:47:45.572Z" -> Output: "Jan 31 12:47 PM"
    String formatHeaderTime(String isoTime) {
        String date, time;
        formatDateTime(isoTime, date, time);
        return date + " " + time;
    }

    // Helper to truncate text with ellipsis
    String truncateText(String text, int maxChars) {
        if (text.length() <= maxChars) return text;
        return text.substring(0, maxChars - 3) + "...";
    }

    // Word-wrap helper - returns wrapped lines
    // Fills the lines array and returns number of lines created
    int wrapText(String text, int maxCharsPerLine, String* lines, int maxLines) {
        int lineCount = 0;
        int startIdx = 0;
        bool wasTruncated = false;

        // Trim leading/trailing spaces
        text.trim();

        while (startIdx < text.length() && lineCount < maxLines) {
            // Skip any leading spaces at the start of a new line
            while (startIdx < text.length() && text.charAt(startIdx) == ' ') {
                startIdx++;
            }

            if (startIdx >= text.length()) break;

            int endIdx = startIdx + maxCharsPerLine;

            if (endIdx >= text.length()) {
                // Last segment - fits completely
                lines[lineCount++] = text.substring(startIdx);
                wasTruncated = false;
                break;
            }

            // Find last space before maxCharsPerLine
            int lastSpace = -1;
            for (int i = startIdx; i < endIdx && i < text.length(); i++) {
                if (text.charAt(i) == ' ') {
                    lastSpace = i;
                }
            }

            if (lastSpace > startIdx) {
                lines[lineCount++] = text.substring(startIdx, lastSpace);
                startIdx = lastSpace + 1;
            } else {
                // No space found, hard break
                lines[lineCount++] = text.substring(startIdx, endIdx);
                startIdx = endIdx;
            }

            // Check if we've hit max lines but still have text remaining
            if (lineCount >= maxLines && startIdx < text.length()) {
                wasTruncated = true;
            }
        }

        // Only add ellipsis if text was actually truncated
        if (wasTruncated && lineCount > 0) {
            String lastLine = lines[lineCount - 1];
            if (lastLine.length() > 3) {
                lines[lineCount - 1] = lastLine.substring(0, lastLine.length() - 3) + "...";
            }
        }

        return lineCount;
    }

public:
    NewsView() : dataFetched(false), lastFetchOk(false), articleCount(0), currentPage(0), articlesPerPage(4),
                 lastPageChange(0), dataSignature(0), renderedSignature(0),
                 pageChangeInterval(5UL * 60UL * 1000UL) {} // a page turn is a full refresh, so not often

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

            // Display: 800x480
            // Layout: compact header with timestamp, then four article cards
            // Each card: [Number/Source/Time] | [Headline + Description]

            int16_t x1, y1;
            uint16_t w, h;

            // Layout constants
            int16_t margin = 8;
            int16_t cornerRadius = 6;

            // === COMPACT HEADER: "NEWS" title with date/time on right ===
            display.setFont(&FreeSans12pt7b);
            display.setTextColor(GxEPD_RED);
            display.getTextBounds("NEWS", 0, 0, &x1, &y1, &w, &h);
            int16_t newsWidth = w;
            display.setCursor(margin, margin + 18);
            display.print("NEWS");

            // Right side of the header: the page, and when the news was fetched
            String dateStr, timeStr;
            formatDateTime(timestamp, dateStr, timeStr);
            int totalPages = (articleCount + articlesPerPage - 1) / articlesPerPage;

            char pageStr[32] = "";
            if (totalPages > 1) {
                snprintf(pageStr, sizeof(pageStr), "Page %d of %d", currentPage + 1, totalPages);
            }

            int16_t rightEdge = 800 - margin - 2;
            String headerRight;
            if (staleNotice.length() > 0) {
                // The news is out of date: a notice saying since when takes
                // the place of the fetch time.
                display.setFont(&FreeSansBold9pt7b);
                int16_t noticeWidth = textWidth(display, staleNotice) + 14;
                drawNotice(display, staleNotice, rightEdge, margin - 2, 400, NOTICE_RIGHT);
                rightEdge -= noticeWidth + 12;
                headerRight = pageStr;
            } else {
                headerRight = dateStr + ", " + timeStr;
                if (totalPages > 1) headerRight = String(pageStr) + "    " + headerRight;
            }

            display.setFont(&FreeSans9pt7b);
            display.setTextColor(GxEPD_BLACK);
            int16_t headerRightX = rightEdge - textWidth(display, headerRight);
            display.setCursor(headerRightX, margin + 18);
            display.print(headerRight.c_str());

            // Rule between the title and the right-hand text
            int16_t lineY = margin + 18 / 2 + 4;
            display.drawLine(margin + newsWidth + 15, lineY, headerRightX - 12, lineY, GxEPD_RED);
            display.drawLine(margin + newsWidth + 15, lineY + 2, headerRightX - 12, lineY + 2, GxEPD_RED);

            int16_t headerBottom = margin + 24;

            // === ARTICLE CARDS ===
            // Four cards to a page, each the same height whether the page is
            // full or not. Left column: number, outlet, time. Right column:
            // a large headline and the start of the story.

            int16_t articlesStartY = headerBottom + 6;
            int16_t bottomMargin = 6;
            int16_t cardSpacing = 4;
            int16_t cardHeight = (480 - articlesStartY - bottomMargin - (articlesPerPage - 1) * cardSpacing) / articlesPerPage;
            int16_t cardWidth = 800 - 2 * margin;

            int startIdx = currentPage * articlesPerPage;
            int endIdx = min(startIdx + articlesPerPage, articleCount);

            int16_t col1Width = 124;  // Column for number, outlet and time

            for (int articleIdx = startIdx; articleIdx < endIdx; articleIdx++) {
                int16_t cardY = articlesStartY + (articleIdx - startIdx) * (cardHeight + cardSpacing);

                display.drawRoundRect(margin, cardY, cardWidth, cardHeight, cornerRadius, GxEPD_RED);

                // === COLUMN 1: Number circle + Outlet + Time ===
                int16_t col1X = margin + 6;
                int16_t numCenterX = col1X + col1Width / 2;
                int16_t numCenterY = cardY + 20;
                display.fillCircle(numCenterX, numCenterY, 12, GxEPD_RED);

                display.setFont(&FreeSansBold9pt7b);
                display.setTextColor(GxEPD_WHITE);
                char numStr[4];
                snprintf(numStr, sizeof(numStr), "%d", articleIdx + 1);
                display.getTextBounds(numStr, 0, 0, &x1, &y1, &w, &h);
                display.setCursor(numCenterX - w / 2 - x1, numCenterY - h / 2 - y1);
                display.print(numStr);

                // The outlet in bold, on up to two lines. A one-word name
                // that is too wide is shortened, not split mid-word.
                display.setTextColor(GxEPD_BLACK);
                String sourceLines[2];
                int sourceLineCount;
                if (articles[articleIdx].source.indexOf(' ') < 0) {
                    sourceLines[0] = fitText(display, articles[articleIdx].source, col1Width - 6);
                    sourceLineCount = articles[articleIdx].source.length() > 0 ? 1 : 0;
                } else {
                    sourceLineCount = wrapToWidth(display, articles[articleIdx].source, col1Width - 6, sourceLines, 2);
                }
                for (int line = 0; line < sourceLineCount; line++) {
                    display.setCursor(numCenterX - textWidth(display, sourceLines[line]) / 2, cardY + 56 + line * 17);
                    display.print(sourceLines[line].c_str());
                }

                // When it was published: the time if that was today,
                // otherwise the date.
                String articleDate, articleTime;
                formatDateTime(articles[articleIdx].publishedAt, articleDate, articleTime);
                String published = (articleDate == dateStr) ? articleTime : articleDate;

                display.setFont(&FreeSans9pt7b);
                display.setCursor(numCenterX - textWidth(display, published) / 2, cardY + 58 + sourceLineCount * 17);
                display.print(published.c_str());

                // === COLUMN 2: Headline + Description ===
                int16_t col2X = col1X + col1Width + 12;
                int16_t col2ContentWidth = (800 - margin - 12) - col2X;
                const int16_t headlinePitch = 23;
                const int16_t descriptionPitch = 17;

                // Headline: large and bold, on up to two lines. The
                // description is smaller and regular weight, so the two
                // differ by size and weight, not by colour.
                display.setFont(&FreeSansBold12pt7b);
                display.setTextColor(GxEPD_BLACK);
                String headlineLines[2];
                int headlineLineCount = wrapToWidth(display, articles[articleIdx].title, col2ContentWidth, headlineLines, 2);

                int16_t headlineY = cardY + 25;
                for (int line = 0; line < headlineLineCount; line++) {
                    display.setCursor(col2X, headlineY + line * headlinePitch);
                    display.print(headlineLines[line].c_str());
                }

                // Description: three lines under a one-line headline, two
                // under a two-line one.
                display.setFont(&FreeSans9pt7b);
                String descLines[3];
                int descLineCount = wrapToWidth(display, articles[articleIdx].description, col2ContentWidth,
                                                descLines, headlineLineCount <= 1 ? 3 : 2);

                int16_t descY = headlineY + (headlineLineCount - 1) * headlinePitch + 21;
                for (int line = 0; line < descLineCount; line++) {
                    display.setCursor(col2X, descY + line * descriptionPitch);
                    display.print(descLines[line].c_str());
                }
            }

        } while (display.nextPage());

        if (dataFetched) renderedSignature = dataSignature;
    }

    // Cycle to next page of articles. Returns false if there is only one.
    bool nextPage() override {
        int totalPages = (articleCount + articlesPerPage - 1) / articlesPerPage;
        if (totalPages <= 1) return false;

        currentPage = (currentPage + 1) % totalPages;
        lastPageChange = millis();
        Serial.print("News: Switched to page ");
        Serial.print(currentPage + 1);
        Serial.print(" of ");
        Serial.println(totalPages);
        return true;
    }

    // Reset to first page
    void resetPage() {
        currentPage = 0;
        lastPageChange = millis();
    }

    // Check if it's time to auto-cycle to next page
    // Returns true if page changed
    bool checkAutoCycle() {
        if (!dataFetched) return false;

        int totalPages = (articleCount + articlesPerPage - 1) / articlesPerPage;
        if (totalPages <= 1) return false; // Only one page, no cycling needed

        unsigned long now = millis();
        if (now - lastPageChange >= pageChangeInterval) {
            nextPage();
            return true;
        }
        return false;
    }

    void update() override {
        Serial.println("NewsView: Fetching news data...");

        JsonDocument doc;
        if (!Api::fetchJson("/news", doc)) {
            lastFetchOk = false;
            return;
        }

        // Parse timestamp
        timestamp = doc["timestamp"].as<String>();

        // Parse articles array
        JsonArray articlesArray = doc["articles"];
        articleCount = 0;

        for (JsonObject article : articlesArray) {
            if (articleCount >= MAX_ARTICLES) break;

            articles[articleCount].title = article["title"].as<String>();
            articles[articleCount].description = article["description"].as<String>();
            articles[articleCount].source = article["source"].as<String>();
            articles[articleCount].publishedAt = article["publishedAt"].as<String>();
            articleCount++;
        }

        // Different news starts again from the first page. The same news
        // keeps the page that is on screen.
        uint32_t signature = HASH_SEED;
        for (int i = 0; i < articleCount; i++) {
            signature = hashText(signature, articles[i].title);
            signature = hashText(signature, articles[i].description);
            signature = hashText(signature, articles[i].source);
            signature = hashText(signature, articles[i].publishedAt);
        }
        if (!dataFetched || signature != dataSignature) {
            resetPage();
        }
        dataSignature = signature;

        dataFetched = true;
        lastFetchOk = true;
        Serial.println("News data parsed successfully!");
        Serial.print("Article count: ");
        Serial.println(articleCount);

        if (articleCount > 0) {
            Serial.print("First headline: ");
            Serial.println(articles[0].title);
        }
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

        // Switching to the news always starts at the first page. The main
        // loop fetches fresh data right after switching views.
        resetPage();
    }
};

#endif
