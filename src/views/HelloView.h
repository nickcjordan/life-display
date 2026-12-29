// Simple "Hello World" view for testing
#ifndef HELLO_VIEW_H
#define HELLO_VIEW_H

#include "View.h"

class HelloView : public View {
private:
    int renderCount;

public:
    HelloView() : renderCount(0) {}

    void render(GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4>& display) override {
        // Always do full refresh for clean, crisp display
        display.setFullWindow();
        display.firstPage();
        do {
            display.fillScreen(GxEPD_WHITE);

            // Draw centered text in black
            display.setTextColor(GxEPD_BLACK);
            display.setTextSize(3);
            drawCentered(display, "Hello, World!", display.height() / 2 - 50);

            // Draw render count in red to test 3-color capability
            display.setTextColor(GxEPD_RED);
            display.setTextSize(2);
            char countStr[32];
            snprintf(countStr, sizeof(countStr), "Renders: %d", renderCount);
            drawCentered(display, countStr, display.height() / 2 + 20);

        } while (display.nextPage());
    }

    void update() override {
        // Nothing to fetch for this static view
        renderCount++;
    }

    const char* getName() override {
        return "hello";
    }

    void onActivate() override {
        Serial.println("HelloView activated");
    }
};

#endif
