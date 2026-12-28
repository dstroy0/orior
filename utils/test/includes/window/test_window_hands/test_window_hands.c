// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_window_hands.c: the cases of the sources named below.
// Each function of the sources gets a case that shows what it does. The sources:
// deps/window/includes/window/pointer_words.c
// deps/window/includes/window/window_hands.c
//
// The caller here has no window. It reads the words, drives the pointer, and reads the inputs on the queue
#include "base/system_calls/system_calls.h"
#include "window/window_hands.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define WORDS(...)                                                                                                     \
    (const char *const[]){__VA_ARGS__}, (EMBED_SIZEOF(((const char *const[]){__VA_ARGS__})) / EMBED_SIZEOF(char *))

static PointerDrive s_drive;

void setUp(void)
{
    cli_unity_begun();
    window_hands.begin();
}

void tearDown(void)
{
}

// the words read, and the hand that they name driven with the pointer at 10, 20 and the control at 200, 100
static int driven(const char *const *words, unsigned long long count)
{
    if (!pointer_words_read(&(PointerWordsCfg){.drive = &s_drive, .words = words, .count = (unsigned int)count}))
    {
        return 0;
    }
    const unsigned int hand = (s_drive.hand != EMBED_NULL)
                                  ? EMBED_CALL(window_hands.named, WindowHandsCfg, .name = s_drive.hand, .make = 1)
                                  : 0u;
    EMBED_CALL(window_hands.verb, WindowHandsCfg, .hand = hand, .pointed = &s_drive);
    return EMBED_CALL(window_hands.drive, WindowHandsCfg, .hand = hand, .pointed = &s_drive, .x = 10, .y = 20,
                      .to_x = 200, .to_y = 100);
}

// the input `at` of the queue is of `type` at x, y for the pointer `hand`
static void assert_input(unsigned int at, unsigned int type, int x, int y, unsigned int hand)
{
    TEST_ASSERT_TRUE(at < window_hands.state()->driven_count);
    const Input *const input = &window_hands.state()->driven[at];
    TEST_ASSERT_EQUAL_UINT(type, input->type);
    TEST_ASSERT_EQUAL_INT(x, input->x);
    TEST_ASSERT_EQUAL_INT(y, input->y);
    TEST_ASSERT_EQUAL_UINT(hand, input->hand);
}

void test_a_click_goes_down_and_up_where_the_pointer_is(void)
{
    TEST_ASSERT_TRUE(driven(WORDS("30", "40")));
    TEST_ASSERT_TRUE(driven(WORDS("click")));
    TEST_ASSERT_EQUAL_UINT(3u, window_hands.state()->driven_count);
    assert_input(0u, INPUT_MOVED, 30, 40, 0u);
    assert_input(1u, INPUT_DOWN, 30, 40, 0u);
    assert_input(2u, INPUT_UP, 30, 40, 0u);
    TEST_ASSERT_TRUE(window_hands.state()->own);
}

void test_a_drag_goes_through_each_place(void)
{
    TEST_ASSERT_TRUE(driven(WORDS("--as", "robot", "drag", "1", "2", "3", "4")));
    TEST_ASSERT_EQUAL_UINT(4u, window_hands.state()->driven_count);
    assert_input(0u, INPUT_DOWN, 0, 0, 1u);
    assert_input(1u, INPUT_MOVED, 1, 2, 1u);
    assert_input(2u, INPUT_MOVED, 3, 4, 1u);
    assert_input(3u, INPUT_UP, 3, 4, 1u);
}

void test_a_glide_ends_at_its_control(void)
{
    TEST_ASSERT_TRUE(driven(WORDS("to", "menu", "Go", "To", "--speed", "4000")));
    TEST_ASSERT_EQUAL_STRING("Go To", s_drive.name);
    TEST_ASSERT_TRUE(window_hands.due_ms() != 0ULL);
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    while ((window_hands.due_ms() != 0ULL) && (clock_milliseconds() < until))
    {
        EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
        window_hands.glide();
    }
    TEST_ASSERT_EQUAL_UINT64(0ULL, window_hands.due_ms());
    assert_input(0u, INPUT_MOVED, 200, 100, 0u);
}

void test_the_words_of_no_pointer_are_refused(void)
{
    TEST_ASSERT_FALSE(driven(EMBED_NULL, 0ULL));
    TEST_ASSERT_FALSE(driven(WORDS("300")));
    TEST_ASSERT_FALSE(driven(WORDS("1", "2", "3", "4")));
    TEST_ASSERT_FALSE(driven(WORDS("drag", "1")));
    TEST_ASSERT_FALSE(driven(WORDS("wheel", "left")));
    TEST_ASSERT_FALSE(driven(WORDS("to", "menu")));
    TEST_ASSERT_EQUAL_UINT(0u, window_hands.state()->driven_count);
    int number = 0;
    TEST_ASSERT_FALSE(pointer_words_number("2147483648", &number));
    TEST_ASSERT_TRUE(pointer_words_number("2147483647", &number));
    TEST_ASSERT_EQUAL_INT(2147483647, number);
}

void test_a_hand_that_goes_off_is_free(void)
{
    TEST_ASSERT_TRUE(driven(WORDS("--as", "robot", "5", "6")));
    TEST_ASSERT_TRUE(EMBED_CALL(window_hands.track, WindowHandsCfg, .hand = 1u, .x = 5, .y = 6, .on = 1));
    TEST_ASSERT_TRUE(pointer_words_read(
        &(PointerWordsCfg){.drive = &s_drive, .words = (const char *const[]){"--as", "robot", "off"}, .count = 3u}));
    EMBED_CALL(window_hands.verb, WindowHandsCfg, .hand = 1u, .pointed = &s_drive);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(window_hands.named, WindowHandsCfg, .name = "robot"));
    TEST_ASSERT_FALSE(EMBED_CALL(window_hands.track, WindowHandsCfg, .hand = 1u, .on = 1));
}
