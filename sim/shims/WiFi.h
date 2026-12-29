// Stand-in for the ESP32 WiFi library: always connected.
#ifndef SIM_WIFI_H
#define SIM_WIFI_H

#include "Arduino.h"

enum { WIFI_OFF = 0, WIFI_STA = 1 };
enum { WL_CONNECTED = 3 };

class SimWiFi {
public:
    void mode(int) {}
    void begin(const char*, const char*) {}
    int status() { return WL_CONNECTED; }
    void disconnect() {}
    String localIP() { return String("simulator"); }
};
inline SimWiFi WiFi;

#endif
