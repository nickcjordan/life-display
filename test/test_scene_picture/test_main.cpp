#include <unity.h>
#include "util/ScenePicture.h"

static uint8_t scene[ScenePicture::TOTAL_BYTES + 1];

void setUp() {
    memset(scene, 0, sizeof(scene));
    const uint8_t header[] = {'L', 'D', 'S', 'C', 1, 0, 800 >> 8, 800 & 255, 0, 150, 0, 0};
    memcpy(scene, header, sizeof(header));
}
void tearDown() {}

void test_accepts_a_complete_scene() {
    TEST_ASSERT_EQUAL_INT(30012, (int)ScenePicture::TOTAL_BYTES);
    TEST_ASSERT_TRUE(ScenePicture::isValid(scene, ScenePicture::TOTAL_BYTES));
}

void test_rejects_the_wrong_length() {
    TEST_ASSERT_FALSE(ScenePicture::isValid(scene, ScenePicture::TOTAL_BYTES - 1));
    TEST_ASSERT_FALSE(ScenePicture::isValid(scene, ScenePicture::TOTAL_BYTES + 1));
    TEST_ASSERT_FALSE(ScenePicture::isValid(scene, 0));
    TEST_ASSERT_FALSE(ScenePicture::isValid(nullptr, ScenePicture::TOTAL_BYTES));
}

void test_rejects_another_format_version_or_size() {
    const int changed[] = {0, 4, 7, 9};
    for (int at : changed) {
        setUp();
        scene[at] ^= 0x02;
        TEST_ASSERT_FALSE(ScenePicture::isValid(scene, ScenePicture::TOTAL_BYTES));
    }
}

void test_reads_the_text_ink_and_finds_the_planes() {
    TEST_ASSERT_FALSE(ScenePicture::whiteText(scene));
    scene[5] = 1;
    TEST_ASSERT_TRUE(ScenePicture::whiteText(scene));
    TEST_ASSERT_EQUAL_INT(12, (int)(ScenePicture::blackPlane(scene) - scene));
    TEST_ASSERT_EQUAL_INT(15012, (int)(ScenePicture::redPlane(scene) - scene));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_accepts_a_complete_scene);
    RUN_TEST(test_rejects_the_wrong_length);
    RUN_TEST(test_rejects_another_format_version_or_size);
    RUN_TEST(test_reads_the_text_ink_and_finds_the_planes);
    return UNITY_END();
}
