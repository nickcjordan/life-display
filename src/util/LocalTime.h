// Converts the API's UTC timestamps to local wall-clock time.
//
// The timezone is a POSIX TZ rule, so daylight saving time is handled by the
// C library: no clock needs to be set and no network call is made. This file
// uses only the C standard library so it can be unit-tested off the device
// (see test/test_local_time).
#ifndef LOCAL_TIME_H
#define LOCAL_TIME_H

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// US Central: CST is UTC-6, CDT is UTC-5. Daylight saving starts on the second
// Sunday of March and ends on the first Sunday of November.
#ifndef LOCAL_TIMEZONE
#define LOCAL_TIMEZONE "CST6CDT,M3.2.0,M11.1.0"
#endif

namespace LocalTime {

// Call once at startup, before any conversion.
inline void begin() {
    setenv("TZ", LOCAL_TIMEZONE, 1);
    tzset();
}

// Parses an ISO 8601 UTC timestamp ("2026-01-19T13:28:38.000Z"; seconds and
// anything after them are optional) into seconds since 1970 UTC.
// Returns false, leaving `out` untouched, if the text is not a timestamp.
inline bool epochFromIsoUtc(const char* iso, time_t& out) {
    if (iso == nullptr) return false;

    int year, month, day, hour, minute, second = 0;
    int consumed = 0;
    if (sscanf(iso, "%4d-%2d-%2dT%2d:%2d%n", &year, &month, &day, &hour, &minute, &consumed) != 5) {
        return false;
    }
    if (iso[consumed] == ':') {
        sscanf(iso + consumed, ":%2d", &second);
    }
    if (year < 1970 || month < 1 || month > 12 || day < 1 || day > 31 ||
        hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 60) {
        return false;
    }

    // Days since 1970-01-01 for a Gregorian date (Howard Hinnant's
    // days_from_civil). newlib has no timegm(), so this is done by hand.
    int y = year - (month <= 2 ? 1 : 0);
    long era = y / 400;
    long yearOfEra = y - era * 400;
    long dayOfYear = (153L * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    long dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
    long long days = era * 146097LL + dayOfEra - 719468LL;

    out = (time_t)(days * 86400LL + hour * 3600L + minute * 60L + second);
    return true;
}

// Parses an ISO 8601 UTC timestamp, as epochFromIsoUtc does, and fills `out`
// with the local time. Returns false, leaving `out` untouched, if the text
// is not a timestamp.
inline bool fromIsoUtc(const char* iso, struct tm& out) {
    time_t epoch;
    if (!epochFromIsoUtc(iso, epoch)) return false;
    return localtime_r(&epoch, &out) != nullptr;
}

// "7:28" or, with includeAmPm, "7:28 AM".
inline void formatClock(const struct tm& t, bool includeAmPm, char* buf, size_t size) {
    int hour = t.tm_hour % 12;
    if (hour == 0) hour = 12;
    if (includeAmPm) {
        snprintf(buf, size, "%d:%02d %s", hour, t.tm_min, t.tm_hour >= 12 ? "PM" : "AM");
    } else {
        snprintf(buf, size, "%d:%02d", hour, t.tm_min);
    }
}

// "Jan 31"
inline void formatMonthDay(const struct tm& t, char* buf, size_t size) {
    static const char* const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                         "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    snprintf(buf, size, "%s %d", months[t.tm_mon % 12], t.tm_mday);
}

} // namespace LocalTime

#endif
