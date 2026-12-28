// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_regexp_read.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/text/regexp/regexp_read.c
//
// The cases are characters, classes and quantifiers, anchors and boundaries, alternation, groups and their names. Then
// come lookahead and lookbehind, laziness, backreferences, case, and the properties of Unicode under the u flag. The
// last are the syntax that the reader refuses, a string of any length, and a pattern that goes too deep. Each case runs
// on the thread of the program, whose stack has room for more than a match can use
#include "text/regexp/regexp.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static RegexpWorkState s_work_state;

static Regexp s_regexp;

// `source` with `flags` read: 1, or 0 where the reader refuses it
static int pattern_read(const char *source, const char *flags)
{
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = &s_regexp, .work_state = &s_work_state);
    return EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = &s_regexp, .source = source, .flags = flags,
                      .err_msg = &err_msg);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_lookbehind_reads(void)
{
    TEST_ASSERT_TRUE(pattern_read("(?<=a)b(?<!c)", ""));
    TEST_ASSERT_EQUAL_UINT(0u, s_regexp.groups);
}

void test_an_unclosed_lookbehind_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<=a", ""));
}

void test_a_quantifier_after_a_lookbehind_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<=a)*b", ""));
}

void test_a_named_group_reads_in_each_form(void)
{
    TEST_ASSERT_TRUE(pattern_read("(?<name>a)(?P<other>b)(?'last_1'c)", ""));
    TEST_ASSERT_EQUAL_UINT(3u, s_regexp.groups);
}

void test_a_group_with_no_name_or_a_wrong_one_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<>a)", ""));
    TEST_ASSERT_FALSE(pattern_read("(?<1a>a)", ""));
    TEST_ASSERT_FALSE(pattern_read("(?<a-b>a)", ""));
    TEST_ASSERT_FALSE(pattern_read("(?<name", ""));
    TEST_ASSERT_FALSE(pattern_read("(?P(a)", ""));
}

void test_two_groups_of_one_name_are_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<name>a)(?<name>b)", ""));
    TEST_ASSERT_TRUE(pattern_read("(?<name>a)(?<name2>b)", ""));
}

void test_a_backreference_to_a_name_of_no_group_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<name>a)\\k<nam>", ""));
}

void test_a_property_not_read_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("\\p{Script=Greek}", "u"));
}

void test_an_unclosed_group_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(a", ""));
}

void test_an_unopened_group_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("a)", ""));
}

void test_a_quantifier_of_nothing_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("*a", ""));
}
