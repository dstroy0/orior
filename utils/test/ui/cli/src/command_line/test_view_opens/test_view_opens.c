// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_view_opens.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/view_opens.c
//
// A command leaves its file for the view once. The settings of the tree are a file of the tree, and the release notes
// are a file of a mount. A step with no problem leaves no file. The steps through the problems, and past a file that
// does not open, are in window_test.c, which reports problems as a server does
#include "includes/base/system_calls/query_internal.h"
#include "includes/program/command_line/command_line.h"
#include "ui/cli/src/command_line/view_opens.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_home[PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("view_opens_home", s_home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    (void)cli_view_opens_taken();
}

void tearDown(void)
{
}

// the command `name` run on the suite's folder. 1 where the module has it. Whether it ran goes into `ran_out`
static int commanded(const char *name, int *ran_out)
{
    *ran_out = -1;
    return EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = name, .count = 0u, .root = s_home,
                      .now_ms = 1000ULL, .ran_out = ran_out);
}

// whether the path of `open` ends with `end`
static int path_ends(const CliViewOpen *open, const char *end)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = open->path, .cap = PATH_MAX_LEN});
    const unsigned long long end_size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = PATH_MAX_LEN});
    return (size >= end_size) && cellul.eq(&(CatenaFinitaCfg){
                                     .src = open->path + (size - end_size), .other = end, .cap = PATH_MAX_LEN});
}

void test_a_name_of_no_command_is_left_alone(void)
{
    int ran = -1;
    TEST_ASSERT_FALSE(cli_view_opens_command(&(CliViewCommandsCfg){.name = "no-such-command", .ran_out = &ran}));
    TEST_ASSERT_EQUAL_INT(-1, ran);
}

void test_the_settings_of_the_tree_are_a_file_to_open_once(void)
{
    int ran = 0;
    TEST_ASSERT_TRUE(commanded("open-workspace-settings-json", &ran));
    TEST_ASSERT_EQUAL_INT(1, ran);
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL(open);
    TEST_ASSERT_TRUE(path_ends(open, "/.orior/settings.json"));
    TEST_ASSERT_FALSE(open->placed);
    TEST_ASSERT_NULL(cli_view_opens_taken());
}

void test_the_release_notes_are_a_file_of_a_mount(void)
{
    int ran = 0;
    TEST_ASSERT_TRUE(commanded("show-release-notes", &ran));
    TEST_ASSERT_EQUAL_INT(1, ran);
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL(open);
    TEST_ASSERT_EQUAL_INT('@', open->path[0]);
    TEST_ASSERT_TRUE(path_ends(open, "release_notes.md"));
    // a file of no problem that does not open gives no other file
    cli_view_opens_failed();
    TEST_ASSERT_NULL(cli_view_opens_taken());
}

void test_a_file_outside_the_tree_that_does_not_mount_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT(0, cli_view_opens_own("/nowhere/at/all.txt"));
    TEST_ASSERT_NULL(cli_view_opens_taken());
}

void test_a_step_with_no_problem_leaves_no_file(void)
{
    int ran = 0;
    TEST_ASSERT_TRUE(commanded("next-problem", &ran));
    TEST_ASSERT_EQUAL_INT(1, ran);
    TEST_ASSERT_NULL(cli_view_opens_taken());
    TEST_ASSERT_TRUE(commanded("previous-problem", &ran));
    TEST_ASSERT_NULL(cli_view_opens_taken());
}
