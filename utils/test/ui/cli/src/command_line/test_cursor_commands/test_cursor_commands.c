// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cursor_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/cursor_commands.c
//
// The views are the tree's own. The change on display is a stand-in that gives the line that the case says
#include "includes/develop/editor/view.h"
#include "includes/program/command_line/command_line.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/code/crumbs.h"
#include "ui/cli/src/command_line/cursor_commands.h"
#include "ui/cli/src/editor/change_shown.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_tree[PATH_MAX_LEN];
static char s_notice[ERR_MSG_MAX_LEN];
static int s_changes;
static unsigned long long s_from;
static int s_by;
static int s_crumbs;

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, EMBED_SIZEOF(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

static int shown_given(const char *key, unsigned long long line)
{
    s_from = line;
    return (key != EMBED_NULL) && s_changes;
}

static int step_given(const char *key, unsigned long long line, int by, unsigned long long *line_out)
{
    s_by = by;
    *line_out = 2ULL;
    return shown_given(key, line);
}

static int crumbs_shown_given(const CliCrumbsCfg *args)
{
    (void)args;
    return s_crumbs;
}

static void crumbs_set_given(const CliCrumbsCfg *args)
{
    s_crumbs = args->on;
}

static const struct
{
    int (*go)(const CliCrumbsCfg *args);
    int (*displayed)(const CliCrumbsCfg *args);
    void (*displayed_set)(const CliCrumbsCfg *args);
} s_test_crumbs = {cli_crumbs_go, crumbs_shown_given, crumbs_set_given};

#define notice_post notice_given
#define cli_change_shown_at shown_given
#define cli_change_shown_step step_given
#define cli_crumbs s_test_crumbs
#include "ui/cli/src/command_line/cursor_commands.c"
#undef notice_post
#undef cli_change_shown_at
#undef cli_change_shown_step
#undef cli_crumbs

// ---- the fixture ----

static void views_ended(void)
{
    while (editor_view_count() != 0u)
    {
        view_file_close(&(ViewAtCfg){.at = editor_view_count() - 1u});
    }
}

void setUp(void)
{
    cli_unity_begun();
    views_ended();
    cli_unity_folder("build/cursor_tree", s_tree);
    s_notice[0] = '\0';
    s_changes = 1;
    s_crumbs = 0;
    s_wish = 0u;
    s_compares = 0;
}

void tearDown(void)
{
    views_ended();
}

static void displayed(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_file(s_tree, "a.txt", "one\ntwo\nthree\nfour\n");
    TEST_ASSERT_TRUE_MESSAGE(view_file_open(s_tree, "a.txt", 20u, 80u, EMBED_NULL, &err_msg) >= 0, why);
}

static int ran(const char *name, const char *first, const char *second)
{
    const char *const words[2] = {first, second};
    int answer = -1;
    (void)cli_cursor_commands_command(
        &(CliViewCommandsCfg){.name = name,
                              .words = words,
                              .count = ((first != EMBED_NULL) ? 1u : 0u) + ((second != EMBED_NULL) ? 1u : 0u),
                              .root = s_tree,
                              .ran_out = &answer});
    return answer;
}

// the cursor of the view on display is at `line`, `col`, and its anchor at `anchor_line`, `anchor_col`
static void cursor_checked(unsigned long long line, unsigned long long col, unsigned long long anchor_line,
                           unsigned long long anchor_col)
{
    char key[NAME_MAX_LEN];
    Position cursor = {99ULL, 99ULL};
    Position anchor = {99ULL, 99ULL};
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    TEST_ASSERT_TRUE(view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor, .anchor = &anchor}));
    TEST_ASSERT_TRUE((cursor.line == line) && (cursor.col == col));
    TEST_ASSERT_TRUE((anchor.line == anchor_line) && (anchor.col == anchor_col));
}

// ---- the cases ----

void test_a_cursor_needs_a_file(void)
{
    static const char *const s_names[4] = {"change-peek", "cursor", "next-change", "symbol-go"};
    TEST_ASSERT_EQUAL_INT(-1, ran("nowhere", EMBED_NULL, EMBED_NULL));
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_notice[0] = '\0';
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, ran(s_names[at], EMBED_NULL, EMBED_NULL), s_names[at]);
        TEST_ASSERT_EQUAL_STRING(command_line_message("editor.no-file"), s_notice);
    }
    TEST_ASSERT_EQUAL_UINT(0u, cli_cursor_commands_wish_taken());
}

void test_the_cursor_goes_to_the_place_that_the_words_read_as(void)
{
    displayed();
    TEST_ASSERT_EQUAL_INT(1, ran("cursor", "0", "2:3"));
    cursor_checked(1ULL, 2ULL, 1ULL, 2ULL);
    TEST_ASSERT_EQUAL_UINT(CLI_CURSOR_WISH_PLACED, cli_cursor_commands_wish_taken());
    TEST_ASSERT_EQUAL_UINT(0u, cli_cursor_commands_wish_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("cursor", "0", "1:1-3:4"));
    cursor_checked(2ULL, 3ULL, 0ULL, 0ULL);
    // one past the last adds a cursor, and two past it is no cursor
    TEST_ASSERT_EQUAL_INT(1, ran("cursor", "1", "4:1"));
    (void)cli_cursor_commands_wish_taken();
    TEST_ASSERT_EQUAL_INT(0, ran("cursor", "3", "1:1"));
    static const char *const s_unfit[7] = {"", "2", "2:", "0:1", "1:0", "1:1-", "1:1-2:2x"};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, ran("cursor", "0", s_unfit[at]), s_unfit[at]);
    }
    TEST_ASSERT_EQUAL_INT(0, ran("cursor", "one", "1:1"));
    TEST_ASSERT_EQUAL_INT(0, ran("cursor", "0", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, cli_cursor_commands_wish_taken());
}

void test_a_row_of_the_breadcrumbs_puts_the_cursor_on_its_line(void)
{
    displayed();
    TEST_ASSERT_EQUAL_INT(1, ran("symbol-go", "3", EMBED_NULL));
    cursor_checked(3ULL, 0ULL, 3ULL, 0ULL);
    TEST_ASSERT_EQUAL_UINT(CLI_CURSOR_WISH_PLACED, cli_cursor_commands_wish_taken());
    TEST_ASSERT_EQUAL_INT(0, ran("symbol-go", "three", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("symbol-go", EMBED_NULL, EMBED_NULL));
}

void test_the_breadcrumbs_take_their_word_and_turn_with_none(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("breadcrumbs", "on", EMBED_NULL));
    TEST_ASSERT_TRUE(s_crumbs);
    TEST_ASSERT_EQUAL_INT(1, ran("breadcrumbs", "on", EMBED_NULL));
    TEST_ASSERT_TRUE(s_crumbs);
    TEST_ASSERT_EQUAL_INT(1, ran("breadcrumbs", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_FALSE(s_crumbs);
    TEST_ASSERT_EQUAL_UINT(CLI_CURSOR_WISH_CRUMBS, cli_cursor_commands_wish_taken());
}

void test_the_steps_go_to_the_changes_of_the_file(void)
{
    displayed();
    (void)ran("cursor", "0", "2:3");
    (void)cli_cursor_commands_wish_taken();
    TEST_ASSERT_EQUAL_INT(1, ran("change-peek", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_TRUE(s_from == 1ULL);
    TEST_ASSERT_EQUAL_UINT(0u, cli_cursor_commands_wish_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("next-change", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, s_by);
    cursor_checked(2ULL, 0ULL, 2ULL, 0ULL);
    TEST_ASSERT_EQUAL_INT(1, ran("previous-change", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(-1, s_by);
    TEST_ASSERT_EQUAL_UINT(CLI_CURSOR_WISH_PLACED, cli_cursor_commands_wish_taken());
    s_changes = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("next-change", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("change-peek.no-change-displayed"), s_notice);
    s_notice[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, ran("change-peek", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("change-peek.no-change-displayed"), s_notice);
}

void test_the_steps_go_to_the_compare_that_is_over_the_editor(void)
{
    cli_cursor_commands_compares(1);
    TEST_ASSERT_EQUAL_INT(1, ran("next-change", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_CURSOR_WISH_NEXT, cli_cursor_commands_wish_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("previous-change", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_CURSOR_WISH_PREVIOUS, cli_cursor_commands_wish_taken());
}
