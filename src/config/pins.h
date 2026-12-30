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

// Button inputs, left to right along the top of the case as seen from the
// front. Each button connects its pin to ground. What each one does is set
// in the BUTTONS list in main.cpp.
//
// 32, 33 and 4 are pins that can also wake the ESP32 from deep sleep, which
// battery power will need. 16 cannot.
#define BUTTON_1_PIN  32
#define BUTTON_2_PIN  33
#define BUTTON_3_PIN  4
#define BUTTON_4_PIN  16

// Optional: Status LED
#define LED_PIN       2

#endif
