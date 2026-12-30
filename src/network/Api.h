// Fetches data from the Life Display API over WiFi.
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

// How many times to try joining the WiFi network. A router now and then
// ignores one attempt and accepts the next.
const int MAX_JOINS = 3;

// Connects to WiFi, giving each try 10 seconds. Returns false, with WiFi off
// again, if none succeeds.
inline bool connect() {
    for (int join = 1; join <= MAX_JOINS; join++) {
        WiFi.mode(WIFI_STA);
        // Where several access points share the network's name, look at all
        // of them and take the strongest. The default is the first one
        // found, which may be too far away to work.
        WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
        WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

        for (int waits = 0; WiFi.status() != WL_CONNECTED && waits < 20; waits++) {
            delay(500);
            Serial.print(".");
        }

        if (WiFi.status() == WL_CONNECTED) {
            Serial.print("\nWiFi connected! IP: ");
            Serial.println(WiFi.localIP());
            return true;
        }

        Serial.println("\nWiFi connection failed!");
        WiFi.disconnect();
        WiFi.mode(WIFI_OFF);
        if (join < MAX_JOINS) delay(1000);
    }
    return false;
}

// Turns WiFi off to save power.
inline void disconnect() {
    WiFi.disconnect();
    WiFi.mode(WIFI_OFF);
    Serial.println("WiFi disconnected");
}

// Requests API_BASE_URL + path with the API key, trying up to MAX_ATTEMPTS
// times. When the answer is 200, calls read(http) to take in the body.
// Returns true if it was 200 and read returned true. Needs connect() first.
template <typename Reader>
bool request(const char* path, const char* accept, Reader read) {
    String url = String(API_BASE_URL) + path;
    Serial.print("Fetching from: ");
    Serial.println(url);

    int httpCode = 0;
    for (int attempt = 1; attempt <= MAX_ATTEMPTS; attempt++) {
        HTTPClient http;
        http.begin(url);
        http.setTimeout(10000);
        http.addHeader("x-api-key", API_KEY);
        http.addHeader("Accept", accept);
        httpCode = http.GET();
        if (httpCode == HTTP_CODE_OK) {
            bool ok = read(http);
            http.end();
            return ok;
        }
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

    Serial.print("HTTP error: ");
    Serial.println(httpCode);
    return false;
}

// Fetches path and parses the response into doc. Every JSON response carries
// the server's time, which is used to set the device's clock.
//
// Returns false, with the reason on Serial, if the server does not answer 200
// or the body is not valid JSON. doc holds no usable data in that case.
inline bool getJson(const char* path, JsonDocument& doc) {
    String payload;
    if (!request(path, "application/json", [&](HTTPClient& http) {
            payload = http.getString();
            return true;
        })) {
        return false;
    }

    DeserializationError error = deserializeJson(doc, payload);
    if (error) {
        Serial.print("JSON parsing failed: ");
        Serial.println(error.c_str());
        return false;
    }

    time_t serverTime;
    if (LocalTime::epochFromIsoUtc(doc["timestamp"].as<const char*>(), serverTime)) {
        Clock::sync(serverTime, millis());
    }
    return true;
}

// Collects a response body in a fixed buffer. Bytes past its end are counted
// but not kept.
class BufferStream : public Stream {
public:
    BufferStream(uint8_t* buffer, size_t capacity) : buffer(buffer), capacity(capacity), received(0) {}

    size_t write(uint8_t c) override {
        return write(&c, 1);
    }
    size_t write(const uint8_t* data, size_t size) override {
        if (received < capacity) {
            size_t room = capacity - received;
            memcpy(buffer + received, data, size < room ? size : room);
        }
        received += size;
        return size;
    }
    size_t length() const {
        return received;
    }

    // Nothing is ever read back through the stream.
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }

private:
    uint8_t* buffer;
    size_t capacity;
    size_t received;
};

// Fetches path as raw bytes into buffer. Returns true only if the response
// was exactly size bytes long.
inline bool getBytes(const char* path, uint8_t* buffer, size_t size) {
    return request(path, "application/octet-stream", [&](HTTPClient& http) {
        BufferStream body(buffer, size);
        int result = http.writeToStream(&body);
        if (result < 0 || body.length() != size) {
            Serial.print("Expected ");
            Serial.print((unsigned long)size);
            Serial.print(" bytes, got ");
            Serial.println((unsigned long)body.length());
            return false;
        }
        return true;
    });
}

// Connects, fetches one JSON response and turns WiFi off again. Returns false
// if any of it fails.
inline bool fetchJson(const char* path, JsonDocument& doc) {
    if (!connect()) return false;
    bool ok = getJson(path, doc);
    disconnect();
    return ok;
}

} // namespace Api

#endif
