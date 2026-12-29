// AWS API client for fetching device configuration
#ifndef API_CLIENT_H
#define API_CLIENT_H

#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "../config/Config.h"

class APIClient {
private:
    String apiBaseURL;
    String deviceId;

public:
    APIClient(const String& baseURL = "", const String& devId = "esp32-001")
        : apiBaseURL(baseURL), deviceId(devId) {}

    void setBaseURL(const String& url) {
        apiBaseURL = url;
    }

    void setDeviceId(const String& id) {
        deviceId = id;
    }

    bool fetchConfig(Config& config) {
        if (apiBaseURL.isEmpty()) {
            Serial.println("API base URL not set - using defaults");
            return false;
        }

        HTTPClient http;
        String url = apiBaseURL + "/config/" + deviceId;

        Serial.print("Fetching config from: ");
        Serial.println(url);

        http.begin(url);
        http.setTimeout(10000);  // 10 second timeout
        int httpCode = http.GET();

        if (httpCode == HTTP_CODE_OK) {
            String payload = http.getString();
            Serial.println("Config received successfully");
            bool success = parseConfigResponse(payload, config);
            http.end();
            return success;
        } else if (httpCode > 0) {
            Serial.print("HTTP error: ");
            Serial.println(httpCode);
            http.end();
            return false;
        } else {
            Serial.print("Connection error: ");
            Serial.println(http.errorToString(httpCode));
            http.end();
            return false;
        }
    }

    bool updateConfig(const Config& config) {
        // TODO: Implement POST to update config
        // Not critical for MVP - can update via web UI directly
        Serial.println("updateConfig not yet implemented");
        return false;
    }

private:
    bool parseConfigResponse(const String& json, Config& config) {
        // Use a minimal JSON document size to save RAM (512 bytes should be enough)
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, json);

        if (error) {
            Serial.print("JSON parsing failed: ");
            Serial.println(error.c_str());
            return false;
        }

        // Parse config fields using modern ArduinoJson v7 syntax
        if (!doc["deviceId"].isNull()) {
            config.deviceId = doc["deviceId"].as<String>();
        }

        if (!doc["currentView"].isNull()) {
            config.currentView = doc["currentView"].as<String>();
        }

        if (!doc["updateInterval"].isNull()) {
            config.updateInterval = doc["updateInterval"];
        }

        // Parse location
        if (!doc["location"].isNull()) {
            JsonObject location = doc["location"];
            if (!location["latitude"].isNull()) {
                config.location.latitude = location["latitude"];
            }
            if (!location["longitude"].isNull()) {
                config.location.longitude = location["longitude"];
            }
            if (!location["city"].isNull()) {
                config.location.city = location["city"].as<String>();
            }
            if (!location["timezone"].isNull()) {
                config.location.timezone = location["timezone"].as<String>();
            }
        }

        // Parse preferences
        if (!doc["preferences"].isNull()) {
            JsonObject preferences = doc["preferences"];
            if (!preferences["temperatureUnit"].isNull()) {
                config.preferences.temperatureUnit = preferences["temperatureUnit"].as<String>();
            }
            if (!preferences["displayIcons"].isNull()) {
                config.preferences.displayIcons = preferences["displayIcons"];
            }
            if (!preferences["use24HourTime"].isNull()) {
                config.preferences.use24HourTime = preferences["use24HourTime"];
            }
        }

        Serial.println("Config parsed successfully");
        return true;
    }
};

#endif
