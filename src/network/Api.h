// Fetches JSON from the Life Display API over WiFi.
#ifndef API_H
#define API_H

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "../config/secrets.h"
#include "../util/Clock.h"
#include "../util/LocalTime.h"

namespace Api {

// How many times one fetch asks the server before giving up, and how long it
// waits between tries.
const int MAX_ATTEMPTS = 3;
const unsigned long RETRY_PAUSE_MS = 2000;

// True for a failure that is worth asking again straight away: the request
// never got an answer (HTTPClient reports those as negative codes, such as a
// connection that could not be opened), or a gateway in front of the API
// answered that it is briefly unavailable. Anything else is the server's real
// answer and asking again would get the same one.
inline bool worthRetrying(int httpCode) {
    return httpCode < 0 || httpCode == 502 || httpCode == 503 || httpCode == 504;
}

// Connects to WiFi, requests API_BASE_URL + path with the API key, parses the
// response into doc, and turns WiFi off again to save power. Every response
// carries the server's time, which is used to set the device's clock.
//
// Returns false, with the reason on Serial, if WiFi does not connect, the
// server does not answer 200 within MAX_ATTEMPTS tries, or the body is not
// valid JSON. doc holds no usable data in that case.
inline bool fetchJson(const char* path, JsonDocument& doc) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    // Wait up to 10 seconds for the connection
    int retries = 0;
    while (WiFi.status() != WL_CONNECTED && retries < 20) {
        delay(500);
        Serial.print(".");
        retries++;
    }

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("\nWiFi connection failed!");
        WiFi.disconnect();
        WiFi.mode(WIFI_OFF);
        return false;
    }

    Serial.print("\nWiFi connected! IP: ");
    Serial.println(WiFi.localIP());

    String url = String(API_BASE_URL) + path;

    Serial.print("Fetching from: ");
    Serial.println(url);

    int httpCode = 0;
    String payload;
    for (int attempt = 1; attempt <= MAX_ATTEMPTS; attempt++) {
        HTTPClient http;
        http.begin(url);
        http.setTimeout(10000);
        http.addHeader("x-api-key", API_KEY);
        httpCode = http.GET();
        if (httpCode == HTTP_CODE_OK) payload = http.getString();
        http.end();

        if (!worthRetrying(httpCode) || attempt == MAX_ATTEMPTS) break;

        Serial.print("HTTP error: ");
        Serial.print(httpCode);
        Serial.print(". Trying again, attempt ");
        Serial.print(attempt + 1);
        Serial.print(" of ");
        Serial.println(MAX_ATTEMPTS);
        delay(RETRY_PAUSE_MS);
    }

    bool ok = false;
    if (httpCode == HTTP_CODE_OK) {
        DeserializationError error = deserializeJson(doc, payload);
        if (error) {
            Serial.print("JSON parsing failed: ");
            Serial.println(error.c_str());
        } else {
            ok = true;

            time_t serverTime;
            if (LocalTime::epochFromIsoUtc(doc["timestamp"].as<const char*>(), serverTime)) {
                Clock::sync(serverTime, millis());
            }
        }
    } else {
        Serial.print("HTTP error: ");
        Serial.println(httpCode);
    }

    WiFi.disconnect();
    WiFi.mode(WIFI_OFF);
    Serial.println("WiFi disconnected");
    return ok;
}

} // namespace Api

#endif
