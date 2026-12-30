// The rules for the push buttons: when a pin reading counts as a press, and
// what a press does. No Arduino code here, so it is unit-tested on the
// computer (test/test_buttons).
#ifndef BUTTON_LOGIC_H
#define BUTTON_LOGIC_H

#include <stdint.h>

// Turns readings of one button's pin into presses. A press counts once the
// pin has read as pressed several times in a row, which filters out contact
// bounce and electrical noise. The button must be released before it can
// count again.
class Debouncer {
public:
    // How many readings in a row must agree before the state changes.
    static const uint8_t READINGS_NEEDED = 4;

    // Takes one reading: true while the button connects its pin to ground.
    // Returns true on the reading that completes a press.
    bool reading(bool pressed) {
        if (pressed == down_) {
            run_ = 0;
            return false;
        }
        if (++run_ < READINGS_NEEDED) return false;
        down_ = pressed;
        run_ = 0;
        return down_;
    }

private:
    // Starts as held down, so that a pin which is low from power-on (a
    // wiring short, or a button held during reset) is not a press until it
    // has been released.
    bool down_ = true;
    uint8_t run_ = 0;
};

namespace ButtonLogic {

enum PressAction {
    SHOW_VIEW,             // switch to the button's view
    TURN_PAGE_OR_REFRESH,  // next page if the view has one, else fetch and redraw
    IGNORE,
};

// What a press does.
//
//   forViewOnScreen   the button belongs to the view already on screen, or
//                     to no view at all
//   pressedWhileBusy  the press was made while the screen was still being
//                     fetched or drawn
//
// A button for another view always switches to it, even when pressed during
// a redraw. A button for the view on screen turns its page or refreshes it,
// but not when pressed during a redraw: that is someone pressing again
// because the panel is slow, and acting on it would flash the screen twice.
inline PressAction actionFor(bool forViewOnScreen, bool pressedWhileBusy) {
    if (!forViewOnScreen) return SHOW_VIEW;
    return pressedWhileBusy ? IGNORE : TURN_PAGE_OR_REFRESH;
}

}  // namespace ButtonLogic

#endif
