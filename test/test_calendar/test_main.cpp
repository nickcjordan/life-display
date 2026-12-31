// Host-side tests for src/util/Calendar.h. Run with: pio test -e native
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unity.h>
#include "util/Calendar.h"
#include "util/LocalTime.h"

using namespace Calendar;

void setUp() {}
void tearDown() {}

// The holidays on a date, joined by "+"; "" if there are none.
static const char* holidays(int year, int month, int day) {
    static char out[64];
    const char* names[MAX_HOLIDAYS_PER_DAY];
    int count = holidaysOn(dayNumber(year, month, day), names);
    out[0] = 0;
    for (int i = 0; i < count; i++) {
        if (i) strcat(out, "+");
        strcat(out, names[i]);
    }
    return out;
}

void test_every_day_converts_both_ways() {
    Date before = dateOf(dayNumber(2024, 1, 1) - 1);
    TEST_ASSERT_EQUAL(2023, before.year);
    TEST_ASSERT_EQUAL(31, before.day);
    for (long day = 0; day < 40000; day++) {
        Date date = dateOf(day);
        TEST_ASSERT_EQUAL(day, dayNumber(date.year, date.month, date.day));
    }
}

void test_weekdays() {
    TEST_ASSERT_EQUAL(3, weekday(dayNumber(2026, 12, 30)));
    TEST_ASSERT_EQUAL(2, weekday(dayNumber(2028, 2, 29)));
}

void test_fixed_holidays() {
    TEST_ASSERT_EQUAL_STRING("New Year's Day", holidays(2027, 1, 1));
    TEST_ASSERT_EQUAL_STRING("Christmas Day", holidays(2026, 12, 25));
    TEST_ASSERT_EQUAL_STRING("", holidays(2026, 12, 30));
}

void test_floating_holidays() {
    TEST_ASSERT_EQUAL_STRING("Martin Luther King Day", holidays(2027, 1, 18));
    TEST_ASSERT_EQUAL_STRING("Memorial Day", holidays(2027, 5, 31));
    TEST_ASSERT_EQUAL_STRING("Memorial Day", holidays(2026, 5, 25));
    TEST_ASSERT_EQUAL_STRING("", holidays(2027, 5, 24));
    TEST_ASSERT_EQUAL_STRING("Thanksgiving", holidays(2026, 11, 26));
    TEST_ASSERT_EQUAL_STRING("Labor Day", holidays(2026, 9, 7));
    TEST_ASSERT_EQUAL_STRING("Clocks go forward", holidays(2027, 3, 14));
    TEST_ASSERT_EQUAL_STRING("Clocks go back", holidays(2027, 11, 7));
}

void test_easter() {
    TEST_ASSERT_EQUAL_STRING("Easter Sunday", holidays(2026, 4, 5));
    TEST_ASSERT_EQUAL_STRING("Easter Sunday", holidays(2027, 3, 28));
    TEST_ASSERT_EQUAL_STRING("Easter Sunday", holidays(2038, 4, 25));
}

void test_two_holidays_on_one_day() {
    TEST_ASSERT_EQUAL_STRING("Juneteenth+Father's Day", holidays(2033, 6, 19));
}

// Finds the phase nearest a known moment and checks it is within 10 minutes.
static void check_moon(int phase, const char* iso) {
    time_t expected;
    TEST_ASSERT_TRUE(LocalTime::epochFromIsoUtc(iso, expected));
    long quarter = quarterBefore((long)(expected / 86400));
    TEST_ASSERT_TRUE(moonPhaseTime(quarter) < expected - 86400);
    while (moonPhaseTime(quarter) < expected - 86400) quarter++;
    TEST_ASSERT_EQUAL(phase, quarter & 3);
    TEST_ASSERT_TRUE(labs((long)(moonPhaseTime(quarter) - expected)) < 600);
}

// Solar and lunar eclipses are at new and full moon.
void test_moon_phases() {
    check_moon(NEW_MOON, "2024-04-08T18:21:00Z");
    check_moon(FULL_MOON, "2025-03-14T06:55:00Z");
    check_moon(FULL_MOON, "2026-03-03T11:38:00Z");
    check_moon(NEW_MOON, "2026-08-12T17:37:00Z");
    check_moon(NEW_MOON, "2027-08-02T10:05:00Z");
    check_moon(FIRST_QUARTER, "2000-01-14T13:34:00Z");
    check_moon(LAST_QUARTER, "2000-01-28T07:57:00Z");
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_every_day_converts_both_ways);
    RUN_TEST(test_weekdays);
    RUN_TEST(test_fixed_holidays);
    RUN_TEST(test_floating_holidays);
    RUN_TEST(test_easter);
    RUN_TEST(test_two_holidays_on_one_day);
    RUN_TEST(test_moon_phases);
    return UNITY_END();
}
