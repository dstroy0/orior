// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_scripts_calls.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/scripts/scripts_calls.c
//
// The source compiles here. Thus a case reads the tree that a call of a script plugin runs on, as a call reads it
#include "ui/cli/src/scripts/scripts.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#include "ui/cli/src/scripts/scripts_calls.c"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = NULL});
}

// the tree that a call reads into `tree`: 1, or 0 where it has none
static int tree_read(char *tree)
{
    ScriptsCallsJob read = {NULL, tree, 0u, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_calls_jobs, calls_tree_job, &read);
    return read.result;
}

void test_a_call_runs_on_the_tree_set_and_on_none_where_none_is_set_or_the_root_does_not_fit(void)
{
    char tree[CLI_PATH_MAX_LEN];
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = "/srv/tree"});
    TEST_ASSERT_TRUE(tree_read(tree));
    TEST_ASSERT_EQUAL_STRING("/srv/tree", tree);
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = NULL});
    TEST_ASSERT_FALSE(tree_read(tree));
    // a root past the room of a path, which a copy would cut to another folder
    static char s_long[CLI_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'f', .bytes = sizeof(s_long) - 1u});
    s_long[0] = '/';
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = s_long});
    TEST_ASSERT_FALSE(tree_read(tree));
}
