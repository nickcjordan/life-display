// Screen simulator: runs the firmware's views on a computer and writes what
// the panel would show as image files.
//
//   sim <fixture-dir> <output-dir>
//
// Each view fetches its data through the HTTP stand-in, which serves
// <fixture-dir>/home.json, weather.json, time.json and news.json. One .ppm image is
// written per screen; sim/render.py builds this program and converts them
// to PNG. Each view is also drawn with its out-of-date notice
// (<view>-stale.ppm), and no-data.ppm is what a screen shows when the device
// could not fetch anything. If <fixture-dir>/alert exists, home and weather
// are also drawn from it (<view>-alert.ppm): the same data with a weather
// alert in force. In the same way weather-night.ppm comes from
// <fixture-dir>/night, and weather-no-scene.ppm from <fixture-dir>/no-scene:
// what the weather view shows when its picture could not be fetched.
#include <Arduino.h>
#include <GxEPD2_3C.h>
#include <HTTPClient.h>
#include "views/HomeView.h"
#include "views/NewsView.h"
#include "views/TimeView.h"
#include "views/WeatherView.h"
#include "util/Clock.h"
#include "util/LocalTime.h"
#include "util/RefreshPolicy.h"

typedef GxEPD2_3C<GxEPD2_750c_Z08, GxEPD2_750c_Z08::HEIGHT / 4> Display;

static bool writePpm(const Display& display, const std::string& path) {
    static const uint8_t rgb[3][3] = {{255, 255, 255}, {0, 0, 0}, {215, 25, 28}};
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) {
        fprintf(stderr, "cannot write %s\n", path.c_str());
        return false;
    }
    fprintf(f, "P6\n%d %d\n255\n", (int)GxEPD2_750c_Z08::WIDTH, (int)GxEPD2_750c_Z08::HEIGHT);
    for (uint8_t ink : display.panel()) fwrite(rgb[ink], 1, 3, f);
    fclose(f);
    return true;
}

static bool show(View& view, Display& display, const std::string& path) {
    view.onActivate();
    view.update();
    view.recordUpdate(millis(), Clock::now(millis()));
    view.render(display);
    bool ok = view.lastUpdateSucceeded();
    if (!ok) fprintf(stderr, "%s: no data, rendered the screen it shows without data\n", view.getName());
    return writePpm(display, path) && ok;
}

int main(int argc, char** argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: sim <fixture-dir> <output-dir>\n");
        return 2;
    }
    sim::fixtureDir = argv[1];
    const std::string out = argv[2];

    LocalTime::begin();
    Display display;
    bool ok = true;

    HomeView home;
    ok &= show(home, display, out + "/home.ppm");

    WeatherView weather;
    ok &= show(weather, display, out + "/weather.ppm");

    TimeView timeView;
    ok &= show(timeView, display, out + "/time.ppm");

    // The news view has several pages. Keep turning the page until the
    // screen comes back to the first one.
    NewsView news;
    ok &= show(news, display, out + "/news-1.ppm");
    const std::vector<uint8_t> firstPage = display.panel();
    for (int page = 2; page <= 8; page++) {
        news.nextPage();
        news.render(display);
        if (display.panel() == firstPage) break;
        ok &= writePpm(display, out + "/news-" + std::to_string(page) + ".ppm");
    }

    // The same screens with the notice they carry when their data is out of
    // date. The text comes from the firmware's own formatting: last good
    // data at 2:01 PM, looked at later the same day.
    struct tm lastGood, now;
    char notice[40] = "";
    if (LocalTime::fromIsoUtc("2026-12-29T20:01:00Z", lastGood) && LocalTime::fromIsoUtc("2026-12-29T23:40:00Z", now)) {
        RefreshPolicy::formatStaleNotice(lastGood, now, notice, sizeof(notice));
    }
    View* staleViews[] = {&home, &weather, &timeView, &news};
    for (View* view : staleViews) {
        view->setStaleNotice(notice);
        view->render(display);
        ok &= writePpm(display, out + "/" + view->getName() + "-stale.ppm");
        view->setStaleNotice("");
    }

    // Home and weather with a weather alert in force. Skipped if the fixture
    // folder has no alert set (as with live data).
    const std::string fixtures = sim::fixtureDir;
    sim::fixtureDir = fixtures + "/alert";
    HomeView homeAlert;
    WeatherView weatherAlert;
    View* alertViews[] = {&homeAlert, &weatherAlert};
    for (View* view : alertViews) {
        view->update();
        if (!view->lastUpdateSucceeded()) continue;
        view->render(display);
        ok &= writePpm(display, out + "/" + view->getName() + "-alert.ppm");
    }

    // The weather view at night, and without its scene.
    for (const char* variant : {"night", "no-scene"}) {
        sim::fixtureDir = fixtures + "/" + variant;
        WeatherView view;
        view.update();
        if (!view.lastUpdateSucceeded()) continue;
        view.render(display);
        ok &= writePpm(display, out + "/weather-" + variant + ".ppm");
    }

    // What a screen shows when the device has never managed to fetch data.
    sim::fixtureDir = out + "/no-such-folder";
    HomeView unreachable;
    unreachable.update();
    unreachable.recordUpdate(millis(), 0);
    unreachable.render(display);
    ok &= writePpm(display, out + "/no-data.ppm");

    return ok ? 0 : 1;
}
