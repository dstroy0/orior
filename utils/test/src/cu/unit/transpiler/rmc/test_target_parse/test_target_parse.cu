// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_target_parse.cu: the folder of the rulesets and the search of a name list in target_parse.cu. Each test sets
// CYCLE_RULESETS through the platform. The tests compare the folder of the part with the answer of ruleset_part_folder.
#include "transpiler/rmc/target_parse_wrap.cu"
#include "unity.h"

#define TARGET_PARSE_TEST_TO_TERMINATOR (~(embed_word)0)

static const RulesetName s_names[] = {{"add", 2u}, {"sub", 2u}, {"addr", 1u}, {"neg", 1u}, {"sub", 3u}};
static const unsigned int s_name_count = (unsigned int)(sizeof(s_names) / sizeof(s_names[0]));

// 1 where `folder` holds exactly `text`
static int folder_is(const char *folder, const char *text)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = folder, .cap = TARGET_PARSE_TEST_TO_TERMINATOR, .other = text,
                      .other_cap = TARGET_PARSE_TEST_TO_TERMINATOR, .ci = EMBED_FALSE) != 0;
}

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("CYCLE_RULESETS", ""));
}

void tearDown(void)
{
    (void)platform_environment_set("CYCLE_RULESETS", "");
}

void test_a_whole_name_is_found_at_its_place(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, ruleset_find(s_names, s_name_count, "add"));
    TEST_ASSERT_EQUAL_UINT(3u, ruleset_find(s_names, s_name_count, "neg"));
}

void test_a_name_that_only_starts_another_is_not_that_other(void)
{
    TEST_ASSERT_EQUAL_UINT(2u, ruleset_find(s_names, s_name_count, "addr"));
    TEST_ASSERT_EQUAL_UINT(s_name_count, ruleset_find(s_names, s_name_count, "ad"));
}

void test_a_name_not_in_the_list_answers_the_count(void)
{
    TEST_ASSERT_EQUAL_UINT(s_name_count, ruleset_find(s_names, s_name_count, "mul"));
    TEST_ASSERT_EQUAL_UINT(s_name_count, ruleset_find(s_names, s_name_count, ""));
    TEST_ASSERT_EQUAL_UINT(0u, ruleset_find(s_names, 0u, "add"));
}

void test_a_name_in_the_list_twice_answers_its_last_place(void)
{
    TEST_ASSERT_EQUAL_UINT(4u, ruleset_find(s_names, s_name_count, "sub"));
}

void test_a_span_is_matched_by_its_length_alone(void)
{
    static const char line[] = "addr r1, r2";
    TEST_ASSERT_EQUAL_UINT(0u, ruleset_find_span(s_names, s_name_count, line, 3u));
    TEST_ASSERT_EQUAL_UINT(2u, ruleset_find_span(s_names, s_name_count, line, 4u));
    TEST_ASSERT_EQUAL_UINT(s_name_count, ruleset_find_span(s_names, s_name_count, line, 5u));
}

void test_the_folder_is_the_parts_where_the_environment_names_none(void)
{
    char folder[PLATFORM_PATH_BYTES];
    char part[PLATFORM_PATH_BYTES];
    const int named = ruleset_folder(folder, EMBED_SIZEOF(folder));
    TEST_ASSERT_EQUAL_INT(ruleset_part_folder(part, EMBED_SIZEOF(part)), named);
    if (named != 0)
    {
        TEST_ASSERT_TRUE(folder_is(folder, part));
    }
}

void test_the_folder_the_environment_names_comes_before_the_parts(void)
{
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("CYCLE_RULESETS", "E:/mine"));
    char folder[PLATFORM_PATH_BYTES];
    TEST_ASSERT_EQUAL_INT(1, ruleset_folder(folder, EMBED_SIZEOF(folder)));
    TEST_ASSERT_TRUE(folder_is(folder, "E:/mine"));
}

void test_a_named_folder_that_does_not_fit_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("CYCLE_RULESETS", "E:/mine"));
    char folder[7];
    TEST_ASSERT_EQUAL_INT(0, ruleset_folder(folder, EMBED_SIZEOF(folder)));
}
