# Phase 2: WiFi & AWS Integration - COMPLETE

## Overview
Successfully integrated WiFi and AWS API connectivity into the ESP32 e-ink dashboard while maintaining all Phase 1 functionality (display and button).

## Challenge: RAM Limitations
The standard ESP32 has only 320KB of RAM. Initial implementation failed with a 19KB RAM overflow because:
- Full-height display buffer: 96KB (800×480 pixels, 3-color)
- WiFi stack: ~40KB
- Application code + overhead: ~20KB
- **Total**: ~156KB, but linker reported overflow

## Solution: Reduced Display Buffer
Changed the GxEPD2 template parameter from `HEIGHT` to `HEIGHT/4`:

```cpp
// Before: Full buffer (96KB)
GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT> display(...);

// After: Paged buffer (24KB)
GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4> display(...);
```

This reduces the framebuffer from 480 pixels to 120 pixels (HEIGHT/4), saving 72KB of RAM.

## Results
- **RAM Usage**: 21.8% (71,580 / 327,680 bytes)
- **Free RAM**: ~256KB available
- **Flash Usage**: 29.4% (926,013 / 3,145,728 bytes)
- **Build Status**: SUCCESS ✅

## Files Modified
1. **src/main.cpp**:
   - Changed display template to `HEIGHT / 4`
   - Added WiFi includes (always enabled)
   - Removed conditional compilation

2. **src/views/View.h**:
   - Updated base class template parameter
   - Updated helper function signature

3. **src/views/HelloView.h**:
   - Updated render() method signature

4. **platformio.ini**:
   - Merged WiFi and non-WiFi environments
   - Single `esp32dev` environment with WiFi support

## New Features
- ✅ WiFi connectivity with automatic retry
- ✅ Fetches device configuration from AWS API Gateway
- ✅ Falls back to defaults if WiFi/API unavailable
- ✅ Disconnects WiFi after config fetch to save power
- ✅ All Phase 1 features maintained (display, button)

## Components Created
1. **WiFiManager** (src/network/WiFiManager.h):
   - Manages WiFi connections
   - Connection retry logic (20 attempts)
   - Reports signal strength and IP address

2. **APIClient** (src/network/APIClient.h):
   - Fetches configuration from AWS
   - Parses JSON using ArduinoJson v7
   - Updates Config object with remote settings

## Configuration
Device settings can now be controlled via AWS API:
- Current view to display
- Update interval (auto-refresh timing)
- Location (latitude, longitude, city, timezone)
- Preferences (temperature unit, 24-hour time, icons)

## How It Works
1. ESP32 boots and initializes display
2. Connects to WiFi (credentials in src/config/secrets.h)
3. Fetches configuration from AWS API
4. Disconnects WiFi to save power
5. Renders the configured view
6. Operates normally with button and auto-refresh

## Next Steps: Phase 3
With WiFi working and RAM constraints solved, we can now implement:
- Weather API integration (Open-Meteo)
- Calendar view with Google Calendar
- Additional data dashboards
- More complex views with graphics

## Technical Notes
- GxEPD2 paged mode automatically handles the smaller buffer
- The display renders in 4 passes instead of 1 (HEIGHT/4)
- Visual output is identical to full-buffer mode
- No performance impact on e-ink refresh (slow by nature)
- Could reduce to HEIGHT/8 if more RAM needed in future
