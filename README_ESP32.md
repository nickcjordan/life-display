# ESP32 E-Ink Dashboard

A personal e-ink display dashboard powered by ESP32 that shows useful life information with selectable views.

## Project Status

**Current Phase:** Phase 2 - WiFi & API Integration

**Completed:**
- ✅ Phase 1: Basic Display & Button Functionality
- ✅ Phase 2 ESP32 Code: WiFi Manager, API Client

## Hardware Requirements

- 7.5" E-Paper Display with ESP32 Driver Board (800x480 pixels)
- USB-C cable for programming
- Push button (momentary, normally open)
- 10kΩ pull-up resistor (or use internal pull-up)
- Breadboard and jumper wires

## Pin Configuration

**Display (HSPI) - Waveshare ESP32 Driver Board:**
```
CS:    GPIO 15
DC:    GPIO 27
RST:   GPIO 26
BUSY:  GPIO 25
MOSI:  GPIO 14
SCLK:  GPIO 13
MISO:  GPIO 12
```

**Button:**
```
GPIO 32 (with internal pull-up, active LOW)
```

**Status LED:**
```
GPIO 2 (onboard LED)
```

## Getting Started

### 1. Install PlatformIO

Install [PlatformIO](https://platformio.org/) or use the PlatformIO IDE extension for VS Code.

### 2. Navigate to Project

```bash
cd life-display
```

### 3. Configure Secrets

For Phase 2 WiFi connectivity, copy the secrets template and fill in your WiFi credentials:

**Windows (PowerShell):**
```powershell
copy src\config\secrets.h.template src\config\secrets.h
# Then edit src\config\secrets.h with your WiFi credentials
```

**Linux/Mac:**
```bash
cp src/config/secrets.h.template src/config/secrets.h
# Then edit src/config/secrets.h with your WiFi credentials
```

**Edit src/config/secrets.h:**
```cpp
#define WIFI_SSID "YourWiFiNetwork"
#define WIFI_PASSWORD "YourWiFiPassword"
#define API_BASE_URL ""  // Leave empty for now (Phase 2 AWS deployment coming soon)
#define DEVICE_ID "esp32-001"
```

**Note:** `secrets.h` is git-ignored and will not be committed. If you skip this step, the device will work in offline mode with default configuration.

### 4. Build and Upload

```bash
# Build the project
pio run

# Upload to ESP32
pio run --target upload

# Monitor serial output
pio device monitor
```

### 5. Wire the Hardware

1. Connect the display to the ESP32 (usually pre-wired via FFC cable)
2. Connect the button:
   - One side to GPIO 34
   - Other side to GND
   - Add 10kΩ pull-up resistor between GPIO 34 and 3.3V (or use internal pull-up)

### 6. Test

1. Power on the ESP32
2. You should see "Hello, World!" on the display
3. Press the button to trigger a manual refresh
4. Check the serial monitor for debug output

## Phase 1 Features

- ✅ Display initialization and rendering
- ✅ Button interrupt handling for manual refresh
- ✅ View system architecture (abstract base class)
- ✅ HelloView implementation
- ✅ ViewRouter for managing multiple views
- ✅ Serial debug output

## Next Phases

- **Phase 2:** AWS Backend & Configuration (WiFi, API client, web UI)
- **Phase 3:** Weather View (Open-Meteo API integration)
- **Phase 4:** Polish & Power Optimization (error handling, deep sleep)

## Troubleshooting

### Display doesn't update
- Check SPI connections
- Verify pin definitions in `src/config/pins.h` match your board
- Ensure BUSY pin is properly connected
- Check serial monitor for error messages

### Button doesn't trigger
- Verify GPIO pin is correct
- Check pull-up resistor (or use INPUT_PULLUP)
- Test button continuity with multimeter
- Check serial monitor for interrupt messages

### Compilation errors
- Ensure all libraries are installed
- Check PlatformIO environment configuration
- Verify ArduinoJson version is 7.x

## Serial Monitor

Expected output on boot:
```
=== ESP32 Dashboard Starting ===
Initializing display...
Showing boot screen...
Registering views...
Setting up button interrupt...
Performing initial render...
HelloView activated
Updating view: hello
View updated successfully
=== Setup complete! ===
Press the button to refresh the display.
```

## Project Structure

```
life-display/
├── platformio.ini          # PlatformIO configuration
├── README_ESP32.md        # This file
├── PROJECT_SPEC.md        # Complete project specification
├── PHASE1_COMPLETE.md     # Phase 1 completion guide
├── .gitignore
└── src/
    ├── main.cpp           # Main application
    ├── config/
    │   ├── pins.h        # Pin definitions
    │   ├── Config.h      # Configuration class
    │   └── secrets.h.template
    └── views/
        ├── View.h        # Abstract base class
        ├── ViewRouter.h  # View management
        └── HelloView.h   # Simple test view
```

## Reference Documentation

See [PROJECT_SPEC.md](PROJECT_SPEC.md) for complete project specification and architecture details.

## License

Personal project - not for commercial use.
