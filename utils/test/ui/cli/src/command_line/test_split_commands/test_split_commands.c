// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_split_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/split_commands.c
//
// The views are the tree's own, on the files of a tree of the case
#include "includes/develop/editor/view.h"
#include "includes/program/command_line/command_line.h"
#include "includes/text/messages/messages.h"
#include "includes/window/frame.h"
#include "ui/cli/src/command_line/split_commands.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_tree[PATH_MAX_LEN];
static char s_notice[ERR_MSG_MAX_LEN];

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, EMBED_SIZEOF(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

static const char *root_given(void)
{
    return s_tree;
}

#define notice_post notice_given
#define command_line_root root_given
#include "ui/cli/src/command_line/split_commands.c"
#undef notice_post
#undef command_line_root

// ---- the fixture ----

static void views_ended(void)
{
    view_beside_close();
    while (editor_view_count() != 0u)
    {
        view_file_close(&(ViewAtCfg){.at = editor_view_count() - 1u});
    }
}

void setUp(void)
{
    cli_unity_begun();
    views_ended();
    cli_unity_folder("build/split_tree", s_tree);
    cli_unity_file(s_tree, "a.c", "int a;\n");
    cli_unity_file(s_tree, "b.c", "int b;\n");
    cli_unity_file(s_tree, "c.c", "int c;\n");
    cli_split_commands_begin();
    s_notice[0] = '\0';
}

void tearDown(void)
{
    views_ended();
}

static void opened(const char *path)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(view_file_open(s_tree, path, 20u, 80u, EMBED_NULL, &err_msg) >= 0, why);
}

static int ran(const char *name, const char *word)
{
    const char *const words[1] = {word};
    int answer = -1;
    (void)cli_split_commands_command(&(CliViewCommandsCfg){
        .name = name, .words = words, .count = (word != EMBED_NULL) ? 1u : 0u, .root = s_tree, .ran_out = &answer});
    return answer;
}

// the split is `mode` with the keys in the half `second`, `displayed` on display and `beside` beside it, EMBED_NULL for
// none
static void split_checked(int mode, int second, const char *displayed, const char *beside)
{
    char path[PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_INT(mode, cli_split_commands()->mode);
    TEST_ASSERT_EQUAL_INT(second, cli_split_commands()->second);
    TEST_ASSERT_TRUE(view_path_at(&(ViewAtCfg){.at = (unsigned int)editor_view_displayed(), .path_out = path}));
    TEST_ASSERT_EQUAL_STRING(displayed, path);
    TEST_ASSERT_EQUAL_INT(beside != EMBED_NULL, view_beside() >= 0);
    if (beside != EMBED_NULL)
    {
        TEST_ASSERT_TRUE(view_path_at(&(ViewAtCfg){.at = (unsigned int)view_beside(), .path_out = path}));
        TEST_ASSERT_EQUAL_STRING(beside, path);
    }
}

// ---- the cases ----

void test_a_split_needs_a_view(void)
{
    TEST_ASSERT_EQUAL_INT(-1, ran("nowhere", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("split-right", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("editor.no-file"), s_notice);
    TEST_ASSERT_EQUAL_INT(FRAME_SPLIT_OFF, cli_split_commands()->mode);
}

void test_a_split_shows_the_view_before_beside_and_turns_down(void)
{
    opened("a.c");
    opened("b.c");
    TEST_ASSERT_TRUE(cli_split_commands_step());
    TEST_ASSERT_FALSE(cli_split_commands_step());
    TEST_ASSERT_EQUAL_INT(1, ran("split-right", EMBED_NULL));
    TEST_ASSERT_TRUE(cli_split_commands_step());
    split_checked(FRAME_SPLIT_RIGHT, 0, "b.c", "a.c");
    // the split that is open turns, with the same views
    TEST_ASSERT_EQUAL_INT(1, ran("split-down", EMBED_NULL));
    TEST_ASSERT_TRUE(cli_split_commands_step());
    split_checked(FRAME_SPLIT_DOWN, 0, "b.c", "a.c");
    TEST_ASSERT_EQUAL_INT(1, ran("join-all-editor-groups", EMBED_NULL));
    TEST_ASSERT_TRUE(cli_split_commands_step());
    split_checked(FRAME_SPLIT_OFF, 0, "b.c", EMBED_NULL);
}

void test_one_view_goes_in_both_halves(void)
{
    opened("a.c");
    TEST_ASSERT_EQUAL_INT(1, ran("split-right", EMBED_NULL));
    TEST_ASSERT_TRUE(cli_split_commands_step());
    split_checked(FRAME_SPLIT_RIGHT, 0, "a.c", "a.c");
    // the keys move, and the view stays in both
    TEST_ASSERT_EQUAL_INT(1, ran("move-editor-into-next-group", EMBED_NULL));
    TEST_ASSERT_TRUE(cli_split_commands_step());
    split_checked(FRAME_SPLIT_RIGHT, 1, "a.c", "a.c");
}

void test_two_views_trade_places_and_the_keys_go_with_them(void)
{
    opened("a.c");
    opened("b.c");
    (void)ran("split-right", EMBED_NULL);
    (void)cli_split_commands_step();
    TEST_ASSERT_EQUAL_INT(1, ran("move-editor-into-next-group", EMBED_NULL));
    TEST_ASSERT_TRUE(cli_split_commands_step());
    split_checked(FRAME_SPLIT_RIGHT, 1, "a.c", "b.c");
    // no split has no other half
    (void)ran("join-all-editor-groups", EMBED_NULL);
    (void)cli_split_commands_step();
    TEST_ASSERT_EQUAL_INT(1, ran("move-editor-into-next-group", EMBED_NULL));
    TEST_ASSERT_FALSE(cli_split_commands_step());
}

void test_a_tab_named_goes_beside(void)
{
    opened("a.c");
    opened("b.c");
    opened("c.c");
    TEST_ASSERT_EQUAL_INT(1, ran("tab-split-down", "a.c"));
    TEST_ASSERT_TRUE(cli_split_commands_step());
    split_checked(FRAME_SPLIT_DOWN, 0, "c.c", "a.c");
}

void test_a_file_opens_in_the_other_half(void)
{
    opened("a.c");
    (void)cli_split_commands_step();
    TEST_ASSERT_EQUAL_INT(1, ran("open-to-the-side", "b.c"));
    TEST_ASSERT_TRUE(cli_split_commands_shown_taken());
    TEST_ASSERT_FALSE(cli_split_commands_shown_taken());
    TEST_ASSERT_TRUE(cli_split_commands_step());
    split_checked(FRAME_SPLIT_RIGHT, 1, "b.c", "a.c");
    // the split is open, and the next file goes to the half without the keys
    TEST_ASSERT_EQUAL_INT(1, ran("open-to-the-side", "c.c"));
    TEST_ASSERT_TRUE(cli_split_commands_step());
    split_checked(FRAME_SPLIT_RIGHT, 0, "c.c", "b.c");
    TEST_ASSERT_EQUAL_INT(0, ran("open-to-the-side", "nowhere/d.c"));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    split_checked(FRAME_SPLIT_RIGHT, 0, "c.c", "b.c");
}
