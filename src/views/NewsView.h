// News view with API integration
#ifndef NEWS_VIEW_H
#define NEWS_VIEW_H

#include "View.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "../config/secrets.h"

// Include smooth fonts for better typography
#include <Fonts/FreeSansBold24pt7b.h>  // Header
#include <Fonts/FreeSans18pt7b.h>      // Titles
#include <Fonts/FreeSans12pt7b.h>      // Headlines
#include <Fonts/FreeSans9pt7b.h>       // Description/source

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
    bool dataFetched;

    // Pagination state
    int currentPage;
    int articlesPerPage;

    // Auto-cycling timer
    unsigned long lastPageChange;
    unsigned long pageChangeInterval;

    // Helper function to format ISO timestamp to date + time
    // Input: "2026-01-31T06:31:20Z" -> Output: "Jan 31" and "6:31 AM"
    void formatDateTime(String isoTime, String& dateOut, String& timeOut) {
        if (isoTime.length() < 16) {
            dateOut = "";
            timeOut = "";
            return;
        }

        // Extract components from ISO format (UTC time)
        int month = isoTime.substring(5, 7).toInt();
        int day = isoTime.substring(8, 10).toInt();
        int hour = isoTime.substring(11, 13).toInt();
        int minute = isoTime.substring(14, 16).toInt();

        // Apply CST timezone offset (UTC-6)
        const int cstOffset = -6;
        hour += cstOffset;

        // Handle day wrap-around
        if (hour < 0) {
            hour += 24;
            day--; // Simplified - doesn't handle month boundaries
        } else if (hour >= 24) {
            hour -= 24;
            day++; // Simplified - doesn't handle month boundaries
        }

        // Format date
        const char* months[] = {"", "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
        char dateStr[16];
        if (month >= 1 && month <= 12) {
            snprintf(dateStr, sizeof(dateStr), "%s %d", months[month], day);
        } else {
            snprintf(dateStr, sizeof(dateStr), "%d/%d", month, day);
        }
        dateOut = String(dateStr);

        // Format time in 12-hour format
        String ampm = (hour >= 12) ? "PM" : "AM";
        if (hour > 12) hour -= 12;
        if (hour == 0) hour = 12;

        char timeStr[16];
        snprintf(timeStr, sizeof(timeStr), "%d:%02d %s", hour, minute, ampm.c_str());
        timeOut = String(timeStr);
    }

    // Helper to format timestamp for header
    // Input: "2026-01-31T18:47:45.572Z" -> Output: "Jan 31 6:47 PM"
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
    NewsView() : dataFetched(false), articleCount(0), currentPage(0), articlesPerPage(5),
                 lastPageChange(0), pageChangeInterval(120000) {} // 120 seconds (2 minutes)

    void render(GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4>& display) override {
        display.setFullWindow();
        display.firstPage();
        do {
            display.fillScreen(GxEPD_WHITE);

            if (!dataFetched) {
                // Show loading message
                display.setTextColor(GxEPD_BLACK);
                display.setTextSize(2);
                drawCentered(display, "Loading news...", display.height() / 2);
                continue;
            }

            // Display: 800x480
            // Layout: Compact header with timestamp, then 5 article rows
            // Each row: [Number/Date/Source] | [Headline + Description]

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

            // Date and time on right side (date above time) - smaller font
            String dateStr, timeStr;
            formatDateTime(timestamp, dateStr, timeStr);

            display.setFont();
            display.setTextSize(1);
            display.setTextColor(GxEPD_BLACK);

            // Date on top line
            display.getTextBounds(dateStr.c_str(), 0, 0, &x1, &y1, &w, &h);
            display.setCursor(800 - margin - w, margin + 8);
            display.print(dateStr.c_str());

            // Time on bottom line
            display.getTextBounds(timeStr.c_str(), 0, 0, &x1, &y1, &w, &h);
            display.setCursor(800 - margin - w, margin + 18);
            display.print(timeStr.c_str());

            // Decorative line next to NEWS (horizontally centered)
            int16_t lineY = margin + 18 / 2 + 4;
            display.drawLine(margin + newsWidth + 15, lineY, 800 - margin, lineY, GxEPD_RED);
            display.drawLine(margin + newsWidth + 15, lineY + 2, 800 - margin, lineY + 2, GxEPD_RED);

            int16_t headerBottom = margin + 24;

            // === ARTICLE CARDS ===
            // 2-column layout: Column 1 (80px) = number + date/source, Column 2 (rest) = headline + description

            int16_t articlesStartY = headerBottom + 6;
            int16_t bottomMargin = 12;  // More margin at bottom to prevent cutoff
            int16_t availableHeight = 480 - articlesStartY - bottomMargin;
            int16_t cardSpacing = 4;

            // Calculate pagination
            int startIdx = currentPage * articlesPerPage;
            int endIdx = min(startIdx + articlesPerPage, articleCount);
            int articlesToShow = endIdx - startIdx;

            int16_t cardHeight = (availableHeight - (articlesToShow - 1) * cardSpacing) / articlesToShow;

            // Ensure we have enough room for content but not too much
            if (cardHeight < 82) cardHeight = 82;
            if (cardHeight > 88) cardHeight = 88;

            int16_t col1Width = 80;  // Narrow column for number + metadata
            int16_t col2Width = 800 - 2 * margin - col1Width - 10;  // Wide column for content

            for (int i = 0; i < articlesToShow; i++) {
                int articleIdx = startIdx + i;
                int16_t cardY = articlesStartY + i * (cardHeight + cardSpacing);
                int16_t cardWidth = 800 - 2 * margin;

                // Draw card border
                display.drawRoundRect(margin, cardY, cardWidth, cardHeight, cornerRadius, GxEPD_RED);

                // === COLUMN 1: Number circle + Date + Source ===
                int16_t col1X = margin + 8;

                // Article number indicator (larger circle with bigger number)
                int16_t numCenterX = col1X + col1Width / 2;
                int16_t numCenterY = cardY + 18;
                display.fillCircle(numCenterX, numCenterY, 14, GxEPD_RED);

                // Number text (larger, size 2)
                display.setFont();
                display.setTextSize(2);
                display.setTextColor(GxEPD_WHITE);
                char numStr[4];
                snprintf(numStr, sizeof(numStr), "%d", articleIdx + 1);
                display.getTextBounds(numStr, 0, 0, &x1, &y1, &w, &h);
                display.setCursor(numCenterX - w / 2, numCenterY - h / 2 + 2);
                display.print(numStr);

                // Date and time below number (small font)
                String dateStr, timeStr;
                formatDateTime(articles[articleIdx].publishedAt, dateStr, timeStr);

                display.setFont();
                display.setTextSize(1);
                display.setTextColor(GxEPD_BLACK);

                int16_t metaY = cardY + 38;
                display.getTextBounds(dateStr.c_str(), 0, 0, &x1, &y1, &w, &h);
                display.setCursor(numCenterX - w / 2, metaY);
                display.print(dateStr.c_str());

                display.getTextBounds(timeStr.c_str(), 0, 0, &x1, &y1, &w, &h);
                display.setCursor(numCenterX - w / 2, metaY + 10);
                display.print(timeStr.c_str());

                // Source below time (red, centered)
                display.setTextColor(GxEPD_RED);
                String source = articles[articleIdx].source;
                // Truncate source to fit in narrow column (max ~10 chars)
                if (source.length() > 12) {
                    source = source.substring(0, 10) + "..";
                }
                display.getTextBounds(source.c_str(), 0, 0, &x1, &y1, &w, &h);
                display.setCursor(numCenterX - w / 2, metaY + 22);
                display.print(source.c_str());

                // === COLUMN 2: Headline + Description ===
                int16_t col2X = margin + col1Width + 18;  // More space from left column
                int16_t rightPadding = 12;  // Padding from right edge
                int16_t col2ContentWidth = col2Width - 24;  // Much more conservative padding

                // Headline (black, FreeSans9pt7b - smaller font)
                display.setFont(&FreeSans9pt7b);
                display.setTextColor(GxEPD_BLACK);

                // Calculate max chars per line - VERY conservative to prevent wrapping
                // FreeSans9pt7b varies, but use 9 pixels per character to be safe
                int maxCharsHeadline = (col2ContentWidth - rightPadding) / 9;
                String headlineLines[3];  // Allow up to 3 lines for headline
                int headlineLineCount = wrapText(articles[articleIdx].title, maxCharsHeadline, headlineLines, 3);

                int16_t textY = cardY + 13;
                for (int line = 0; line < headlineLineCount; line++) {
                    display.setCursor(col2X, textY + line * 15);
                    display.print(headlineLines[line].c_str());
                }

                // Description below headline (red, FreeSans9pt7b)
                display.setFont(&FreeSans9pt7b);
                display.setTextColor(GxEPD_RED);

                int maxCharsDesc = (col2ContentWidth - rightPadding) / 9;  // Same very conservative calculation
                String descLines[2];  // Allow 2 lines for description
                int descLineCount = wrapText(articles[articleIdx].description, maxCharsDesc, descLines, 2);

                int16_t descY = textY + headlineLineCount * 15 + 5;
                // Make sure description doesn't go beyond card bounds
                int16_t maxDescY = cardY + cardHeight - 10;  // More padding from bottom
                for (int line = 0; line < descLineCount; line++) {
                    int16_t lineY = descY + line * 15;
                    if (lineY < maxDescY) {  // Only draw if within card bounds
                        display.setCursor(col2X, lineY);
                        display.print(descLines[line].c_str());
                    }
                }
            }

            // Show page indicator if multiple pages
            int totalPages = (articleCount + articlesPerPage - 1) / articlesPerPage;
            if (totalPages > 1) {
                display.setFont();
                display.setTextSize(1);
                display.setTextColor(GxEPD_BLACK);
                char pageStr[32];
                snprintf(pageStr, sizeof(pageStr), "Page %d/%d", currentPage + 1, totalPages);
                display.getTextBounds(pageStr, 0, 0, &x1, &y1, &w, &h);
                display.setCursor(800 - margin - w - 8, 480 - 10);  // Higher up to prevent cutoff
                display.print(pageStr);
            }

        } while (display.nextPage());
    }

    // Cycle to next page of articles
    void nextPage() {
        int totalPages = (articleCount + articlesPerPage - 1) / articlesPerPage;
        if (totalPages > 1) {
            currentPage = (currentPage + 1) % totalPages;
            lastPageChange = millis();
            Serial.print("News: Switched to page ");
            Serial.print(currentPage + 1);
            Serial.print(" of ");
            Serial.println(totalPages);
        }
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

        // Reset to first page when fetching new data
        resetPage();

        // Connect WiFi
        WiFi.mode(WIFI_STA);
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

        int retries = 0;
        while (WiFi.status() != WL_CONNECTED && retries < 20) {
            delay(500);
            Serial.print(".");
            retries++;
        }

        if (WiFi.status() != WL_CONNECTED) {
            Serial.println("\nWiFi connection failed!");
            dataFetched = false;
            WiFi.disconnect();
            WiFi.mode(WIFI_OFF);
            return;
        }

        Serial.print("\nWiFi connected! IP: ");
        Serial.println(WiFi.localIP());

        // Fetch news data
        HTTPClient http;
        String url = String(API_BASE_URL) + "/news";

        Serial.print("Fetching from: ");
        Serial.println(url);

        http.begin(url);
        http.setTimeout(10000);
        http.addHeader("x-api-key", API_KEY);
        int httpCode = http.GET();

        if (httpCode == HTTP_CODE_OK) {
            String payload = http.getString();
            Serial.println("News data received!");

            // Parse JSON
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, payload);

            if (!error) {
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

                dataFetched = true;
                Serial.println("News data parsed successfully!");
                Serial.print("Article count: ");
                Serial.println(articleCount);

                if (articleCount > 0) {
                    Serial.print("First headline: ");
                    Serial.println(articles[0].title);
                }
            } else {
                Serial.print("JSON parsing failed: ");
                Serial.println(error.c_str());
                dataFetched = false;
            }
        } else {
            Serial.print("HTTP error: ");
            Serial.println(httpCode);
            dataFetched = false;
        }

        http.end();

        // Disconnect WiFi to save power
        WiFi.disconnect();
        WiFi.mode(WIFI_OFF);
        Serial.println("WiFi disconnected");
    }

    const char* getName() override {
        return "news";
    }

    void onActivate() override {
        Serial.println("NewsView activated");

        // Only fetch data if we don't have any yet
        if (!dataFetched) {
            Serial.println("NewsView: No data cached, fetching from API...");
            update();
        } else {
            Serial.println("NewsView: Using cached data");
            // Reset timer when entering view
            lastPageChange = millis();
        }
    }
};

#endif
