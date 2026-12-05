// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tests_pane.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/tests/tests_pane.c
//
// Its cases come from the first suite test_testing.
//
// test_testing.c: tests are found as pytest and unittest find them, a tree's configuration sets pytest's rules, and a
// tree is searched for its tests
#include "ui/cli/src/tests/testing.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliTestRules s_rules;

static char s_ids[4096];

static VerbaLinea s_found = {s_ids, sizeof(s_ids), 0ULL};

static unsigned int s_count;

// the found tests cleared
static void found_cleared(void)
{
    s_found.at = 0ULL;
    s_count = 0u;
}

void setUp(void)
{
    cli_unity_begun();
    found_cleared();
    EMBED_CALL(cli_testing_rules.test_rules_own, CliTestingRulesCfg, .rules = &s_rules);
}

void tearDown(void)
{
}

void test_a_runs_spread_over_the_cores_is_set_and_saved(void)
{
    char home[CLI_PATH_MAX_LEN];
    cli_unity_folder("testing_home", home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home));
    EMBED_CALL(cli_tests_pane.parallel_set, CliTestsPaneCfg, .on = 1);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .on = 0));
    EMBED_CALL(cli_tests_pane.parallel_set, CliTestsPaneCfg, .on = 0);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .on = 0));
}
