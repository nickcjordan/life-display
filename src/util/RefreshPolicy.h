// The rules for when the screen is redrawn. A full refresh of this panel
// takes about 20 seconds and flashes, so it is only worth doing when there is
// something new to show.
//
// This file uses only the C standard library so it can be unit-tested off
// the device (see test/test_refresh_policy).
#ifndef REFRESH_POLICY_H
#define REFRESH_POLICY_H

#include <stdio.h>
#include <time.h>
#include "LocalTime.h"

namespace RefreshPolicy {

// A screen that is not changing is still redrawn this often, so the time
// printed on it never falls far behind.
const unsigned long MAX_UNCHANGED_SCREEN_AGE_MS = 2UL * 60UL * 60UL * 1000UL;

// Whether `hour` (0-23, local) falls in the quiet hours that run from
// startHour up to, but not including, endHour. The range may cross midnight
// (23 to 6). Equal start and end means there are no quiet hours.
inline bool inQuietHours(int hour, int startHour, int endHour) {
    if (startHour == endHour) return false;
    if (startHour < endHour) return hour >= startHour && hour < endHour;
    return hour >= startHour || hour < endHour;
}

// Milliseconds from the given local time until quiet hours end, or 0 if it is
// not a quiet hour.
inline unsigned long msUntilQuietEnds(int hour, int minute, int second, int startHour, int endHour) {
    if (!inQuietHours(hour, startHour, endHour)) return 0;

    long nowSeconds = hour * 3600L + minute * 60L + second;
    long endSeconds = endHour * 3600L;
    if (endSeconds <= nowSeconds) endSeconds += 24L * 3600L;
    return (unsigned long)(endSeconds - nowSeconds) * 1000UL;
}

// How long after its last good fetch a view's data counts as out of date:
// two missed refreshes, and never less than 15 minutes.
inline unsigned long staleAfterMs(unsigned long refreshIntervalMs) {
    const unsigned long minimum = 15UL * 60UL * 1000UL;
    unsigned long twoIntervals = refreshIntervalMs * 2UL;
    return twoIntervals > minimum ? twoIntervals : minimum;
}

// Whether to redraw the screen after fetching.
//
//   automatic       the refresh timer fired (false: a button was pressed)
//   fetchOk         the fetch got fresh data
//   noticeChanged   the out-of-date notice appeared, changed or cleared
//   contentChanged  the fresh data differs from what is on screen
//   screenAgeMs     time since the screen was last drawn
//   maxAgeMs        redraw an unchanged screen once it is this old
//
// A button press always redraws, because the view changed. An automatic
// refresh redraws only when there is something new to show.
inline bool shouldRedraw(bool automatic, bool fetchOk, bool noticeChanged, bool contentChanged,
                         unsigned long screenAgeMs,
                         unsigned long maxAgeMs = MAX_UNCHANGED_SCREEN_AGE_MS) {
    if (!automatic) return true;
    if (noticeChanged) return true;
    if (!fetchOk) return false;
    return contentChanged || screenAgeMs >= maxAgeMs;
}

// The notice shown on a screen whose data is out of date:
// "No update since 3:32 PM", or with the date if that was another day,
// "No update since Dec 28, 3:32 PM".
inline void formatStaleNotice(const struct tm& lastGood, const struct tm& now, char* buf, size_t size) {
    char clock[12];
    LocalTime::formatClock(lastGood, true, clock, sizeof(clock));

    if (lastGood.tm_year == now.tm_year && lastGood.tm_yday == now.tm_yday) {
        snprintf(buf, size, "No update since %s", clock);
    } else {
        char date[12];
        LocalTime::formatMonthDay(lastGood, date, sizeof(date));
        snprintf(buf, size, "No update since %s, %s", date, clock);
    }
}

} // namespace RefreshPolicy

#endif
