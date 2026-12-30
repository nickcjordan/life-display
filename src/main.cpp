// Life Display firmware: draws the current view on the e-paper panel,
// refreshes it on a timer, and switches views on a button press.
//
// A refresh of this panel flashes for about 20 seconds, so the screen is only
// redrawn when there is something new to show, and not at all during the
// quiet hours set in config/settings.h. See util/RefreshPolicy.h.

#include <Arduino.h>
#include <SPI.h>
#include <GxEPD2_3C.h>
#include "views/ViewRouter.h"
#include "views/HomeView.h"
#include "views/WeatherView.h"
#include "views/TimeView.h"
#include "views/NewsView.h"
#include "config/pins.h"
#include "config/settings.h"
#include "util/Clock.h"
#include "util/LocalTime.h"
#include "util/RefreshPolicy.h"
#include "tools/PanelCalibration.h"

// HSPI for Waveshare ESP32 Driver Board
SPIClass hspi(HSPI);

// Global objects - 7.5" 3-color display (800x480, Red/Black/White)
// Using GxEPD2_750c_Z08 for GDEW075Z08 (800x480, Red/Black/White)
// Using smaller page buffer (HEIGHT/4) to save RAM for WiFi - reduces from 96KB to 24KB
//
// The driver stops waiting for the panel after 20 seconds, and the library
// has no setting for that. A full refresh of this panel usually takes 18
// seconds but has been seen to take 29, which made the driver send its
// power-off command while the panel was still drawing. PatientPanel only
// raises that limit; the display object keeps a plain GxEPD2_750c_Z08 copy
// of it, limit included.
struct PatientPanel : GxEPD2_750c_Z08 {
    PatientPanel(int16_t cs, int16_t dc, int16_t rst, int16_t busy) : GxEPD2_750c_Z08(cs, dc, rst, busy) {
        _busy_timeout = DISPLAY_BUSY_TIMEOUT_MS * 1000UL;
    }
};

EpdDisplay display(PatientPanel(DISPLAY_CS, DISPLAY_DC, DISPLAY_RST, DISPLAY_BUSY));

ViewRouter router;
HomeView homeView;
WeatherView weatherView;
TimeView timeView;
NewsView newsView;

// State tracking
// When the view on screen was last refreshed, and how long to wait before the
// next automatic refresh. Each view sets its own interval; after a failed
// fetch the wait is shortened so the retry comes sooner.
unsigned long lastUpdate = 0;
unsigned long nextUpdateDelay = 0;
const unsigned long RETRY_INTERVAL_MS = 5UL * 60UL * 1000UL;
// During quiet hours the refresh timer is put off in steps no longer than
// this, so the end of quiet hours is found from a fresh look at the clock.
const unsigned long QUIET_RECHECK_MS = 30UL * 60UL * 1000UL;
// When the screen was last drawn.
unsigned long lastRender = 0;
volatile bool manualRefreshRequested = false;
volatile bool newsButtonPressed = false;
volatile unsigned long lastButtonPress = 0;
volatile unsigned long lastButton2Press = 0;

// Button interrupt handler with debouncing (cycles views)
void IRAM_ATTR buttonISR() {
    unsigned long now = millis();
    // Debounce: ignore button presses within 500ms of last press
    if (now - lastButtonPress > 500) {
        manualRefreshRequested = true;
        lastButtonPress = now;
    }
}

// Button 2 interrupt handler (jump to news view)
void IRAM_ATTR button2ISR() {
    unsigned long now = millis();
    // Debounce: ignore button presses within 500ms of last press
    if (now - lastButton2Press > 500) {
        newsButtonPressed = true;
        lastButton2Press = now;
    }
}

void cycleToNextView() {
    Serial.println("=== Cycling to next view ===");
    router.nextView();
    View* currentView = router.getCurrentView();
    if (currentView) {
        Serial.print("Switched to view: ");
        Serial.println(currentView->getName());
    }
}

void drawCurrentView() {
    View* currentView = router.getCurrentView();
    if (currentView == nullptr) return;
    currentView->render(display);
    lastRender = millis();
}

// Milliseconds until quiet hours end, or 0 if it is not a quiet hour. Also 0
// while the clock is unknown (before the first successful fetch), so that the
// device keeps trying to get its first data.
unsigned long quietHoursRemainingMs() {
    time_t now = Clock::now(millis());
    if (now == 0) return 0;

    struct tm local;
    if (localtime_r(&now, &local) == nullptr) return 0;
    return RefreshPolicy::msUntilQuietEnds(local.tm_hour, local.tm_min, local.tm_sec,
                                           QUIET_HOURS_START, QUIET_HOURS_END);
}

// The notice for a view whose data is out of date ("No update since 3:32
// PM"), or an empty string if its data is current.
String staleNoticeFor(View* view, unsigned long nowMs) {
    if (!view->isStale(nowMs)) return String();

    time_t lastGood = view->lastGoodFetchTime();
    time_t now = Clock::now(nowMs);
    struct tm lastGoodLocal, nowLocal;
    if (lastGood == 0 || now == 0 || localtime_r(&lastGood, &lastGoodLocal) == nullptr ||
        localtime_r(&now, &nowLocal) == nullptr) {
        return String("No recent update");
    }

    char notice[40];
    RefreshPolicy::formatStaleNotice(lastGoodLocal, nowLocal, notice, sizeof(notice));
    return String(notice);
}

// Fetches fresh data for the current view and draws it if there is anything
// new to show.
//
// automatic is true when the refresh timer fired and false for a button
// press. A button press always redraws, because the view changed. An
// automatic refresh leaves the screen alone when the fetch failed (the next
// attempt is then scheduled sooner) or brought nothing new, and redraws when
// the content changed or the out-of-date notice appeared or cleared.
void updateAndRender(bool automatic = false) {
    View* currentView = router.getCurrentView();
    if (currentView == nullptr) return;

    Serial.print("Updating view: ");
    Serial.println(currentView->getName());

    currentView->update();  // Fetch fresh data
    bool ok = currentView->lastUpdateSucceeded();

    unsigned long now = millis();
    currentView->recordUpdate(now, Clock::now(now));
    bool noticeChanged = currentView->setStaleNotice(staleNoticeFor(currentView, now));

    if (RefreshPolicy::shouldRedraw(automatic, ok, noticeChanged, currentView->contentChanged(), now - lastRender)) {
        drawCurrentView();
    } else if (ok) {
        Serial.println("Nothing new to show. Screen left as it is.");
    }

    unsigned long interval = currentView->refreshIntervalMs();
    nextUpdateDelay = (ok || interval < RETRY_INTERVAL_MS) ? interval : RETRY_INTERVAL_MS;
    lastUpdate = millis();

    if (ok) {
        Serial.print("View updated. Next refresh in ");
    } else {
        Serial.print("Fetch failed. Retrying in ");
    }
    Serial.print(nextUpdateDelay / 60000UL);
    Serial.println(" minutes");
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n\n=== ESP32 E-Paper Test (Waveshare Driver Board) ===");

    // Timestamps from the API are UTC; this sets the rule for showing them
    // as local time, including daylight saving.
    LocalTime::begin();

    // Configure power pin if needed
    if (DISPLAY_PWR >= 0) {
        pinMode(DISPLAY_PWR, OUTPUT);
        digitalWrite(DISPLAY_PWR, HIGH);
        Serial.println("Power pin enabled");
        delay(100);
    }

    Serial.print("Pin config - CS: ");
    Serial.print(DISPLAY_CS);
    Serial.print(", DC: ");
    Serial.print(DISPLAY_DC);
    Serial.print(", RST: ");
    Serial.print(DISPLAY_RST);
    Serial.print(", BUSY: ");
    Serial.println(DISPLAY_BUSY);

    // Initialize HSPI for Waveshare ESP32 Driver Board
    Serial.println("Initializing HSPI...");
    hspi.begin(HSPI_SCLK, HSPI_MISO, HSPI_MOSI, DISPLAY_CS);

    // Configure SPI settings for the display
    display.epd2.selectSPI(hspi, SPISettings(4000000, MSBFIRST, SPI_MODE0));
    Serial.println("HSPI configured");

    Serial.println("Initializing display...");
    display.init(115200, true, 2, false);
    Serial.println("Display initialized");

#ifdef PANEL_CALIBRATION
    // The calibration build stops here and draws test charts on command.
    PanelCalibration::run(display);
#endif

    Serial.print("Display width: ");
    Serial.println(display.width());
    Serial.print("Display height: ");
    Serial.println(display.height());

    // Register views
    Serial.println("Registering views...");
    router.registerView(&homeView);
    router.registerView(&weatherView);
    router.registerView(&newsView);
    router.registerView(&timeView);

    // Setup LED
    Serial.println("Setting up LED...");
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);  // LED off initially

    // Setup button 1 (cycle views)
    Serial.println("Setting up button 1 interrupt...");
    pinMode(BUTTON_PIN, INPUT_PULLUP);

    // Check initial button state
    delay(100);
    int initialState = digitalRead(BUTTON_PIN);
    Serial.print("Button 1 pin initial state: ");
    Serial.print(initialState);
    Serial.println(initialState == HIGH ? " (HIGH - not pressed)" : " (LOW - PRESSED!)");

    // Only attach interrupt if pin is actually HIGH (not pressed)
    if (initialState == HIGH) {
        attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), buttonISR, FALLING);
        Serial.println("Button 1 interrupt enabled");
    } else {
        Serial.println("WARNING: Button 1 pin is LOW - check wiring or release button!");
    }

    // Setup button 2 (news view)
    Serial.println("Setting up button 2 interrupt...");
    pinMode(BUTTON2_PIN, INPUT_PULLUP);

    delay(100);
    int initialState2 = digitalRead(BUTTON2_PIN);
    Serial.print("Button 2 pin initial state: ");
    Serial.print(initialState2);
    Serial.println(initialState2 == HIGH ? " (HIGH - not pressed)" : " (LOW - PRESSED!)");

    if (initialState2 == HIGH) {
        attachInterrupt(digitalPinToInterrupt(BUTTON2_PIN), button2ISR, FALLING);
        Serial.println("Button 2 interrupt enabled");
    } else {
        Serial.println("WARNING: Button 2 pin is LOW - check wiring or release button!");
    }

    // Set initial view to weather (will fetch data on first render)
    Serial.println("\\n--- Setting Initial View ---");
    router.setCurrentView("home");

    // Initial render
    Serial.println("\\n--- Initial Render ---");
    Serial.println("Performing initial render...");
    updateAndRender();

    Serial.println("\\n=== Setup complete! ===");
    Serial.println("Display is showing home view.");
    Serial.println("Button 1 (GPIO 32): Cycle between views");
    Serial.println("Button 2 (GPIO 33): Jump to news view");
}

void loop() {
    // Check for manual refresh request (button 1 press - cycle views)
    if (manualRefreshRequested) {
        // Double-check button is actually pressed (not noise)
        delay(50); // Brief delay for debounce
        if (digitalRead(BUTTON_PIN) == LOW) {
            manualRefreshRequested = false;

            // Blink LED to confirm button press
            digitalWrite(LED_PIN, HIGH);
            Serial.println("=== BUTTON 1 PRESSED! Cycling to next view ===");

            cycleToNextView();
            updateAndRender();

            digitalWrite(LED_PIN, LOW);
            Serial.println("View switch complete. Press button again to cycle views.");
        } else {
            // False trigger (noise), ignore it
            manualRefreshRequested = false;
            Serial.println("False button 1 trigger detected (noise) - ignoring");
        }
    }

    // Check for news button press (button 2 - jump to news view)
    if (newsButtonPressed) {
        delay(50); // Brief delay for debounce
        if (digitalRead(BUTTON2_PIN) == LOW) {
            newsButtonPressed = false;

            digitalWrite(LED_PIN, HIGH);
            Serial.println("=== BUTTON 2 PRESSED! Switching to news view ===");

            router.setCurrentView("news");
            updateAndRender();

            digitalWrite(LED_PIN, LOW);
            Serial.println("Now showing news view.");
        } else {
            newsButtonPressed = false;
            Serial.println("False button 2 trigger detected (noise) - ignoring");
        }
    }

    // Automatic refresh. Unsigned subtraction keeps this correct when
    // millis() wraps around after about 49 days.
    if (millis() - lastUpdate >= nextUpdateDelay) {
        unsigned long quietMs = quietHoursRemainingMs();
        if (quietMs > 0) {
            // Quiet hours: leave the screen alone and look again later.
            nextUpdateDelay = quietMs < QUIET_RECHECK_MS ? quietMs : QUIET_RECHECK_MS;
            lastUpdate = millis();
            Serial.print("Quiet hours. Next look in ");
            Serial.print(nextUpdateDelay / 60000UL);
            Serial.println(" minutes");
        } else {
            Serial.println("=== Automatic refresh ===");
            digitalWrite(LED_PIN, HIGH);
            updateAndRender(true);
            digitalWrite(LED_PIN, LOW);
        }
    }

    // Check if current view is news and needs auto-cycling
    View* currentView = router.getCurrentView();
    if (currentView != nullptr && strcmp(currentView->getName(), "news") == 0) {
        // Cast to NewsView to access checkAutoCycle method
        NewsView* nView = static_cast<NewsView*>(currentView);
        // No page turns during quiet hours: each one is a full refresh.
        if (quietHoursRemainingMs() == 0 && nView->checkAutoCycle()) {
            Serial.println("Auto-cycling to next news page...");
            drawCurrentView();
        }
    }

    // Small delay to prevent tight loop
    delay(100);
}
