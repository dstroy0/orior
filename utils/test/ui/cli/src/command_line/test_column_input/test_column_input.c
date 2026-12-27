// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_column_input.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/column_input.c
//
// The view and the switch are the tree's own. The clipboard is a stand-in that keeps the text it gets
#include "includes/base/system_calls/system_calls.h"
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "includes/program/command_line/command_line.h"
#include "ui/cli/src/command_line/column_input.h"
#include "ui/cli/src/command_line/view_switches.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_clipboard[64];

static int clipboard_given(const SizeTextCtx *args)
{
    VerbaLinea line = {s_clipboard, EMBED_SIZEOF(s_clipboard), 0ULL};
    (void)mmgr_line_put_n(&line, args->text, args->size);
    (void)mmgr_line_finish(&line);
    return 1;
}

#define command_line_clipboard_text_write clipboard_given
#include "ui/cli/src/command_line/column_input.c"
#undef command_line_clipboard_text_write

// ---- the fixture ----

static char s_tree[PATH_MAX_LEN];
static char s_key[NAME_MAX_LEN];
static char s_read[256];

static void views_ended(void)
{
    while (editor_view_count() != 0u)
    {
        view_file_close(&(ViewAtCfg){.at = editor_view_count() - 1u});
    }
}

static void mode_set(const char *value)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = "column-mode", .value = value));
}

void setUp(void)
{
    cli_unity_begun();
    views_ended();
    cli_unity_folder("build/column_tree", s_tree);
    cli_view_switches_begin();
    mode_set("true");
    s_clipboard[0] = '\0';
}

void tearDown(void)
{
    views_ended();
}

static void placed(unsigned long long line, unsigned long long col, int shift)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_key,
                     .input = &(ViewInput){.type = VIEW_POSITION, .row = line, .column = col, .shift = shift},
                     .err_msg = &err_msg);
}

// the file a.txt with the text `text`, and a block from the first place to the second
static void blocked(const char *text, Position from, Position to)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    views_ended();
    cli_unity_file(s_tree, "a.txt", text);
    TEST_ASSERT_TRUE_MESSAGE(view_file_open(s_tree, "a.txt", 20u, 80u, EMBED_NULL, &err_msg) >= 0, why);
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = s_key}));
    placed(from.line, from.col, 0);
    placed(to.line, to.col, 1);
}

static void text_taken(const EachTextLengthCfg *args)
{
    VerbaLinea line = {s_read, EMBED_SIZEOF(s_read), 0ULL};
    (void)mmgr_line_put_n(&line, args->text, args->length);
    (void)mmgr_line_finish(&line);
}

static const char *shown(void)
{
    s_read[0] = '\0';
    TEST_ASSERT_TRUE(EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_key, .each = text_taken));
    return s_read;
}

static int typed(const char *text)
{
    return cli_column_input(s_key, &(ViewInput){.type = VIEW_TEXT, .text = text, .length = CLI_UNITY_LENGTH(text)});
}

static int pressed(const char *name)
{
    return cli_column_input(s_key, &(ViewInput){.type = EDITOR_VIEW_KEY, .name = name});
}

// the block stands from the column `col` of the line `first` to the same column of the line `last`
static void block_checked(unsigned long long first, unsigned long long last, unsigned long long col)
{
    Position cursor = {0ULL, 0ULL};
    Position anchor = {0ULL, 0ULL};
    TEST_ASSERT_TRUE(view_cursor(&(ViewCursorCfg){.key = s_key, .cursor = &cursor, .anchor = &anchor}));
    TEST_ASSERT_TRUE((anchor.line == first) && (cursor.line == last));
    TEST_ASSERT_TRUE((anchor.col == col) && (cursor.col == col));
}

// ---- the cases ----

void test_a_text_goes_over_the_span_of_each_line(void)
{
    blocked("one\ntwo\nsix\n", (Position){0ULL, 1ULL}, (Position){2ULL, 2ULL});
    TEST_ASSERT_TRUE(typed("--"));
    TEST_ASSERT_EQUAL_STRING("o--e\nt--o\ns--x\n", shown());
    block_checked(0ULL, 2ULL, 3ULL);
    // the block from the end to the start is the same block
    blocked("one\ntwo\nsix\n", (Position){2ULL, 2ULL}, (Position){0ULL, 1ULL});
    TEST_ASSERT_TRUE(typed("--"));
    TEST_ASSERT_EQUAL_STRING("o--e\nt--o\ns--x\n", shown());
}

void test_a_short_line_gets_spaces_before_the_text(void)
{
    blocked("four\na\nfour\n", (Position){0ULL, 3ULL}, (Position){2ULL, 3ULL});
    TEST_ASSERT_TRUE(typed("+"));
    TEST_ASSERT_EQUAL_STRING("fou+r\na  +\nfou+r\n", shown());
}

void test_backspace_and_delete_take_the_spans_or_one_unit(void)
{
    blocked("one\ntwo\n", (Position){0ULL, 1ULL}, (Position){1ULL, 3ULL});
    TEST_ASSERT_TRUE(pressed("Delete"));
    TEST_ASSERT_EQUAL_STRING("o\nt\n", shown());
    blocked("one\ntwo\n", (Position){0ULL, 1ULL}, (Position){1ULL, 1ULL});
    TEST_ASSERT_TRUE(pressed("Backspace"));
    TEST_ASSERT_EQUAL_STRING("ne\nwo\n", shown());
    block_checked(0ULL, 1ULL, 0ULL);
    TEST_ASSERT_TRUE(pressed("Delete"));
    TEST_ASSERT_EQUAL_STRING("e\no\n", shown());
}

void test_copy_and_cut_put_the_spans_on_the_clipboard(void)
{
    blocked("one\ntwo\n", (Position){0ULL, 1ULL}, (Position){1ULL, 3ULL});
    TEST_ASSERT_TRUE(pressed("Mod+C"));
    TEST_ASSERT_EQUAL_STRING("ne\nwo", s_clipboard);
    TEST_ASSERT_EQUAL_STRING("one\ntwo\n", shown());
    TEST_ASSERT_TRUE(pressed("Mod+X"));
    TEST_ASSERT_EQUAL_STRING("o\nt\n", shown());
}

void test_the_view_takes_every_other_input_itself(void)
{
    blocked("one\ntwo\n", (Position){0ULL, 1ULL}, (Position){1ULL, 1ULL});
    TEST_ASSERT_FALSE(pressed("Enter"));
    TEST_ASSERT_FALSE(cli_column_input(s_key, &(ViewInput){.type = VIEW_POSITION}));
    mode_set("false");
    TEST_ASSERT_FALSE(typed("+"));
    mode_set("true");
    blocked("one\ntwo\n", (Position){0ULL, 0ULL}, (Position){0ULL, 2ULL});
    TEST_ASSERT_FALSE(typed("+"));
    TEST_ASSERT_EQUAL_STRING("one\ntwo\n", shown());
}
