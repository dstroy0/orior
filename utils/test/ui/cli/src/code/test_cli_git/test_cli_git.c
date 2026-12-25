// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cli_git.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/cli_git.c
//
// Its cases come from the first suite test_git.
//
// test_git.c: a clone is named as git names it, a partly staged file commits that part alone, a branch is made,
// switched to, renamed, merged and deleted, a merged branch has its own column and joins where it began, a repository
// owns the deepest folder that contains a path, and each status has one character
#include "includes/develop/editor/document.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/git_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char *const s_repos[3] = {"", "lib", "lib/inner"};

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_file_at_the_top_belongs_to_the_top_repository(void)
{
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_git_count_internal.owner, CliGitCountCtx, .repos = s_repos, .count = 3u,
                                            .path = "a.txt", .length = 5ULL));
}

void test_a_file_in_a_repository_belongs_to_it(void)
{
    TEST_ASSERT_EQUAL_STRING("lib", EMBED_CALL(cli_git_count_internal.owner, CliGitCountCtx, .repos = s_repos,
                                               .count = 3u, .path = "lib/a.txt", .length = 9ULL));
}

void test_the_deepest_repository_owner_a_path(void)
{
    TEST_ASSERT_EQUAL_STRING("lib/inner", EMBED_CALL(cli_git_count_internal.owner, CliGitCountCtx, .repos = s_repos,
                                                     .count = 3u, .path = "lib/inner/b/c.txt", .length = 17ULL));
}

void test_a_folder_sharing_a_prefix_is_not_the_repository(void)
{
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_git_count_internal.owner, CliGitCountCtx, .repos = s_repos, .count = 3u,
                                            .path = "library/a.txt", .length = 13ULL));
}

void test_a_path_no_repository_contains_has_no_owner(void)
{
    TEST_ASSERT_NULL(EMBED_CALL(cli_git_count_internal.owner, CliGitCountCtx, .repos = s_repos + 1, .count = 2u,
                                .path = "a.txt", .length = 5ULL));
}

void test_each_status_has_one_character(void)
{
    TEST_ASSERT_EQUAL_CHAR(
        'U', EMBED_CALL(cli_git_index_internal.state_get, CliGitIndexCtx, .index_value = '?', .tree = '?'));
    TEST_ASSERT_EQUAL_CHAR(
        'M', EMBED_CALL(cli_git_index_internal.state_get, CliGitIndexCtx, .index_value = ' ', .tree = 'M'));
    TEST_ASSERT_EQUAL_CHAR(
        'M', EMBED_CALL(cli_git_index_internal.state_get, CliGitIndexCtx, .index_value = 'M', .tree = ' '));
    TEST_ASSERT_EQUAL_CHAR(
        'A', EMBED_CALL(cli_git_index_internal.state_get, CliGitIndexCtx, .index_value = 'A', .tree = ' '));
    TEST_ASSERT_EQUAL_CHAR(
        'D', EMBED_CALL(cli_git_index_internal.state_get, CliGitIndexCtx, .index_value = ' ', .tree = 'D'));
    TEST_ASSERT_EQUAL_CHAR(
        'R', EMBED_CALL(cli_git_index_internal.state_get, CliGitIndexCtx, .index_value = 'R', .tree = ' '));
    TEST_ASSERT_EQUAL_CHAR(
        'C', EMBED_CALL(cli_git_index_internal.state_get, CliGitIndexCtx, .index_value = 'U', .tree = 'U'));
    TEST_ASSERT_EQUAL_CHAR(
        'C', EMBED_CALL(cli_git_index_internal.state_get, CliGitIndexCtx, .index_value = 'A', .tree = 'A'));
}
