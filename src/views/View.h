// Abstract base class for all views
#ifndef VIEW_H
#define VIEW_H

#include <GxEPD2_3C.h>

class View {
public:
    virtual ~View() {}

    // Pure virtual functions - must be implemented by derived classes
    virtual void render(GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4>& display) = 0;
    virtual void update() = 0;
    virtual const char* getName() = 0;

    // Whether the most recent update() got fresh data. Views that fetch from
    // the network override this so a failed refresh can be retried sooner.
    virtual bool lastUpdateSucceeded() {
        return true;
    }

    // How often the view should be refreshed while it is on screen.
    // A full refresh of this three-colour panel takes about 15 seconds and
    // flashes, and the panel should not be refreshed more than once every
    // three minutes, so keep this well above that.
    virtual unsigned long refreshIntervalMs() {
        return 60UL * 60UL * 1000UL;
    }

    // Optional lifecycle hooks
    virtual void onActivate() {
        // Called when view becomes active
    }

    virtual void onDeactivate() {
        // Called when switching away from this view
    }

protected:
    // Helper function available to all views
    void drawCentered(GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4>& display, const char* text, int16_t y) {
        int16_t x1, y1;
        uint16_t w, h;
        display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
        int16_t x = (display.width() - w) / 2;
        display.setCursor(x, y);
        display.print(text);
    }
};

#endif
