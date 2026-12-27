// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_line_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/line_commands.c
//
// The breakpoints and the bookmarks are those of the CLI, with no tree to save them in. The view on display is a file
// in a tree of the case's own under build/. The notices and the guard of the pool are stand-ins
#include "includes/develop/editor/view.h"
#include "includes/platform/platform.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/commands.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/command_line/line_commands.h"
#include "ui/cli/src/debug/breakpoints.h"
#include "ui/cli/src/editor/bookmarks.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_notice[ERR_MSG_MAX_LEN];

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, EMBED_SIZEOF(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

// whether `text` holds `part`
static int holds(const char *text, const char *part)
{
    return cellul.has(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES, .other = part, .other_cap = POOL_BYTES});
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// the test's guard: the pool's, which refuses each temporary cell where `s_refused` is 1
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static int s_refused;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return s_refused ? EMBED_NULL : pool_guard()->temporary_buf_alloc(size, owner);
}

#define notice_post notice_given
#define g_platform_guard s_test_guard
#include "ui/cli/src/command_line/line_commands.c"
#undef notice_post
#undef g_platform_guard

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
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused = 0;
    views_ended();
    EMBED_CALL(cli_breakpoints.begin, CliBreakpointsCfg, .root = EMBED_NULL);
    EMBED_CALL(cli_bookmarks.begin, CliBookmarksCfg, .root = EMBED_NULL);
    (void)cli_line_commands_menu_taken();
    s_notice[0] = '\0';
    cli_unity_folder("build/line_tree", s_tree);
}

void tearDown(void)
{
    views_ended();
}

// the file `name` of the tree on display with its cursor on the line `line`, from 0
static void displayed(const char *name, unsigned long long line)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const Position place = {line, 0ULL};
    cli_unity_file(s_tree, name, "one\ntwo\nthree\nfour\nfive\n");
    TEST_ASSERT_TRUE_MESSAGE(view_file_open(s_tree, name, 20u, 80u, &place, &err_msg) >= 0, name);
}

// the command `name` run with the `count` words at `words`. What the command gave, -1 where the module has no command
// of the name
static int breakpoint_ran(const char *name, const char *const *words, unsigned int count)
{
    int answer = -1;
    (void)cli_line_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = s_tree, .ran_out = &answer});
    return answer;
}

// ---- the breakpoints ----

void test_a_breakpoint_turns_at_the_line_of_the_cursor(void)
{
    TEST_ASSERT_EQUAL_INT(0, breakpoint_ran("breakpoint", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("editor.no-file"), s_notice);
    TEST_ASSERT_EQUAL_UINT(0u, cli_breakpoints_count());
    displayed("a.txt", 2ULL);
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("breakpoint", EMBED_NULL, 0u));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_breakpoints.has, CliBreakpointsCfg, .path = "a.txt", .line = 2u));
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("breakpoint", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(0u, cli_breakpoints_count());
}

void test_a_breakpoint_goes_in_and_out_at_a_line_of_a_file(void)
{
    // a line from 1, with a condition, a hit count and a message; a message alone; then one taken out
    const char *const edit[5] = {"b.c", "7", "x > 1", "3", "hit"};
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("breakpoint-edit", edit, 5u));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_breakpoints.has, CliBreakpointsCfg, .path = "b.c", .line = 6u));
    const char *const message[3] = {"b.c", "9", "seen"};
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("add-logpoint", message, 3u));
    char text[4096];
    VerbaLinea json = {text, EMBED_SIZEOF(text), 0ULL};
    EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &json);
    TEST_ASSERT_TRUE(mmgr_line_finish(&json) != 0ULL);
    TEST_ASSERT_TRUE(holds(text, "x > 1") && holds(text, "hit") && holds(text, "seen"));
    const char *const bare[2] = {"b.c", "11"};
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("breakpoint-edit", bare, 2u));
    TEST_ASSERT_EQUAL_UINT(3u, cli_breakpoints_count());
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("breakpoint-remove", edit, 2u));
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("breakpoint-remove", edit, 2u));
    TEST_ASSERT_EQUAL_UINT(2u, cli_breakpoints_count());
    // a line that is no number, a line 0, a number with more after it, and no line: the notice says how to name one
    static const char *const s_lines[3] = {"x", "0", "4x"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_notice[0] = '\0';
        const char *const words[2] = {"b.c", (at < 3u) ? s_lines[at] : ""};
        TEST_ASSERT_EQUAL_INT(0, breakpoint_ran("breakpoint-edit", words, (at < 3u) ? 2u : 1u));
        TEST_ASSERT_EQUAL_STRING(command_line_message("window-runs.type-file-path-line"), s_notice);
    }
    TEST_ASSERT_EQUAL_INT(-1, breakpoint_ran("nowhere", EMBED_NULL, 0u));
}

void test_the_breakpoints_go_to_a_file_of_the_tree_and_come_back_from_it(void)
{
    const char *const edit[2] = {"b.c", "7"};
    const char *const saved[1] = {"saved.json"};
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("breakpoint-edit", edit, 2u));
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("export-breakpoints", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("export-breakpoints", saved, 1u));
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("breakpoint-remove", edit, 2u));
    TEST_ASSERT_EQUAL_UINT(0u, cli_breakpoints_count());
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("import-breakpoints", saved, 1u));
    TEST_ASSERT_EQUAL_UINT(1u, cli_breakpoints_count());
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("import-breakpoints", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(1u, cli_breakpoints_count());
}

void test_a_file_of_breakpoints_that_cannot_be_written_or_read_says_why(void)
{
    const char *const outside[1] = {"../outside.json"};
    TEST_ASSERT_EQUAL_INT(0, breakpoint_ran("export-breakpoints", outside, 1u));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    int answer = -1;
    TEST_ASSERT_EQUAL_INT(
        1, cli_line_commands_command(&(CliViewCommandsCfg){.name = "import-breakpoints", .ran_out = &answer}));
    TEST_ASSERT_EQUAL_INT(0, answer);
    TEST_ASSERT_EQUAL_STRING(command_line_message("root.no-folder-open"), s_notice);
    // a folder where the file goes, and a write with no cell
    char folder[PATH_MAX_LEN];
    cli_unity_folder("build/line_tree/taken.json", folder);
    const char *const taken[1] = {"taken.json"};
    TEST_ASSERT_EQUAL_INT(0, breakpoint_ran("export-breakpoints", taken, 1u));
    TEST_ASSERT_TRUE(holds(s_notice, "taken.json"));
    s_refused = 1;
    TEST_ASSERT_EQUAL_INT(0, breakpoint_ran("export-breakpoints", EMBED_NULL, 0u));
    s_refused = 0;
    TEST_ASSERT_TRUE(holds(s_notice, "breakpoints.json"));
    // a file that is not there, and one that is no JSON of breakpoints
    const char *const missing[1] = {"missing.json"};
    TEST_ASSERT_EQUAL_INT(0, breakpoint_ran("import-breakpoints", missing, 1u));
    TEST_ASSERT_TRUE(holds(s_notice, "missing.json"));
    cli_unity_file(s_tree, "broken.json", "{");
    const char *const broken[1] = {"broken.json"};
    s_notice[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, breakpoint_ran("import-breakpoints", broken, 1u));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
}

// ---- the bookmarks ----

void test_the_line_of_the_cursor_turns_bookmarked_and_a_full_list_refuses(void)
{
    TEST_ASSERT_EQUAL_INT(0, breakpoint_ran("bookmark", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("editor.no-file"), s_notice);
    displayed("y.txt", 3ULL);
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("bookmark", EMBED_NULL, 0u));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_bookmarks.has, CliBookmarksCfg, .path = "y.txt", .line = 3u));
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("bookmark", EMBED_NULL, 0u));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_bookmarks.has, CliBookmarksCfg, .path = "y.txt", .line = 3u));
    for (unsigned int at = 0u; at < CLI_BOOKMARKS_MAX; at += 1u)
    {
        (void)EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "z.c", .line = at, .err_msg = EMBED_NULL);
    }
    TEST_ASSERT_EQUAL_INT(0, breakpoint_ran("bookmark", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("bookmarks.project-maximum-number-bookmarks"), s_notice);
}

void test_the_bookmarks_are_the_rows_of_a_menu_that_opens_each_at_its_line(void)
{
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("bookmarks", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("bookmarks.none"), s_notice);
    TEST_ASSERT_FALSE(cli_line_commands_menu_taken());
    (void)EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "x.c", .line = 0u, .err_msg = EMBED_NULL);
    (void)EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "x.c", .line = 41u, .err_msg = EMBED_NULL);
    TEST_ASSERT_EQUAL_INT(1, breakpoint_ran("bookmarks", EMBED_NULL, 0u));
    TEST_ASSERT_TRUE(cli_line_commands_menu_taken());
    TEST_ASSERT_FALSE(cli_line_commands_menu_taken());
    TEST_ASSERT_EQUAL_UINT(2u, menus_own_count());
    CommandLineItem item;
    TEST_ASSERT_TRUE(menus_own_read(&(MenusCfg){.at = 1u, .item = &item}));
    TEST_ASSERT_EQUAL_STRING("x.c:42", item.label);
    TEST_ASSERT_EQUAL_STRING("x.c:42", item.args);
    TEST_ASSERT_EQUAL_STRING("file-open", item.command);
    menus_close(&(MenusCfg){.level = 0u});
}
