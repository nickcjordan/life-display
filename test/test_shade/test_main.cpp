#include <unity.h>
#include "util/Shade.h"

void setUp() {}
void tearDown() {}

// Counts the inks a shade puts in one 4x4 tile starting at (x0, y0).
static void countTile(Shade::Mix mix, int16_t x0, int16_t y0, int& black, int& red, int& white) {
    black = red = white = 0;
    for (int16_t y = y0; y < y0 + 4; y++) {
        for (int16_t x = x0; x < x0 + 4; x++) {
            Shade::Ink ink = Shade::inkAt(mix, x, y);
            if (ink == Shade::BLACK) black++;
            else if (ink == Shade::RED) red++;
            else white++;
        }
    }
}

void test_every_tile_holds_exactly_the_parts_asked_for() {
    for (uint16_t n = 0; n < Shade::COUNT; n++) {
        Shade::Mix mix = Shade::nth(n);
        int black, red, white;
        countTile(mix, 0, 0, black, red, white);
        TEST_ASSERT_EQUAL_INT(mix.black, black);
        TEST_ASSERT_EQUAL_INT(mix.red, red);
        TEST_ASSERT_EQUAL_INT(16 - mix.black - mix.red, white);

        // The same holds for a tile that does not start on a multiple of four.
        countTile(mix, 801, 479, black, red, white);
        TEST_ASSERT_EQUAL_INT(mix.black, black);
        TEST_ASSERT_EQUAL_INT(mix.red, red);
    }
}

void test_plain_inks() {
    TEST_ASSERT_EQUAL_INT(Shade::WHITE, Shade::inkAt({0, 0}, 5, 9));
    TEST_ASSERT_EQUAL_INT(Shade::BLACK, Shade::inkAt({16, 0}, 5, 9));
    TEST_ASSERT_EQUAL_INT(Shade::RED, Shade::inkAt({0, 16}, 5, 9));
}

void test_a_stronger_shade_only_adds_ink() {
    // Going from 3/16 to 4/16 black keeps every pixel that was already black.
    for (int16_t y = 0; y < 4; y++) {
        for (int16_t x = 0; x < 4; x++) {
            if (Shade::inkAt({3, 0}, x, y) == Shade::BLACK) {
                TEST_ASSERT_EQUAL_INT(Shade::BLACK, Shade::inkAt({4, 0}, x, y));
            }
        }
    }
}

void test_half_black_is_a_checkerboard() {
    for (int16_t y = 0; y < 8; y++) {
        for (int16_t x = 0; x < 8; x++) {
            Shade::Ink expected = ((x + y) % 2 == 0) ? Shade::BLACK : Shade::WHITE;
            TEST_ASSERT_EQUAL_INT(expected, Shade::inkAt({8, 0}, x, y));
        }
    }
}

void test_the_palette_lists_every_shade_once() {
    bool seen[17][17] = {};
    for (uint16_t n = 0; n < Shade::COUNT; n++) {
        Shade::Mix mix = Shade::nth(n);
        TEST_ASSERT_TRUE(mix.black + mix.red <= 16);
        TEST_ASSERT_FALSE(seen[mix.black][mix.red]);
        seen[mix.black][mix.red] = true;
    }
    TEST_ASSERT_EQUAL_INT(0, Shade::nth(0).black);
    TEST_ASSERT_EQUAL_INT(16, Shade::nth(152).black);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_every_tile_holds_exactly_the_parts_asked_for);
    RUN_TEST(test_plain_inks);
    RUN_TEST(test_a_stronger_shade_only_adds_ink);
    RUN_TEST(test_half_black_is_a_checkerboard);
    RUN_TEST(test_the_palette_lists_every_shade_once);
    return UNITY_END();
}
