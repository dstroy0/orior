// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_symbol_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/symbol_commands.c
//
// The references and the language servers are stand-ins that keep what they get and give what the case says
#include "includes/develop/editor/view.h"
#include "includes/develop/servers/servers.h"
#include "includes/develop/servers/servers_internal.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/code/references.h"
#include "ui/cli/src/command_line/symbol_commands.h"
#include "ui/cli/src/command_line/view_layout.h"
#include "ui/cli/src/command_line/view_opens.h"
#include "ui/cli/src/command_line/view_panes.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_tree[PATH_MAX_LEN];
static char s_notice[ERR_MSG_MAX_LEN];
static int s_failed;
static char s_asked[64];
// the name and the place that a call of the references got, what it gives, and why not
static char s_name[NAME_MAX_LEN];
static unsigned int s_line;
static unsigned int s_col;
static int s_finds;
static const char *s_why;
static unsigned int s_rows;
// what the ask of the actions got and gives, and the title and the edits of an action
static char s_only[64];
static TextPosition s_from;
static TextPosition s_to;
static const char *s_titles;
static int s_count;
static char s_title[128];
static const char *s_edits;
static int s_acts;
static int s_writes;

static void text_kept(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, (embed_word)capacity, 0ULL};
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

static void notice_given(const NoticesCfg *args)
{
    text_kept(s_notice, EMBED_SIZEOF(s_notice), args->text);
    s_failed = args->failed;
}

static const char *root_given(void)
{
    return s_tree;
}

static int ask_given(const CliViewCommandsCfg *args)
{
    text_kept(s_asked, EMBED_SIZEOF(s_asked), args->name);
    return 1;
}

// whether the first reading of the tree still runs
static int s_unwalked;

static int unwalked_given(void)
{
    return s_unwalked;
}

static int definition_given(const CliReferencesPlaceCfg *args)
{
    text_kept(s_name, EMBED_SIZEOF(s_name), args->name);
    text_kept(args->path_out, PATH_MAX_LEN, "other.c");
    *args->line_out = 6ULL;
    *args->col_out = 4ULL;
    return s_unwalked ? -1 : s_finds;
}

static int find_given(const CliReferencesPlaceCfg *args)
{
    s_line = args->line;
    s_col = args->col;
    mmgr_line_put(args->err_msg, s_why);
    return s_finds;
}

// the searches that go on, and whether the last one was for callers
static int s_searches;
static int s_callers;

static void begin_given(const CliReferencesPlaceCfg *args)
{
    s_line = args->line;
    s_col = args->col;
    s_callers = args->callers;
    s_searches = 1;
}

static int ended_given(const CliReferencesPlaceCfg *args)
{
    if (!s_searches)
    {
        return 0;
    }
    s_searches = 0;
    mmgr_line_put(args->err_msg, s_why);
    *args->found_out = s_finds;
    return 1;
}

static int reading_given(void)
{
    return s_searches;
}

static int rename_given(const CliReferencesPlaceCfg *args)
{
    text_kept(s_name, EMBED_SIZEOF(s_name), args->name);
    *args->files_out = 2u;
    return find_given(args);
}

static unsigned int rows_given(void)
{
    return s_rows;
}

// the first row is the row of a file, and the others are places
static int row_given(const CliReferencesAtRowCfg *args)
{
    args->row->type = (args->at == 0u) ? (CLI_REFERENCES_ROW_PLACE + 1u) : CLI_REFERENCES_ROW_PLACE;
    return args->at < s_rows;
}

static const char *report_given(const CliReferencesLengthCfg *args)
{
    text_kept(args->name_out, NAME_MAX_LEN, "area");
    return args->text_out;
}

static int actions_given(const ServersActionsCfg *args)
{
    text_kept(s_only, EMBED_SIZEOF(s_only), (args->only != EMBED_NULL) ? args->only : "");
    s_from = args->from;
    s_to = args->to;
    mmgr_line_put(args->out, s_titles);
    mmgr_line_put(args->err_msg, s_why);
    return s_count;
}

static int act_given(const ServersActionsCfg *args)
{
    text_kept(s_title, EMBED_SIZEOF(s_title), args->title);
    mmgr_line_put(args->out, s_edits);
    mmgr_line_put(args->err_msg, s_acts ? "" : s_why);
    return s_acts;
}

static int edits_given(const ServersEditsCfg *args)
{
    mmgr_line_put(args->err_msg, s_why);
    return s_writes;
}

static const struct
{
    int (*ask)(const CliViewCommandsCfg *args);
} s_test_view = {ask_given};

// the job that a worker has, which a case runs, and whether the pool has a cell for one
static ServersJob s_job;
static int s_jobs_taken;

static int later_given(const ServersRunCtx *args)
{
    s_job = s_jobs_taken ? args->run : EMBED_NULL;
    return s_jobs_taken;
}

static const struct
{
    int (*later)(const ServersRunCtx *args);
} s_test_run = {later_given};

#define notice_post notice_given
#define command_line_root root_given
#define cli_view_commands s_test_view
#define tree_unwalked unwalked_given
#define cli_references_definition definition_given
#define cli_references_begin begin_given
#define cli_references_ended ended_given
#define cli_references_reading reading_given
#define cli_references_rename rename_given
#define cli_references_rows rows_given
#define cli_references_row row_given
#define cli_references_report report_given
#define servers_actions actions_given
#define servers_act act_given
#define servers_edits_write edits_given
#define servers_run_internal s_test_run
#include "ui/cli/src/command_line/symbol_commands.c"
#undef notice_post
#undef command_line_root
#undef cli_view_commands
#undef tree_unwalked
#undef cli_references_definition
#undef cli_references_begin
#undef cli_references_ended
#undef cli_references_reading
#undef cli_references_rename
#undef cli_references_rows
#undef cli_references_row
#undef cli_references_report
#undef servers_actions
#undef servers_act
#undef servers_edits_write
#undef servers_run_internal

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
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_begun();
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    views_ended();
    cli_view_panes_begin();
    cli_unity_folder("build/symbol_tree", s_tree);
    s_notice[0] = '\0';
    s_failed = 0;
    s_asked[0] = '\0';
    s_name[0] = '\0';
    s_finds = 1;
    s_why = "";
    s_rows = 3u;
    s_only[0] = '\0';
    s_titles = "Add it\nRemove it\n";
    s_count = 2;
    s_title[0] = '\0';
    s_edits = "";
    s_acts = 1;
    s_writes = 1;
    s_wish = 0u;
    s_peeks = 0;
    s_unwalked = 0;
    s_definition.waits = 0;
    s_searches = 0;
    s_job = EMBED_NULL;
    s_jobs_taken = 1;
    s_fixes.going = 0;
    s_fixes.waits = 0;
    (void)cli_view_opens_taken();
}

void tearDown(void)
{
    views_ended();
}

// the command `name` with the word `word`, EMBED_NULL for none: what it gave, -1 where the module has no command of the
// name
static int ran(const char *name, const char *word)
{
    const char *const words[1] = {word};
    int answer = -1;
    (void)cli_symbol_commands_command(&(CliViewCommandsCfg){
        .name = name, .words = words, .count = (word != EMBED_NULL) ? 1u : 0u, .root = s_tree, .ran_out = &answer});
    return answer;
}

// the search `name` begun, and the step at its end
static void searched(const char *name)
{
    s_notice[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, ran(name, EMBED_NULL));
    TEST_ASSERT_TRUE(cli_symbol_commands_waits());
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    TEST_ASSERT_TRUE(cli_symbol_commands_step());
    TEST_ASSERT_FALSE(cli_symbol_commands_waits());
}

// the job of the worker run, and the step at its end
static void fixes_answered(void)
{
    const ServersJob job = s_job;
    TEST_ASSERT_NOT_NULL(job);
    s_job = EMBED_NULL;
    TEST_ASSERT_TRUE(cli_symbol_commands_waits());
    TEST_ASSERT_FALSE(cli_symbol_commands_step());
    job(&(ServersJobCfg){.size = 0ULL});
    TEST_ASSERT_TRUE(cli_symbol_commands_step());
}

// the fixes asked for by the command `name` with the word `word`, and answered
static void fixed(const char *name, const char *word)
{
    s_notice[0] = '\0';
    s_failed = 0;
    TEST_ASSERT_EQUAL_INT(1, ran(name, word));
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    fixes_answered();
}

// the file a.c on display, its text `text` and its cursor at `line`, `col`
static void displayed(const char *text, unsigned long long line, unsigned long long col)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const Position place = {line, col};
    cli_unity_file(s_tree, "a.c", text);
    TEST_ASSERT_TRUE_MESSAGE(view_file_open(s_tree, "a.c", 20u, 80u, &place, &err_msg) >= 0, why);
}

// ---- the cases ----

void test_each_command_needs_a_file_and_the_definition_a_name(void)
{
    static const char *const s_names[7] = {
        "definition", "find-all-references", "peek-call-hierarchy", "peek-definition",
        "rename",     "quick-fix",           "extract-function"};
    TEST_ASSERT_EQUAL_INT(-1, ran("nowhere", EMBED_NULL));
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        s_notice[0] = '\0';
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, ran(s_names[at], EMBED_NULL), s_names[at]);
        TEST_ASSERT_EQUAL_STRING(command_line_message("editor.no-file"), s_notice);
    }
    displayed("   \n", 0ULL, 1ULL);
    TEST_ASSERT_EQUAL_INT(0, ran("definition", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("editor.no-symbol"), s_notice);
    s_notice[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, ran("rename", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("editor.no-symbol"), s_notice);
    TEST_ASSERT_EQUAL_UINT(0u, cli_symbol_commands_wish_taken());
}

void test_the_definition_opens_its_file_or_a_peek(void)
{
    displayed("int area;\n", 0ULL, 5ULL);
    TEST_ASSERT_EQUAL_INT(1, ran("definition", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("area", s_name);
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL(open);
    TEST_ASSERT_EQUAL_STRING("other.c", open->path);
    TEST_ASSERT_TRUE(open->placed && (open->place.line == 6ULL) && (open->place.col == 4ULL));
    TEST_ASSERT_NULL(cli_symbol_commands_peek_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("peek-definition", EMBED_NULL));
    TEST_ASSERT_NULL(cli_view_opens_taken());
    const CliSymbolPeek *const peek = cli_symbol_commands_peek_taken();
    TEST_ASSERT_NOT_NULL(peek);
    TEST_ASSERT_TRUE(peek->one && (peek->line == 0ULL) && (peek->place.line == 6ULL));
    TEST_ASSERT_EQUAL_STRING("other.c", peek->path);
    TEST_ASSERT_NULL(cli_symbol_commands_peek_taken());
    s_finds = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("definition", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-commands.window-cannot-find-declaration"), s_notice);
}

void test_a_definition_waits_for_the_first_reading_of_the_tree_and_the_window_goes_on(void)
{
    displayed("int area;\n", 0ULL, 5ULL);
    TEST_ASSERT_FALSE(cli_symbol_commands_step());
    s_unwalked = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("definition", EMBED_NULL));
    TEST_ASSERT_TRUE(cli_symbol_commands_waits());
    TEST_ASSERT_NULL(cli_view_opens_taken());
    TEST_ASSERT_FALSE(cli_symbol_commands_step());
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    s_unwalked = 0;
    TEST_ASSERT_TRUE(cli_symbol_commands_step());
    TEST_ASSERT_FALSE(cli_symbol_commands_waits());
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL(open);
    TEST_ASSERT_EQUAL_STRING("other.c", open->path);
    TEST_ASSERT_FALSE(cli_symbol_commands_step());
    // the peek waits too, and the last ask alone goes on
    s_unwalked = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("definition", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("peek-definition", EMBED_NULL));
    s_unwalked = 0;
    TEST_ASSERT_TRUE(cli_symbol_commands_step());
    TEST_ASSERT_NULL(cli_view_opens_taken());
    TEST_ASSERT_NOT_NULL(cli_symbol_commands_peek_taken());
    // a name that the tree does not have gets its notice after the reading
    s_unwalked = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("definition", EMBED_NULL));
    s_unwalked = 0;
    s_finds = 0;
    TEST_ASSERT_TRUE(cli_symbol_commands_step());
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-commands.window-cannot-find-declaration"), s_notice);
}

void test_a_definition_that_waits_goes_with_the_cursor_or_the_view_it_was_for(void)
{
    char key[NAME_MAX_LEN];
    displayed("int area;\n", 0ULL, 5ULL);
    s_unwalked = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("definition", EMBED_NULL));
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    displayed("int area;\n", 0ULL, 1ULL);
    s_unwalked = 0;
    TEST_ASSERT_TRUE(cli_symbol_commands_step());
    TEST_ASSERT_NULL(cli_view_opens_taken());
    s_unwalked = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("definition", EMBED_NULL));
    views_ended();
    s_unwalked = 0;
    TEST_ASSERT_TRUE(cli_symbol_commands_step());
    TEST_ASSERT_NULL(cli_view_opens_taken());
    TEST_ASSERT_EQUAL_STRING("", s_notice);
}

void test_the_references_show_in_their_pane_or_in_a_peek(void)
{
    displayed("int area;\n", 0ULL, 5ULL);
    // the pane shows, and the next find reads it again
    searched("find-all-references");
    TEST_ASSERT_EQUAL_UINT(5u, s_col);
    const int tool = (int)EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = "references");
    TEST_ASSERT_EQUAL_INT(tool, cli_view_panes()->sides.displayed);
    TEST_ASSERT_EQUAL_UINT(0u, cli_symbol_commands_wish_taken());
    TEST_ASSERT_FALSE(s_callers);
    searched("show-call-hierarchy");
    TEST_ASSERT_TRUE(s_callers);
    TEST_ASSERT_EQUAL_UINT(CLI_SYMBOL_WISH_REFERENCES, cli_symbol_commands_wish_taken());
    searched("peek-references");
    const CliSymbolPeek *peek = cli_symbol_commands_peek_taken();
    TEST_ASSERT_NOT_NULL(peek);
    TEST_ASSERT_FALSE(peek->one);
    TEST_ASSERT_EQUAL_STRING("a.c", peek->path);
    TEST_ASSERT_EQUAL_STRING("", peek->name);
    searched("peek-call-hierarchy");
    peek = cli_symbol_commands_peek_taken();
    TEST_ASSERT_NOT_NULL(peek);
    TEST_ASSERT_EQUAL_STRING("area", peek->name);
    // the row of a file alone is no place to show
    s_rows = 1u;
    searched("peek-references");
    TEST_ASSERT_EQUAL_STRING(command_line_message("reference-peek.no-results"), s_notice);
    TEST_ASSERT_NULL(cli_symbol_commands_peek_taken());
    s_finds = 0;
    searched("find-all-references");
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.no-symbol"), s_notice);
    searched("show-call-hierarchy");
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.no-function"), s_notice);
    s_why = "no index";
    searched("find-all-references");
    TEST_ASSERT_EQUAL_STRING("no index", s_notice);
    // a peek goes with the cursor that it was for
    s_why = "";
    s_finds = 1;
    s_rows = 3u;
    TEST_ASSERT_EQUAL_INT(1, ran("peek-references", EMBED_NULL));
    displayed("int area;\n", 0ULL, 1ULL);
    TEST_ASSERT_TRUE(cli_symbol_commands_step());
    TEST_ASSERT_NULL(cli_symbol_commands_peek_taken());
}

void test_a_rename_takes_its_word_or_asks_for_the_box(void)
{
    displayed("int area;\n", 0ULL, 5ULL);
    TEST_ASSERT_EQUAL_INT(1, ran("rename", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_SYMBOL_WISH_RENAME, cli_symbol_commands_wish_taken());
    TEST_ASSERT_EQUAL_STRING("", s_name);
    s_finds = 3;
    TEST_ASSERT_EQUAL_INT(1, ran("rename", "surface"));
    TEST_ASSERT_EQUAL_STRING("surface", s_name);
    TEST_ASSERT_EQUAL_UINT(CLI_SYMBOL_WISH_SHOWN, cli_symbol_commands_wish_taken());
    TEST_ASSERT_TRUE(!s_failed && (s_notice[0] != '\0'));
    // the answer of the box renames at the place where the box opened
    const Position place = {2ULL, 7ULL};
    s_finds = 1;
    TEST_ASSERT_EQUAL_INT(1, cli_symbol_commands_renamed("a.c", &place, "surface"));
    TEST_ASSERT_EQUAL_UINT(2u, s_line);
    TEST_ASSERT_EQUAL_UINT(7u, s_col);
    (void)cli_symbol_commands_wish_taken();
    s_finds = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("rename", "surface"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.no-symbol"), s_notice);
    TEST_ASSERT_EQUAL_UINT(0u, cli_symbol_commands_wish_taken());
}

void test_the_fixes_are_the_rows_of_a_menu(void)
{
    char key[NAME_MAX_LEN];
    displayed("int area;\n", 0ULL, 5ULL);
    // a file that no server serves has no fix
    TEST_ASSERT_EQUAL_INT(0, ran("quick-fix", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.no-code-actions"), s_notice);
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    TEST_ASSERT_TRUE(view_served_set(&(ViewFullCfg){.key = key, .full = "/tree/a.c"}));
    fixed("quick-fix", EMBED_NULL);
    TEST_ASSERT_FALSE(cli_symbol_commands_waits());
    TEST_ASSERT_EQUAL_UINT(2u, menus_own_count());
    TEST_ASSERT_EQUAL_UINT(CLI_SYMBOL_WISH_ACTIONS, cli_symbol_commands_wish_taken());
    TEST_ASSERT_EQUAL_STRING("", s_only);
    TEST_ASSERT_EQUAL_STRING("", s_title);
    TEST_ASSERT_TRUE((s_from.line == s_to.line) && (s_from.col == s_to.col));
    s_count = 0;
    s_titles = "";
    fixed("quick-fix", EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.no-code-actions"), s_notice);
    s_count = -1;
    s_why = "no server";
    fixed("quick-fix", EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING("no server", s_notice);
    // one action of any kind still opens the menu, and the one action of a kind runs at once
    s_count = 1;
    s_why = "";
    s_titles = "Extract it\n";
    fixed("quick-fix", EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING("", s_title);
    fixed("extract-function", EMBED_NULL);
    fixes_answered();
    TEST_ASSERT_EQUAL_STRING("refactor.extract.function", s_only);
    TEST_ASSERT_EQUAL_STRING("Extract it", s_title);
}

void test_a_fix_writes_its_edits_and_says_what_it_did(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("quick-fix-apply", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("quick-fix-apply", s_asked);
    fixed("quick-fix-apply", "Add it");
    TEST_ASSERT_EQUAL_STRING("Add it", s_title);
    TEST_ASSERT_EQUAL_UINT(CLI_SYMBOL_WISH_SHOWN, cli_symbol_commands_wish_taken());
    TEST_ASSERT_FALSE(s_failed);
    s_acts = 0;
    s_why = "too late";
    fixed("quick-fix-apply", "Add it");
    TEST_ASSERT_TRUE(s_failed);
    // the action runs, and its edits do not go in
    s_acts = 1;
    s_edits = "[]";
    s_writes = -1;
    fixed("quick-fix-apply", "Add it");
    TEST_ASSERT_TRUE(s_failed);
    TEST_ASSERT_EQUAL_UINT(0u, cli_symbol_commands_wish_taken());
    // the pool has no cell for the job, and the action still runs
    s_writes = 1;
    s_jobs_taken = 0;
    s_title[0] = '\0';
    s_failed = 0;
    TEST_ASSERT_EQUAL_INT(1, ran("quick-fix-apply", "Add it"));
    TEST_ASSERT_TRUE(cli_symbol_commands_step());
    TEST_ASSERT_EQUAL_STRING("Add it", s_title);
    TEST_ASSERT_FALSE(s_failed);
}

// one character typed at the cursor of the view on display
static void typed(void)
{
    char key[NAME_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                     .input = &(ViewInput){.type = VIEW_TEXT, .text = "x", .length = 1ULL}, .err_msg = &err_msg);
}

void test_a_text_that_changes_before_the_answer_gets_no_menu_and_no_edit(void)
{
    char key[NAME_MAX_LEN];
    displayed("int area;\n", 0ULL, 5ULL);
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    TEST_ASSERT_TRUE(view_served_set(&(ViewFullCfg){.key = key, .full = "/tree/a.c"}));
    TEST_ASSERT_EQUAL_INT(1, ran("quick-fix", EMBED_NULL));
    typed();
    fixes_answered();
    TEST_ASSERT_EQUAL_UINT(0u, cli_symbol_commands_wish_taken());
    s_edits = "[]";
    s_writes = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("quick-fix-apply", "Add it"));
    typed();
    fixes_answered();
    TEST_ASSERT_TRUE(s_failed);
    TEST_ASSERT_EQUAL_UINT(0u, cli_symbol_commands_wish_taken());
    // with no edit since the ask, the same action goes in
    fixed("quick-fix-apply", "Add it");
    TEST_ASSERT_FALSE(s_failed);
    TEST_ASSERT_EQUAL_UINT(CLI_SYMBOL_WISH_SHOWN, cli_symbol_commands_wish_taken());
}

void test_an_ask_waits_for_the_end_of_the_one_that_runs(void)
{
    char key[NAME_MAX_LEN];
    displayed("int area;\n", 0ULL, 5ULL);
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    TEST_ASSERT_TRUE(view_served_set(&(ViewFullCfg){.key = key, .full = "/tree/a.c"}));
    TEST_ASSERT_EQUAL_INT(1, ran("quick-fix", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("quick-fix-apply", "Add it"));
    // a fix to apply keeps its place
    TEST_ASSERT_EQUAL_INT(0, ran("quick-fix", EMBED_NULL));
    fixes_answered();
    TEST_ASSERT_EQUAL_UINT(0u, cli_symbol_commands_wish_taken());
    TEST_ASSERT_EQUAL_STRING("", s_title);
    fixes_answered();
    TEST_ASSERT_EQUAL_STRING("Add it", s_title);
    TEST_ASSERT_EQUAL_UINT(CLI_SYMBOL_WISH_SHOWN, cli_symbol_commands_wish_taken());
    TEST_ASSERT_FALSE(cli_symbol_commands_waits());
}
