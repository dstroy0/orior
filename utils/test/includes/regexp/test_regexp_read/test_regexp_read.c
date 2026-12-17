// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_regexp_read.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/regexp/regexp_read.c
//
// Its cases come from the first suite test_regexp.
//
// test_regexp.c: patterns: characters, classes and quantifiers, sticky matches with anchors and boundaries,
// alternation, groups, lookahead and laziness, backreferences and case, Unicode's properties under the u flag, refused
// syntax, a string of any length taken a pass at a time, and a pattern that goes too deep or runs away gives up. Each
// runs on the program's own thread, whose stack has room for more than a match may use
#include "includes/regexp/regexp.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static RegexpWorkState s_work_state;

static Regexp s_regexp;

// `source` with `flags` read: 1, or 0 where it is refused
static int pattern_read(const char *source, const char *flags)
{
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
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

void test_lookbehind_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<=a)b", ""));
}

void test_a_named_group_is_refused(void)
{
    TEST_ASSERT_FALSE(pattern_read("(?<name>a)", ""));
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
