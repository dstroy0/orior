// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_target_parse.cu: the folder of the rulesets and the search of a name list in target_parse.cu. The suite gives
// the environment and the part's folder itself, so that each test sets what the source reads.
#include "transpiler/rmc/target_parse_wrap.cu"
#include "unity.h"

#define TARGET_PARSE_TEST_TO_TERMINATOR (~(embed_word)0)

// the value of CYCLE_RULESETS that the environment gives, empty where the process has none
static char s_environment[64];
// the folder that the part names, and 0 where the part refuses
static const char *s_part_folder;

unsigned long long platform_environment(const char *name, char *out, unsigned long long capacity)
{
    (void)name;
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_environment, .cap = EMBED_SIZEOF(s_environment));
    if ((length == 0u) || (length >= capacity))
    {
        return 0ULL;
    }
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = s_environment, .cap = (embed_word)capacity, .dst = out);
    return length;
}

int ruleset_part_folder(char *folder, embed_word bytes)
{
    if (s_part_folder == EMBED_NULL)
    {
        return 0;
    }
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_part_folder, .cap = TARGET_PARSE_TEST_TO_TERMINATOR);
    return (length < bytes) &&
           (EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = s_part_folder, .cap = bytes, .dst = folder) == length);
}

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
    s_environment[0] = '\0';
    s_part_folder = "D:/part/rulesets";
}

void tearDown(void)
{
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
    char folder[64];
    TEST_ASSERT_EQUAL_INT(1, ruleset_folder(folder, EMBED_SIZEOF(folder)));
    TEST_ASSERT_TRUE(folder_is(folder, "D:/part/rulesets"));
}

void test_the_folder_the_environment_names_comes_before_the_parts(void)
{
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = "E:/mine", .cap = EMBED_SIZEOF(s_environment),
                     .dst = s_environment);
    char folder[64];
    TEST_ASSERT_EQUAL_INT(1, ruleset_folder(folder, EMBED_SIZEOF(folder)));
    TEST_ASSERT_TRUE(folder_is(folder, "E:/mine"));
}

void test_a_named_folder_that_does_not_fit_is_refused(void)
{
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = "E:/mine", .cap = EMBED_SIZEOF(s_environment),
                     .dst = s_environment);
    char folder[7];
    TEST_ASSERT_EQUAL_INT(0, ruleset_folder(folder, EMBED_SIZEOF(folder)));
}

void test_the_folder_is_refused_where_the_part_names_none(void)
{
    s_part_folder = EMBED_NULL;
    char folder[64];
    TEST_ASSERT_EQUAL_INT(0, ruleset_folder(folder, EMBED_SIZEOF(folder)));
}
