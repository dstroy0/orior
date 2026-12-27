// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_clone.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_clone.c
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

static char s_error[1024];

// a clone of `url` under work makes the folder work/orior
static void assert_clone_folder(const char *url)
{
    char folder[PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_git_err_msg_folder.clone_folder, CliGitErrMsgFolderCfg, .url = url,
                                        .parent = "work", .folder = folder, .err_msg = &err_msg),
                             url);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("work/orior", folder, url);
}

// a clone of `url` names no folder
static void assert_no_clone_folder(const char *url)
{
    char folder[PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_FALSE_MESSAGE(EMBED_CALL(cli_git_err_msg_folder.clone_folder, CliGitErrMsgFolderCfg, .url = url,
                                         .parent = "work", .folder = folder, .err_msg = &err_msg),
                              url);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_clone_of_an_https_url_ending_in_git(void)
{
    assert_clone_folder("https://github.com/dstroy0/orior.git");
}

void test_a_clone_of_an_https_url_ending_in_a_slash(void)
{
    assert_clone_folder("https://github.com/dstroy0/orior/");
}

void test_a_clone_of_an_ssh_address(void)
{
    assert_clone_folder("git@github.com:dstroy0/orior.git");
}

void test_a_clone_of_a_short_ssh_address(void)
{
    assert_clone_folder("git@host:orior");
}

void test_a_clone_of_a_windows_path(void)
{
    assert_clone_folder("D:\\repos\\orior.git");
}

void test_a_url_with_no_path_names_no_folder(void)
{
    assert_no_clone_folder("https://");
}

void test_blanks_name_no_folder(void)
{
    assert_no_clone_folder("  ");
}

void test_clones_go_under_the_home_folder_and_opened_repositories_under_its_repositories(void)
{
    char folder[PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_git_err_msg_folder.clone_parent, CliGitErrMsgFolderCfg, .folder = folder, .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL(0, folder[0]);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_git_err_msg_folder.opened_parent, CliGitErrMsgFolderCfg, .folder = folder, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(text_size_suffix.ends, TextSizeSuffixCfg, .text = folder,
                                .size = CLI_UNITY_LENGTH(folder), .suffix = "/repositories"));
}
