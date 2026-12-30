// Host-side tests for src/input/ButtonLogic.h. Run with: pio test -e native
#include <unity.h>
#include "input/ButtonLogic.h"

void setUp() {}
void tearDown() {}

// Feeds the same reading `count` times and returns how many presses came out.
static int feed(Debouncer& button, bool pressed, int count) {
    int presses = 0;
    for (int i = 0; i < count; i++) {
        if (button.reading(pressed)) presses++;
    }
    return presses;
}

// A button that has been seen released, ready to be pressed.
static Debouncer releasedButton() {
    Debouncer button;
    feed(button, false, Debouncer::READINGS_NEEDED);
    return button;
}

void test_a_steady_press_counts_once() {
    Debouncer button = releasedButton();
    TEST_ASSERT_EQUAL_INT(1, feed(button, true, 200));
}

void test_a_press_counts_on_the_fourth_reading() {
    Debouncer button = releasedButton();
    TEST_ASSERT_EQUAL_INT(0, feed(button, true, Debouncer::READINGS_NEEDED - 1));
    TEST_ASSERT_TRUE(button.reading(true));
}

void test_a_short_glitch_is_not_a_press() {
    Debouncer button = releasedButton();
    for (int i = 0; i < 50; i++) {
        TEST_ASSERT_EQUAL_INT(0, feed(button, true, Debouncer::READINGS_NEEDED - 1));
        TEST_ASSERT_EQUAL_INT(0, feed(button, false, 1));
    }
}

void test_contact_bounce_gives_one_press() {
    Debouncer button = releasedButton();
    int presses = 0;
    // Bounces on the way down, a steady hold, bounces on the way up.
    const bool readings[] = {true, false, true, true, false, true, true, true, true, true, true,
                             false, true, false, false, true, false, false, false, false, false};
    for (bool reading : readings) {
        if (button.reading(reading)) presses++;
    }
    TEST_ASSERT_EQUAL_INT(1, presses);
}

void test_each_press_needs_a_release_first() {
    Debouncer button = releasedButton();
    TEST_ASSERT_EQUAL_INT(1, feed(button, true, 20));
    TEST_ASSERT_EQUAL_INT(0, feed(button, false, 20));
    TEST_ASSERT_EQUAL_INT(1, feed(button, true, 20));
}

void test_a_pin_that_is_low_from_power_on_is_not_a_press() {
    Debouncer button;
    TEST_ASSERT_EQUAL_INT(0, feed(button, true, 1000));
    // Once it has been released it works normally.
    TEST_ASSERT_EQUAL_INT(0, feed(button, false, 20));
    TEST_ASSERT_EQUAL_INT(1, feed(button, true, 20));
}

void test_a_button_for_another_view_switches_to_it() {
    TEST_ASSERT_EQUAL_INT(ButtonLogic::SHOW_VIEW, ButtonLogic::actionFor(false, false));
    // Also when pressed during a redraw: the last button pressed wins.
    TEST_ASSERT_EQUAL_INT(ButtonLogic::SHOW_VIEW, ButtonLogic::actionFor(false, true));
}

void test_the_button_for_the_view_on_screen_turns_the_page_or_refreshes() {
    TEST_ASSERT_EQUAL_INT(ButtonLogic::TURN_PAGE_OR_REFRESH, ButtonLogic::actionFor(true, false));
}

void test_pressing_again_during_a_redraw_does_nothing() {
    TEST_ASSERT_EQUAL_INT(ButtonLogic::IGNORE, ButtonLogic::actionFor(true, true));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_a_steady_press_counts_once);
    RUN_TEST(test_a_press_counts_on_the_fourth_reading);
    RUN_TEST(test_a_short_glitch_is_not_a_press);
    RUN_TEST(test_contact_bounce_gives_one_press);
    RUN_TEST(test_each_press_needs_a_release_first);
    RUN_TEST(test_a_pin_that_is_low_from_power_on_is_not_a_press);
    RUN_TEST(test_a_button_for_another_view_switches_to_it);
    RUN_TEST(test_the_button_for_the_view_on_screen_turns_the_page_or_refreshes);
    RUN_TEST(test_pressing_again_during_a_redraw_does_nothing);
    return UNITY_END();
}
