// ESP32 E-Ink Dashboard - Main Application
// Supports two build modes: with/without WiFi

#include <Arduino.h>
#include <SPI.h>
#include <GxEPD2_3C.h>
#include "views/ViewRouter.h"
#include "views/HelloView.h"
#include "views/WeatherView.h"
#include "views/TimeView.h"
#include "views/NewsView.h"
#include "config/Config.h"
#include "config/pins.h"
#include "util/LocalTime.h"

// WiFi support - always enabled
#include "network/WiFiManager.h"
#include "network/APIClient.h"
#include "config/secrets.h"

// HSPI for Waveshare ESP32 Driver Board
SPIClass hspi(HSPI);

// Global objects - 7.5" 3-color display (800x480, Red/Black/White)
// Using GxEPD2_750c_Z08 for GDEW075Z08 (800x480, Red/Black/White)
// Using smaller page buffer (HEIGHT/4) to save RAM for WiFi - reduces from 96KB to 24KB
GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4> display(
    GxEPD2_750c_Z08(DISPLAY_CS, DISPLAY_DC, DISPLAY_RST, DISPLAY_BUSY)
);

ViewRouter router;
HelloView helloView;
WeatherView weatherView;
TimeView timeView;
NewsView newsView;
Config config;

// WiFi and API objects will be created only when needed (saves RAM)

// State tracking
// When the view on screen was last refreshed, and how long to wait before the
// next automatic refresh. Each view sets its own interval; after a failed
// fetch the wait is shortened so the retry comes sooner.
unsigned long lastUpdate = 0;
unsigned long nextUpdateDelay = 0;
const unsigned long RETRY_INTERVAL_MS = 5UL * 60UL * 1000UL;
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

void showBootScreen() {
    Serial.println("Boot screen: Setting full window...");
    display.setFullWindow();
    Serial.println("Boot screen: Starting first page...");
    display.firstPage();
    Serial.println("Boot screen: Rendering...");
    do {
        display.fillScreen(GxEPD_WHITE);
        display.setTextColor(GxEPD_BLACK);
        display.setTextSize(2);
        display.setCursor(10, 100);
        display.println("ESP32 Dashboard");
        display.println("Initializing...");
        Serial.println("Boot screen: Page rendered");
    } while (display.nextPage());
    Serial.println("Boot screen: Complete");
}

// Fetches fresh data for the current view and draws it.
//
// keepScreenOnFailure is for automatic refreshes: if the fetch fails, the
// screen is left as it is instead of being redrawn, and the next attempt is
// scheduled sooner. A button press always redraws, because the view changed.
void updateAndRender(bool keepScreenOnFailure = false) {
    View* currentView = router.getCurrentView();
    if (currentView == nullptr) return;

    Serial.print("Updating view: ");
    Serial.println(currentView->getName());

    currentView->update();  // Fetch fresh data
    bool ok = currentView->lastUpdateSucceeded();

    if (ok || !keepScreenOnFailure) {
        currentView->render(display);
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

    Serial.print("Display width: ");
    Serial.println(display.width());
    Serial.print("Display height: ");
    Serial.println(display.height());

    // Register views
    Serial.println("Registering views...");
    router.registerView(&weatherView);
    router.registerView(&timeView);
    router.registerView(&newsView);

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
    router.setCurrentView("weather");

    // Initial render
    Serial.println("\\n--- Initial Render ---");
    Serial.println("Performing initial render...");
    updateAndRender();

    Serial.println("\\n=== Setup complete! ===");
    Serial.println("Display is showing weather view.");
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
        Serial.println("=== Automatic refresh ===");
        digitalWrite(LED_PIN, HIGH);
        updateAndRender(true);
        digitalWrite(LED_PIN, LOW);
    }

    // Check if current view is news and needs auto-cycling
    View* currentView = router.getCurrentView();
    if (currentView != nullptr && strcmp(currentView->getName(), "news") == 0) {
        // Cast to NewsView to access checkAutoCycle method
        NewsView* nView = static_cast<NewsView*>(currentView);
        if (nView->checkAutoCycle()) {
            // Page changed, re-render
            Serial.println("Auto-cycling to next news page...");
            currentView->render(display);
        }
    }

    // Small delay to prevent tight loop
    delay(100);
}
