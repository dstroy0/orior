// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_macro_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/macro_commands.c
//
// The views, the settings and the menus are the tree's own, with the folder of the settings in a tree of the case
#include "includes/base/system_calls/query_internal.h"
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/command_line/macro_commands.h"
#include "ui/cli/src/command_line/view_switches.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_notice[ERR_MSG_MAX_LEN];

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, EMBED_SIZEOF(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

#define notice_post notice_given
#include "ui/cli/src/command_line/macro_commands.c"
#undef notice_post

// ---- the fixture ----

static char s_tree[PATH_MAX_LEN];
static char s_read[256];

static void views_ended(void)
{
    while (editor_view_count() != 0u)
    {
        view_file_close(&(ViewAtCfg){.at = editor_view_count() - 1u});
    }
}

static int ran(const char *name, const char *first, const char *second)
{
    const char *const words[2] = {first, second};
    int answer = -1;
    (void)cli_macro_commands_command(
        &(CliViewCommandsCfg){.name = name,
                              .words = words,
                              .count = ((first != EMBED_NULL) ? 1u : 0u) + ((second != EMBED_NULL) ? 1u : 0u),
                              .root = s_tree,
                              .ran_out = &answer});
    return answer;
}

void setUp(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_begun();
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    views_ended();
    cli_unity_folder("build/macro_tree", s_tree);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_tree));
    cli_view_switches_begin();
    s_notice[0] = '\0';
    s_records = 0;
    s_length = 0ULL;
    s_text[0] = '\0';
    s_bound_count = 0u;
    s_played = 0;
    // the settings of the case before go
    (void)ran("macro-forget", "two", EMBED_NULL);
    (void)ran("macro-forget", "three", EMBED_NULL);
}

void tearDown(void)
{
    views_ended();
}

// the file a.txt of the tree on display with the text `text`
static void displayed(const char *text)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_file(s_tree, "a.txt", text);
    TEST_ASSERT_TRUE_MESSAGE(view_file_open(s_tree, "a.txt", 20u, 80u, EMBED_NULL, &err_msg) >= 0, why);
}

static void text_taken(const EachTextLengthCfg *args)
{
    VerbaLinea line = {s_read, EMBED_SIZEOF(s_read), 0ULL};
    (void)mmgr_line_put_n(&line, args->text, args->length);
    (void)mmgr_line_finish(&line);
}

// the text of the view on display
static const char *shown(void)
{
    char key[NAME_MAX_LEN];
    s_read[0] = '\0';
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    TEST_ASSERT_TRUE(EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_taken));
    return s_read;
}

static void text_typed(const char *text, unsigned long long size)
{
    cli_macro_commands_taken(&(ViewInput){.type = VIEW_TEXT, .text = text, .length = size});
}

static void key_pressed(const char *name)
{
    cli_macro_commands_taken(&(ViewInput){.type = EDITOR_VIEW_KEY, .name = name});
}

// ---- the cases ----

void test_the_macro_records_what_the_view_takes(void)
{
    TEST_ASSERT_EQUAL_INT(-1, ran("nowhere", EMBED_NULL, EMBED_NULL));
    text_typed("a", 1ULL);
    TEST_ASSERT_EQUAL_STRING("", cli_macro_commands_text());
    TEST_ASSERT_EQUAL_INT(1, ran("macro-record", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_TRUE(cli_macro_commands_records());
    TEST_ASSERT_EQUAL_STRING(command_line_message("macro.recording"), s_notice);
    text_typed("ab", 2ULL);
    key_pressed("Enter");
    text_typed("c\\d\ne", 5ULL);
    // an input of the pointer is no part of a macro
    cli_macro_commands_taken(&(ViewInput){.type = VIEW_POSITION});
    TEST_ASSERT_EQUAL_INT(1, ran("macro-record", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_FALSE(cli_macro_commands_records());
    TEST_ASSERT_EQUAL_STRING("text ab\nkey Enter\ntext c\\\\d\\ne\n", cli_macro_commands_text());
    TEST_ASSERT_EQUAL_STRING(command_line_message("macro.recorded"), s_notice);
    // a second record begins empty
    TEST_ASSERT_EQUAL_INT(1, ran("macro-record", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", cli_macro_commands_text());
}

void test_a_full_macro_ends_with_its_last_whole_line(void)
{
    static char s_long[1000];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'x', .bytes = EMBED_SIZEOF(s_long)});
    TEST_ASSERT_EQUAL_INT(1, ran("macro-record", EMBED_NULL, EMBED_NULL));
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        text_typed(s_long, EMBED_SIZEOF(s_long));
    }
    TEST_ASSERT_FALSE(cli_macro_commands_records());
    TEST_ASSERT_EQUAL_STRING(command_line_message("macro.full"), s_notice);
    TEST_ASSERT_EQUAL_UINT(8u * 1006u, (unsigned int)CLI_UNITY_LENGTH(cli_macro_commands_text()));
}

void test_the_macro_plays_in_the_view(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("macro-play", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.no-macro"), s_notice);
    (void)ran("macro-record", EMBED_NULL, EMBED_NULL);
    text_typed("a\\b", 3ULL);
    key_pressed("Enter");
    (void)ran("macro-record", EMBED_NULL, EMBED_NULL);
    TEST_ASSERT_EQUAL_INT(0, ran("macro-play", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("editor.no-file"), s_notice);
    TEST_ASSERT_FALSE(cli_macro_commands_played_taken());
    displayed("");
    TEST_ASSERT_EQUAL_INT(1, ran("macro-play", "2", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("a\\b\na\\b\n", shown());
    TEST_ASSERT_TRUE(cli_macro_commands_played_taken());
    TEST_ASSERT_FALSE(cli_macro_commands_played_taken());
}

void test_a_macro_types_over_the_block_of_column_mode(void)
{
    char key[NAME_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)ran("macro-record", EMBED_NULL, EMBED_NULL);
    text_typed("+", 1ULL);
    (void)ran("macro-record", EMBED_NULL, EMBED_NULL);
    displayed("one\ntwo\n");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = "column-mode", .value = "true"));
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                     .input = &(ViewInput){.type = VIEW_POSITION, .row = 1ULL, .column = 0ULL, .shift = 1},
                     .err_msg = &err_msg);
    TEST_ASSERT_EQUAL_INT(1, ran("macro-play", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("+one\n+two\n", shown());
}

void test_a_retained_macro_plays_by_its_name(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("macro-retain", "two", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("macro.none"), s_notice);
    (void)ran("macro-record", EMBED_NULL, EMBED_NULL);
    text_typed("x", 1ULL);
    (void)ran("macro-record", EMBED_NULL, EMBED_NULL);
    TEST_ASSERT_EQUAL_INT(1, ran("macro-retain", "two", EMBED_NULL));
    (void)ran("macro-record", EMBED_NULL, EMBED_NULL);
    (void)ran("macro-record", EMBED_NULL, EMBED_NULL);
    displayed("");
    TEST_ASSERT_EQUAL_INT(1, ran("macro-play", "3", "two"));
    TEST_ASSERT_EQUAL_STRING("xxx", shown());
    TEST_ASSERT_EQUAL_INT(0, ran("macro-play", "nowhere", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.no-macro-named"), s_notice);
    // a play row, a line and a forget row
    menus_own_begin();
    cli_macro_commands_rows();
    TEST_ASSERT_EQUAL_UINT(3u, menus_own_count());
    TEST_ASSERT_EQUAL_INT(1, ran("macro-forget", "two", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("macro-play", "two", EMBED_NULL));
    menus_own_begin();
    cli_macro_commands_rows();
    TEST_ASSERT_EQUAL_UINT(0u, menus_own_count());
    // a command with no name asks for it, and there is no person here to answer
    TEST_ASSERT_EQUAL_INT(0, ran("macro-retain", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("macro-forget", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("macro-keys", EMBED_NULL, EMBED_NULL));
}

void test_the_keys_of_a_macro_name_it(void)
{
    TEST_ASSERT_NULL(cli_macro_commands_keyed("Ctrl+Alt+F12"));
    TEST_ASSERT_EQUAL_INT(1, ran("macro-keys", "two", "Ctrl+Alt+F12"));
    TEST_ASSERT_EQUAL_INT(1, ran("macro-keys", "three", "Ctrl+Alt+F11"));
    TEST_ASSERT_EQUAL_STRING("two", cli_macro_commands_keyed("Ctrl+Alt+F12"));
    // the settings give the keys again
    s_bound_count = 0u;
    StateEntries entries = macro_entries();
    cli_macro_commands_read(&entries);
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    TEST_ASSERT_EQUAL_STRING("two", cli_macro_commands_keyed("Ctrl+Alt+F12"));
    TEST_ASSERT_EQUAL_STRING("three", cli_macro_commands_keyed("Ctrl+Alt+F11"));
    TEST_ASSERT_EQUAL_INT(1, ran("macro-keys", "two", EMBED_NULL));
    TEST_ASSERT_NULL(cli_macro_commands_keyed("Ctrl+Alt+F12"));
    TEST_ASSERT_EQUAL_INT(1, ran("macro-forget", "three", EMBED_NULL));
    TEST_ASSERT_NULL(cli_macro_commands_keyed("Ctrl+Alt+F11"));
    // the table is full at its bound
    for (unsigned int at = 0u; at < MACRO_BOUND; at += 1u)
    {
        char name[NAME_MAX_LEN];
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&line, "n");
        mmgr_line_decimal(&line, at, 1u);
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_TRUE(macro_bound(name, "F9"));
    }
    TEST_ASSERT_EQUAL_INT(0, ran("macro-keys", "two", "F9"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("macro.keys-full"), s_notice);
}
