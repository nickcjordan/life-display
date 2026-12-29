// WiFi connection management for ESP32
#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <WiFi.h>

class WiFiManager {
private:
    const char* ssid;
    const char* password;
    int maxRetries;

public:
    WiFiManager(const char* ssid = nullptr, const char* password = nullptr, int retries = 20)
        : ssid(ssid), password(password), maxRetries(retries) {}

    bool connect() {
        if (ssid == nullptr || password == nullptr) {
            Serial.println("WiFi credentials not set!");
            return false;
        }

        Serial.print("Connecting to WiFi: ");
        Serial.println(ssid);

        WiFi.mode(WIFI_STA);
        WiFi.begin(ssid, password);

        int retries = 0;
        while (WiFi.status() != WL_CONNECTED && retries < maxRetries) {
            delay(500);
            Serial.print(".");
            retries++;
        }
        Serial.println();

        if (WiFi.status() == WL_CONNECTED) {
            Serial.print("Connected! IP: ");
            Serial.println(WiFi.localIP());
            return true;
        } else {
            Serial.println("Connection failed!");
            return false;
        }
    }

    bool isConnected() {
        return WiFi.status() == WL_CONNECTED;
    }

    void disconnect() {
        WiFi.disconnect();
        Serial.println("WiFi disconnected");
    }

    String getIPAddress() {
        return WiFi.localIP().toString();
    }

    int getSignalStrength() {
        return WiFi.RSSI();
    }
};

#endif
