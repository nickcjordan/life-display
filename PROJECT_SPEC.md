# ESP32 E-Ink Weather Dashboard - Project Specification

**Version:** 1.0  
**Last Updated:** December 30, 2024  
**Author:** Software Engineer (experienced with hardware)

---

## Table of Contents

1. [Project Overview](#project-overview)
2. [Hardware Specifications](#hardware-specifications)
3. [Architecture Decisions](#architecture-decisions)
4. [Software Architecture](#software-architecture)
5. [AWS Backend Infrastructure](#aws-backend-infrastructure)
6. [Development Phases](#development-phases)
7. [API Specifications](#api-specifications)
8. [Code Patterns & Examples](#code-patterns--examples)
9. [Configuration & Setup](#configuration--setup)
10. [Testing & Debugging](#testing--debugging)

---

## Project Overview

### Goal
Build a personal e-ink display dashboard powered by ESP32 that shows useful life information with selectable views. Initial focus: weather view with multi-day forecast.

### Core Requirements
- Display weather data from free API (no paid services)
- Extensible view system for future additions (calendar, news, etc.)
- Web-based configuration (AWS-hosted)
- Manual refresh via physical button
- Hourly automatic updates
- All AWS infrastructure managed via Terraform
- Stay within AWS free tier

### Inspiration Projects
- **TRMNL** (usetrmnl.com) - Commercial e-ink dashboard with plugin system
- **InkyPi** - Raspberry Pi e-ink display with web interface and plugins
- **Solar E-Ink Weather Station** - Low-power ESP32 weather display

---

## Hardware Specifications

### Purchased Components

**Display Module:**
- 7.5" E-Paper Display with ESP-32 Driver Board
- Resolution: 800x480 pixels
- Interface: SPI
- Manufacturer: Likely Waveshare-based (similar to GDEW075T7)
- Features: Bluetooth/HTML refresh, ultra-low power
- Includes: Display, ESP32 board, adapter board, 24-pin FFC cable

**Display Characteristics:**
- Black and white (not tri-color)
- Full refresh: ~15 seconds
- Partial refresh: ~2 seconds (may have ghosting)
- No backlight (paper-like appearance)
- Retains image without power

### ESP32 Board Specifications
- Microcontroller: ESP32 (WiFi + Bluetooth)
- Operating Voltage: 3.3V
- Programming: USB-C
- Flash Memory: ~4MB (typical)
- RAM: ~520KB
- SPI pins for display already connected via FFC

### Additional Hardware Needed

**For Basic Development:**
- USB-C cable for programming
- Breadboard (for button prototyping)
- Push button (momentary, normally open)
- 10kΩ pull-up resistor (for button)
- Jumper wires

**For Final Assembly:**
- Push button (panel mount if desired)
- Wire for button connection
- Housing (3D printed - user will design)

**Optional (Future Phases):**
- 3.7V LiPo battery (500-2000mAh)
- TP4056 charging module
- Solar panel (for off-grid operation)
- TPL5110 power timer (for ultra-low power)

### Pin Configuration

**Display Connections (SPI):**
```
ESP32 Pin      →  E-Paper Display Function
GPIO 23 (MOSI) →  DIN (Data In)
GPIO 18 (SCK)  →  CLK (Clock)
GPIO 5  (CS)   →  CS (Chip Select)
GPIO 17 (DC)   →  DC (Data/Command)
GPIO 16 (RST)  →  RST (Reset)
GPIO 4  (BUSY) →  BUSY (Busy signal)
3.3V           →  VCC
GND            →  GND
```

**Button Connection:**
```
GPIO 34        →  Button (with pull-up resistor)
GND            →  Button other side
```

**Notes:**
- GPIO 34 is input-only, ideal for button
- Internal pull-up may be sufficient (test without external resistor first)
- Button connected to ground (active LOW)

### Wiring Diagram Notes

The display likely comes pre-wired via the FFC cable to the ESP32 board. Verify the actual pin mappings match the above or adjust in code accordingly. Check your specific board documentation.

---

## Architecture Decisions

### Configuration: AWS Backend (Not Local Web Server)

**Decision:** Use AWS-hosted backend for configuration instead of local web server on ESP32.

**Rationale:**

**Performance Benefits:**
- ESP32 dedicated to display rendering (no web server overhead)
- E-ink displays are slow (2-15 seconds refresh)
- Web server would consume ~50KB RAM and create contention
- Button interrupts and display updates need priority

**Scalability:**
- One backend can manage multiple devices (future-proof)
- Easy to add view scheduling, analytics, etc.
- Remote configuration from anywhere

**Development Workflow:**
- Easier to test/debug with separate web UI
- No need to connect to ESP32's WiFi network
- Can update config without touching device

**Cost:**
- Essentially free (within AWS free tier for single device)
- ~720 API calls/month = $0.00
- Minimal DynamoDB storage = $0.00

**Complexity Trade-off:**
- More initial setup, but user is comfortable with Terraform
- Better separation of concerns
- Cleaner codebase

---

## Software Architecture

### High-Level Architecture

```
┌─────────────────────────────────────────────────────────────┐
│  AWS (Terraform-managed)                                    │
│                                                              │
│  ┌──────────────┐     ┌──────────────┐     ┌─────────────┐ │
│  │  S3 Bucket   │────▶│ CloudFront   │     │  DynamoDB   │ │
│  │  (Web UI)    │     │  (Optional)  │     │  (Config)   │ │
│  └──────────────┘     └──────────────┘     └──────┬──────┘ │
│                                                     │        │
│  ┌──────────────┐     ┌──────────────┐            │        │
│  │  API Gateway │────▶│   Lambda     │────────────┘        │
│  │  (REST API)  │     │  (Python)    │                     │
│  └──────┬───────┘     └──────────────┘                     │
└─────────┼──────────────────────────────────────────────────┘
          │
          │ HTTPS (GET /config)
          ▼
┌─────────────────────────────────────────────────────────────┐
│  ESP32 Device                                               │
│                                                              │
│  ┌──────────────┐     ┌──────────────┐     ┌─────────────┐ │
│  │   Button     │────▶│     Main     │◀────│ Display Mgr │ │
│  │  (GPIO 34)   │     │   Controller │     │  (GxEPD2)   │ │
│  └──────────────┘     └──────┬───────┘     └─────────────┘ │
│                              │                              │
│                              ▼                              │
│                       ┌──────────────┐                      │
│                       │  View Router │                      │
│                       └──────┬───────┘                      │
│                              │                              │
│              ┌───────────────┼───────────────┐             │
│              ▼               ▼               ▼             │
│      ┌──────────────┐ ┌──────────────┐ ┌──────────────┐   │
│      │ Weather View │ │  Hello View  │ │ Future Views │   │
│      └──────────────┘ └──────────────┘ └──────────────┘   │
└─────────────────────────────────────────────────────────────┘
```

### ESP32 Project Structure

```
/esp32-dashboard/
├── platformio.ini              # PlatformIO config (or use Arduino IDE structure)
├── README.md
├── .gitignore
└── src/
    ├── main.cpp                # Entry point, setup(), loop()
    │
    ├── config/
    │   ├── Config.h            # Configuration class
    │   ├── Config.cpp
    │   ├── pins.h              # Pin definitions
    │   └── secrets.h           # WiFi credentials (git-ignored)
    │
    ├── display/
    │   ├── DisplayManager.h    # Display abstraction
    │   └── DisplayManager.cpp
    │
    ├── network/
    │   ├── WiFiManager.h       # WiFi connection management
    │   ├── WiFiManager.cpp
    │   ├── APIClient.h         # AWS API client
    │   └── APIClient.cpp
    │
    ├── views/
    │   ├── View.h              # Abstract base class for all views
    │   ├── ViewRouter.h        # View management and routing
    │   ├── ViewRouter.cpp
    │   ├── WeatherView.h       # Weather display view
    │   ├── WeatherView.cpp
    │   ├── HelloView.h         # Simple "Hello World" view
    │   └── HelloView.cpp
    │
    ├── weather/
    │   ├── WeatherData.h       # Weather data structures
    │   ├── WeatherService.h    # Open-Meteo API client
    │   └── WeatherService.cpp
    │
    └── assets/
        ├── fonts.h             # Font definitions
        └── icons.h             # Weather icons as byte arrays
```

### View System Design Pattern

**Core Concept:** Abstract base class with polymorphic views that can be easily swapped.

**Benefits:**
- Easy to add new views (calendar, news, etc.)
- Clean separation of concerns
- View lifecycle management (activate/deactivate hooks)
- Testable in isolation

**View Interface:**
```cpp
class View {
public:
    virtual ~View() {}
    
    // Required implementations
    virtual void render(GxEPD2_BW& display) = 0;  // Draw to display
    virtual void update() = 0;                     // Fetch fresh data
    virtual const char* getName() = 0;             // Unique identifier
    
    // Optional lifecycle hooks
    virtual void onActivate() {}    // Called when view becomes active
    virtual void onDeactivate() {}  // Called when switching away
};
```

---

## AWS Backend Infrastructure

### Technology Stack
- **IaC:** Terraform (user preference)
- **Compute:** AWS Lambda (Python 3.12)
- **API:** API Gateway (REST)
- **Database:** DynamoDB
- **Hosting:** S3 + CloudFront (optional)
- **Region:** us-east-1 (or user's preferred region)

### AWS Project Structure

```
/aws-infrastructure/
├── terraform/
│   ├── main.tf                 # Provider, backend config
│   ├── variables.tf            # Input variables
│   ├── outputs.tf              # Output values (API URL, etc.)
│   ├── api_gateway.tf          # API Gateway resources
│   ├── lambda.tf               # Lambda functions
│   ├── dynamodb.tf             # DynamoDB table
│   ├── iam.tf                  # IAM roles and policies
│   ├── s3.tf                   # S3 bucket for web UI
│   └── cloudfront.tf           # (Optional) CDN
│
├── lambda/
│   ├── get_config/
│   │   ├── lambda_function.py
│   │   └── requirements.txt
│   ├── update_config/
│   │   ├── lambda_function.py
│   │   └── requirements.txt
│   └── common/
│       └── response_helper.py  # Shared utilities
│
└── web/
    ├── index.html              # Configuration UI
    ├── style.css               # Styling
    └── app.js                  # Frontend logic
```

### DynamoDB Schema

**Table Name:** `esp32-device-configs`

**Primary Key:** `deviceId` (String)

**Item Structure:**
```json
{
  "deviceId": "esp32-001",
  "currentView": "weather",
  "updateInterval": 3600,
  "location": {
    "latitude": 33.02,
    "longitude": -96.74,
    "city": "Plano, TX",
    "timezone": "America/Chicago"
  },
  "preferences": {
    "temperatureUnit": "fahrenheit",
    "displayIcons": true,
    "use24HourTime": false
  },
  "lastUpdated": "2024-12-30T10:30:00Z",
  "version": 1
}
```

### API Endpoints

**Base URL:** `https://{api-id}.execute-api.{region}.amazonaws.com/prod`

**Endpoints:**

1. **GET /config/{deviceId}**
   - Returns device configuration
   - No authentication (for now - can add API key later)
   - Response: JSON config object

2. **POST /config/{deviceId}**
   - Updates device configuration
   - Request body: JSON with fields to update
   - Response: Updated config object

3. **GET /config/{deviceId}/views** (Future)
   - Lists available views for device
   - Response: Array of view definitions

**Example Request/Response:**

```bash
# GET config
curl https://abc123.execute-api.us-east-1.amazonaws.com/prod/config/esp32-001

# Response
{
  "deviceId": "esp32-001",
  "currentView": "weather",
  "updateInterval": 3600,
  "location": {
    "latitude": 33.02,
    "longitude": -96.74,
    "city": "Plano, TX",
    "timezone": "America/Chicago"
  },
  "preferences": {
    "temperatureUnit": "fahrenheit",
    "displayIcons": true,
    "use24HourTime": false
  }
}
```

### Lambda Function Specifications

**get_config Lambda:**
- Runtime: Python 3.12
- Memory: 128 MB (minimal)
- Timeout: 10 seconds
- Environment variables: `TABLE_NAME`
- Permissions: `dynamodb:GetItem`

**update_config Lambda:**
- Runtime: Python 3.12
- Memory: 128 MB
- Timeout: 10 seconds
- Environment variables: `TABLE_NAME`
- Permissions: `dynamodb:PutItem`, `dynamodb:UpdateItem`

### Cost Estimates

**Monthly (1 device, hourly updates):**
- API Gateway: 720 requests = **$0.00** (1M free tier)
- Lambda: 720 invocations, 128MB, <1s = **$0.00** (1M free, 400K GB-seconds free)
- DynamoDB: <1KB storage, 720 reads/writes = **$0.00** (25GB free, 25 RCU/WCU free)
- S3: ~1MB static site = **~$0.02/month**
- **Total: ~$0.02/month** (essentially free)

---

## Development Phases

### Phase 1: Hello World + Button (Week 1)

**Goals:**
- Get display showing content
- Wire up button for manual refresh
- Establish View system pattern

**Tasks:**
1. Set up development environment (Arduino IDE or PlatformIO)
2. Install required libraries
3. Create basic project structure
4. Implement DisplayManager class
5. Create View base class and HelloView
6. Wire button and implement interrupt handler
7. Test display refresh on button press

**Deliverables:**
- Display shows "Hello, World!"
- Button triggers display refresh
- Serial debug output working
- View system architecture in place

**Testing:**
- Serial monitor shows button presses
- Display updates on button press
- No crashes or hangs

---

### Phase 2: AWS Backend + Configuration (Week 2)

**Goals:**
- Deploy AWS infrastructure
- ESP32 fetches config from cloud
- Web UI for configuration

**Tasks:**
1. Write Terraform configuration
2. Deploy DynamoDB table
3. Create Lambda functions (get_config)
4. Set up API Gateway
5. Create simple web UI (hosted on S3)
6. Implement WiFiManager on ESP32
7. Implement APIClient on ESP32
8. Fetch config on boot and apply settings

**Deliverables:**
- Working API endpoint
- Web UI accessible via browser
- ESP32 connects to WiFi
- ESP32 fetches and parses config
- Config stored in DynamoDB

**Testing:**
- Change config in web UI
- Restart ESP32
- Verify new config is applied

---

### Phase 3: Weather View (Week 3)

**Goals:**
- Integrate Open-Meteo API
- Display weather data with proper formatting
- Multi-day forecast

**Tasks:**
1. Sign up for Open-Meteo (no key required)
2. Create WeatherData structures
3. Implement WeatherService (API client)
4. Design weather display layout
5. Create/source weather icons
6. Implement WeatherView rendering
7. Add view switching capability
8. Implement automatic hourly updates

**Deliverables:**
- Weather data fetched from Open-Meteo
- Current conditions displayed
- 5-day forecast shown
- Weather icons rendered
- Can switch between HelloView and WeatherView

**Testing:**
- Weather data updates
- Display shows correct information
- Icons render properly
- View switching works

---

### Phase 4: Polish & Power Optimization (Week 4)

**Goals:**
- Error handling
- Deep sleep between updates
- Display optimizations

**Tasks:**
1. Add error handling (WiFi, API failures)
2. Implement retry logic
3. Add status indicators on display
4. Optimize display refresh (partial vs full)
5. Implement deep sleep between updates
6. Add OTA update capability (optional)
7. Finalize display layout

**Deliverables:**
- Robust error handling
- Power-efficient operation
- Professional-looking display
- System runs reliably unattended

---

### Future Phases (Not in Scope for Initial Build)

**Phase 5: Additional Views**
- Calendar view (Google Calendar integration)
- News feed view
- Custom message view

**Phase 6: Advanced Features**
- View scheduling (different views at different times)
- Battery operation with solar charging
- Multiple device support

---

## API Specifications

### Open-Meteo Weather API

**Website:** https://open-meteo.com/

**Key Features:**
- ✅ Completely free, no API key required
- ✅ No rate limits for fair use (<10,000 requests/day)
- ✅ Open-source
- ✅ High accuracy (national weather service data)
- ✅ Simple JSON API
- ✅ Current weather + forecasts

**Base URL:** `https://api.open-meteo.com/v1/forecast`

**Example Request:**
```
https://api.open-meteo.com/v1/forecast?
  latitude=33.02&
  longitude=-96.74&
  current=temperature_2m,relative_humidity_2m,weather_code&
  daily=temperature_2m_max,temperature_2m_min,weather_code&
  temperature_unit=fahrenheit&
  timezone=America/Chicago&
  forecast_days=5
```

**Response Structure:**
```json
{
  "latitude": 33.02,
  "longitude": -96.74,
  "timezone": "America/Chicago",
  "current": {
    "time": "2024-12-30T10:00",
    "temperature_2m": 72.5,
    "relative_humidity_2m": 65,
    "weather_code": 3
  },
  "daily": {
    "time": ["2024-12-30", "2024-12-31", "2025-01-01", "2025-01-02", "2025-01-03"],
    "temperature_2m_max": [75.2, 68.9, 71.3, 73.8, 70.1],
    "temperature_2m_min": [58.3, 54.7, 56.2, 59.8, 57.4],
    "weather_code": [3, 61, 2, 0, 1]
  }
}
```

**Weather Codes (WMO):**
- 0: Clear sky
- 1, 2, 3: Mainly clear, partly cloudy, overcast
- 45, 48: Fog
- 51, 53, 55: Drizzle
- 61, 63, 65: Rain
- 71, 73, 75: Snow
- 95: Thunderstorm

**Parameters We'll Use:**
- `latitude`, `longitude`: Location
- `current`: Current conditions
- `daily`: Daily forecast (max/min temps, weather code)
- `temperature_unit`: fahrenheit or celsius
- `timezone`: IANA timezone string
- `forecast_days`: Number of days (default 7, we'll use 5)

**Documentation:** https://open-meteo.com/en/docs

---

## Code Patterns & Examples

### Main Application Flow

```cpp
// main.cpp
#include <Arduino.h>
#include <GxEPD2_BW.h>
#include "views/ViewRouter.h"
#include "views/WeatherView.h"
#include "views/HelloView.h"
#include "network/WiFiManager.h"
#include "network/APIClient.h"
#include "config/Config.h"
#include "config/pins.h"

// Global objects
GxEPD2_BW<GxEPD2_750, GxEPD2_750::HEIGHT> display(
    GxEPD2_750(DISPLAY_CS, DISPLAY_DC, DISPLAY_RST, DISPLAY_BUSY)
);

ViewRouter router;
WeatherView weatherView;
HelloView helloView;
WiFiManager wifiManager;
APIClient apiClient;
Config config;

// State tracking
unsigned long lastUpdate = 0;
unsigned long updateInterval = 3600000; // 1 hour in milliseconds
volatile bool manualRefreshRequested = false;

// Button interrupt handler
void IRAM_ATTR buttonISR() {
    manualRefreshRequested = true;
}

void setup() {
    Serial.begin(115200);
    Serial.println("ESP32 Dashboard Starting...");
    
    // Initialize display
    display.init();
    display.setRotation(0);
    display.setTextColor(GxEPD_BLACK);
    
    // Show boot message
    showBootScreen();
    
    // Register views
    router.registerView(&weatherView);
    router.registerView(&helloView);
    
    // Setup button interrupt
    pinMode(BUTTON_PIN, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), buttonISR, FALLING);
    
    // Connect to WiFi
    if (!wifiManager.connect()) {
        Serial.println("WiFi connection failed!");
        showErrorScreen("WiFi Connection Failed");
        return;
    }
    
    // Fetch configuration from AWS
    if (apiClient.fetchConfig(config)) {
        Serial.println("Config loaded successfully");
        updateInterval = config.updateInterval * 1000; // Convert to ms
        router.setCurrentView(config.currentView.c_str());
    } else {
        Serial.println("Failed to fetch config, using defaults");
        router.setCurrentView("hello");
    }
    
    // Initial render
    updateAndRender();
    lastUpdate = millis();
}

void loop() {
    unsigned long now = millis();
    
    // Check for manual refresh request (button press)
    if (manualRefreshRequested) {
        manualRefreshRequested = false;
        Serial.println("Manual refresh triggered");
        updateAndRender();
        lastUpdate = now;
    }
    
    // Check for scheduled update
    if (now - lastUpdate >= updateInterval) {
        Serial.println("Scheduled refresh triggered");
        updateAndRender();
        lastUpdate = now;
    }
    
    // Small delay to prevent tight loop
    delay(100);
}

void updateAndRender() {
    View* currentView = router.getCurrentView();
    if (currentView) {
        Serial.print("Updating view: ");
        Serial.println(currentView->getName());
        
        currentView->update();  // Fetch fresh data
        currentView->render(display);  // Render to display
        
        Serial.println("View updated successfully");
    }
}

void showBootScreen() {
    display.setFullWindow();
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);
        display.setTextSize(2);
        display.setCursor(10, 100);
        display.println("ESP32 Dashboard");
        display.println("Initializing...");
    } while (display.nextPage());
}

void showErrorScreen(const char* message) {
    display.setFullWindow();
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);
        display.setTextSize(2);
        display.setCursor(10, 100);
        display.println("ERROR:");
        display.println(message);
    } while (display.nextPage());
}
```

### View Base Class

```cpp
// views/View.h
#ifndef VIEW_H
#define VIEW_H

#include <GxEPD2_BW.h>

class View {
public:
    virtual ~View() {}
    
    // Pure virtual functions - must be implemented by derived classes
    virtual void render(GxEPD2_BW& display) = 0;
    virtual void update() = 0;
    virtual const char* getName() = 0;
    
    // Optional lifecycle hooks
    virtual void onActivate() {
        // Called when view becomes active
    }
    
    virtual void onDeactivate() {
        // Called when switching away from this view
    }
    
protected:
    // Helper function available to all views
    void drawCentered(GxEPD2_BW& display, const char* text, int16_t y) {
        int16_t x1, y1;
        uint16_t w, h;
        display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
        int16_t x = (display.width() - w) / 2;
        display.setCursor(x, y);
        display.print(text);
    }
};

#endif
```

### View Router

```cpp
// views/ViewRouter.h
#ifndef VIEW_ROUTER_H
#define VIEW_ROUTER_H

#include "View.h"
#include <vector>

class ViewRouter {
private:
    std::vector<View*> views;
    int currentViewIndex;
    
public:
    ViewRouter() : currentViewIndex(-1) {}
    
    void registerView(View* view) {
        views.push_back(view);
        if (currentViewIndex == -1) {
            currentViewIndex = 0;
        }
    }
    
    void setCurrentView(int index) {
        if (index >= 0 && index < views.size()) {
            if (currentViewIndex >= 0 && currentViewIndex < views.size()) {
                views[currentViewIndex]->onDeactivate();
            }
            currentViewIndex = index;
            views[currentViewIndex]->onActivate();
        }
    }
    
    void setCurrentView(const char* name) {
        for (size_t i = 0; i < views.size(); i++) {
            if (strcmp(views[i]->getName(), name) == 0) {
                setCurrentView(i);
                return;
            }
        }
    }
    
    View* getCurrentView() {
        if (currentViewIndex >= 0 && currentViewIndex < views.size()) {
            return views[currentViewIndex];
        }
        return nullptr;
    }
    
    void nextView() {
        if (!views.empty()) {
            setCurrentView((currentViewIndex + 1) % views.size());
        }
    }
    
    void previousView() {
        if (!views.empty()) {
            int newIndex = currentViewIndex - 1;
            if (newIndex < 0) {
                newIndex = views.size() - 1;
            }
            setCurrentView(newIndex);
        }
    }
    
    int getViewCount() const {
        return views.size();
    }
};

#endif
```

### Hello View Implementation

```cpp
// views/HelloView.h
#ifndef HELLO_VIEW_H
#define HELLO_VIEW_H

#include "View.h"

class HelloView : public View {
private:
    int renderCount;
    
public:
    HelloView() : renderCount(0) {}
    
    void render(GxEPD2_BW& display) override {
        display.setFullWindow();
        display.firstPage();
        do {
            display.fillScreen(GxEPD_WHITE);
            
            // Draw centered text
            display.setTextSize(3);
            drawCentered(display, "Hello, World!", display.height() / 2 - 50);
            
            // Draw render count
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
```

### Weather View Skeleton

```cpp
// views/WeatherView.h
#ifndef WEATHER_VIEW_H
#define WEATHER_VIEW_H

#include "View.h"
#include "../weather/WeatherData.h"
#include "../weather/WeatherService.h"

class WeatherView : public View {
private:
    WeatherData weatherData;
    WeatherService weatherService;
    bool hasData;
    
public:
    WeatherView() : hasData(false) {}
    
    void render(GxEPD2_BW& display) override;
    void update() override;
    const char* getName() override { return "weather"; }
    void onActivate() override;
    
private:
    void drawCurrentWeather(GxEPD2_BW& display);
    void drawForecast(GxEPD2_BW& display);
    void drawWeatherIcon(GxEPD2_BW& display, int code, int16_t x, int16_t y);
};

#endif

// views/WeatherView.cpp
#include "WeatherView.h"

void WeatherView::render(GxEPD2_BW& display) {
    display.setFullWindow();
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);
        
        if (hasData) {
            drawCurrentWeather(display);
            drawForecast(display);
        } else {
            display.setTextSize(2);
            drawCentered(display, "Loading weather...", display.height() / 2);
        }
        
    } while (display.nextPage());
}

void WeatherView::update() {
    Serial.println("Fetching weather data...");
    hasData = weatherService.fetchWeather(weatherData);
    if (hasData) {
        Serial.println("Weather data updated successfully");
    } else {
        Serial.println("Failed to fetch weather data");
    }
}

void WeatherView::onActivate() {
    Serial.println("WeatherView activated");
    // Optionally fetch fresh data when view activates
}

void WeatherView::drawCurrentWeather(GxEPD2_BW& display) {
    // TODO: Implement current weather display
    // - Large temperature
    // - Weather description
    // - Weather icon
    // - Humidity, etc.
}

void WeatherView::drawForecast(GxEPD2_BW& display) {
    // TODO: Implement 5-day forecast
    // - Date labels
    // - High/low temps
    // - Weather icons
}

void WeatherView::drawWeatherIcon(GxEPD2_BW& display, int code, int16_t x, int16_t y) {
    // TODO: Draw weather icon based on WMO code
}
```

### Weather Data Structures

```cpp
// weather/WeatherData.h
#ifndef WEATHER_DATA_H
#define WEATHER_DATA_H

#include <Arduino.h>

struct CurrentWeather {
    float temperature;
    int humidity;
    int weatherCode;
    String time;
};

struct DailyForecast {
    String date;
    float tempMax;
    float tempMin;
    int weatherCode;
};

struct WeatherData {
    CurrentWeather current;
    DailyForecast daily[5];  // 5-day forecast
    String location;
    String timezone;
    bool isValid;
    
    WeatherData() : isValid(false) {}
};

#endif
```

### Weather Service (API Client)

```cpp
// weather/WeatherService.h
#ifndef WEATHER_SERVICE_H
#define WEATHER_SERVICE_H

#include "WeatherData.h"
#include <HTTPClient.h>
#include <ArduinoJson.h>

class WeatherService {
private:
    float latitude;
    float longitude;
    String temperatureUnit;
    String timezone;
    
public:
    WeatherService() 
        : latitude(33.02), 
          longitude(-96.74),
          temperatureUnit("fahrenheit"),
          timezone("America/Chicago") {}
    
    void setLocation(float lat, float lon) {
        latitude = lat;
        longitude = lon;
    }
    
    void setPreferences(const String& tempUnit, const String& tz) {
        temperatureUnit = tempUnit;
        timezone = tz;
    }
    
    bool fetchWeather(WeatherData& data);
    
private:
    String buildURL();
    bool parseResponse(const String& json, WeatherData& data);
    String getWeatherDescription(int code);
};

#endif

// weather/WeatherService.cpp
#include "WeatherService.h"

bool WeatherService::fetchWeather(WeatherData& data) {
    HTTPClient http;
    String url = buildURL();
    
    Serial.print("Fetching weather from: ");
    Serial.println(url);
    
    http.begin(url);
    int httpCode = http.GET();
    
    if (httpCode == HTTP_CODE_OK) {
        String payload = http.getString();
        bool success = parseResponse(payload, data);
        http.end();
        return success;
    } else {
        Serial.print("HTTP error: ");
        Serial.println(httpCode);
        http.end();
        return false;
    }
}

String WeatherService::buildURL() {
    String url = "https://api.open-meteo.com/v1/forecast?";
    url += "latitude=" + String(latitude, 2);
    url += "&longitude=" + String(longitude, 2);
    url += "&current=temperature_2m,relative_humidity_2m,weather_code";
    url += "&daily=temperature_2m_max,temperature_2m_min,weather_code";
    url += "&temperature_unit=" + temperatureUnit;
    url += "&timezone=" + timezone;
    url += "&forecast_days=5";
    return url;
}

bool WeatherService::parseResponse(const String& json, WeatherData& data) {
    StaticJsonDocument<4096> doc;
    DeserializationError error = deserializeJson(doc, json);
    
    if (error) {
        Serial.print("JSON parsing failed: ");
        Serial.println(error.c_str());
        return false;
    }
    
    // Parse current weather
    data.current.temperature = doc["current"]["temperature_2m"];
    data.current.humidity = doc["current"]["relative_humidity_2m"];
    data.current.weatherCode = doc["current"]["weather_code"];
    data.current.time = doc["current"]["time"].as<String>();
    
    // Parse daily forecast
    JsonArray times = doc["daily"]["time"];
    JsonArray maxTemps = doc["daily"]["temperature_2m_max"];
    JsonArray minTemps = doc["daily"]["temperature_2m_min"];
    JsonArray codes = doc["daily"]["weather_code"];
    
    for (int i = 0; i < 5 && i < times.size(); i++) {
        data.daily[i].date = times[i].as<String>();
        data.daily[i].tempMax = maxTemps[i];
        data.daily[i].tempMin = minTemps[i];
        data.daily[i].weatherCode = codes[i];
    }
    
    data.timezone = doc["timezone"].as<String>();
    data.isValid = true;
    
    return true;
}

String WeatherService::getWeatherDescription(int code) {
    // WMO Weather interpretation codes
    if (code == 0) return "Clear";
    if (code <= 3) return "Cloudy";
    if (code <= 48) return "Foggy";
    if (code <= 55) return "Drizzle";
    if (code <= 65) return "Rain";
    if (code <= 75) return "Snow";
    if (code >= 95) return "Thunderstorm";
    return "Unknown";
}
```

### Configuration Management

```cpp
// config/Config.h
#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

class Config {
public:
    String deviceId;
    String currentView;
    unsigned long updateInterval;  // seconds
    
    struct Location {
        float latitude;
        float longitude;
        String city;
        String timezone;
    } location;
    
    struct Preferences {
        String temperatureUnit;
        bool displayIcons;
        bool use24HourTime;
    } preferences;
    
    Config() {
        // Default values
        deviceId = "esp32-001";
        currentView = "hello";
        updateInterval = 3600;  // 1 hour
        
        location.latitude = 33.02;
        location.longitude = -96.74;
        location.city = "Plano, TX";
        location.timezone = "America/Chicago";
        
        preferences.temperatureUnit = "fahrenheit";
        preferences.displayIcons = true;
        preferences.use24HourTime = false;
    }
    
    void print() {
        Serial.println("Current Configuration:");
        Serial.print("  Device ID: "); Serial.println(deviceId);
        Serial.print("  View: "); Serial.println(currentView);
        Serial.print("  Update Interval: "); Serial.print(updateInterval); Serial.println("s");
        Serial.print("  Location: "); Serial.println(location.city);
        Serial.print("  Latitude: "); Serial.println(location.latitude);
        Serial.print("  Longitude: "); Serial.println(location.longitude);
    }
};

#endif
```

### Pin Definitions

```cpp
// config/pins.h
#ifndef PINS_H
#define PINS_H

// Display SPI pins (adjust based on your specific board)
#define DISPLAY_CS    5
#define DISPLAY_DC    17
#define DISPLAY_RST   16
#define DISPLAY_BUSY  4

// Button input
#define BUTTON_PIN    34

// Optional: Status LED
#define LED_PIN       2

#endif
```

### WiFi Manager

```cpp
// network/WiFiManager.h
#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <WiFi.h>

class WiFiManager {
private:
    const char* ssid;
    const char* password;
    int maxRetries;
    
public:
    WiFiManager(const char* ssid = nullptr, const char* password = nullptr, int retries = 10)
        : ssid(ssid), password(password), maxRetries(retries) {}
    
    bool connect();
    bool isConnected();
    void disconnect();
    String getIPAddress();
};

#endif

// network/WiFiManager.cpp
#include "WiFiManager.h"

bool WiFiManager::connect() {
    if (ssid == nullptr || password == nullptr) {
        Serial.println("WiFi credentials not set!");
        return false;
    }
    
    Serial.print("Connecting to WiFi: ");
    Serial.println(ssid);
    
    WiFi.begin(ssid, password);
    
    int retries = 0;
    while (WiFi.status() != WL_CONNECTED && retries < maxRetries) {
        delay(500);
        Serial.print(".");
        retries++;
    }
    Serial.println();
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.print("Connected! IP: ");
        Serial.println(WiFi.localIP());
        return true;
    } else {
        Serial.println("Connection failed!");
        return false;
    }
}

bool WiFiManager::isConnected() {
    return WiFi.status() == WL_CONNECTED;
}

void WiFiManager::disconnect() {
    WiFi.disconnect();
}

String WiFiManager::getIPAddress() {
    return WiFi.localIP().toString();
}
```

### API Client (AWS)

```cpp
// network/APIClient.h
#ifndef API_CLIENT_H
#define API_CLIENT_H

#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "../config/Config.h"

class APIClient {
private:
    String apiBaseURL;
    String deviceId;
    
public:
    APIClient(const String& baseURL = "", const String& devId = "esp32-001")
        : apiBaseURL(baseURL), deviceId(devId) {}
    
    void setBaseURL(const String& url) { apiBaseURL = url; }
    void setDeviceId(const String& id) { deviceId = id; }
    
    bool fetchConfig(Config& config);
    bool updateConfig(const Config& config);
    
private:
    bool parseConfigResponse(const String& json, Config& config);
};

#endif

// network/APIClient.cpp
#include "APIClient.h"

bool APIClient::fetchConfig(Config& config) {
    if (apiBaseURL.isEmpty()) {
        Serial.println("API base URL not set!");
        return false;
    }
    
    HTTPClient http;
    String url = apiBaseURL + "/config/" + deviceId;
    
    Serial.print("Fetching config from: ");
    Serial.println(url);
    
    http.begin(url);
    int httpCode = http.GET();
    
    if (httpCode == HTTP_CODE_OK) {
        String payload = http.getString();
        bool success = parseConfigResponse(payload, config);
        http.end();
        return success;
    } else {
        Serial.print("HTTP error: ");
        Serial.println(httpCode);
        http.end();
        return false;
    }
}

bool APIClient::parseConfigResponse(const String& json, Config& config) {
    StaticJsonDocument<2048> doc;
    DeserializationError error = deserializeJson(doc, json);
    
    if (error) {
        Serial.print("JSON parsing failed: ");
        Serial.println(error.c_str());
        return false;
    }
    
    config.deviceId = doc["deviceId"].as<String>();
    config.currentView = doc["currentView"].as<String>();
    config.updateInterval = doc["updateInterval"];
    
    config.location.latitude = doc["location"]["latitude"];
    config.location.longitude = doc["location"]["longitude"];
    config.location.city = doc["location"]["city"].as<String>();
    config.location.timezone = doc["location"]["timezone"].as<String>();
    
    config.preferences.temperatureUnit = doc["preferences"]["temperatureUnit"].as<String>();
    config.preferences.displayIcons = doc["preferences"]["displayIcons"];
    config.preferences.use24HourTime = doc["preferences"]["use24HourTime"];
    
    return true;
}

bool APIClient::updateConfig(const Config& config) {
    // TODO: Implement POST to update config
    // Not critical for MVP - can update via web UI directly
    return false;
}
```

---

## Configuration & Setup

### PlatformIO Configuration

```ini
; platformio.ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino

monitor_speed = 115200
upload_speed = 921600

lib_deps = 
    zinggjm/GxEPD2@^1.5.8
    adafruit/Adafruit GFX Library@^1.11.10
    bblanchon/ArduinoJson@^7.2.1

build_flags = 
    -DCORE_DEBUG_LEVEL=3
```

### Required Arduino Libraries

If using Arduino IDE:
1. **GxEPD2** - E-paper display driver
2. **Adafruit GFX Library** - Graphics primitives
3. **ArduinoJson** - JSON parsing (v7.x)

Install via Library Manager:
- Sketch → Include Library → Manage Libraries
- Search for each library and install

### Secrets Configuration

Create `secrets.h` (DO NOT commit to git):

```cpp
// config/secrets.h
#ifndef SECRETS_H
#define SECRETS_H

// WiFi credentials
#define WIFI_SSID "YourWiFiSSID"
#define WIFI_PASSWORD "YourWiFiPassword"

// AWS API configuration
#define API_BASE_URL "https://your-api-id.execute-api.us-east-1.amazonaws.com/prod"
#define DEVICE_ID "esp32-001"

#endif
```

Add to `.gitignore`:
```
config/secrets.h
```

### Initial Upload Steps

1. **Connect ESP32** via USB-C
2. **Select Board** in Arduino IDE:
   - Tools → Board → ESP32 Arduino → ESP32 Dev Module
3. **Select Port**:
   - Tools → Port → (your USB port)
4. **Configure Upload**:
   - Upload Speed: 921600
   - Flash Frequency: 80MHz
   - Flash Mode: QIO
   - Flash Size: 4MB
5. **Upload Code**
6. **Open Serial Monitor** (115200 baud)

### Terraform Configuration

**Prerequisites:**
- AWS CLI installed and configured (`aws configure`)
- Terraform installed (>= 1.0)

**Basic Terraform Setup:**

```hcl
# terraform/main.tf
terraform {
  required_version = ">= 1.0"
  
  required_providers {
    aws = {
      source  = "hashicorp/aws"
      version = "~> 5.0"
    }
  }
  
  # Optional: Remote state backend
  # backend "s3" {
  #   bucket = "your-terraform-state-bucket"
  #   key    = "esp32-dashboard/terraform.tfstate"
  #   region = "us-east-1"
  # }
}

provider "aws" {
  region = var.aws_region
}

# terraform/variables.tf
variable "aws_region" {
  description = "AWS region"
  type        = string
  default     = "us-east-1"
}

variable "project_name" {
  description = "Project name for resource naming"
  type        = string
  default     = "esp32-dashboard"
}

variable "device_id" {
  description = "Device ID"
  type        = string
  default     = "esp32-001"
}
```

**Deploy Commands:**
```bash
cd terraform/
terraform init
terraform plan
terraform apply
```

---

## Testing & Debugging

### Serial Debug Output

Use liberal Serial.println() statements:

```cpp
#define DEBUG true

#if DEBUG
  #define DEBUG_PRINT(x) Serial.print(x)
  #define DEBUG_PRINTLN(x) Serial.println(x)
#else
  #define DEBUG_PRINT(x)
  #define DEBUG_PRINTLN(x)
#endif

void someFunction() {
    DEBUG_PRINTLN("Entering someFunction");
    // ... code ...
    DEBUG_PRINT("Value: ");
    DEBUG_PRINTLN(value);
}
```

### Common Issues & Solutions

**Display doesn't update:**
- Check SPI connections
- Verify pin definitions match your board
- Ensure display.init() is called
- Check BUSY pin is properly connected
- Try increasing delays

**WiFi won't connect:**
- Verify SSID/password in secrets.h
- Check 2.4GHz vs 5GHz (ESP32 only does 2.4GHz)
- Try increasing connection timeout
- Check router settings (some routers block ESP32)

**API calls fail:**
- Verify WiFi is connected first
- Check API URL is correct
- Test API endpoint in browser/Postman
- Check for HTTPS certificate issues
- Add retry logic

**Button doesn't trigger:**
- Check GPIO pin is correct
- Verify pull-up resistor (or use INPUT_PULLUP)
- Check interrupt is properly attached
- Debounce button in software if needed

**Display shows garbage:**
- Wrong display model in code
- Incorrect resolution settings
- Bad SPI connections
- Try different display library examples

### Performance Optimization

**Display refresh strategies:**
- Full refresh: Slow but clean (use for major changes)
- Partial refresh: Fast but can ghost (use for minor updates)
- Differential update: Only update changed regions

**Memory management:**
- ESP32 has limited heap (~300KB usable)
- Be careful with large buffers
- Use PROGMEM for large constants
- Monitor stack usage with `uxTaskGetStackHighWaterMark()`

**Power optimization (future):**
- Use deep sleep between updates
- Disable WiFi after fetching data
- Consider TPL5110 for complete power cutoff

### Testing Checklist

**Phase 1:**
- [ ] Display initializes
- [ ] Hello World shows
- [ ] Button press detected
- [ ] Button triggers refresh
- [ ] Serial output working

**Phase 2:**
- [ ] WiFi connects
- [ ] API endpoint accessible
- [ ] Config fetched successfully
- [ ] Config parsed correctly
- [ ] View changes based on config

**Phase 3:**
- [ ] Weather data fetched
- [ ] JSON parsed correctly
- [ ] Weather displayed properly
- [ ] Icons render (if implemented)
- [ ] Automatic updates work
- [ ] View switching works

---

## Additional Resources

### Documentation Links

**ESP32:**
- ESP32 Arduino Core: https://docs.espressif.com/projects/arduino-esp32/
- ESP32 Datasheet: https://www.espressif.com/en/products/socs/esp32

**Display:**
- GxEPD2 Library: https://github.com/ZinggJM/GxEPD2
- Adafruit GFX Guide: https://learn.adafruit.com/adafruit-gfx-graphics-library

**APIs:**
- Open-Meteo Docs: https://open-meteo.com/en/docs
- WMO Weather Codes: https://www.nodc.noaa.gov/archive/arc0021/0002199/1.1/data/0-data/HTML/WMO-CODE/WMO4677.HTM

**AWS:**
- API Gateway: https://docs.aws.amazon.com/apigateway/
- Lambda Python: https://docs.aws.amazon.com/lambda/latest/dg/lambda-python.html
- DynamoDB: https://docs.aws.amazon.com/dynamodb/
- Terraform AWS Provider: https://registry.terraform.io/providers/hashicorp/aws/

### Useful Tools

**Development:**
- Arduino IDE: https://www.arduino.cc/en/software
- PlatformIO: https://platformio.org/
- VS Code: https://code.visualstudio.com/

**Testing:**
- Postman (API testing): https://www.postman.com/
- curl (command line)
- AWS CLI: https://aws.amazon.com/cli/

**Design:**
- Image converter for bitmaps: https://javl.github.io/image2cpp/
- Font converter: https://rop.nl/truetype2gfx/

---

## Project Timeline Summary

| Phase | Duration | Key Deliverables |
|-------|----------|------------------|
| 1 - Hello World + Button | 1 week | Working display, button interrupt, view system |
| 2 - AWS Backend | 1 week | Terraform deployed, config fetch working |
| 3 - Weather View | 1 week | Weather data displayed, view switching |
| 4 - Polish | 1 week | Error handling, optimizations |

**Total estimated time:** 4 weeks for MVP

---

## Next Steps for Development

1. **Set up development environment**
   - Install Arduino IDE or PlatformIO
   - Install required libraries
   - Create project structure

2. **Hardware setup**
   - Connect display to ESP32
   - Wire button with pull-up resistor
   - Test basic display functionality

3. **Phase 1 implementation**
   - Create View base class
   - Implement HelloView
   - Implement button interrupt
   - Test manual refresh

4. **Phase 2 implementation**
   - Write Terraform configuration
   - Deploy AWS infrastructure
   - Implement WiFiManager
   - Implement APIClient
   - Test config fetch

5. **Phase 3 implementation**
   - Implement WeatherService
   - Create WeatherView
   - Design display layout
   - Test weather updates

---

## Contact & Support

**Project Owner:** You (experienced software engineer)

**Development Support:** Claude Code (VS Code extension)

**Reference Document:** This PROJECT_SPEC.md

---

**Document Version History:**
- v1.0 (2024-12-30): Initial specification based on project planning discussion

---

## Appendix: Quick Reference

### Key Classes Overview

| Class | Purpose | Location |
|-------|---------|----------|
| View | Abstract base for all views | views/View.h |
| ViewRouter | Manages view switching | views/ViewRouter.h |
| WeatherView | Displays weather data | views/WeatherView.h |
| HelloView | Simple test view | views/HelloView.h |
| WeatherService | Fetches from Open-Meteo | weather/WeatherService.h |
| WeatherData | Weather data structures | weather/WeatherData.h |
| WiFiManager | WiFi connection | network/WiFiManager.h |
| APIClient | AWS API communication | network/APIClient.h |
| Config | Configuration management | config/Config.h |
| DisplayManager | Display abstraction | display/DisplayManager.h |

### Important Constants

```cpp
// Display dimensions
#define DISPLAY_WIDTH  800
#define DISPLAY_HEIGHT 480

// Update intervals
#define UPDATE_INTERVAL_MS 3600000  // 1 hour

// API endpoints
#define OPEN_METEO_BASE "https://api.open-meteo.com/v1"
#define AWS_API_BASE "[SET_FROM_TERRAFORM_OUTPUT]"

// WiFi
#define WIFI_TIMEOUT_MS 10000
#define WIFI_MAX_RETRIES 10
```

### Weather Code Reference (Quick)

| Code | Description |
|------|-------------|
| 0 | Clear sky |
| 1-3 | Partly cloudy to overcast |
| 45, 48 | Fog |
| 51, 53, 55 | Drizzle |
| 61, 63, 65 | Rain |
| 71, 73, 75 | Snow |
| 95 | Thunderstorm |

---

**End of Project Specification**

This document should be referenced throughout development and updated as the project evolves.
