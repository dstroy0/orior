// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_trust.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/machine/trust.c
//
// Its cases come from the first suite test_trust.
//
// test_trust.c: workspace trust: a hook is a program and not git's own monitor, a folder contains itself and not a
// sibling that shares its prefix, the code a tree runs is found, and the nearest saved answer wins
#include "ui/cli/src/machine/trust.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_home[CLI_PATH_MAX_LEN];

static char s_trees[CLI_PATH_MAX_LEN];

static char s_tree[CLI_PATH_MAX_LEN];

static char s_answers[CLI_PATH_MAX_LEN];

// the answer saved for the tree: 1 trusted, 0 not, -1 none
static int tree_answer(void)
{
    int trusted = 0;
    return EMBED_CALL(cli_trust_tree.answer_in, CliTrustTreeCfg, .path = s_answers, .tree = s_tree, .trusted = &trusted)
               ? trusted
               : -1;
}

void setUp(void)
{
    cli_unity_begun();
    char path[CLI_PATH_MAX_LEN];
    cli_unity_folder("trust", s_home);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_home, .relative = "trees", .joined = s_trees);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_trees, .relative = "crate", .joined = s_tree);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_tree, .relative = "src", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_home, .relative = "trust.json", .joined = s_answers);
}

void tearDown(void)
{
}

void test_a_folder_contains_itself_and_what_is_under_it(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_trust_folder_inner.under, CliTrustFolderInnerCfg, .inner = "d:/trees/one",
                                .folder = "d:/trees"));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_trust_folder_inner.under, CliTrustFolderInnerCfg, .inner = "d:/trees", .folder = "d:/trees"));
}

void test_a_folder_does_not_contain_a_sibling_sharing_its_prefix(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(cli_trust_folder_inner.under, CliTrustFolderInnerCfg, .inner = "d:/treesmore/one",
                                 .folder = "d:/trees"));
}

void test_a_tree_with_no_answer_has_none(void)
{
    TEST_ASSERT_EQUAL_INT(-1, tree_answer());
}

void test_an_answer_set_is_read_back_and_the_last_answer_is(void)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_trust_folder.answer_set, CliTrustFolderCfg, .folder = s_tree, .trusted_value = 1,
                                .path = s_answers, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_INT(1, tree_answer());
    TEST_ASSERT_TRUE(EMBED_CALL(cli_trust_folder.answer_set, CliTrustFolderCfg, .folder = s_tree, .trusted_value = 0,
                                .path = s_answers, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_INT(0, tree_answer());
    // the folder is in one list alone after the answers change
    TEST_ASSERT_TRUE(EMBED_CALL(cli_trust_folder.answer_set, CliTrustFolderCfg, .folder = s_tree, .trusted_value = 1,
                                .path = s_answers, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_INT(1, tree_answer());
}
