// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cycle_compile_toolchain.cu: the settings that the compile of a cycle reads from the environment, and the head of
// its source. The suite also holds the hash of a source to the published values of FNV-1a. Then come the cells that an
// image and a source go into.
#include "engine/analysis/cycle/cycle_compile_toolchain_wrap.cu"
#include "unity.h"

#define TOOLCHAIN_TEST_NAME "CYCLE_TOOLCHAIN_TEST"
#define TOOLCHAIN_TEST_OTHERWISE 77ULL
#define TOOLCHAIN_TEST_TEXT_BYTES (1ULL << 20u)

static PlatformText s_text;

// the setting of the test in the environment
static void named(const char *value)
{
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(TOOLCHAIN_TEST_NAME, value));
}

// 1 where the text of the test holds `part`
static int text_holds(const char *part)
{
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = platform_text_bytes(&s_text),
                      .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = part,
                      .other_cap = PLATFORM_TEXT_TO_TERMINATOR) != EMBED_NULL;
}

void setUp(void)
{
    named("");
    platform_text_begun(&s_text, TOOLCHAIN_TEST_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
}

void tearDown(void)
{
    platform_text_ended(&s_text);
    (void)platform_environment_set(TOOLCHAIN_TEST_NAME, "");
}

void test_a_setting_is_on_where_its_value_starts_with_one(void)
{
    TEST_ASSERT_EQUAL_INT(0, cycle_environment_set(TOOLCHAIN_TEST_NAME));
    named("1");
    TEST_ASSERT_EQUAL_INT(1, cycle_environment_set(TOOLCHAIN_TEST_NAME));
    named("0");
    TEST_ASSERT_EQUAL_INT(0, cycle_environment_set(TOOLCHAIN_TEST_NAME));
}

void test_a_whole_number_of_microseconds_is_read(void)
{
    named("250");
    TEST_ASSERT_EQUAL_UINT64(250ULL, cycle_environment_microseconds(TOOLCHAIN_TEST_NAME, TOOLCHAIN_TEST_OTHERWISE));
    named("0");
    TEST_ASSERT_EQUAL_UINT64(0ULL, cycle_environment_microseconds(TOOLCHAIN_TEST_NAME, TOOLCHAIN_TEST_OTHERWISE));
}

void test_a_value_that_is_no_whole_number_gives_the_other_count(void)
{
    static const char *const values[] = {"", "fast", "-5", "12us", "1.5"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(values) / EMBED_SIZEOF(values[0])); at += 1u)
    {
        named(values[at]);
        TEST_ASSERT_EQUAL_UINT64_MESSAGE(TOOLCHAIN_TEST_OTHERWISE,
                                         cycle_environment_microseconds(TOOLCHAIN_TEST_NAME, TOOLCHAIN_TEST_OTHERWISE),
                                         values[at]);
    }
}

void test_the_head_of_a_source_names_the_device_and_the_link(void)
{
    cycle_target_source(8, 6, 1, &s_text);
    TEST_ASSERT_TRUE(text_holds("// a record program's lane, for sm_86, NVRTC "));
    TEST_ASSERT_TRUE(text_holds(", as LTO-IR\n"));
    TEST_ASSERT_FALSE(text_holds("relocatable cubin\n"));
}

void test_a_source_with_no_lto_names_the_relocatable_cubin(void)
{
    cycle_target_source(7, 5, 0, &s_text);
    TEST_ASSERT_TRUE(text_holds("for sm_75, "));
    TEST_ASSERT_TRUE(text_holds(", as relocatable cubin\n"));
}

void test_the_prelude_follows_the_head(void)
{
    cycle_target_source(8, 6, 0, &s_text);
    TEST_ASSERT_TRUE(text_holds(cycle_prelude()));
}

void test_the_hash_is_fnv_1a(void)
{
    TEST_ASSERT_EQUAL_HEX64(0xCBF29CE484222325ULL, cycle_source_hash("", 0ULL));
    TEST_ASSERT_EQUAL_HEX64(0xAF63DC4C8601EC8CULL, cycle_source_hash("a", 1ULL));
    TEST_ASSERT_EQUAL_HEX64(0x85944171F73967E8ULL, cycle_source_hash("foobar", 6ULL));
}

void test_the_hash_reads_the_bytes_of_its_length_alone(void)
{
    TEST_ASSERT_EQUAL_HEX64(cycle_source_hash("foo", 3ULL), cycle_source_hash("foobar", 3ULL));
}

void test_an_image_holds_its_bytes_and_a_zero_after_them(void)
{
    static const unsigned char bytes[4] = {0x7Fu, 0x45u, 0x00u, 0xFFu};
    CycleImage image = {};
    TEST_ASSERT_EQUAL_INT(1, cycle_image_taken(&image, bytes, 4ULL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, image.count);
    TEST_ASSERT_EQUAL_MEMORY(bytes, image.bytes, 4u);
    TEST_ASSERT_EQUAL_UINT8(0u, image.bytes[4]);
    cycle_image_ended(&image);
    TEST_ASSERT_NULL(image.bytes);
    TEST_ASSERT_EQUAL_UINT64(0ULL, image.count);
}

void test_a_source_cell_holds_its_text_and_a_terminator(void)
{
    static const char source[] = "lane";
    char read[5] = {'x', 'x', 'x', 'x', 'x'};
    const void *const cell = cycle_source_cell(source, 4ULL);
    TEST_ASSERT_NOT_NULL(cell);
    TEST_ASSERT_TRUE(platform_movable_read(cell, 0ULL, read, 5ULL) != 0);
    platform_movable_released(cell, platform_place_g_program_owner);
    TEST_ASSERT_EQUAL_STRING(source, read);
}
