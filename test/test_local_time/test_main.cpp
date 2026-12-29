// Host-side tests for src/util/LocalTime.h. Run with: pio test -e native
#include <string.h>
#include <unity.h>
#include "util/LocalTime.h"

void setUp() {}
void tearDown() {}

// Converts and formats as "Jan 19 7:28 AM"; "(invalid)" if parsing fails.
static const char* local(const char* iso) {
    static char out[32];
    struct tm t;
    if (!LocalTime::fromIsoUtc(iso, t)) return "(invalid)";
    char date[12], clock[12];
    LocalTime::formatMonthDay(t, date, sizeof(date));
    LocalTime::formatClock(t, true, clock, sizeof(clock));
    snprintf(out, sizeof(out), "%s %s", date, clock);
    return out;
}

void test_winter_is_utc_minus_6() {
    TEST_ASSERT_EQUAL_STRING("Jan 19 7:28 AM", local("2026-01-19T13:28:38.000Z"));
}

void test_summer_is_utc_minus_5() {
    TEST_ASSERT_EQUAL_STRING("Jul 4 6:30 AM", local("2026-07-04T11:30:00Z"));
}

void test_clocks_spring_forward_on_second_sunday_of_march() {
    TEST_ASSERT_EQUAL_STRING("Mar 8 1:59 AM", local("2026-03-08T07:59:00Z"));
    TEST_ASSERT_EQUAL_STRING("Mar 8 3:00 AM", local("2026-03-08T08:00:00Z"));
}

void test_clocks_fall_back_on_first_sunday_of_november() {
    TEST_ASSERT_EQUAL_STRING("Nov 1 1:59 AM", local("2026-11-01T06:59:00Z"));
    TEST_ASSERT_EQUAL_STRING("Nov 1 1:00 AM", local("2026-11-01T07:00:00Z"));
}

void test_date_rolls_back_across_month_and_year() {
    TEST_ASSERT_EQUAL_STRING("Jan 31 9:15 PM", local("2026-02-01T03:15:00Z"));
    TEST_ASSERT_EQUAL_STRING("Dec 31 11:59 PM", local("2027-01-01T05:59:00Z"));
    TEST_ASSERT_EQUAL_STRING("Feb 29 8:00 PM", local("2028-03-01T02:00:00Z"));
}

void test_noon_and_midnight() {
    TEST_ASSERT_EQUAL_STRING("Jan 19 12:00 PM", local("2026-01-19T18:00:00Z"));
    TEST_ASSERT_EQUAL_STRING("Jan 19 12:05 AM", local("2026-01-19T06:05:00Z"));
}

void test_seconds_are_optional() {
    TEST_ASSERT_EQUAL_STRING("Jan 19 7:28 AM", local("2026-01-19T13:28"));
}

void test_clock_without_am_pm() {
    struct tm t;
    char clock[12];
    TEST_ASSERT_TRUE(LocalTime::fromIsoUtc("2026-01-20T00:07:00Z", t));
    LocalTime::formatClock(t, false, clock, sizeof(clock));
    TEST_ASSERT_EQUAL_STRING("6:07", clock);
}

void test_rejects_text_that_is_not_a_timestamp() {
    TEST_ASSERT_EQUAL_STRING("(invalid)", local(""));
    TEST_ASSERT_EQUAL_STRING("(invalid)", local("null"));
    TEST_ASSERT_EQUAL_STRING("(invalid)", local("2026-13-01T00:00:00Z"));
    TEST_ASSERT_EQUAL_STRING("(invalid)", local("2026-01-19 13:28:38"));
    TEST_ASSERT_EQUAL_STRING("(invalid)", local(nullptr));
}

int main() {
    LocalTime::begin();
    UNITY_BEGIN();
    RUN_TEST(test_winter_is_utc_minus_6);
    RUN_TEST(test_summer_is_utc_minus_5);
    RUN_TEST(test_clocks_spring_forward_on_second_sunday_of_march);
    RUN_TEST(test_clocks_fall_back_on_first_sunday_of_november);
    RUN_TEST(test_date_rolls_back_across_month_and_year);
    RUN_TEST(test_noon_and_midnight);
    RUN_TEST(test_seconds_are_optional);
    RUN_TEST(test_clock_without_am_pm);
    RUN_TEST(test_rejects_text_that_is_not_a_timestamp);
    return UNITY_END();
}
