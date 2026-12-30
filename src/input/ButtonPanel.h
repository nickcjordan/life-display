// Reads the push buttons. Each button connects its pin to ground; the
// ESP32's internal pull-up holds the pin high the rest of the time.
//
// The pins are read every few milliseconds by a small background task, not
// by the main loop, because the main loop stops for about 20 seconds
// whenever the screen is redrawn. A press made during a redraw is kept and
// acted on afterwards. If several are made, the last one wins.
#ifndef BUTTON_PANEL_H
#define BUTTON_PANEL_H

#include <Arduino.h>
#include "ButtonLogic.h"

class ButtonPanel {
public:
    static const int NONE = -1;
    static const int MAX_BUTTONS = 8;

    // Sets up the pins and starts reading them. Call once, from setup().
    void begin(const uint8_t* pins, int count) {
        count_ = count < MAX_BUTTONS ? count : MAX_BUTTONS;
        for (int i = 0; i < count_; i++) {
            pins_[i] = pins[i];
            pinMode(pins_[i], INPUT_PULLUP);
        }
        xTaskCreate(taskEntry, "buttons", STACK_BYTES, this, TASK_PRIORITY, nullptr);
    }

    // The latest press since the last call: the button's position in the
    // list given to begin(), or NONE. pressedAtMs gets the millis() of the
    // press.
    int takePress(unsigned long& pressedAtMs) {
        portENTER_CRITICAL(&lock_);
        int index = pendingIndex_;
        pressedAtMs = pendingAtMs_;
        pendingIndex_ = NONE;
        portEXIT_CRITICAL(&lock_);
        return index;
    }

private:
    static const uint32_t READ_INTERVAL_MS = 5;
    static const uint32_t STACK_BYTES = 2048;
    // One above the main loop, so the pins are still read on time while the
    // loop is busy drawing.
    static const UBaseType_t TASK_PRIORITY = 2;

    static void taskEntry(void* self) {
        static_cast<ButtonPanel*>(self)->readForever();
    }

    void readForever() {
        for (;;) {
            for (int i = 0; i < count_; i++) {
                if (debouncers_[i].reading(digitalRead(pins_[i]) == LOW)) {
                    portENTER_CRITICAL(&lock_);
                    pendingIndex_ = i;
                    pendingAtMs_ = millis();
                    portEXIT_CRITICAL(&lock_);
                }
            }
            vTaskDelay(pdMS_TO_TICKS(READ_INTERVAL_MS));
        }
    }

    uint8_t pins_[MAX_BUTTONS];
    int count_ = 0;
    Debouncer debouncers_[MAX_BUTTONS];

    portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;
    int pendingIndex_ = NONE;
    unsigned long pendingAtMs_ = 0;
};

#endif
