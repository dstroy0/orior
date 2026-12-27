// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/debug_commands.c
//
// The debugger is a stand-in that keeps the start that it gets. Thus no case starts a program
#include "includes/develop/debug/debug.h"
#include "includes/develop/debug/debug_pane.h"
#include "includes/develop/editor/view.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/json_tree/json_tree.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/command_line/debug_commands.h"
#include "ui/cli/src/command_line/view_layout.h"
#include "ui/cli/src/command_line/view_panes.h"
#include "ui/cli/src/debug/breakpoints.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// what the parts did, each a word after a space
static char s_calls[2048];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether `text` holds `part`
static int holds(const char *text, const char *part)
{
    return cellul.has(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES, .other = part, .other_cap = POOL_BYTES});
}

// the words that a command asks for, and the answer
static int s_asked;

static int ask_given(const CliViewCommandsCfg *args)
{
    char word[64];
    VerbaLinea line = {word, EMBED_SIZEOF(word), 0ULL};
    mmgr_line_put(&line, "ask-");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    called(word);
    return s_asked;
}

// the last notice's text
static char s_notice[ERR_MSG_MAX_LEN];

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, EMBED_SIZEOF(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

// the tree's top
static char s_tree[PATH_MAX_LEN];

static const char *root_given(void)
{
    return s_tree;
}

// whether the `length` bytes at `path` end with `end`
static int same_end(const char *path, unsigned long long length, const char *end)
{
    const unsigned long long size = CLI_UNITY_LENGTH(end);
    return cellul.eq(
        &(CatenaFinitaCfg){.src = path + length - size, .cap = size + 1u, .other = end, .other_cap = size + 1u});
}

// a file's language by the end of its name: .py is Python and .c is C, and any other has none
static int language_given(const PluginsLanguagesPathCfg *args)
{
    const unsigned long long length = CLI_UNITY_LENGTH(args->path);
    const char *const language = ((length > 3u) && same_end(args->path, length, ".py"))  ? "python"
                                 : ((length > 2u) && same_end(args->path, length, ".c")) ? "c"
                                                                                         : EMBED_NULL;
    if (language != EMBED_NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id_out, .src = language, .cap = NAME_MAX_LEN});
    }
    return language != EMBED_NULL;
}

// the machine's processes and the debug sessions as the case lists them, in the JSON that the CLI writes
static const char *s_processes;
static const char *s_sessions;

static void processes_given(const DebugOutErrMsgIdStepCfg *args)
{
    mmgr_line_put(args->out, s_processes);
}

static void sessions_given(const DebugOutErrMsgIdStepCfg *args)
{
    mmgr_line_put(args->out, s_sessions);
}

// The start of a session: the members of the start that it got, and whether it starts. A start that does not start
// gives why where the case names one. One that starts writes its record, `{"id":` and the session's number
static char s_start_type[32];
static char s_start_language[NAME_MAX_LEN];
static char s_start_parent[32];
static char s_start_host[64];
static char s_start_port[32];
static char s_start_remote[64];
static int s_starts;
static const char *s_start_why;
static const char *s_started;

// the member `name` of the object `object` of `json`, as text into `out`, empty where there is none
static void member_text(const Json *json, unsigned int object, const char *name, char *out, unsigned long long size)
{
    const unsigned int member =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = object, .name = name);
    unsigned long long length = 0ULL;
    const char *text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                  .node = member, .length_pointer = &length);
    if ((text == EMBED_NULL) && (member != JSON_NONE))
    {
        // a number reads as its text
        text = json->text + json->node[member].text;
        length = cellul.span(&(CatenaFinitaCfg){.src = text, .cap = 32ULL, .other = "0123456789"});
    }
    VerbaLinea line = {out, size, 0ULL};
    mmgr_line_put_n(&line, (text != EMBED_NULL) ? text : "", (text != EMBED_NULL) ? length : 0ULL);
    (void)mmgr_line_finish(&line);
}

static int start_given(const DebugRootCfg *args)
{
    member_text(args->json, args->start, "type", s_start_type, EMBED_SIZEOF(s_start_type));
    member_text(args->json, args->start, "language", s_start_language, EMBED_SIZEOF(s_start_language));
    member_text(args->json, args->start, "parent", s_start_parent, EMBED_SIZEOF(s_start_parent));
    member_text(args->json, args->start, "host", s_start_host, EMBED_SIZEOF(s_start_host));
    member_text(args->json, args->start, "port", s_start_port, EMBED_SIZEOF(s_start_port));
    member_text(args->json, args->start, "remote", s_start_remote, EMBED_SIZEOF(s_start_remote));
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

static int command_is_given(const DebugPaneCommandCfg *args)
{
    return debug_pane_commands.command_is(args);
}

static unsigned int least_given(const DebugPaneCommandCfg *args)
{
    return debug_pane_commands.least(args);
}

static int command_given(const DebugPaneCommandCfg *args)
{
    called((args->path != EMBED_NULL) ? "command-at-file" : "command");
    return s_command_runs;
}

static void options_given(const DebugPaneCommandCfg *args)
{
    debug_pane_commands.options(args);
}

static DebugSink sink_given(const DebugPaneViewCfg *args)
{
    return debug_pane_view.sink(args);
}

static void view_set_given(const DebugPaneViewCfg *args)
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
static embed_word s_refused_size;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? EMBED_NULL
                                                                : pool_guard()->temporary_buf_alloc(size, owner);
}

static const struct
{
    int (*ask)(const CliViewCommandsCfg *args);
} s_test_view = {ask_given};

// Whether the events of the pane wait. The start of a thread: with `s_later` the case runs the job itself, and else the
// call that starts it runs it
static int s_held;
static int s_later;
static const Thread *s_job;

static void hold_given(const DebugPaneViewCfg *args)
{
    s_held = args->on;
}

static int job_start_given(const ThreadCtx *args)
{
    s_job = s_later ? args->thread : EMBED_NULL;
    return s_later;
}

static void job_waited_given(const ThreadCtx *args)
{
    (void)args;
}

static const struct
{
    int (*job_start)(const ThreadCtx *args);
    void (*job_waited)(const ThreadCtx *args);
} s_test_threads = {job_start_given, job_waited_given};
static const DebugRootNs s_test_debug_root = {.start = start_given};
static const DebugPaneCommandNs s_test_pane_commands = {
    .command_is = command_is_given, .least = least_given, .command = command_given, .options = options_given};
static const DebugPaneViewNs s_test_pane_view = {.sink = sink_given, .view_set = view_set_given, .hold = hold_given};
static const PluginsLanguagesPathNs s_test_languages = {.language_for = language_given};

#define g_platform_guard s_test_guard
#define notice_post notice_given
#define command_line_root root_given
#define cli_view_commands s_test_view
#define plugins_languages_path s_test_languages
#define debug_processes processes_given
#define debug_sessions sessions_given
#define debug_root s_test_debug_root
#define debug_pane_commands s_test_pane_commands
#define debug_pane_view s_test_pane_view
#define thread_internal s_test_threads
#include "ui/cli/src/command_line/debug_commands.c"
#undef g_platform_guard
#undef notice_post
#undef command_line_root
#undef cli_view_commands
#undef plugins_languages_path
#undef debug_processes
#undef debug_sessions
#undef debug_root
#undef debug_pane_commands
#undef debug_pane_view
#undef thread_internal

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
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    cli_view_panes_begin();
    cli_unity_folder("build/debug_tree", s_tree);
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    s_asked = 1;
    s_processes = "[]";
    s_sessions = "[]";
    s_start_type[0] = '\0';
    s_start_language[0] = '\0';
    s_start_parent[0] = '\0';
    s_start_host[0] = '\0';
    s_start_port[0] = '\0';
    s_start_remote[0] = '\0';
    s_starts = 0;
    s_start_why = "";
    s_started = "";
    s_command_runs = 1;
    s_followed = 0ULL;
    s_menu = 0;
    s_held = 0;
    s_later = 0;
    s_job = EMBED_NULL;
    s_start.going = 0;
    s_start.waits = 0;
    // no breakpoint stays from an earlier case
    EMBED_CALL(cli_breakpoints.begin, CliBreakpointsCfg, .root = EMBED_NULL);
}

void tearDown(void)
{
    views_ended();
}

// the command `name` with `count` words at `words`: what it gave, -1 where the module has no command of the name
static int debug_ran(const char *name, const char *const *words, unsigned int count)
{
    int answer = -1;
    (void)cli_debug_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = s_tree, .ran_out = &answer});
    return answer;
}

// the command `name` as debug_ran runs it, whose start ends in the step after it
static void started(const char *name, const char *const *words, unsigned int count)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, debug_ran(name, words, count), name);
    TEST_ASSERT_TRUE(cli_debug_commands_waits());
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cli_debug_commands_step(), name);
    TEST_ASSERT_FALSE(cli_debug_commands_waits());
}

// the file `name` of the tree on display
static void displayed(const char *name)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_file(s_tree, name, "one\n");
    TEST_ASSERT_TRUE_MESSAGE(view_file_open(s_tree, name, 20u, 80u, EMBED_NULL, &err_msg) >= 0, name);
}

// whether the pane of the debugger is at the foot
static int pane_footed(void)
{
    const int foot = cli_view_panes()->sides.foot;
    return (foot >= 0) && cellul.eq(&(CatenaFinitaCfg){
                              .src = cli_view_tools[(unsigned int)foot].name, .other = "debug", .cap = LABEL_MAX_LEN});
}

// ---- the debugger ----

void test_the_debug_pane_shows_once_with_its_view(void)
{
    TEST_ASSERT_FALSE(pane_footed());
    debug_shown(DEBUG_VIEW_CONSOLE);
    TEST_ASSERT_TRUE(pane_footed());
    debug_shown(DEBUG_VIEW_CONSOLE);
    TEST_ASSERT_TRUE(pane_footed());
    TEST_ASSERT_EQUAL_STRING(" pane-view pane-view", s_calls);
}

void test_a_file_debugs_in_a_session_of_its_language_and_record_and_its_c_take_python_alone(void)
{
    // no file named and none on display, a name past a path's room, and a file of no language
    TEST_ASSERT_EQUAL_INT(0, debug_ran("debug", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug.no-file"), s_notice);
    static char s_long[PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'p', .bytes = EMBED_SIZEOF(s_long) - 1u});
    const char *const long_name[1] = {s_long};
    TEST_ASSERT_EQUAL_INT(0, debug_ran("debug", long_name, 1u));
    const char *const text[1] = {"notes.txt"};
    TEST_ASSERT_EQUAL_INT(0, debug_ran("debug", text, 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug.no-plugin"), s_notice);
    // Record and Debug File with Its C take Python alone
    const char *const c_file[1] = {"main.c"};
    TEST_ASSERT_EQUAL_INT(0, debug_ran("record", c_file, 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.record-debug-python"), s_notice);
    TEST_ASSERT_EQUAL_INT(0, debug_ran("debug-mixed", c_file, 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.debug-c-python"), s_notice);
    // the file on display, and a start that refuses with why and with no why
    displayed("main.c");
    s_start_why = "no debugger here";
    started("debug", EMBED_NULL, 0u);
    TEST_ASSERT_EQUAL_STRING("file", s_start_type);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    TEST_ASSERT_EQUAL_STRING("no debugger here", s_notice);
    s_start_why = "";
    const char *const py[1] = {"tool.py"};
    started("record", py, 1u);
    TEST_ASSERT_EQUAL_STRING("record", s_start_type);
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.debug-not-started"), s_notice);
}

void test_a_session_that_starts_shows_the_debug_pane_and_its_c_follows_its_process(void)
{
    s_starts = 1;
    s_started = "{\"id\":7}";
    const char *const py[1] = {"tool.py"};
    started("debug-mixed", py, 1u);
    TEST_ASSERT_TRUE(pane_footed() && holds(s_calls, "pane-view"));
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_followed);
    // the session reports no process yet: the step follows it still
    s_sessions = "[{\"id\":7},{\"id\":8,\"process\":5}]";
    (void)cli_debug_commands_step();
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_followed);
    // then it does, and a session of C attaches to it with the session as its parent
    s_sessions = "[{\"id\":7,\"process\":4321}]";
    (void)cli_debug_commands_step();
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_followed);
    TEST_ASSERT_EQUAL_INT(1, cli_debug_commands_step());
    TEST_ASSERT_EQUAL_STRING("process", s_start_type);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    TEST_ASSERT_EQUAL_STRING("7", s_start_parent);
    // with nothing to follow, the call does nothing
    s_calls[0] = '\0';
    (void)cli_debug_commands_step();
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // a record shorter than its number starts all the same
    s_started = "{}";
    started("debug-mixed", py, 1u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_followed);
}

void test_a_session_followed_that_ends_or_has_no_cell_goes(void)
{
    s_followed = 9ULL;
    s_refused_size = DEBUG_LISTED;
    (void)cli_debug_commands_step();
    TEST_ASSERT_EQUAL_UINT64(9ULL, s_followed);
    s_refused_size = 0u;
    s_sessions = "[{\"id\":3}]";
    (void)cli_debug_commands_step();
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_followed);
}

void test_a_session_with_no_cell_for_its_request_does_not_start(void)
{
    const unsigned long long request = (2ULL * DEBUG_OPTION_TEXTS * (NAME_MAX_LEN + 3u)) + 256ULL;
    s_refused_size = request + CLI_UNITY_LENGTH("{\"type\":\"test\",\"id\":\"t1\"}");
    const char *const test[1] = {"t1"};
    TEST_ASSERT_EQUAL_INT(0, debug_ran("test-debug", test, 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug.no-memory"), s_notice);
    s_refused_size = 0u;
    started("test-debug", test, 1u);
    TEST_ASSERT_EQUAL_STRING("test", s_start_type);
    // no test named: the command asks for the words
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, debug_ran("test-debug", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" ask-test-debug", s_calls);
}

void test_the_debug_panes_own_commands_ask_for_their_words_and_then_run_at_the_file_on_display(void)
{
    TEST_ASSERT_EQUAL_INT(-1, debug_ran("nowhere", EMBED_NULL, 0u));
    // too few words: asked for, and a question that does not open
    TEST_ASSERT_EQUAL_INT(1, debug_ran("view-binary-data", EMBED_NULL, 0u));
    s_asked = 0;
    TEST_ASSERT_EQUAL_INT(0, debug_ran("view-binary-data", EMBED_NULL, 0u));
    // a command with its words, with no file on display and at one
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, debug_ran("stepping", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" command pane-view", s_calls);
    displayed("main.c");
    s_command_runs = 0;
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, debug_ran("open-disassembly-view", EMBED_NULL, 0u));
    TEST_ASSERT_TRUE(holds(s_calls, " command-at-file"));
}

// ---- Attach to Process ----

// an attach to the process `pid`, its language the word `language` where that is not EMBED_NULL
static void attached(const char *pid, const char *language)
{
    const char *const words[2] = {pid, language};
    s_start_language[0] = '\0';
    (void)debug_ran("attach-process", words, (language != EMBED_NULL) ? 2u : 1u);
    (void)cli_debug_commands_step();
}

void test_an_attach_by_number_starts_python_for_a_python_program_and_c_for_any_other(void)
{
    s_processes = "[{\"pid\":10,\"name\":\"python3.12\",\"command\":\"\"},"
                  "{\"pid\":20,\"name\":\"server\",\"command\":\"\"},"
                  "{\"pid\":30,\"name\":\"Python\",\"command\":\"\"},"
                  "{\"pid\":40,\"name\":\"py\",\"command\":\"\"}]";
    attached("10", EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING("python", s_start_language);
    // a program whose name does not hold python, and one whose name is shorter than python, is C
    attached("20", EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    attached("40", EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    // the name's case does not count
    attached("30", EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING("python", s_start_language);
    // a number that no process has is C, and a language among the words wins over the program's
    attached("50", EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    attached("10", "rust");
    TEST_ASSERT_EQUAL_STRING("rust", s_start_language);
}

void test_an_attach_with_no_words_lists_the_processes_in_a_menu_and_one_with_no_number_says_so(void)
{
    s_processes = "[{\"pid\":10,\"name\":\"python3.12\",\"command\":\"\"},{\"pid\":20,\"command\":\"\"}]";
    TEST_ASSERT_EQUAL_INT(1, debug_ran("attach-process", EMBED_NULL, 0u));
    TEST_ASSERT_TRUE(cli_debug_commands_menu_taken());
    TEST_ASSERT_FALSE(cli_debug_commands_menu_taken());
    TEST_ASSERT_EQUAL_UINT(2u, menus_own_count());
    menus_close(&(MenusCfg){.level = 0u});
    // no process, a list past its cell, and a number with more after it
    s_processes = "[]";
    TEST_ASSERT_EQUAL_INT(0, debug_ran("attach-process", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug.no-process"), s_notice);
    s_refused_size = DEBUG_LISTED;
    TEST_ASSERT_EQUAL_INT(0, debug_ran("attach-process", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-runs.window-cannot-get-memory"), s_notice);
    s_refused_size = 0u;
    const char *const odd[1] = {"12x"};
    TEST_ASSERT_EQUAL_INT(0, debug_ran("attach-process", odd, 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug.process-id-needed"), s_notice);
    const char *const empty[1] = {""};
    TEST_ASSERT_EQUAL_INT(0, debug_ran("attach-process", empty, 1u));
}

void test_an_attach_to_a_process_with_no_name_is_c_and_a_number_past_its_room_starts_nothing(void)
{
    s_processes = "[{\"pid\":20,\"command\":\"\"}]";
    attached("20", EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    static char s_digits[600];
    memor.set(&(MemoriaCfg){.dst = s_digits, .val = '1', .bytes = EMBED_SIZEOF(s_digits) - 1u});
    s_calls[0] = '\0';
    attached(s_digits, EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

// a text of the JSON `head`, then spaces past a list's cell
static const char *past_a_list(const char *head)
{
    static char s_past[DEBUG_LISTED + 16u];
    memor.set(&(MemoriaCfg){.dst = s_past, .val = ' ', .bytes = EMBED_SIZEOF(s_past) - 1u});
    memor.cpy(&(MemoriaCfg){.dst = s_past, .src = head, .bytes = CLI_UNITY_LENGTH(head)});
    return s_past;
}

void test_a_list_of_processes_or_sessions_past_its_cell_or_no_json_reads_as_none(void)
{
    s_processes = past_a_list("[");
    TEST_ASSERT_EQUAL_INT(0, debug_ran("attach-process", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug.no-process"), s_notice);
    s_processes = "[";
    TEST_ASSERT_EQUAL_INT(0, debug_ran("attach-process", EMBED_NULL, 0u));
    s_followed = 7ULL;
    s_sessions = past_a_list("[");
    (void)cli_debug_commands_step();
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_followed);
    s_followed = 7ULL;
    s_sessions = "[";
    (void)cli_debug_commands_step();
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_followed);
}

void test_a_start_whose_text_passes_its_room_starts_nothing(void)
{
    // a file of the tree whose name quotes past the start's room, and a test whose name does
    static char s_name[1004];
    memor.set(&(MemoriaCfg){.dst = s_name, .val = '\x01', .bytes = 1000u});
    memor.cpy(&(MemoriaCfg){.dst = s_name + 1000, .src = ".py", .bytes = 4u});
    const char *const file[1] = {s_name};
    TEST_ASSERT_EQUAL_INT(0, debug_ran("debug", file, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_start_type);
    static char s_test[NAME_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_test, .val = '\x01', .bytes = EMBED_SIZEOF(s_test) - 1u});
    const char *const test[1] = {s_test};
    TEST_ASSERT_EQUAL_INT(0, debug_ran("test-debug", test, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_start_type);
}

void test_a_plain_debug_that_starts_follows_no_process_and_a_long_record_starts(void)
{
    s_starts = 1;
    s_started = "{\"id\":7}";
    const char *const py[1] = {"tool.py"};
    started("debug", py, 1u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_followed);
    TEST_ASSERT_EQUAL_STRING("file", s_start_type);
    // a record of the session longer than the call reads
    static char s_record[ERR_MSG_MAX_LEN + 64u];
    memor.set(&(MemoriaCfg){.dst = s_record, .val = '9', .bytes = EMBED_SIZEOF(s_record) - 1u});
    memor.cpy(&(MemoriaCfg){.dst = s_record, .src = "{\"id\":", .bytes = 6u});
    s_started = s_record;
    started("debug-mixed", py, 1u);
}

void test_a_request_that_the_pool_has_no_room_to_read_starts_nothing(void)
{
    s_starts = 1;
    s_later = 1;
    const char *const test[1] = {"t1"};
    TEST_ASSERT_EQUAL_INT(1, debug_ran("test-debug", test, 1u));
    // the pool refuses the cell of the thread, and the step gives the notice
    s_refused_size = (embed_word)s_start.one.size + 1u;
    s_job->run(s_job->context);
    s_refused_size = 0u;
    TEST_ASSERT_EQUAL_INT(1, cli_debug_commands_step());
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.debug-not-started"), s_notice);
    TEST_ASSERT_EQUAL_STRING("", s_start_type);
}

// ---- Attach to Address ----

void test_an_attach_to_an_address_starts_at_its_host_and_port_with_the_folder_of_its_tree(void)
{
    const char *const words[2] = {"10.0.0.2:5678", "/srv/app"};
    started("attach-address", words, 2u);
    TEST_ASSERT_EQUAL_STRING("address", s_start_type);
    TEST_ASSERT_EQUAL_STRING("10.0.0.2", s_start_host);
    TEST_ASSERT_EQUAL_STRING("5678", s_start_port);
    TEST_ASSERT_EQUAL_STRING("/srv/app", s_start_remote);
    // the host is the text before the last colon, and no folder is no remote
    const char *const host_six[1] = {"[::1]:5678"};
    s_start_remote[0] = '\0';
    started("attach-address", host_six, 1u);
    TEST_ASSERT_EQUAL_STRING("[::1]", s_start_host);
    TEST_ASSERT_EQUAL_STRING("5678", s_start_port);
    TEST_ASSERT_EQUAL_STRING("", s_start_remote);
}

void test_an_attach_to_an_address_with_no_port_has_none_and_one_with_no_words_asks_for_them(void)
{
    static const char *const s_portless[4] = {"host", "host:", "host:56a8", "host:567890"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_start_port[0] = '\0';
        started("attach-address", &s_portless[at], 1u);
        TEST_ASSERT_EQUAL_STRING("", s_start_port);
    }
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(debug_ran("attach-address", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" ask-attach-address", s_calls);
}

// ---- the steps ----

void test_a_step_with_no_session_refuses_and_shows_the_console(void)
{
    TEST_ASSERT_EQUAL_INT(0, debug_ran("step-over", EMBED_NULL, 0u));
    TEST_ASSERT_TRUE(pane_footed());
    TEST_ASSERT_EQUAL_STRING(" pane-view", s_calls);
}

void test_restart_begins_the_last_start_again(void)
{
    s_starts = 1;
    s_started = "{\"id\":7}";
    const char *const test[1] = {"t1"};
    started("test-debug", test, 1u);
    s_start_type[0] = '\0';
    started("restart-debug", EMBED_NULL, 0u);
    TEST_ASSERT_EQUAL_STRING("test", s_start_type);
}

void test_a_start_on_a_thread_keeps_the_events_of_the_pane_and_the_next_start_waits(void)
{
    s_starts = 1;
    s_started = "{\"id\":7}";
    s_later = 1;
    const char *const py[1] = {"tool.py"};
    const char *const test[1] = {"t1"};
    TEST_ASSERT_EQUAL_INT(1, debug_ran("debug-mixed", py, 1u));
    // the call returns before the debugger gets the start, and the step waits for the end
    TEST_ASSERT_EQUAL_STRING("", s_start_type);
    TEST_ASSERT_TRUE(s_held);
    TEST_ASSERT_EQUAL_INT(0, cli_debug_commands_step());
    TEST_ASSERT_FALSE(pane_footed());
    // the next start waits for this one, and the module refuses one more
    TEST_ASSERT_EQUAL_INT(1, debug_ran("test-debug", test, 1u));
    TEST_ASSERT_EQUAL_INT(0, debug_ran("debug", py, 1u));
    const Thread *const first = s_job;
    s_job = EMBED_NULL;
    first->run(first->context);
    TEST_ASSERT_EQUAL_STRING("file", s_start_type);
    TEST_ASSERT_EQUAL_INT(1, cli_debug_commands_step());
    TEST_ASSERT_TRUE(pane_footed());
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_followed);
    // the second start goes on now, and the events wait for it
    TEST_ASSERT_TRUE(s_held && cli_debug_commands_waits());
    TEST_ASSERT_NOT_NULL(s_job);
    s_job->run(s_job->context);
    TEST_ASSERT_EQUAL_STRING("test", s_start_type);
    TEST_ASSERT_EQUAL_INT(1, cli_debug_commands_step());
    TEST_ASSERT_FALSE(s_held || cli_debug_commands_waits());
}
