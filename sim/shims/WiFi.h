// Stand-in for the ESP32 WiFi library: always connected.
#ifndef SIM_WIFI_H
#define SIM_WIFI_H

#include "Arduino.h"

enum { WIFI_OFF = 0, WIFI_STA = 1 };
enum { WL_CONNECTED = 3 };

enum { WIFI_FAST_SCAN, WIFI_ALL_CHANNEL_SCAN };
enum { WIFI_CONNECT_AP_BY_SIGNAL, WIFI_CONNECT_AP_BY_SECURITY };

class SimWiFi {
public:
    void setScanMethod(int) {}
    void setSortMethod(int) {}
    void mode(int) {}
    void begin(const char*, const char*) {}
    int status() { return WL_CONNECTED; }
    void disconnect() {}
    String localIP() { return String("simulator"); }
};
inline SimWiFi WiFi;

#endif
