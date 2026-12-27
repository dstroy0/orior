// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_item_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/item_commands.c
//
// The menus and the commands of the view are the tree's own. The start of a command in the terminal is a stand-in
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "ui/cli/src/command_line/command_job.h"
#include "ui/cli/src/command_line/item_commands.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_notice[ERR_MSG_MAX_LEN];
static int s_starts;
static unsigned int s_count;

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, EMBED_SIZEOF(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

static int start_given(const CliCommandJobCfg *args)
{
    s_count = args->count;
    mmgr_line_put(args->err_msg, s_starts ? "" : "no tab is free");
    return s_starts;
}

static const struct
{
    int (*is)(const CliCommandJobCfg *args);
    int (*start)(const CliCommandJobCfg *args);
} s_test_job = {cli_command_job_is, start_given};

#define notice_post notice_given
#define cli_command_job s_test_job
#include "ui/cli/src/command_line/item_commands.c"
#undef notice_post
#undef cli_command_job

// ---- the fixture ----

void setUp(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_begun();
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    s_notice[0] = '\0';
    s_starts = 1;
    s_keyed = 0;
    s_terminal = 0;
}

void tearDown(void)
{
}

static int ran(const char *name, const CommandLineItem *item)
{
    const char *const words[1] = {"one"};
    int answer = -1;
    (void)cli_item_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = 1u, .item = item, .ran_out = &answer});
    return answer;
}

// ---- the cases ----

void test_a_command_of_no_menu_is_left_alone(void)
{
    TEST_ASSERT_EQUAL_INT(-1, ran("no-such-command", EMBED_NULL));
    TEST_ASSERT_NULL(cli_item_commands_key_taken());
    TEST_ASSERT_FALSE(cli_item_commands_terminal_taken());
}

void test_a_command_of_the_command_line_starts_in_the_terminal(void)
{
    // the row says that its command runs in the console
    const CommandLineItem item = {.label = "one", .command = "one", .needs = "", .input = "", .console = 1};
    TEST_ASSERT_EQUAL_INT(1, ran("one", &item));
    TEST_ASSERT_EQUAL_UINT(1u, s_count);
    TEST_ASSERT_TRUE(cli_item_commands_terminal_taken());
    TEST_ASSERT_FALSE(cli_item_commands_terminal_taken());
    s_starts = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("one", &item));
    TEST_ASSERT_EQUAL_STRING("no tab is free", s_notice);
    TEST_ASSERT_FALSE(cli_item_commands_terminal_taken());
}

void test_a_command_of_the_editor_goes_on_as_a_key(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("undo", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("undo", cli_item_commands_key_taken());
    TEST_ASSERT_NULL(cli_item_commands_key_taken());
    TEST_ASSERT_FALSE(cli_item_commands_terminal_taken());
}
