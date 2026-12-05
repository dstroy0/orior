// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_window_runs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/gui/src/window_runs.c
//
// The window of the case is zeros, and no part of it draws. Its settings, panes, tools and questions are stand-ins
// that record what the source asked of them. So are the notices, the view on display, the tree's top and a file's
// language. The machine's processes, the debug sessions, the start of a session and the Debug pane's own commands are
// the case's too. The start records what the window asked for, and starts no debugger. The breakpoints, the JSON, the
// menus and the view switches are the tree's own, in a tree of the case
#include "ui/cli/src/command_line/command_line.h"
#include "ui/cli/src/debug/debug.h"
#include "ui/cli/src/debug/debug_pane.h"
#include "ui/cli/src/editor/view.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/plugins/plugins.h"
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
        &(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES, .other = part, .other_cap = CLI_POOL_BYTES});
}

// a setting saved, as `key=value`
static void setting_save_given(const GuiWindowCtx *args)
{
    char word[128];
    VerbaLinea line = {word, sizeof(word), 0ULL};
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, '=');
    mmgr_line_put(&line, args->value);
    (void)mmgr_line_finish(&line);
    called(word);
}

static void pane_read_event_given(const GuiWindowCtx *args)
{
    (void)args;
    called("pane-event");
}

static void autohide_given(const GuiWindowCtx *args)
{
    called(args->on ? "autohide-on" : "autohide-off");
}

// a tool turned, by its name; whether the tool shows; and the words that a command asks for, with the answer
static int s_tool_shown;
static int s_asked;

static void tool_toggle_given(const GuiWindowCtx *args)
{
    char word[64];
    VerbaLinea line = {word, sizeof(word), 0ULL};
    mmgr_line_put(&line, "toggle-");
    mmgr_line_put(&line, g_gui_tools[args->at].name);
    (void)mmgr_line_finish(&line);
    called(word);
}

static int tool_shown_given(const GuiWindowCtx *args)
{
    (void)args;
    return s_tool_shown;
}

static int words_ask_given(const GuiWindowCtx *args)
{
    char word[64];
    VerbaLinea line = {word, sizeof(word), 0ULL};
    mmgr_line_put(&line, "ask-");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    called(word);
    return s_asked;
}

static void menus_positioned_given(const GuiWindowCtx *args)
{
    (void)args;
    called("menus");
}

// the last notice's text
static char s_notice[CLI_ERR_MSG_MAX_LEN];

static void notice_given(const CliNoticesCfg *args)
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

static int view_path_at_given(const CliViewAtCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = s_displayed_path, .cap = CLI_PATH_MAX_LEN});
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

// a file's language by the end of its name: .py is Python and .c is C, and any other has none
static int language_given(const CliPluginsLanguagesPathCfg *args)
{
    const unsigned long long length = CLI_UNITY_LENGTH(args->path);
    const char *const language = ((length > 3u) && same_end(args->path, length, ".py"))  ? "python"
                                 : ((length > 2u) && same_end(args->path, length, ".c")) ? "c"
                                                                                         : NULL;
    if (language != NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id_out, .src = language, .cap = CLI_NAME_MAX_LEN});
    }
    return language != NULL;
}

// the machine's processes and the debug sessions as the case lists them, in the JSON that the CLI writes
static const char *s_processes;
static const char *s_sessions;

static void processes_given(const CliDebugOutErrMsgIdStepCfg *args)
{
    mmgr_line_put(args->out, s_processes);
}

static void sessions_given(const CliDebugOutErrMsgIdStepCfg *args)
{
    mmgr_line_put(args->out, s_sessions);
}

// The start of a session: the members of the start that it got, and whether it starts. A start that does not start
// gives why where the case names one. One that starts writes its record, `{"id":` and the session's number
static char s_start_type[32];
static char s_start_language[CLI_NAME_MAX_LEN];
static char s_start_parent[32];
static int s_starts;
static const char *s_start_why;
static const char *s_started;

// the member `name` of the object `object` of `json`, as text into `out`, empty where there is none
static void member_text(const CliJson *json, unsigned int object, const char *name, char *out, unsigned long long size)
{
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = object, .name = name);
    unsigned long long length = 0ULL;
    const char *text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                                  .node = member, .length_pointer = &length);
    if ((text == NULL) && (member != CLI_JSON_NONE))
    {
        // a number reads as its text
        text = json->text + json->node[member].text;
        length = cellul.span(&(CatenaFinitaCfg){.src = text, .cap = 32ULL, .other = "0123456789"});
    }
    VerbaLinea line = {out, size, 0ULL};
    mmgr_line_put_n(&line, (text != NULL) ? text : "", (text != NULL) ? length : 0ULL);
    (void)mmgr_line_finish(&line);
}

static int start_given(const CliDebugRootCfg *args)
{
    member_text(args->json, args->start, "type", s_start_type, sizeof(s_start_type));
    member_text(args->json, args->start, "language", s_start_language, sizeof(s_start_language));
    member_text(args->json, args->start, "parent", s_start_parent, sizeof(s_start_parent));
    called("start");
    if (!s_starts)
    {
        mmgr_line_put(args->err_msg, s_start_why);
        return 0;
    }
    mmgr_line_put(args->out, s_started);
    return 1;
}

// the Debug pane's own commands: the tree's own names and least words, and a run that the case records
static int s_command_runs;

static int command_is_given(const CliDebugPaneCommandCfg *args)
{
    return cli_debug_pane_commands.command_is(args);
}

static unsigned int least_given(const CliDebugPaneCommandCfg *args)
{
    return cli_debug_pane_commands.least(args);
}

static int command_given(const CliDebugPaneCommandCfg *args)
{
    called((args->path != NULL) ? "command-at-file" : "command");
    return s_command_runs;
}

static void options_given(const CliDebugPaneCommandCfg *args)
{
    cli_debug_pane_commands.options(args);
}

static CliDebugSink sink_given(const CliDebugPaneViewCfg *args)
{
    return cli_debug_pane_view.sink(args);
}

static void view_set_given(const CliDebugPaneViewCfg *args)
{
    (void)args;
    called("pane-view");
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes, 0 for none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static size_t s_refused_size;

// a cell of `s_filled_after` bytes given, after which the owner's pool fills, so that the next cell finds no room
static size_t s_filled_after;

static void *temporary_refused(size_t size, const CellOwner *owner)
{
    void *const cell =
        ((s_refused_size != 0u) && (size == s_refused_size)) ? NULL : pool_guard()->temporary_buf_alloc(size, owner);
    if ((cell != NULL) && (s_filled_after != 0u) && (size == s_filled_after))
    {
        s_filled_after = 0u;
        cli_unity_pool_filled(owner);
    }
    return cell;
}

static const CliDebugRootNs s_test_debug_root = {.start = start_given};
static const CliDebugPaneCommandNs s_test_pane_commands = {
    .command_is = command_is_given, .least = least_given, .command = command_given, .options = options_given};
static const CliDebugPaneViewNs s_test_pane_view = {.sink = sink_given, .view_set = view_set_given};
static const CliPluginsLanguagesPathNs s_test_languages = {.language_for = language_given};

// the source compiled here, with the case's window parts, notices, view, tree, languages, debugger and guard
#define g_platform_guard s_test_guard
#define window_setting_save setting_save_given
#define window_pane_read_event pane_read_event_given
#define window_autohide autohide_given
#define window_tool_toggle tool_toggle_given
#define window_tool_shown tool_shown_given
#define window_words_ask words_ask_given
#define window_menus_positioned menus_positioned_given
#define cli_notice_post notice_given
#define cli_view_displayed view_displayed_given
#define cli_view_path_at view_path_at_given
#define cli_command_line_root root_given
#define cli_plugins_languages_path s_test_languages
#define cli_debug_processes processes_given
#define cli_debug_sessions sessions_given
#define cli_debug_root s_test_debug_root
#define cli_debug_pane_commands s_test_pane_commands
#define cli_debug_pane_view s_test_pane_view
#include "ui/gui/src/window_runs.c"
#undef g_platform_guard
#undef window_setting_save
#undef window_pane_read_event
#undef window_autohide
#undef window_tool_toggle
#undef window_tool_shown
#undef window_words_ask
#undef window_menus_positioned
#undef cli_notice_post
#undef cli_view_displayed
#undef cli_view_path_at
#undef cli_command_line_root
#undef cli_plugins_languages_path
#undef cli_debug_processes
#undef cli_debug_sessions
#undef cli_debug_root
#undef cli_debug_pane_commands
#undef cli_debug_pane_view

// ---- the fixture ----

static GuiWindow s_window;
static CliViewFrame s_frame;
static char s_tree[CLI_PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_filled_after = 0u;
    memor.set(&(MemoriaCfg){.dst = &s_window, .val = 0, .bytes = sizeof(s_window)});
    memor.set(&(MemoriaCfg){.dst = &s_frame, .val = 0, .bytes = sizeof(s_frame)});
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    s_tool_shown = 0;
    s_asked = 1;
    s_displayed = -1;
    s_displayed_path = "a.c";
    s_path_reads = 1;
    cli_unity_folder("window_runs_tree", s_tree);
    s_root = s_tree;
    s_processes = "[]";
    s_sessions = "[]";
    s_start_type[0] = '\0';
    s_start_language[0] = '\0';
    s_start_parent[0] = '\0';
    s_starts = 0;
    s_start_why = "";
    s_started = "";
    s_command_runs = 1;
    s_window_debug_mixed = 0ULL;
    // no breakpoint stays from an earlier case
    cli_unity_file(s_tree, "none.json", "{}");
    char why[CLI_ERR_MSG_MAX_LEN];
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(window_breakpoints_filed, GuiWindowCtx, .name = "none.json", .on = 0, .value_out = why), why);
}

void tearDown(void)
{
}

// the command `name` of the View menu with `count` words at `words`: what the call returns
static int view_ran(const char *name, const char *const *words, unsigned int count)
{
    return window_view_run(&(GuiWindowCtx){.window = &s_window, .name = name, .words = words, .count = count});
}

// the breakpoint command `name` with `count` words at `words`: what the call returns
static int breakpoint_ran(const char *name, const char *const *words, unsigned int count)
{
    return window_breakpoint_run(&(GuiWindowCtx){.window = &s_window, .name = name, .words = words, .count = count});
}

// the Run menu's or the Debug pane's command `name` with `count` words at `words`: what the call returns
static int debug_ran(const char *name, const char *const *words, unsigned int count)
{
    return window_debug_run(&(GuiWindowCtx){.window = &s_window, .name = name, .words = words, .count = count});
}

// the view on display as the file `path`, its cursor on the line `line` from 0
static void displayed(const char *path, unsigned long long line)
{
    s_displayed = 0;
    s_displayed_path = path;
    s_frame.cursor.line = line;
    s_window.editor.frame = &s_frame;
}

// ---- the View menu ----

void test_a_tool_is_found_by_its_name_and_a_switch_turns_or_takes_its_word(void)
{
    TEST_ASSERT_EQUAL_UINT(7u, window_tool_named(&(GuiWindowCtx){.name = "debug"}));
    TEST_ASSERT_EQUAL_UINT(g_gui_tools_count, window_tool_named(&(GuiWindowCtx){.name = "nowhere"}));
    const char *const on[1] = {"on"};
    const char *const off[1] = {"off"};
    TEST_ASSERT_TRUE(window_switch_next(&(GuiWindowCtx){.words = on, .count = 1u, .on = 1}));
    TEST_ASSERT_FALSE(window_switch_next(&(GuiWindowCtx){.words = off, .count = 1u, .on = 0}));
    TEST_ASSERT_TRUE(window_switch_next(&(GuiWindowCtx){.words = NULL, .count = 0u, .on = 0}));
    TEST_ASSERT_FALSE(window_switch_next(&(GuiWindowCtx){.words = NULL, .count = 0u, .on = 1}));
    TEST_ASSERT_TRUE(window_view_is(&(GuiWindowCtx){.name = "bracket-pairs"}));
    TEST_ASSERT_FALSE(window_view_is(&(GuiWindowCtx){.name = "debug"}));
}

void test_each_switch_of_the_view_menu_turns_and_goes_into_its_setting(void)
{
    static const char *const s_switches[9] = {"sticky-scroll", "smooth-scroll", "whitespace",
                                              "margin-line",   "bracket-pairs", "past-ends",
                                              "flick-scroll",  "focus-follows", "auto-collapse"};
    const char *const on[1] = {"on"};
    const char *const off[1] = {"off"};
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        s_calls[0] = '\0';
        TEST_ASSERT_TRUE_MESSAGE(view_ran(s_switches[at], on, 1u), s_switches[at]);
        TEST_ASSERT_TRUE_MESSAGE(holds(s_calls, "=true"), s_switches[at]);
        s_calls[0] = '\0';
        TEST_ASSERT_TRUE_MESSAGE(view_ran(s_switches[at], off, 1u), s_switches[at]);
        TEST_ASSERT_TRUE_MESSAGE(holds(s_calls, "=false"), s_switches[at]);
    }
    // the view reads its switch again, and the bracket pairs read their colors again
    TEST_ASSERT_TRUE(holds(s_calls, "autohide-off"));
    TEST_ASSERT_FALSE(cli_view_sticky());
    TEST_ASSERT_FALSE(cli_view_past_ends());
    s_window.flick_down = 4.0;
    TEST_ASSERT_TRUE(view_ran("flick-scroll", on, 1u));
    TEST_ASSERT_TRUE(s_window.flick_down == 4.0);
    TEST_ASSERT_TRUE(view_ran("flick-scroll", off, 1u));
    TEST_ASSERT_TRUE(s_window.flick_down == 0.0);
}

void test_a_pane_opens_shows_or_hides_its_tool_and_a_tool_view_turns_it(void)
{
    // no tool named: the window asks for the words. A tool that the window has not, or a menu, is no tool window
    TEST_ASSERT_TRUE(view_ran("pane-open", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" ask-pane-open", s_calls);
    const char *const nowhere[1] = {"nowhere"};
    TEST_ASSERT_FALSE(view_ran("pane-open", nowhere, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("view.tool-window-needed"), s_notice);
    const char *const more[1] = {"more"};
    TEST_ASSERT_FALSE(view_ran("pane-show", more, 1u));
    // Open a Pane shows a tool that does not show, and leaves one that does
    s_calls[0] = '\0';
    const char *const debug[1] = {"debug"};
    TEST_ASSERT_TRUE(view_ran("pane-open", debug, 1u));
    TEST_ASSERT_EQUAL_STRING(" toggle-debug", s_calls);
    s_tool_shown = 1;
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(view_ran("pane-open", debug, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // Show or Hide a Pane turns it as its second word says
    const char *const hide[2] = {"debug", "off"};
    TEST_ASSERT_TRUE(view_ran("pane-show", hide, 2u));
    TEST_ASSERT_EQUAL_STRING(" toggle-debug", s_calls);
    // a tool view turns its tool, and a view of no tool is no command
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(view_ran("terminal-view", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" toggle-terminal", s_calls);
    TEST_ASSERT_FALSE(view_ran("nowhere-view", NULL, 0u));
}

// ---- the breakpoints ----

void test_the_place_on_display_is_its_file_and_its_cursors_line(void)
{
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    TEST_ASSERT_FALSE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_window, .value_out = path, .row_out = &row}));
    s_displayed = 0;
    TEST_ASSERT_FALSE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_window, .value_out = path, .row_out = &row}));
    displayed("b.c", 4ULL);
    s_path_reads = 0;
    TEST_ASSERT_FALSE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_window, .value_out = path, .row_out = &row}));
    s_path_reads = 1;
    TEST_ASSERT_TRUE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_window, .value_out = path, .row_out = &row}));
    TEST_ASSERT_EQUAL_STRING("b.c", path);
    TEST_ASSERT_EQUAL_UINT64(4ULL, row);
}

void test_a_breakpoint_turns_at_the_cursor_and_is_set_and_taken_out_at_a_files_line(void)
{
    // no file on display: nothing turns
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(0u, cli_breakpoints_count());
    displayed("a.c", 2ULL);
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(1u, cli_breakpoints_count());
    TEST_ASSERT_TRUE(s_window.pending);
    // a line from 1, with a condition, a hit count and a message; a message alone; then one taken out
    const char *const edit[5] = {"b.c", "7", "x > 1", "3", "hit"};
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-edit", edit, 5u));
    TEST_ASSERT_EQUAL_UINT(2u, cli_breakpoints_count());
    const char *const message[3] = {"b.c", "9", "seen"};
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-message", message, 3u));
    const char *const bare[2] = {"b.c", "11"};
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-edit", bare, 2u));
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-message", bare, 2u));
    TEST_ASSERT_EQUAL_UINT(4u, cli_breakpoints_count());
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-remove", edit, 2u));
    TEST_ASSERT_EQUAL_UINT(3u, cli_breakpoints_count());
    // a line that is no number, a line 0, and no line: the notice says how to name one
    static const char *const s_lines[2] = {"x", "0"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        s_notice[0] = '\0';
        const char *const words[2] = {"b.c", s_lines[at]};
        TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-edit", words, 2u));
        TEST_ASSERT_EQUAL_STRING(cli_message("window-runs.type-file-path-line"), s_notice);
    }
    s_notice[0] = '\0';
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-remove", edit, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-runs.type-file-path-line"), s_notice);
    TEST_ASSERT_FALSE(breakpoint_ran("nowhere", NULL, 0u));
}

void test_the_breakpoints_go_to_a_file_of_the_tree_and_come_back_from_it(void)
{
    const char *const edit[2] = {"b.c", "7"};
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-edit", edit, 2u));
    TEST_ASSERT_TRUE(breakpoint_ran("export-breakpoints", NULL, 0u));
    const char *const saved[1] = {"saved.json"};
    TEST_ASSERT_TRUE(breakpoint_ran("export-breakpoints", saved, 1u));
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-remove", edit, 2u));
    TEST_ASSERT_EQUAL_UINT(0u, cli_breakpoints_count());
    TEST_ASSERT_TRUE(breakpoint_ran("import-breakpoints", saved, 1u));
    TEST_ASSERT_EQUAL_UINT(1u, cli_breakpoints_count());
    TEST_ASSERT_TRUE(breakpoint_ran("import-breakpoints", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(1u, cli_breakpoints_count());
}

void test_a_breakpoints_file_that_cannot_be_written_or_read_says_why(void)
{
    // a file outside the tree, and a tree with no top
    const char *const outside[1] = {"../outside.json"};
    TEST_ASSERT_TRUE(breakpoint_ran("export-breakpoints", outside, 1u));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    s_root = NULL;
    s_notice[0] = '\0';
    TEST_ASSERT_TRUE(breakpoint_ran("import-breakpoints", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.cannot-set-breakpoint"), s_notice);
    s_root = s_tree;
    // a folder where the file goes, and a write with no cell
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_folder("window_runs_tree/taken.json", folder);
    const char *const taken[1] = {"taken.json"};
    TEST_ASSERT_TRUE(breakpoint_ran("export-breakpoints", taken, 1u));
    TEST_ASSERT_TRUE(holds(s_notice, "taken.json"));
    s_refused_size = 16u;
    s_notice[0] = '\0';
    TEST_ASSERT_TRUE(breakpoint_ran("export-breakpoints", NULL, 0u));
    TEST_ASSERT_TRUE(holds(s_notice, "breakpoints.json"));
    s_refused_size = 0u;
    // a file that is not there, and one that is no breakpoints' JSON
    const char *const missing[1] = {"missing.json"};
    TEST_ASSERT_TRUE(breakpoint_ran("import-breakpoints", missing, 1u));
    TEST_ASSERT_TRUE(holds(s_notice, "missing.json"));
    cli_unity_file(s_tree, "broken.json", "{");
    const char *const broken[1] = {"broken.json"};
    s_notice[0] = '\0';
    TEST_ASSERT_TRUE(breakpoint_ran("import-breakpoints", broken, 1u));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
}

// ---- the debugger ----

void test_the_debug_pane_shows_once_with_its_view(void)
{
    window_debug_shown(&(GuiWindowCtx){.window = &s_window, .at = CLI_DEBUG_VIEW_CONSOLE});
    TEST_ASSERT_EQUAL_STRING(" toggle-debug pane-view", s_calls);
    s_window.side_menu.foot = 7;
    s_calls[0] = '\0';
    window_debug_shown(&(GuiWindowCtx){.window = &s_window, .at = CLI_DEBUG_VIEW_CONSOLE});
    TEST_ASSERT_EQUAL_STRING(" pane-view", s_calls);
}

void test_a_file_debugs_in_a_session_of_its_language_and_record_and_its_c_take_python_alone(void)
{
    // no file named and none on display, a name past a path's room, and a file of no language
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.no-file"), s_notice);
    static char s_long[CLI_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'p', .bytes = sizeof(s_long) - 1u});
    const char *const long_name[1] = {s_long};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug", long_name, 1u));
    const char *const text[1] = {"notes.txt"};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug", text, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.no-plugin"), s_notice);
    // Record and Debug File with Its C take Python alone
    const char *const c_file[1] = {"main.c"};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("record", c_file, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.record-debug-python"), s_notice);
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug-mixed", c_file, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.debug-c-python"), s_notice);
    // the file on display, and a start that refuses with why and with no why
    displayed("main.c", 0ULL);
    s_start_why = "no debugger here";
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("file", s_start_type);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    TEST_ASSERT_EQUAL_STRING("no debugger here", s_notice);
    s_start_why = "";
    const char *const py[1] = {"tool.py"};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("record", py, 1u));
    TEST_ASSERT_EQUAL_STRING("record", s_start_type);
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.debug-not-started"), s_notice);
}

void test_a_session_that_starts_shows_the_debug_pane_and_its_c_follows_its_process(void)
{
    s_starts = 1;
    s_started = "{\"id\":7}";
    const char *const py[1] = {"tool.py"};
    TEST_ASSERT_EQUAL_INT(1, debug_ran("debug-mixed", py, 1u));
    TEST_ASSERT_TRUE(holds(s_calls, "toggle-debug pane-view"));
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_window_debug_mixed);
    // the session reports no process yet: the window follows it still
    s_sessions = "[{\"id\":7},{\"id\":8,\"process\":5}]";
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_window_debug_mixed);
    // then it does, and a session of C attaches to it with the session as its parent
    s_sessions = "[{\"id\":7,\"process\":4321}]";
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
    TEST_ASSERT_EQUAL_STRING("process", s_start_type);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    TEST_ASSERT_EQUAL_STRING("7", s_start_parent);
    // with nothing to follow, the call does nothing
    s_calls[0] = '\0';
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // a record shorter than its number starts all the same
    s_started = "{}";
    TEST_ASSERT_EQUAL_INT(1, debug_ran("debug-mixed", py, 1u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
}

void test_a_session_followed_that_ends_or_has_no_cell_goes(void)
{
    s_window_debug_mixed = 9ULL;
    s_refused_size = WINDOW_DEBUG_LISTED;
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(9ULL, s_window_debug_mixed);
    s_refused_size = 0u;
    s_sessions = "[{\"id\":3}]";
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
}

void test_a_session_with_no_cell_for_its_request_does_not_start(void)
{
    const unsigned long long request = (2ULL * WINDOW_DEBUG_OPTION_TEXTS * (CLI_NAME_MAX_LEN + 3u)) + 256ULL;
    s_refused_size = request + CLI_UNITY_LENGTH("{\"type\":\"test\",\"id\":\"t1\"}");
    const char *const test[1] = {"t1"};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("test-debug", test, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.no-memory"), s_notice);
    s_refused_size = 0u;
    TEST_ASSERT_EQUAL_INT(2, debug_ran("test-debug", test, 1u));
    TEST_ASSERT_EQUAL_STRING("test", s_start_type);
    // no test named: the window asks for the words
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, debug_ran("test-debug", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" ask-test-debug", s_calls);
}

void test_the_debug_panes_own_commands_ask_for_their_words_and_then_run_at_the_file_on_display(void)
{
    TEST_ASSERT_TRUE(window_debug_is(&(GuiWindowCtx){.name = "attach-process"}));
    TEST_ASSERT_TRUE(window_debug_is(&(GuiWindowCtx){.name = "stepping"}));
    TEST_ASSERT_FALSE(window_debug_is(&(GuiWindowCtx){.name = "nowhere"}));
    TEST_ASSERT_EQUAL_INT(0, debug_ran("nowhere", NULL, 0u));
    // too few words: asked for, and a question that does not open
    TEST_ASSERT_EQUAL_INT(1, debug_ran("show-memory", NULL, 0u));
    s_asked = 0;
    TEST_ASSERT_EQUAL_INT(2, debug_ran("show-memory", NULL, 0u));
    // a command with its words, with no file on display and at one
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, debug_ran("stepping", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" command toggle-debug pane-view", s_calls);
    displayed("main.c", 3ULL);
    s_command_runs = 0;
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(2, debug_ran("machine-code", NULL, 0u));
    TEST_ASSERT_TRUE(holds(s_calls, " command-at-file"));
}

// ---- Attach to Process ----

// an attach to the process `pid`, its language the word `language` where that is not NULL
static void attached(const char *pid, const char *language)
{
    const char *const words[2] = {pid, language};
    s_start_language[0] = '\0';
    (void)debug_ran("attach-process", words, (language != NULL) ? 2u : 1u);
}

void test_an_attach_by_number_starts_python_for_a_python_program_and_c_for_any_other(void)
{
    s_processes = "[{\"pid\":10,\"name\":\"python3.12\",\"command\":\"\"},"
                  "{\"pid\":20,\"name\":\"server\",\"command\":\"\"},"
                  "{\"pid\":30,\"name\":\"Python\",\"command\":\"\"},"
                  "{\"pid\":40,\"name\":\"py\",\"command\":\"\"}]";
    attached("10", NULL);
    TEST_ASSERT_EQUAL_STRING("python", s_start_language);
    // a program whose name does not hold python, and one whose name is shorter than python, is C
    attached("20", NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    attached("40", NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    // the name's case does not count
    attached("30", NULL);
    TEST_ASSERT_EQUAL_STRING("python", s_start_language);
    // a number that no process has is C, and a language among the words wins over the program's
    attached("50", NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    attached("10", "rust");
    TEST_ASSERT_EQUAL_STRING("rust", s_start_language);
}

void test_an_attach_with_no_words_lists_the_processes_in_a_menu_and_one_with_no_number_says_so(void)
{
    s_processes = "[{\"pid\":10,\"name\":\"python3.12\",\"command\":\"\"},{\"pid\":20,\"command\":\"\"}]";
    TEST_ASSERT_EQUAL_INT(1, debug_ran("attach-process", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" menus", s_calls);
    TEST_ASSERT_EQUAL_UINT(2u, cli_menus_own_count());
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    // no process, a list past its cell, and a number with more after it
    s_processes = "[]";
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.no-process"), s_notice);
    s_refused_size = WINDOW_DEBUG_LISTED;
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-runs.window-cannot-get-memory"), s_notice);
    s_refused_size = 0u;
    const char *const odd[1] = {"12x"};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", odd, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.process-id-needed"), s_notice);
    const char *const empty[1] = {""};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", empty, 1u));
}

void test_an_attach_to_a_process_with_no_name_is_c_and_a_number_past_its_room_starts_nothing(void)
{
    s_processes = "[{\"pid\":20,\"command\":\"\"}]";
    attached("20", NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    static char s_digits[600];
    memor.set(&(MemoriaCfg){.dst = s_digits, .val = '1', .bytes = sizeof(s_digits) - 1u});
    s_calls[0] = '\0';
    attached(s_digits, NULL);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

// a text of the JSON `head`, then spaces past a list's cell
static const char *past_a_list(const char *head)
{
    static char s_past[WINDOW_DEBUG_LISTED + 16u];
    memor.set(&(MemoriaCfg){.dst = s_past, .val = ' ', .bytes = sizeof(s_past) - 1u});
    memor.cpy(&(MemoriaCfg){.dst = s_past, .src = head, .bytes = CLI_UNITY_LENGTH(head)});
    return s_past;
}

void test_a_list_of_processes_or_sessions_past_its_cell_or_no_json_reads_as_none(void)
{
    s_processes = past_a_list("[");
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.no-process"), s_notice);
    s_processes = "[";
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", NULL, 0u));
    s_window_debug_mixed = 7ULL;
    s_sessions = past_a_list("[");
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
    s_window_debug_mixed = 7ULL;
    s_sessions = "[";
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
}

void test_a_start_whose_text_passes_its_room_starts_nothing(void)
{
    // a file of the tree whose name quotes past the start's room, and a test whose name does
    static char s_name[1004];
    memor.set(&(MemoriaCfg){.dst = s_name, .val = '\x01', .bytes = 1000u});
    memor.cpy(&(MemoriaCfg){.dst = s_name + 1000, .src = ".py", .bytes = 4u});
    const char *const file[1] = {s_name};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug", file, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_start_type);
    static char s_test[CLI_NAME_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_test, .val = '\x01', .bytes = sizeof(s_test) - 1u});
    const char *const test[1] = {s_test};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("test-debug", test, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_start_type);
}

void test_a_plain_debug_that_starts_follows_no_process_and_a_call_with_no_key_records_nothing(void)
{
    s_starts = 1;
    s_started = "{\"id\":7}";
    const char *const py[1] = {"tool.py"};
    TEST_ASSERT_EQUAL_INT(1, debug_ran("debug", py, 1u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
    TEST_ASSERT_TRUE(window_debug_started(&(GuiWindowCtx){.window = &s_window, .name = "tool.py", .key = NULL}));
    TEST_ASSERT_EQUAL_STRING("file", s_start_type);
    // a record of the session longer than the call reads
    static char s_record[CLI_ERR_MSG_MAX_LEN + 64u];
    memor.set(&(MemoriaCfg){.dst = s_record, .val = '9', .bytes = sizeof(s_record) - 1u});
    memor.cpy(&(MemoriaCfg){.dst = s_record, .src = "{\"id\":", .bytes = 6u});
    s_started = s_record;
    TEST_ASSERT_EQUAL_INT(1, debug_ran("debug-mixed", py, 1u));
}

void test_a_request_that_the_pool_has_no_room_to_read_starts_nothing(void)
{
    const unsigned long long options = 2ULL * WINDOW_DEBUG_OPTION_TEXTS * (CLI_NAME_MAX_LEN + 3u);
    s_filled_after = options + 256ULL + CLI_UNITY_LENGTH("{\"type\":\"test\",\"id\":\"t1\"}");
    const char *const test[1] = {"t1"};
    const int ran = debug_ran("test-debug", test, 1u);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(2, ran);
    TEST_ASSERT_EQUAL_STRING("", s_start_type);
}
