// Pin definitions for ESP32 E-Ink Dashboard
#ifndef PINS_H
#define PINS_H

// Display SPI pins - Waveshare ESP32 Driver Board
// The Waveshare ESP32 board uses HSPI with specific pin mapping
#define DISPLAY_CS    15
#define DISPLAY_DC    27
#define DISPLAY_RST   26
#define DISPLAY_BUSY  25

// HSPI pins for Waveshare ESP32 Driver Board
#define HSPI_MISO     12  // Not used for display, but needed for SPI init
#define HSPI_MOSI     14
#define HSPI_SCLK     13

// Power control pin (may be needed for some boards)
#define DISPLAY_PWR   -1  // Set to GPIO pin if your board needs explicit power control

// Button inputs
#define BUTTON_PIN    32  // Cycles through views
#define BUTTON2_PIN   33  // Jump to news view

// Optional: Status LED
#define LED_PIN       2

#endif
