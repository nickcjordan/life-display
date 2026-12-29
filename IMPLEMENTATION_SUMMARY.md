# Weather & Time Views Implementation

## Overview

This implementation adds two new views to the ESP32 e-ink display with the following features:

1. **WeatherView**: Displays current weather conditions and 3-day forecast
2. **TimeView**: Displays current time with greeting and date
3. **Button Cycling**: Press the button to cycle between views (Weather → Time → Weather...)
4. **API Integration**: Each view fetches fresh data from your AWS API when activated

## What Was Changed

### New Files Created

1. **[src/views/WeatherView.h](src/views/WeatherView.h)**
   - Fetches data from `/weather` endpoint
   - Displays:
     - Location and current time
     - Large temperature display
     - Weather condition
     - Feels like, humidity, and wind speed
     - 3-day forecast with high/low temps and precipitation
   - Uses WiFi to fetch data, then disconnects to save power

2. **[src/views/TimeView.h](src/views/TimeView.h)**
   - Fetches data from `/time` endpoint
   - Displays:
     - Greeting (e.g., "Good afternoon") in red
     - Large time display
     - Day of week
     - Full date
     - Timezone
   - Uses WiFi to fetch data, then disconnects to save power

### Modified Files

1. **[src/main.cpp](src/main.cpp)**
   - Removed HelloView, added WeatherView and TimeView
   - Changed button behavior: now cycles through views instead of refreshing
   - Sets initial view to weather
   - Removed auto-refresh logic (each view fetches fresh data when activated)
   - Added `cycleToNextView()` function

2. **[src/config/secrets.h](src/config/secrets.h)**
   - Updated API_BASE_URL comment with clearer instructions
   - Ready for you to add your actual API Gateway URL

## How to Use

### 1. Configure Your API URL and Key

Edit [src/config/secrets.h](src/config/secrets.h):

**a) Set your API URL** - Replace `YOUR_API_ID` with your actual API Gateway ID:

```cpp
#define API_BASE_URL "https://YOUR_API_ID.execute-api.us-east-1.amazonaws.com/prod"
```

You can get your API Gateway ID by running:
```bash
cd terraform
terraform output weather_endpoint
```

The output will be something like:
```
https://abc123xyz.execute-api.us-east-1.amazonaws.com/prod/weather
```

Take the `abc123xyz` part and use it in the API_BASE_URL.

**b) Set your API Key** - Replace `your-api-key-here` with your actual API key:

```cpp
#define API_KEY "your-api-key-here"
```

Get your API key from terraform:
```bash
cd terraform
terraform output -raw api_key_value
```

### 2. Build and Upload

```bash
pio run -e esp32dev --target upload
```

### 3. Monitor Serial Output

```bash
pio device monitor
```

### 4. Use the Button

- **On boot**: Display shows weather view (fetches fresh data)
- **Press button**: Cycles to time view (fetches fresh data)
- **Press again**: Cycles back to weather view (fetches fresh data)
- Each view fetches fresh data from the API when it becomes active

## Display Layout

### Weather View
```
┌─────────────────────────────────────┐
│ Plano, TX              2:30 PM      │
│                                     │
│            72°                      │
│        partly cloudy                │
│  Feels like 70° | Humidity 65% ... │
├─────────────────────────────────────┤
│ 3-Day Forecast:                     │
│                                     │
│ Monday    Tuesday    Wednesday      │
│  78° 65°   80° 67°    75° 63°      │
│  cloudy    rain       sunny         │
│           Rain: 20%                 │
└─────────────────────────────────────┘
```

### Time View
```
┌─────────────────────────────────────┐
│                                     │
│       Good afternoon (RED)          │
│                                     │
│         2:30:45 PM                  │
│                                     │
│         Wednesday                   │
│   Wednesday, January 8, 2026        │
│                                     │
│       America/Chicago               │
└─────────────────────────────────────┘
```

## API Endpoints Used

### Weather Endpoint: `/weather`
- Returns current conditions, hourly forecast, and daily forecast
- Data structure documented in README.md lines 119-167

### Time Endpoint: `/time`
- Returns current time, date, and timezone-aware greeting
- Data structure documented in README.md lines 178-199

## Technical Details

### Memory Management
- Each view handles its own WiFi connection
- WiFi is connected only when fetching data, then immediately disconnected
- WeatherView stores only first 3 days of forecast to save RAM
- Uses ArduinoJson v7 for JSON parsing

### View Lifecycle
1. Button pressed → `cycleToNextView()` called
2. ViewRouter switches to next view
3. `updateAndRender()` called
4. View's `update()` fetches fresh data from API (WiFi on → fetch → WiFi off)
5. View's `render()` displays the data on e-ink screen

### WiFi Behavior
- Each view manages its own WiFi connection
- Connection sequence: WiFi ON → HTTP GET (with x-api-key header) → Parse JSON → WiFi OFF
- Saves power by keeping WiFi off when not fetching data
- 10-second timeout for HTTP requests

### API Authentication
- Both views send `x-api-key` header with every request
- API key is defined in [secrets.h](src/config/secrets.h)
- Header format: `http.addHeader("x-api-key", API_KEY);`

## Troubleshooting

### "Loading weather data..." stuck on screen
- Check API_BASE_URL is set correctly in secrets.h
- Verify API_KEY is set correctly in secrets.h
- Verify WiFi credentials are correct
- Check serial monitor for connection errors
- Test API endpoint with curl to verify it's working:
  ```bash
  curl -H "x-api-key: YOUR_API_KEY" https://YOUR_API_URL/prod/weather
  ```

### "WiFi connection failed"
- Verify WIFI_SSID and WIFI_PASSWORD in secrets.h
- Check ESP32 is in range of WiFi
- Serial monitor will show connection attempts

### "HTTP error: 403" (Forbidden)
- API key is missing or incorrect
- Verify API_KEY in secrets.h matches your terraform output
- Check that API key is being sent (check serial monitor logs)

### "HTTP error: 404" or other errors
- Verify API endpoints are correct
- Check API is deployed and accessible
- Use curl to test endpoints from your computer:
  ```bash
  curl -H "x-api-key: YOUR_API_KEY" https://YOUR_API_URL/prod/weather
  curl -H "x-api-key: YOUR_API_KEY" https://YOUR_API_URL/prod/time
  ```

### Button not working
- Check GPIO 32 wiring
- Serial monitor shows button press confirmations
- LED on GPIO 2 should blink when button pressed

## Next Steps

1. **Configure API credentials in secrets.h**:
   - Set `API_BASE_URL` with your actual API Gateway ID
   - Set `API_KEY` from terraform output
2. **Test with curl**: Verify your API endpoints are working with the API key
   ```bash
   curl -H "x-api-key: YOUR_KEY" https://YOUR_URL/prod/weather
   ```
3. **Upload to ESP32**: Build and upload the firmware
4. **Test button cycling**: Verify both views display correctly
5. **Monitor serial output**: Check for any errors during WiFi/API calls

## Color Usage

- **Black**: Main text, temperatures, data
- **Red**: Time view greeting, high temperatures in forecast
- **White**: Background

The display uses a 3-color e-ink panel (black, red, white) for better visual distinction.
