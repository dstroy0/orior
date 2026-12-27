// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_place_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/place_commands.c
//
// The Database pane is a stand-in that keeps the SQL that it gets. The views are those of the editor. The test opens
// the files that the commands leave, as the window does
#include "includes/develop/editor/view.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/command_line/place_commands.h"
#include "ui/cli/src/command_line/view_opens.h"
#include "ui/cli/src/databases/db_pane.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_notice[ERR_MSG_MAX_LEN];
static char s_sql[256];
// whether the Database pane takes a run
static int s_takes;

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, EMBED_SIZEOF(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

static int sql_given(const CliDbPaneCfg *args)
{
    VerbaLinea line = {s_sql, EMBED_SIZEOF(s_sql), 0ULL};
    mmgr_line_put_n(&line, args->statement, (embed_word)args->size);
    (void)mmgr_line_finish(&line);
    return s_takes;
}

static const struct
{
    int (*run)(const CliDbPaneCfg *args);
} s_test_database = {sql_given};

#define notice_post notice_given
#define cli_db_pane s_test_database
#include "ui/cli/src/command_line/place_commands.c"
#undef notice_post
#undef cli_db_pane

// ---- the fixture ----

static char s_tree[PATH_MAX_LEN];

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
    memor.set(&(MemoriaCfg){.dst = &s_places, .val = 0, .bytes = EMBED_SIZEOF(s_places)});
    memor.set(&(MemoriaCfg){.dst = &s_pin, .val = 0, .bytes = EMBED_SIZEOF(s_pin)});
    (void)cli_view_opens_taken();
    s_takes = 1;
    s_notice[0] = '\0';
    s_sql[0] = '\0';
    cli_unity_folder("build/place_tree", s_tree);
    cli_unity_file(s_tree, "a.txt", "one\ntwo\nthree\n");
    cli_unity_file(s_tree, "b.txt", "one\ntwo\nthree\n");
    cli_unity_file(s_tree, "c.txt", "one\ntwo\nthree\n");
    cli_unity_file(s_tree, "q.sql", "SELECT 1;\n SELECT 2 ;\nSELECT 3\n");
}

void tearDown(void)
{
    views_ended();
}

// the file `path` opened at `place` as the window opens it. 1, or 0 where it does not open
static int opened(const char *path, const Position *place)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_place_commands_left();
    if (view_file_open(s_tree, path, 20u, 80u, place, &err_msg) < 0)
    {
        return 0;
    }
    cli_place_commands_came();
    return 1;
}

// the command `name` run with the word `word`, EMBED_NULL for none, and the file that it leaves opened. What the
// command gave, -1 where the module has no command of the name
static int ran(const char *name, const char *word)
{
    const char *const words[1] = {word};
    int answer = -1;
    (void)cli_place_commands_command(&(CliViewCommandsCfg){
        .name = name, .words = words, .count = (word != EMBED_NULL) ? 1u : 0u, .root = s_tree, .ran_out = &answer});
    const CliViewOpen *const open = cli_view_opens_taken();
    if (open != EMBED_NULL)
    {
        (void)opened(open->path, open->placed ? &open->place : EMBED_NULL);
    }
    return answer;
}

// the file `path` is on display with its cursor on `line`
static void shows(const char *path, unsigned long long line)
{
    char key[NAME_MAX_LEN];
    char displayed[PATH_MAX_LEN];
    Position cursor;
    Position anchor;
    TEST_ASSERT_TRUE_MESSAGE(place_path(displayed), path);
    TEST_ASSERT_EQUAL_STRING(path, displayed);
    TEST_ASSERT_TRUE(place_cursor(key, &cursor, &anchor));
    TEST_ASSERT_EQUAL_UINT64(line, cursor.line);
}

// ---- Back and Forward ----

void test_back_and_forward_go_through_the_places_of_the_opens(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("back", EMBED_NULL));
    TEST_ASSERT_TRUE(opened("a.txt", &(Position){1ULL, 0ULL}));
    TEST_ASSERT_EQUAL_INT(0, ran("back", EMBED_NULL));
    TEST_ASSERT_TRUE(opened("b.txt", &(Position){2ULL, 0ULL}));
    TEST_ASSERT_TRUE(opened("c.txt", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("forward", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("back", EMBED_NULL));
    shows("b.txt", 2ULL);
    TEST_ASSERT_EQUAL_INT(1, ran("back", EMBED_NULL));
    shows("a.txt", 1ULL);
    TEST_ASSERT_EQUAL_INT(0, ran("back", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("forward", EMBED_NULL));
    shows("b.txt", 2ULL);
    // an open takes the places after this one away
    TEST_ASSERT_TRUE(opened("a.txt", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("forward", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("back", EMBED_NULL));
    shows("b.txt", 2ULL);
}

void test_the_oldest_place_goes_past_the_bound(void)
{
    for (unsigned int at = 0u; at < (CLI_PLACES_MAX + 4u); at += 1u)
    {
        TEST_ASSERT_TRUE(opened(((at % 2u) == 0u) ? "a.txt" : "b.txt", EMBED_NULL));
    }
    unsigned int back = 0u;
    while (ran("back", EMBED_NULL) == 1)
    {
        back += 1u;
        TEST_ASSERT_TRUE(back < CLI_PLACES_MAX);
    }
    TEST_ASSERT_EQUAL_UINT(CLI_PLACES_MAX - 1u, back);
}

void test_an_open_that_fails_leaves_the_next_open_its_place(void)
{
    TEST_ASSERT_TRUE(opened("a.txt", EMBED_NULL));
    TEST_ASSERT_FALSE(opened("gone/none.txt", EMBED_NULL));
    TEST_ASSERT_TRUE(opened("b.txt", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("back", EMBED_NULL));
    shows("a.txt", 0ULL);
}

// ---- the runs of SQL ----

void test_the_whole_file_or_the_statement_at_the_cursor_runs(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("run-sql-file", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("sql.no-file"), s_notice);
    TEST_ASSERT_TRUE(opened("q.sql", &(Position){1ULL, 4ULL}));
    TEST_ASSERT_EQUAL_INT(1, ran("run-statement", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("SELECT 2", s_sql);
    TEST_ASSERT_EQUAL_INT(1, ran("run-sql-file", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("SELECT 1;\n SELECT 2 ;\nSELECT 3", s_sql);
    TEST_ASSERT_TRUE(opened("q.sql", &(Position){2ULL, 0ULL}));
    TEST_ASSERT_EQUAL_INT(1, ran("run-statement", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("SELECT 3", s_sql);
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("run-statement", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("sql.busy"), s_notice);
}

// ---- the pin of the Outline ----

void test_the_outline_stays_on_the_file_on_display_or_on_the_file_named(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("outline-pin", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, cli_place_commands_pin_taken());
    TEST_ASSERT_TRUE(opened("a.txt", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("outline-pin", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("a.txt", cli_place_commands_pinned());
    TEST_ASSERT_EQUAL_INT(1, cli_place_commands_pin_taken());
    TEST_ASSERT_EQUAL_INT(0, cli_place_commands_pin_taken());
    // the file named opens first, and the pin then goes to it
    TEST_ASSERT_EQUAL_INT(1, ran("outline-pin", "b.txt"));
    shows("b.txt", 0ULL);
    TEST_ASSERT_EQUAL_STRING("b.txt", cli_place_commands_pinned());
    // a file that does not open leaves the pin, and the next open does not take it
    (void)ran("outline-pin", "gone/none.txt");
    TEST_ASSERT_TRUE(opened("a.txt", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("b.txt", cli_place_commands_pinned());
    cli_place_commands_pin_ended();
    TEST_ASSERT_EQUAL_STRING("", cli_place_commands_pinned());
    TEST_ASSERT_EQUAL_INT(1, ran("outline-pin", "none"));
    TEST_ASSERT_EQUAL_STRING("", cli_place_commands_pinned());
    TEST_ASSERT_EQUAL_INT(-1, ran("no-such-command", EMBED_NULL));
}
