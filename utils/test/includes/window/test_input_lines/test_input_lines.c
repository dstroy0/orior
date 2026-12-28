// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_input_lines.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/window/includes/window/input_lines.c
#include "window/input_lines.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_text[256];

static char s_out[64];

static InputLine s_line;

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the first line of the `size` bytes of `text` read into `capacity` bytes: the bytes to the next line
static unsigned long long line_read(const char *text, unsigned long long size, unsigned long long capacity)
{
    return input_line_read(
        &(InputLineCfg){.text = text, .size = size, .out = s_out, .capacity = capacity, .line = &s_line});
}

void test_an_input_written_reads_back(void)
{
    static const char s_typed[] = "a\\b\nc";
    VerbaLinea put = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    input_line_put(
        &(InputLineCfg){.put = &put, .type = INPUT_LINE_TEXT, .text = s_typed, .size = EMBED_SIZEOF(s_typed) - 1u});
    input_line_put(&(InputLineCfg){.put = &put, .type = INPUT_LINE_KEY, .text = "Enter", .size = 5ULL});
    const unsigned long long size = mmgr_line_finish(&put);
    TEST_ASSERT_EQUAL_STRING("text a\\\\b\\nc\nkey Enter\n", s_text);
    const unsigned long long next = line_read(s_text, size, EMBED_SIZEOF(s_out));
    TEST_ASSERT_EQUAL_UINT(INPUT_LINE_TEXT, s_line.type);
    TEST_ASSERT_EQUAL_UINT64(EMBED_SIZEOF(s_typed) - 1u, s_line.length);
    TEST_ASSERT_EQUAL_STRING(s_typed, s_out);
    TEST_ASSERT_EQUAL_UINT64(size, next + line_read(s_text + next, size - next, EMBED_SIZEOF(s_out)));
    TEST_ASSERT_EQUAL_UINT(INPUT_LINE_KEY, s_line.type);
    TEST_ASSERT_EQUAL_STRING("Enter", s_out);
}

void test_a_line_of_no_type_is_passed(void)
{
    TEST_ASSERT_EQUAL_UINT64(6ULL, line_read("wheel\nkey A\n", 12ULL, EMBED_SIZEOF(s_out)));
    TEST_ASSERT_EQUAL_UINT(INPUT_LINE_NONE, s_line.type);
    TEST_ASSERT_EQUAL_UINT64(1ULL, line_read("\nkey A\n", 7ULL, EMBED_SIZEOF(s_out)));
    TEST_ASSERT_EQUAL_UINT(INPUT_LINE_NONE, s_line.type);
}

void test_a_line_past_the_room_is_of_no_type(void)
{
    (void)line_read("text abcd\n", 10ULL, 4ULL);
    TEST_ASSERT_EQUAL_UINT(INPUT_LINE_NONE, s_line.type);
    (void)line_read("text abcd\n", 10ULL, 5ULL);
    TEST_ASSERT_EQUAL_UINT(INPUT_LINE_TEXT, s_line.type);
    TEST_ASSERT_EQUAL_STRING("abcd", s_out);
}
