// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_window_runs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/gui/src/window.c
//
// The window of the case is zeros, and no part of it draws. Its settings, panes, tools and questions are stand-ins
// that record what the source asked of them. So are the notices, the view on display, the tree's top and a file's
// language. The machine's processes, the debug sessions, the start of a session and the Debug pane's own commands are
// the case's too. The start records what the window asked for, and starts no debugger. The breakpoints, the JSON, the
// menus and the view switches are the tree's own, in a tree of the case
#include "includes/command_line/command_line.h"
#include "includes/debug/debug.h"
#include "includes/debug/debug_pane.h"
#include "includes/editor/view.h"
#include "includes/messages/messages.h"
#include "includes/plugins/plugins.h"
#include "ui/gui/src/window_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// what the parts did, each a word after a space
static char s_calls[2048];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, sizeof(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether `text` holds `part`
static int holds(const char *text, const char *part)
{
    return cellul.has(
        &(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES, .other = part, .other_cap = POOL_BYTES});
}

// the last notice's text
static char s_notice[ERR_MSG_MAX_LEN];

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, sizeof(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

// the view on display, -1 for none, its file, and whether the file's path reads
static int s_displayed;
static const char *s_displayed_path;
static int s_path_reads;

static int view_displayed_given(void)
{
    return s_displayed;
}

static int view_path_at_given(const ViewAtCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = s_displayed_path, .cap = PATH_MAX_LEN});
    return s_path_reads;
}

// the tree's top, NULL for none
static const char *s_root;

static const char *root_given(void)
{
    return s_root;
}

// whether the `length` bytes at `path` end with `end`
static int same_end(const char *path, unsigned long long length, const char *end)
{
    const unsigned long long size = CLI_UNITY_LENGTH(end);
    return cellul.eq(
        &(CatenaFinitaCfg){.src = path + length - size, .cap = size + 1u, .other = end, .other_cap = size + 1u});
}

// a file opened in a tab
static void file_open_given(const GuiWindowCtx *args)
{
    char word[PATH_MAX_LEN + 8u];
    VerbaLinea line = {word, sizeof(word), 0ULL};
    mmgr_line_put(&line, "open-");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    called(word);
}

// the formatter's language of a file, NULL for none, and its width, 0 for none
static const char *s_format_language;
static unsigned int s_format_width;

static int language_get_given(const CliFormatCfg *args)
{
    if (s_format_language != NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id, .src = s_format_language, .cap = NAME_MAX_LEN});
    }
    return s_format_language != NULL;
}

static int width_given(const CliFormatPathLanguageCfg *args)
{
    *args->width = s_format_width;
    return s_format_width != 0u;
}

// A mount of a file or a folder beside the tree: whether it refuses, with why where the case names one. A mount that
// works takes the name m1
static int s_mount_refused;
static const char *s_mount_why;

static int mount_given(const PathErrMsgNameCtx *args)
{
    if (s_mount_refused)
    {
        mmgr_line_put(args->err_msg, s_mount_why);
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->name_out, .src = "m1", .cap = NAME_MAX_LEN});
    return 1;
}

// The trust of the tree: whether the reader answered, and what. The dialog opens where the case says, and records
// its body. The store of an answer refuses where the case says, with why
static int s_answered;
static int s_trusted;
static int s_dialog_opens;
static char s_dialog_body[DIALOG_BODY];
static unsigned int s_dialog_owner;
static int s_answer_refused;

static int trust_answer_given(const CliTrustTreeCfg *args)
{
    *args->trusted = s_trusted;
    return s_answered;
}

static int dialog_ask_given(const GuiWindowDialogAskCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_dialog_body, .src = args->body, .cap = sizeof(s_dialog_body)});
    s_dialog_owner = args->owner;
    called("dialog");
    return s_dialog_opens;
}

static int answer_set_given(const CliTrustFolderCfg *args)
{
    if (s_answer_refused)
    {
        mmgr_line_put(args->err_msg, "read-only store");
        return 0;
    }
    called(args->trusted_value ? "trusted" : "untrusted");
    return 1;
}

// a script plugin's question of a right, where one waits, and the answer that it got
static int s_question_waits;
static unsigned int s_rights_answer;

static int question_given(const CliScriptsQuestionCfg *args)
{
    if (s_question_waits)
    {
        mmgr_line_put(args->title, "A plugin");
        mmgr_line_put(args->body, "wants the network");
    }
    return s_question_waits;
}

static void answered_given(const CliScriptsQuestionCfg *args)
{
    s_rights_answer = args->answer;
    called("answered");
}

static int save_all_given(int rested)
{
    (void)rested;
    called("save-all");
    return 1;
}

// the environment of the case has no name
static int environment_read_given(const QueryNameValueCtx *args)
{
    (void)args;
    return 0;
}

static const CliFormatNs s_test_format = {.language_get = language_get_given};
static const CliFormatPathLanguageNs s_test_format_width = {.width = width_given};
static const PathErrMsgNameNs s_test_mount = {.mount = mount_given};
static const QueryNameValueNs s_test_environment = {.environment_read = environment_read_given};
static const GuiWindowDialogAskNs s_test_dialog = {.ask = dialog_ask_given};
static const CliTrustFolderNs s_test_trust = {.answer_set = answer_set_given};
static const CliScriptsQuestionNs s_test_question = {.question = question_given, .answered = answered_given};

// the source compiled here, with the stand-ins of the case
// A stand-in of a function of the window has the name of that function. The macro gives the function of the source
// another name. A call of the source has its function in parentheses, and thus it reaches the stand-in
static void(window_file_open)(const GuiWindowCtx *args);

#define notice_post notice_given
#define editor_view_displayed view_displayed_given
#define view_path_at view_path_at_given
#define command_line_root root_given
#define window_file_open(args_) window_file_open_source(args_)
#define cli_format_table s_test_format
#define cli_format_path_language s_test_format_width
#define path_err_msg_name_internal s_test_mount
#define query_name_value_internal s_test_environment
#define cli_trust_answer trust_answer_given
#define gui_window_dialog_asking s_test_dialog
#define cli_trust_folder s_test_trust
#define cli_scripts_question_table s_test_question
#define cli_save_commands_all save_all_given
#undef EMBED_CALL
#define EMBED_CALL(entry_, ArgsType_, ...) (entry_)(&(ArgsType_){__VA_ARGS__})
#include "ui/gui/src/window.c"
#undef notice_post
#undef editor_view_displayed
#undef view_path_at
#undef command_line_root
#undef window_file_open
#undef cli_format_table
#undef cli_format_path_language
#undef path_err_msg_name_internal
#undef query_name_value_internal
#undef cli_trust_answer
#undef gui_window_dialog_asking
#undef cli_trust_folder
#undef cli_scripts_question_table
#undef cli_save_commands_all
#undef EMBED_CALL
#define EMBED_CALL(entry_, ArgsType_, ...) entry_(&(ArgsType_){__VA_ARGS__})

static void window_file_open(const GuiWindowCtx *args)
{
    file_open_given(args);
}

// ---- the fixture ----

static WindowWindow s_test_window;
static ViewFrame s_frame;
static char s_tree[PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    s_format_language = NULL;
    s_format_width = 0u;
    s_mount_refused = 0;
    s_mount_why = "";
    s_answered = 0;
    s_trusted = 0;
    s_dialog_opens = 1;
    s_dialog_body[0] = '\0';
    s_dialog_owner = 99u;
    s_answer_refused = 0;
    s_question_waits = 1;
    s_rights_answer = 99u;
    s_window_woken = NULL;
    memor.set(&(MemoriaCfg){.dst = &s_test_window, .val = 0, .bytes = sizeof(s_test_window)});
    cli_view_panes_begin();
    s_test_window.chrome.side_menu.panes = cli_view_panes_sides();
    memor.set(&(MemoriaCfg){.dst = &s_frame, .val = 0, .bytes = sizeof(s_frame)});
    s_test_window.pending = 0;
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    s_displayed = -1;
    s_displayed_path = "a.c";
    s_path_reads = 1;
    cli_unity_folder("window_runs_tree", s_tree);
    s_root = s_tree;
}

void tearDown(void)
{
}

// the view on display as the file `path`, its cursor on the line `line` from 0
static void displayed(const char *path, unsigned long long line)
{
    s_displayed = 0;
    s_displayed_path = path;
    s_frame.cursor.line = line;
    s_test_window.editor.frame = &s_frame;
}

// ---- the View menu ----

void test_a_tool_is_found_by_its_name(void)
{
    // the tool's place in the list, wherever a tool put before it moves it
    const unsigned int debug = window_tool_named(&(GuiWindowCtx){.name = "debug"});
    TEST_ASSERT_TRUE(debug < g_tools_count);
    TEST_ASSERT_EQUAL_STRING("debug", g_tools[debug].name);
    TEST_ASSERT_EQUAL_UINT(g_tools_count, window_tool_named(&(GuiWindowCtx){.name = "nowhere"}));
}

// ---- the place on display ----

void test_the_place_on_display_is_its_file_and_its_cursors_line(void)
{
    char path[PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    TEST_ASSERT_FALSE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_test_window, .value_out = path, .row_out = &row}));
    s_displayed = 0;
    TEST_ASSERT_FALSE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_test_window, .value_out = path, .row_out = &row}));
    displayed("b.c", 4ULL);
    s_path_reads = 0;
    TEST_ASSERT_FALSE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_test_window, .value_out = path, .row_out = &row}));
    s_path_reads = 1;
    TEST_ASSERT_TRUE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_test_window, .value_out = path, .row_out = &row}));
    TEST_ASSERT_EQUAL_STRING("b.c", path);
    TEST_ASSERT_EQUAL_UINT64(4ULL, row);
}

// ---- the margin ----

// a step of the margin for the editor's file `path`
static void margin_stepped(const char *path)
{
    s_test_window.editor.path = path;
    window_margin_step(&(GuiWindowCtx){.window = &s_test_window});
}

void test_the_margin_is_the_formatters_width_of_the_editors_file(void)
{
    s_format_language = "c";
    s_format_width = 100u;
    margin_stepped("m.c");
    TEST_ASSERT_EQUAL_UINT(100u, s_test_window.editor.margin);
    TEST_ASSERT_TRUE(s_test_window.pending);
    // the same file reads nothing again
    s_format_width = 80u;
    margin_stepped("m.c");
    TEST_ASSERT_EQUAL_UINT(100u, s_test_window.editor.margin);
    // a language with no width and a file with no language. Then an editor with no file, and a window with no tree
    margin_stepped("n.c");
    TEST_ASSERT_EQUAL_UINT(80u, s_test_window.editor.margin);
    s_format_width = 0u;
    margin_stepped("o.c");
    TEST_ASSERT_EQUAL_UINT(0u, s_test_window.editor.margin);
    s_format_language = NULL;
    margin_stepped("p.c");
    margin_stepped(NULL);
    TEST_ASSERT_EQUAL_UINT(0u, s_test_window.editor.margin);
    s_root = NULL;
    margin_stepped("q.c");
    TEST_ASSERT_EQUAL_UINT(0u, s_test_window.editor.margin);
}

// ---- the File menu's paths and notices ----

void test_a_notice_of_a_failure_names_what_failed(void)
{
    window_failed_notice(&(GuiWindowCtx){.key = "window-runs.window-could-not-open", .name = "why"});
    TEST_ASSERT_TRUE(holds(s_notice, "why"));
}

// ---- a window of its own ----

void test_a_file_of_orior_opens_mounted_beside_the_tree_and_a_refusal_says_why(void)
{
    window_own_file_open(&(GuiWindowCtx){.window = &s_test_window, .name = "/home/me/.orior/settings.json"});
    TEST_ASSERT_EQUAL_STRING(" open-@m1", s_calls);
    s_mount_refused = 1;
    s_mount_why = "no such file";
    window_own_file_open(&(GuiWindowCtx){.window = &s_test_window, .name = "/nowhere"});
    TEST_ASSERT_TRUE(holds(s_notice, "no such file"));
    s_mount_why = "";
    s_notice[0] = '\0';
    window_own_file_open(&(GuiWindowCtx){.window = &s_test_window, .name = "/nowhere"});
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
}

// ---- the trust and the rights ----

// the trust question asked: what the call returns
static int trust_asked(void)
{
    return window_trust_ask(&(GuiWindowCtx){.window = &s_test_window});
}

void test_the_trust_question_says_what_the_tree_has_and_a_dialog_that_does_not_open_asks_nothing(void)
{
    TEST_ASSERT_TRUE(trust_asked());
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-runs.trust-ask"), s_dialog_body);
    TEST_ASSERT_EQUAL_UINT(VIEW_MAIN, s_dialog_owner);
    TEST_ASSERT_TRUE(s_test_window.trust_asked);
    s_answered = 1;
    s_trusted = 1;
    TEST_ASSERT_TRUE(trust_asked());
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-runs.trust-on"), s_dialog_body);
    s_trusted = 0;
    s_test_window.preferences_view.preferences.displayed = 1;
    s_test_window.preferences_view.preferences.focused = 1;
    TEST_ASSERT_TRUE(trust_asked());
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-runs.trust-off"), s_dialog_body);
    TEST_ASSERT_EQUAL_UINT(VIEW_PREFERENCES, s_dialog_owner);
    s_test_window.preferences_view.preferences.focused = 0;
    TEST_ASSERT_TRUE(trust_asked());
    TEST_ASSERT_EQUAL_UINT(VIEW_MAIN, s_dialog_owner);
    s_test_window.trust_asked = 0;
    s_dialog_opens = 0;
    TEST_ASSERT_FALSE(trust_asked());
    TEST_ASSERT_FALSE(s_test_window.trust_asked);
}

// the dialog ended with `type` and `button`, then the trust's answer taken
static void trust_answered(int asked, unsigned int type, unsigned int button)
{
    s_test_window.trust_asked = asked;
    s_test_window.dialog_answer = (DialogChange){type, button};
    window_trust_answered(&(GuiWindowCtx){.window = &s_test_window});
}

void test_the_trust_answer_goes_into_the_store_and_a_close_stores_nothing(void)
{
    trust_answered(0, DIALOG_ANSWERED, 0u);
    trust_answered(1, DIALOG_NOTHING, 0u);
    trust_answered(1, DIALOG_CLOSED, 0u);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    TEST_ASSERT_FALSE(s_test_window.trust_asked);
    trust_answered(1, DIALOG_ANSWERED, 0u);
    TEST_ASSERT_EQUAL_STRING(" trusted", s_calls);
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.trusted"), s_notice);
    trust_answered(1, DIALOG_ANSWERED, 1u);
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.not-trusted"), s_notice);
    s_answer_refused = 1;
    trust_answered(1, DIALOG_ANSWERED, 0u);
    TEST_ASSERT_TRUE(holds(s_notice, "read-only store"));
}

// a script plugin's question asked where it can be
static void rights_asked(void)
{
    window_rights_ask(&(GuiWindowCtx){.window = &s_test_window});
}

void test_a_rights_question_waits_for_no_dialog_and_one_that_does_not_open_refuses_the_right(void)
{
    // a question asked already, a trust question that waits, and a dialog on display: no question now
    s_test_window.rights_asked = 1;
    rights_asked();
    s_test_window.rights_asked = 0;
    s_test_window.trust_asked = 1;
    rights_asked();
    s_test_window.trust_asked = 0;
    s_test_window.dialog.displayed = 1;
    rights_asked();
    s_test_window.dialog.displayed = 0;
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // no question that waits, then one asked, then one whose dialog does not open
    s_question_waits = 0;
    rights_asked();
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    s_question_waits = 1;
    rights_asked();
    TEST_ASSERT_TRUE(s_test_window.rights_asked);
    TEST_ASSERT_EQUAL_UINT(VIEW_MAIN, s_dialog_owner);
    s_test_window.rights_asked = 0;
    s_test_window.preferences_view.preferences.displayed = 1;
    s_test_window.preferences_view.preferences.focused = 1;
    rights_asked();
    TEST_ASSERT_TRUE(s_test_window.rights_asked);
    TEST_ASSERT_EQUAL_UINT(VIEW_PREFERENCES, s_dialog_owner);
    TEST_ASSERT_EQUAL_STRING("wants the network", s_dialog_body);
    // the dialog over the main window where Preferences do not have the keys
    s_test_window.rights_asked = 0;
    s_test_window.preferences_view.preferences.focused = 0;
    rights_asked();
    TEST_ASSERT_EQUAL_UINT(VIEW_MAIN, s_dialog_owner);
    s_test_window.rights_asked = 0;
    s_dialog_opens = 0;
    rights_asked();
    TEST_ASSERT_FALSE(s_test_window.rights_asked);
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_UNASKED, s_rights_answer);
}

// the dialog ended with `type` and `button`, then the right's answer taken
static void rights_answered(int asked, unsigned int type, unsigned int button)
{
    s_test_window.rights_asked = asked;
    s_test_window.dialog_answer = (DialogChange){type, button};
    window_rights_answered(&(GuiWindowCtx){.window = &s_test_window});
}

void test_a_rights_answer_allows_refuses_or_leaves_the_right_unasked(void)
{
    rights_answered(0, DIALOG_ANSWERED, 0u);
    rights_answered(1, DIALOG_NOTHING, 0u);
    TEST_ASSERT_EQUAL_UINT(99u, s_rights_answer);
    rights_answered(1, DIALOG_ANSWERED, 0u);
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_ALLOWED, s_rights_answer);
    rights_answered(1, DIALOG_ANSWERED, 1u);
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_REFUSED, s_rights_answer);
    rights_answered(1, DIALOG_CLOSED, 0u);
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_UNASKED, s_rights_answer);
}
