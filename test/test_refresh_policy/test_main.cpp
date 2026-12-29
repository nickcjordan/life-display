// Host-side tests for src/util/RefreshPolicy.h and src/util/Clock.h.
// Run with: pio test -e native
#include <stdint.h>
#include <string.h>
#include <unity.h>
#include "util/Clock.h"
#include "util/LocalTime.h"
#include "util/RefreshPolicy.h"

void setUp() {}
void tearDown() {}

static const unsigned long MINUTE = 60UL * 1000UL;
static const unsigned long HOUR = 60UL * MINUTE;

// --- Quiet hours -----------------------------------------------------------

void test_quiet_hours_cross_midnight() {
    TEST_ASSERT_FALSE(RefreshPolicy::inQuietHours(22, 23, 6));
    TEST_ASSERT_TRUE(RefreshPolicy::inQuietHours(23, 23, 6));
    TEST_ASSERT_TRUE(RefreshPolicy::inQuietHours(0, 23, 6));
    TEST_ASSERT_TRUE(RefreshPolicy::inQuietHours(5, 23, 6));
    TEST_ASSERT_FALSE(RefreshPolicy::inQuietHours(6, 23, 6));
    TEST_ASSERT_FALSE(RefreshPolicy::inQuietHours(12, 23, 6));
}

void test_quiet_hours_within_one_day() {
    TEST_ASSERT_FALSE(RefreshPolicy::inQuietHours(0, 1, 5));
    TEST_ASSERT_TRUE(RefreshPolicy::inQuietHours(1, 1, 5));
    TEST_ASSERT_TRUE(RefreshPolicy::inQuietHours(4, 1, 5));
    TEST_ASSERT_FALSE(RefreshPolicy::inQuietHours(5, 1, 5));
}

void test_equal_start_and_end_turns_quiet_hours_off() {
    for (int hour = 0; hour < 24; hour++) {
        TEST_ASSERT_FALSE(RefreshPolicy::inQuietHours(hour, 0, 0));
        TEST_ASSERT_FALSE(RefreshPolicy::inQuietHours(hour, 23, 23));
    }
}

void test_time_until_quiet_hours_end() {
    // 11:00:00 PM to 6 AM is seven hours.
    TEST_ASSERT_EQUAL_UINT32(7 * HOUR, RefreshPolicy::msUntilQuietEnds(23, 0, 0, 23, 6));
    // 5:59:30 AM to 6 AM is thirty seconds.
    TEST_ASSERT_EQUAL_UINT32(30 * 1000UL, RefreshPolicy::msUntilQuietEnds(5, 59, 30, 23, 6));
    // 2:15 AM to 6 AM.
    TEST_ASSERT_EQUAL_UINT32(3 * HOUR + 45 * MINUTE, RefreshPolicy::msUntilQuietEnds(2, 15, 0, 23, 6));
    // Not a quiet hour.
    TEST_ASSERT_EQUAL_UINT32(0, RefreshPolicy::msUntilQuietEnds(6, 0, 0, 23, 6));
    TEST_ASSERT_EQUAL_UINT32(0, RefreshPolicy::msUntilQuietEnds(14, 30, 0, 23, 6));
    // Turned off.
    TEST_ASSERT_EQUAL_UINT32(0, RefreshPolicy::msUntilQuietEnds(3, 0, 0, 0, 0));
}

// --- Out-of-date data ------------------------------------------------------

void test_data_is_out_of_date_after_two_missed_refreshes() {
    TEST_ASSERT_EQUAL_UINT32(60 * MINUTE, RefreshPolicy::staleAfterMs(30 * MINUTE));
    TEST_ASSERT_EQUAL_UINT32(2 * HOUR, RefreshPolicy::staleAfterMs(HOUR));
}

void test_out_of_date_threshold_is_never_under_15_minutes() {
    TEST_ASSERT_EQUAL_UINT32(15 * MINUTE, RefreshPolicy::staleAfterMs(5 * MINUTE));
}

static const char* notice(const char* lastGoodIso, const char* nowIso) {
    static char out[48];
    struct tm lastGood, now;
    if (!LocalTime::fromIsoUtc(lastGoodIso, lastGood) || !LocalTime::fromIsoUtc(nowIso, now)) return "(invalid)";
    RefreshPolicy::formatStaleNotice(lastGood, now, out, sizeof(out));
    return out;
}

void test_notice_gives_the_time_of_the_last_good_data() {
    TEST_ASSERT_EQUAL_STRING("No update since 2:01 PM", notice("2026-12-29T20:01:00Z", "2026-12-29T22:30:00Z"));
}

void test_notice_adds_the_date_when_it_was_another_day() {
    TEST_ASSERT_EQUAL_STRING("No update since Dec 28, 9:15 PM", notice("2026-12-29T03:15:00Z", "2026-12-29T14:00:00Z"));
}

// --- Whether to redraw -----------------------------------------------------

void test_button_press_always_redraws() {
    TEST_ASSERT_TRUE(RefreshPolicy::shouldRedraw(false, true, false, false, 0));
    TEST_ASSERT_TRUE(RefreshPolicy::shouldRedraw(false, false, false, false, 0));
}

void test_automatic_refresh_redraws_when_content_changed() {
    TEST_ASSERT_TRUE(RefreshPolicy::shouldRedraw(true, true, false, true, MINUTE));
}

void test_automatic_refresh_skips_unchanged_content() {
    TEST_ASSERT_FALSE(RefreshPolicy::shouldRedraw(true, true, false, false, 30 * MINUTE));
}

void test_unchanged_screen_is_still_redrawn_after_two_hours() {
    TEST_ASSERT_FALSE(RefreshPolicy::shouldRedraw(true, true, false, false, 2 * HOUR - 1));
    TEST_ASSERT_TRUE(RefreshPolicy::shouldRedraw(true, true, false, false, 2 * HOUR));
}

void test_failed_automatic_refresh_keeps_the_screen() {
    TEST_ASSERT_FALSE(RefreshPolicy::shouldRedraw(true, false, false, true, 3 * HOUR));
}

void test_notice_appearing_or_clearing_redraws() {
    TEST_ASSERT_TRUE(RefreshPolicy::shouldRedraw(true, false, true, false, MINUTE));
    TEST_ASSERT_TRUE(RefreshPolicy::shouldRedraw(true, true, true, false, MINUTE));
}

// --- Clock -----------------------------------------------------------------

void test_clock_is_unknown_until_set() {
    Clock::state().known = false;
    TEST_ASSERT_EQUAL_INT32(0, (int32_t)Clock::now(5000));
}

void test_clock_counts_on_from_the_last_sync() {
    Clock::sync(1798581660, 10000);   // 2026-12-29T22:01:00Z
    TEST_ASSERT_EQUAL_INT32(1798581660, (int32_t)Clock::now(10000));
    TEST_ASSERT_EQUAL_INT32(1798581660 + 90, (int32_t)Clock::now(100000));
}

void test_clock_survives_millis_wrapping() {
    // Synced 5 seconds before millis() wraps; read 10 seconds after.
    Clock::sync(1000000, (uint32_t)0xFFFFFFFFUL - 4999U);
    TEST_ASSERT_EQUAL_INT32(1000015, (int32_t)Clock::now(10000U));
}

void test_epoch_from_iso_timestamp() {
    time_t epoch = 0;
    TEST_ASSERT_TRUE(LocalTime::epochFromIsoUtc("2026-12-29T22:01:00.000Z", epoch));
    TEST_ASSERT_EQUAL_INT32(1798581660, (int32_t)epoch);
    TEST_ASSERT_FALSE(LocalTime::epochFromIsoUtc("not a date", epoch));
    TEST_ASSERT_FALSE(LocalTime::epochFromIsoUtc(nullptr, epoch));
}

int main(int, char**) {
    LocalTime::begin();
    UNITY_BEGIN();
    RUN_TEST(test_quiet_hours_cross_midnight);
    RUN_TEST(test_quiet_hours_within_one_day);
    RUN_TEST(test_equal_start_and_end_turns_quiet_hours_off);
    RUN_TEST(test_time_until_quiet_hours_end);
    RUN_TEST(test_data_is_out_of_date_after_two_missed_refreshes);
    RUN_TEST(test_out_of_date_threshold_is_never_under_15_minutes);
    RUN_TEST(test_notice_gives_the_time_of_the_last_good_data);
    RUN_TEST(test_notice_adds_the_date_when_it_was_another_day);
    RUN_TEST(test_button_press_always_redraws);
    RUN_TEST(test_automatic_refresh_redraws_when_content_changed);
    RUN_TEST(test_automatic_refresh_skips_unchanged_content);
    RUN_TEST(test_unchanged_screen_is_still_redrawn_after_two_hours);
    RUN_TEST(test_failed_automatic_refresh_keeps_the_screen);
    RUN_TEST(test_notice_appearing_or_clearing_redraws);
    RUN_TEST(test_clock_is_unknown_until_set);
    RUN_TEST(test_clock_counts_on_from_the_last_sync);
    RUN_TEST(test_clock_survives_millis_wrapping);
    RUN_TEST(test_epoch_from_iso_timestamp);
    return UNITY_END();
}
