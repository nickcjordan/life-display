// Dates, holidays and moon phases for the calendar view, all worked out on
// the device.
//
// A day is a number: days since 1970-01-01, as a plain calendar date with no
// timezone. This file uses only the C standard library so it can be
// unit-tested off the device (see test/test_calendar).
#ifndef CALENDAR_H
#define CALENDAR_H

#include <math.h>
#include <time.h>

namespace Calendar {

struct Date {
    int year;
    int month;      // 1-12
    int day;        // 1-31
};

// Howard Hinnant's days_from_civil and civil_from_days, for years from 1970.
inline long dayNumber(int year, int month, int day) {
    int y = year - (month <= 2 ? 1 : 0);
    long era = y / 400;
    long yearOfEra = y - era * 400;
    long dayOfYear = (153L * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    return era * 146097L + yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear - 719468L;
}

inline Date dateOf(long dayNum) {
    long z = dayNum + 719468L;
    long era = z / 146097L;
    long dayOfEra = z - era * 146097L;
    long yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
    long dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    long shifted = (5 * dayOfYear + 2) / 153;
    Date date;
    date.day = (int)(dayOfYear - (153 * shifted + 2) / 5 + 1);
    date.month = (int)(shifted < 10 ? shifted + 3 : shifted - 9);
    date.year = (int)(yearOfEra + era * 400 + (date.month <= 2 ? 1 : 0));
    return date;
}

// 0 is Sunday.
inline int weekday(long dayNum) {
    return (int)((dayNum + 4) % 7);
}

inline const char* weekdayName(int day) {
    static const char* const names[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    return names[day % 7];
}

inline const char* monthName(int month) {
    static const char* const names[] = {"January", "February", "March", "April", "May", "June",
                                        "July", "August", "September", "October", "November", "December"};
    return names[(month - 1) % 12];
}

// Whether a date is the nth (1-5) of its weekday in its month.
inline int occurrence(const Date& date) {
    return (date.day - 1) / 7 + 1;
}

// Easter Sunday (the Meeus/Jones/Butcher method).
inline long easter(int year) {
    int a = year % 19, b = year / 100, c = year % 100;
    int d = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
    int h = (19 * a + b - d - g + 15) % 30;
    int i = c / 4, k = c % 4;
    int l = (32 + 2 * e + 2 * i - h - k) % 7;
    int m = (a + 11 * h + 22 * l) / 451;
    int n = h + l - 7 * m + 114;
    return dayNumber(year, n / 31, n % 31 + 1);
}

const int MAX_HOLIDAYS_PER_DAY = 2;

// Fills names with the US holidays, and clock changes, on a day. Returns how
// many there are.
inline int holidaysOn(long dayNum, const char* names[MAX_HOLIDAYS_PER_DAY]) {
    struct Fixed { int month, day; const char* name; };
    static const Fixed fixed[] = {
        {1, 1, "New Year's Day"}, {2, 14, "Valentine's Day"}, {3, 17, "St. Patrick's Day"},
        {6, 19, "Juneteenth"}, {7, 4, "Independence Day"}, {10, 31, "Halloween"},
        {11, 11, "Veterans Day"}, {12, 24, "Christmas Eve"}, {12, 25, "Christmas Day"},
        {12, 31, "New Year's Eve"},
    };
    // nth 5 means the last one in the month.
    struct Floating { int month, weekday, nth; const char* name; };
    static const Floating floating[] = {
        {1, 1, 3, "Martin Luther King Day"}, {2, 1, 3, "Presidents' Day"}, {3, 0, 2, "Clocks go forward"},
        {5, 0, 2, "Mother's Day"}, {5, 1, 5, "Memorial Day"}, {6, 0, 3, "Father's Day"},
        {9, 1, 1, "Labor Day"}, {10, 1, 2, "Columbus Day"}, {11, 0, 1, "Clocks go back"},
        {11, 4, 4, "Thanksgiving"},
    };

    const Date date = dateOf(dayNum);
    int count = 0;
    for (const Fixed& holiday : fixed) {
        if (count < MAX_HOLIDAYS_PER_DAY && holiday.month == date.month && holiday.day == date.day) names[count++] = holiday.name;
    }
    for (const Floating& holiday : floating) {
        if (count == MAX_HOLIDAYS_PER_DAY || holiday.month != date.month || holiday.weekday != weekday(dayNum)) continue;
        bool matches = holiday.nth == 5 ? dateOf(dayNum + 7).month != date.month : occurrence(date) == holiday.nth;
        if (matches) names[count++] = holiday.name;
    }
    if (count < MAX_HOLIDAYS_PER_DAY && easter(date.year) == dayNum) names[count++] = "Easter Sunday";
    return count;
}

enum Moon { NO_PHASE = -1, NEW_MOON, FIRST_QUARTER, FULL_MOON, LAST_QUARTER };

inline const char* moonName(int phase) {
    static const char* const names[] = {"New moon", "First quarter", "Full moon", "Last quarter"};
    return names[phase & 3];
}

// The moment of a moon phase, in UTC seconds since 1970. quarter counts moon
// quarters from the new moon of January 6, 2000, so quarter % 4 is the phase.
// From Meeus, Astronomical Algorithms, chapter 49, without the smallest
// terms; good to a few minutes for this century.
inline time_t moonPhaseTime(long quarter) {
    const double k = quarter / 4.0;
    const double T = k / 1236.85;
    const double rad = 3.14159265358979323846 / 180.0;
    const double E = 1 - 0.002516 * T - 0.0000074 * T * T;
    const double M = rad * fmod(2.5534 + 29.10535670 * k, 360);                             // sun's anomaly
    const double N = rad * fmod(201.5643 + 385.81693528 * k + 0.0107582 * T * T, 360);      // moon's anomaly
    const double F = rad * fmod(160.7108 + 390.67050284 * k - 0.0016118 * T * T, 360);      // moon's latitude
    double days = 2451550.09766 + 29.530588861 * k + 0.00015437 * T * T;

    const int phase = (int)(quarter & 3);
    if (phase == NEW_MOON || phase == FULL_MOON) {
        const bool full = phase == FULL_MOON;
        days += (full ? -0.40614 : -0.40720) * sin(N) + (full ? 0.17302 : 0.17241) * E * sin(M)
              + (full ? 0.01614 : 0.01608) * sin(2 * N) + (full ? 0.01043 : 0.01039) * sin(2 * F)
              + (full ? 0.00734 : 0.00739) * E * sin(N - M) - (full ? 0.00515 : 0.00514) * E * sin(N + M)
              + 0.00208 * E * E * sin(2 * M) - 0.00111 * sin(N - 2 * F) - 0.00057 * sin(N + 2 * F);
    } else {
        days += -0.62801 * sin(N) + 0.17172 * E * sin(M) - 0.01183 * E * sin(N + M)
              + 0.00862 * sin(2 * N) + 0.00804 * sin(2 * F) + 0.00454 * E * sin(N - M)
              + 0.00204 * E * E * sin(2 * M) - 0.00180 * sin(N - 2 * F) - 0.00070 * sin(N + 2 * F);
        const double W = 0.00306 - 0.00038 * E * cos(M) + 0.00026 * cos(N);
        days += phase == FIRST_QUARTER ? W : -W;
    }
    // Astronomers' clocks run about 70 seconds ahead of UTC in these decades.
    return (time_t)((days - 2440587.5) * 86400.0 - 70);
}

// The quarter to start from when looking for phases on or after a day: at
// least one before it.
inline long quarterBefore(long dayNum) {
    return (long)floor((dayNum - 10962) / (29.530588861 / 4)) - 2;
}

} // namespace Calendar

#endif
