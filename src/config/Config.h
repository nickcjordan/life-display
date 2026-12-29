// Configuration management for ESP32 E-Ink Dashboard
#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

class Config {
public:
    String deviceId;
    String currentView;
    unsigned long updateInterval;  // seconds

    struct Location {
        float latitude;
        float longitude;
        String city;
        String timezone;
    } location;

    struct Preferences {
        String temperatureUnit;
        bool displayIcons;
        bool use24HourTime;
    } preferences;

    Config() {
        // Default values
        deviceId = "esp32-001";
        currentView = "hello";
        updateInterval = 3600;  // 1 hour

        location.latitude = 33.02;
        location.longitude = -96.74;
        location.city = "Plano, TX";
        location.timezone = "America/Chicago";

        preferences.temperatureUnit = "fahrenheit";
        preferences.displayIcons = true;
        preferences.use24HourTime = false;
    }

    void print() {
        Serial.println("Current Configuration:");
        Serial.print("  Device ID: "); Serial.println(deviceId);
        Serial.print("  View: "); Serial.println(currentView);
        Serial.print("  Update Interval: "); Serial.print(updateInterval); Serial.println("s");
        Serial.print("  Location: "); Serial.println(location.city);
        Serial.print("  Latitude: "); Serial.println(location.latitude);
        Serial.print("  Longitude: "); Serial.println(location.longitude);
    }
};

#endif
