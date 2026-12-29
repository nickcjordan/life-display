// Time view with API integration
#ifndef TIME_VIEW_H
#define TIME_VIEW_H

#include "View.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "../config/secrets.h"
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

class TimeView : public View {
private:
    String greeting;
    String date;
    String dayOfWeek;
    String time;
    String time24h;
    String timezone;
    bool dataFetched;   // true once any fetch has succeeded; old data stays on screen after a failed refresh
    bool lastFetchOk;   // result of the most recent fetch

    // "2:05:33 PM" -> "2:05 PM". The screen refreshes every few minutes, so
    // seconds would be stale the moment they were drawn.
    static String withoutSeconds(const String& clock) {
        int first = clock.indexOf(':');
        int second = first < 0 ? -1 : clock.indexOf(':', first + 1);
        if (second < 0 || (int)clock.length() < second + 3) return clock;
        return clock.substring(0, second) + clock.substring(second + 3);
    }

    // "Tuesday, December 29, 2026" -> "December 29, 2026". The day of week
    // has its own line on screen.
    String dateWithoutWeekday() {
        String prefix = dayOfWeek + ", ";
        if (dayOfWeek.length() > 0 && date.startsWith(prefix)) return date.substring(prefix.length());
        return date;
    }

public:
    TimeView() : dataFetched(false), lastFetchOk(false) {}

    void render(EpdDisplay& display) override {
        display.setFullWindow();
        display.firstPage();
        do {
            display.fillScreen(GxEPD_WHITE);
            resetText(display);

            if (!dataFetched) {
                // Show loading message
                display.setTextColor(GxEPD_BLACK);
                display.setTextSize(2);
                drawCentered(display, "Loading time data...", display.height() / 2);
                continue;
            }

            // Greeting in red at the top
            display.setFont(&FreeSans18pt7b);
            display.setTextColor(GxEPD_RED);
            drawCentered(display, greeting.c_str(), 105);

            // Large time in the centre: the biggest font in use, doubled
            display.setFont(&FreeSansBold24pt7b);
            display.setTextSize(2);
            display.setTextColor(GxEPD_BLACK);
            drawCentered(display, time.c_str(), 255);
            display.setTextSize(1);

            // Day of week below the time
            display.setFont(&FreeSans18pt7b);
            drawCentered(display, dayOfWeek.c_str(), 325);

            // Date below, without repeating the day of week
            display.setFont(&FreeSans12pt7b);
            drawCentered(display, dateWithoutWeekday().c_str(), 368);

            // Timezone at the bottom
            display.setFont(&FreeSans9pt7b);
            drawCentered(display, timezone.c_str(), 415);
            display.setFont();

        } while (display.nextPage());
    }

    void update() override {
        Serial.println("TimeView: Fetching time data...");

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
            lastFetchOk = false;
            WiFi.disconnect();
            WiFi.mode(WIFI_OFF);
            return;
        }

        Serial.print("\nWiFi connected! IP: ");
        Serial.println(WiFi.localIP());

        // Fetch time data
        HTTPClient http;
        String url = String(API_BASE_URL) + "/time";

        Serial.print("Fetching from: ");
        Serial.println(url);

        http.begin(url);
        http.setTimeout(10000);
        http.addHeader("x-api-key", API_KEY);
        int httpCode = http.GET();

        if (httpCode == HTTP_CODE_OK) {
            String payload = http.getString();
            Serial.println("Time data received!");

            // Parse JSON (smaller buffer needed for time data)
            JsonDocument doc;
            DeserializationError error = deserializeJson(doc, payload);

            if (!error) {
                // Parse time data
                greeting = doc["greeting"].as<String>();
                date = doc["date"].as<String>();
                dayOfWeek = doc["dayOfWeek"].as<String>();
                time = withoutSeconds(doc["time"].as<String>());
                time24h = doc["time24h"].as<String>();
                timezone = doc["timezone"].as<String>();

                dataFetched = true;
                lastFetchOk = true;
                Serial.println("Time data parsed successfully!");
                Serial.print("Greeting: "); Serial.println(greeting);
                Serial.print("Time: "); Serial.println(time);
                Serial.print("Date: "); Serial.println(date);
            } else {
                Serial.print("JSON parsing failed: ");
                Serial.println(error.c_str());
                lastFetchOk = false;
            }
        } else {
            Serial.print("HTTP error: ");
            Serial.println(httpCode);
            lastFetchOk = false;
        }

        http.end();

        // Disconnect WiFi to save power
        WiFi.disconnect();
        WiFi.mode(WIFI_OFF);
        Serial.println("WiFi disconnected");
    }

    bool lastUpdateSucceeded() override {
        return lastFetchOk;
    }

    unsigned long refreshIntervalMs() override {
        return 5UL * 60UL * 1000UL;
    }

    const char* getName() override {
        return "time";
    }

    void onActivate() override {
        Serial.println("TimeView activated");
    }
};

#endif
