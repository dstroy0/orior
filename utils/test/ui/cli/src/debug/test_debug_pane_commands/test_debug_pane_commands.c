// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_pane_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_pane.c
//
// Its cases come from the first suite test_debug_pane.
//
// test_debug_pane.c: the Debug pane against a session of the suite's own, a table of requests that gives fixed data.
//
// - With no session, the views show their notices and no step acts.
// - A stop reads three frames and chooses the first. The status line says where it stopped.
// - A frame in the tree opens at its line, and a frame outside it does not.
// - The first scope is open and no other. A variable opens and shuts, and stays open over a new stop.
// - The pane evaluates a watch, and its box takes it out. A refusal gives a failed value.
// - The console runs a piece on into its line and drops its oldest line past its max. Enter evaluates in the frame.
// - The bar's flags follow the session, and each step reaches its request.
// - Continued, exited and terminated change the rows and the status line.
// - The views have their labels, and one view shows at a time.
// - Each of the pane's commands refuses with no session. Memory shows in rows of sixteen bytes.
// - The exceptions and Stepping go into the next start. A value kept compares with the value now.
// - A watch on a variable goes by its scope. The code of a Python frame is its bytecode.
// - The values through a run go one to a line
#include "includes/develop/debug/debug_pane.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the tree the suite's paths are under, and the session and thread its adapter reports
#define CHECK_ROOT "/check/tree"

#define CHECK_SESSION 1ULL

// The last step that the pane asked of the suite's adapter, and how many stops it asked for. Then whether the adapter
// steps back, and whether it refuses its steps
static char s_how[32];

static unsigned int s_stops;

static int s_step_back;

static int s_refused;

static void sessions_written(const DebugOutErrMsgIdStepCfg *args)
{
    mmgr_line_put(args->out,
                  "[{\"id\":1,\"name\":\"prog.py\",\"tool\":\"debugpy\",\"language\":\"python\",\"step_back\":");
    mmgr_line_put(args->out, s_step_back ? "true}]" : "false}]");
}

static int threads_written(const DebugOutErrMsgIdStepCfg *args)
{
    mmgr_line_put(args->out, "[{\"id\":7,\"name\":\"main\"}]");
    return 1;
}

// three frames: one in the tree, one outside it, and one with no file
static int stack_written(const DebugOutErrMsgIdThreadCfg *args)
{
    mmgr_line_put(args->out, "[{\"id\":100,\"name\":\"inner\",\"path\":");
    args->named(&(DebugPathWrittenCfg){.context = args->context, .path = CHECK_ROOT "/src/prog.py", .out = args->out});
    mmgr_line_put(args->out, ",\"line\":11,\"col\":0,\"ip\":null},{\"id\":101,\"name\":\"outer\",\"path\":");
    args->named(&(DebugPathWrittenCfg){.context = args->context, .path = "/usr/lib/other.py", .out = args->out});
    mmgr_line_put(args->out, ",\"line\":3,\"col\":0,\"ip\":null},{\"id\":102,\"name\":\"<module>\",\"path\":null,"
                             "\"line\":0,\"col\":0,\"ip\":null}]");
    return 1;
}

static int scopes_written(const DebugOutErrMsgCfg *args)
{
    mmgr_line_put(args->out, "[{\"name\":\"Locals\",\"reference\":10,\"expensive\":false},"
                             "{\"name\":\"Globals\",\"reference\":20,\"expensive\":false}]");
    return 1;
}

static int variables_written(const DebugOutCfg *args)
{
    switch (args->reference)
    {
    case 10LL:
        mmgr_line_put(args->out,
                      "[{\"name\":\"count\",\"value\":\"3\",\"type\":\"int\",\"reference\":0,\"memory\":null},"
                      "{\"name\":\"items\",\"value\":\"[1, 2]\",\"type\":\"list\",\"reference\":30,"
                      "\"memory\":null}]");
        return 1;
    case 30LL:
        mmgr_line_put(args->out, "[{\"name\":\"0\",\"value\":\"1\",\"type\":\"int\",\"reference\":0,\"memory\":null},"
                                 "{\"name\":\"1\",\"value\":\"2\",\"type\":\"int\",\"reference\":0,\"memory\":null}]");
        return 1;
    default:
        mmgr_line_put(args->out, "[{\"name\":\"G\",\"value\":\"9\",\"type\":\"int\",\"reference\":0,\"memory\":null}]");
        return 1;
    }
}

static int evaluated(const DebugOutErrMsgCfg *args)
{
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->expression, .other = "count", .cap = 64ULL}))
    {
        mmgr_line_put(args->err_msg, "name 'missing' is not defined");
        return 0;
    }
    mmgr_line_put(args->out, "{\"name\":\"count\",\"value\":\"3\",\"type\":\"int\",\"reference\":0,\"memory\":null}");
    return 1;
}

static int stepped(const DebugOutErrMsgIdThreadHowCfg *args)
{
    if (s_refused)
    {
        mmgr_line_put(args->err_msg, "the adapter refused the step");
        return 0;
    }
    VerbaLinea how = {s_how, EMBED_SIZEOF(s_how), 0ULL};
    mmgr_line_put(&how, args->how);
    (void)mmgr_line_finish(&how);
    return 1;
}

static int stepped_across(const DebugRootOutErrMsgCfg *args)
{
    (void)args;
    VerbaLinea how = {s_how, EMBED_SIZEOF(s_how), 0ULL};
    mmgr_line_put(&how, "across");
    (void)mmgr_line_finish(&how);
    return 1;
}

static void stopped(const DebugCfg *args)
{
    (void)args;
    s_stops += 1u;
}

// What the pane's commands last sent the suite's adapter. That is the set of exceptions as JSON, and the name that it
// watches with its reference or its bytes. Then the path and line of the bytecode that the pane asked for
static char s_sent[256];

static char s_watched[64];

static long long s_watched_reference;

static unsigned long long s_watched_bytes;

static char s_bytecode_path[128];

static unsigned int s_bytecode_line;

static int exceptions_sent(const DebugJsonCfg *args)
{
    VerbaLinea sent = {s_sent, EMBED_SIZEOF(s_sent), 0ULL};
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = args->json, .node = args->on,
               .out = &sent, .indent = 0u, .sorted = 0);
    (void)mmgr_line_finish(&sent);
    return 1;
}

static int data_watched(const DebugOutCfg *args)
{
    VerbaLinea watched = {s_watched, EMBED_SIZEOF(s_watched), 0ULL};
    mmgr_line_put(&watched, args->name);
    (void)mmgr_line_finish(&watched);
    s_watched_reference = args->has_reference ? args->reference : -1LL;
    s_watched_bytes = args->has_bytes ? args->bytes : 0ULL;
    mmgr_line_put(args->out, "\"count\"");
    return 1;
}

// eighteen bytes from 0x1000, 0 to 17
static int memory_read(const DebugOutErrMsgIdReferenceOffsetCfg *args)
{
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->reference_text, .other = "0x1000", .cap = 16ULL}))
    {
        mmgr_line_put(args->err_msg, "no memory there");
        return 0;
    }
    mmgr_line_put(args->out, "{\"address\":\"0x1000\",\"bytes\":[");
    for (unsigned int at = 0u; at < 18u; at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? "," : "");
        mmgr_line_decimal(args->out, at, 1u);
    }
    mmgr_line_put(args->out, "]}");
    return 1;
}

static int instructions_read(const DebugOutErrMsgIdReferenceCfg *args)
{
    (void)args;
    mmgr_line_put(args->out, "[{\"address\":\"0x10\",\"text\":\"mov eax, 1\",\"bytes\":\"\",\"symbol\":null}]");
    return 1;
}

static int history_read(const DebugOutErrMsgIdCfg *args)
{
    (void)args;
    mmgr_line_put(args->out, "[{\"step\":4,\"line\":11,\"path\":\"src/prog.py\",\"value\":\"1\",\"before\":false},"
                             "{\"step\":9,\"line\":12,\"path\":\"src/prog.py\",\"value\":\"3\",\"before\":false}]");
    return 1;
}

static int bytecode_read(const DebugRootOutCfg *args)
{
    VerbaLinea path = {s_bytecode_path, EMBED_SIZEOF(s_bytecode_path), 0ULL};
    mmgr_line_put(&path, args->path);
    (void)mmgr_line_finish(&path);
    s_bytecode_line = args->line;
    mmgr_line_put(args->out, "[\"inner\",[{\"address\":\"0\",\"text\":\"LOAD_FAST count\"}]]");
    return 1;
}

static const DebugPaneRequestsNs s_requests = {
    .sessions = sessions_written,
    .threads = threads_written,
    .stack = stack_written,
    .scopes = scopes_written,
    .variables = variables_written,
    .evaluate = evaluated,
    .step = stepped,
    .step_across = stepped_across,
    .stop = stopped,
    .exceptions = exceptions_sent,
    .watch_data = data_watched,
    .memory = memory_read,
    .instructions = instructions_read,
    .history = history_read,
    .bytecode = bytecode_read,
};

void setUp(void)
{
    cli_unity_begun();
    s_how[0] = '\0';
    s_stops = 0u;
    s_step_back = 0;
    s_refused = 0;
    s_sent[0] = '\0';
    s_watched[0] = '\0';
    s_watched_reference = 0LL;
    s_watched_bytes = 0ULL;
    s_bytecode_path[0] = '\0';
    s_bytecode_line = 0u;
    EMBED_CALL(debug_pane_view.begin, DebugPaneViewCfg, .root = CHECK_ROOT, .requests = &s_requests);
}

void tearDown(void)
{
}

// the steps of the pane until no request goes on or waits, for 10 s at most, after a call that gave `answer`: `answer`
static int settled(int answer)
{
    const unsigned long long until = clock_milliseconds() + 10000ULL;
    while (EMBED_CALL(debug_pane_view.waits, DebugPaneViewCfg, .at = 0u) && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
        (void)EMBED_CALL(debug_pane_view.step, DebugPaneViewCfg, .root = CHECK_ROOT, .now_ms = 1ULL);
    }
    TEST_ASSERT_FALSE(EMBED_CALL(debug_pane_view.waits, DebugPaneViewCfg, .at = 0u));
    return answer;
}

// the event `event` with the body `body` of the suite's session passed to the sink, then the step run
static int event_read(const char *event, const char *body)
{
    const DebugSink sink = EMBED_CALL(debug_pane_view.sink, DebugPaneViewCfg, .root = CHECK_ROOT);
    sink.emit(&(DebugEventCfg){.context = sink.context,
                               .session = CHECK_SESSION,
                               .event = event,
                               .body = body,
                               .size = CLI_UNITY_LENGTH(body)});
    return settled(EMBED_CALL(debug_pane_view.step, DebugPaneViewCfg, .root = CHECK_ROOT, .now_ms = 1ULL));
}

static int stop_read(void)
{
    return event_read("stopped", "{\"reason\":\"breakpoint\",\"threadId\":7}");
}

// the row `at` of `view` read into `row`, whose texts are in the row's own bytes
static void row_of(unsigned int view, unsigned int at, DebugPaneRow *row)
{
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(debug_pane_view.row, DebugPaneViewCfg, .view = view, .at = at, .row = row));
}

// the row `at` of `view` read into the one row retained here, for a member read at once
static DebugPaneRow s_row;

static const DebugPaneRow *row_at(unsigned int view, unsigned int at)
{
    row_of(view, at, &s_row);
    return &s_row;
}

static unsigned int rows_of(unsigned int view)
{
    return EMBED_CALL(debug_pane_view.rows, DebugPaneViewCfg, .view = view);
}

// the pane's command `name` run with `count` of `words`: its result
static int command_run(const char *name, const char *const *words, unsigned int count)
{
    return settled(EMBED_CALL(debug_pane_commands.command, DebugPaneCommandCfg, .root = CHECK_ROOT, .name = name,
                              .words = words, .count = count));
}

// the console's line `back` lines up from its last, 0 for the last
static const DebugPaneRow *console_back(unsigned int back)
{
    return row_at(DEBUG_VIEW_CONSOLE, rows_of(DEBUG_VIEW_CONSOLE) - 1u - back);
}

void test_the_commands_are_known_with_the_words_that_each_needs(void)
{
    TEST_ASSERT_EQUAL_INT(1,
                          EMBED_CALL(debug_pane_commands.command_is, DebugPaneCommandCfg, .name = "variable-history"));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(debug_pane_commands.command_is, DebugPaneCommandCfg, .name = "step-over"));
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(debug_pane_commands.least, DebugPaneCommandCfg, .name = "view-binary-data"));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(debug_pane_commands.least, DebugPaneCommandCfg, .name = "stepping"));
}

void test_a_command_with_no_session_says_so_and_refuses(void)
{
    const char *const words[1] = {"0x1000"};
    TEST_ASSERT_EQUAL_INT(0, command_run("view-binary-data", words, 1u));
    CLI_TEST_ASSERT_TEXT("> view-binary-data 0x1000", console_back(1u)->text, console_back(1u)->text_length);
    TEST_ASSERT_EQUAL_UINT(DEBUG_LINE_STDERR, console_back(0u)->line_type);
    CLI_TEST_ASSERT_TEXT("Nothing is being debugged.", console_back(0u)->text, console_back(0u)->text_length);
    TEST_ASSERT_EQUAL_INT(0, command_run("step-back", EMBED_NULL, 0u));
    CLI_TEST_ASSERT_TEXT("Nothing is being debugged.", console_back(0u)->text, console_back(0u)->text_length);
}

void test_a_step_back_on_a_stop_of_a_run_that_does_not_step_back_says_why(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_INT(0, command_run("step-back", EMBED_NULL, 0u));
    CLI_TEST_ASSERT_TEXT("Step Back and Reverse act on a recorded run that waits at a stop.", console_back(0u)->text,
                         console_back(0u)->text_length);
}

void test_show_memory_writes_the_bytes_a_row_of_sixteen(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    const char *const words[1] = {"0x1000"};
    TEST_ASSERT_EQUAL_INT(1, command_run("view-binary-data", words, 1u));
    CLI_TEST_ASSERT_TEXT("0x0000000000001000  00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f", console_back(1u)->text,
                         console_back(1u)->text_length);
    CLI_TEST_ASSERT_TEXT("0x0000000000001010  10 11", console_back(0u)->text, console_back(0u)->text_length);
    const char *const elsewhere[1] = {"0x2000"};
    TEST_ASSERT_EQUAL_INT(1, command_run("view-binary-data", elsewhere, 1u));
    CLI_TEST_ASSERT_TEXT("no memory there", console_back(0u)->text, console_back(0u)->text_length);
}

void test_the_exceptions_go_to_the_session_and_into_the_next_start(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    const char *const on[1] = {"raised"};
    TEST_ASSERT_EQUAL_INT(1, command_run("toggle-exception-breakpoints", on, 1u));
    TEST_ASSERT_EQUAL_STRING("[\"raised\"]", s_sent);
    CLI_TEST_ASSERT_TEXT("The session stops on raised.", console_back(0u)->text, console_back(0u)->text_length);
    char text[256];
    VerbaLinea options = {text, EMBED_SIZEOF(text), 0ULL};
    EMBED_CALL(debug_pane_commands.options, DebugPaneCommandCfg, .out = &options);
    (void)mmgr_line_finish(&options);
    TEST_ASSERT_EQUAL_STRING(",\"exceptions\":[\"raised\"],\"stepping\":{\"mine_only\":true,\"skip\":[]}", text);
    const char *const off[2] = {"raised", "off"};
    TEST_ASSERT_EQUAL_INT(1, command_run("toggle-exception-breakpoints", off, 2u));
    TEST_ASSERT_EQUAL_STRING("[]", s_sent);
}

void test_stepping_sets_how_a_step_goes_from_the_next_start(void)
{
    const char *const words[3] = {"all", "lib/*", "vendor/*"};
    TEST_ASSERT_EQUAL_INT(1, command_run("stepping", words, 3u));
    CLI_TEST_ASSERT_TEXT("A step goes into all code, and skips lib/*, vendor/*. This takes effect on the next start.",
                         console_back(0u)->text, console_back(0u)->text_length);
    char text[256];
    VerbaLinea options = {text, EMBED_SIZEOF(text), 0ULL};
    EMBED_CALL(debug_pane_commands.options, DebugPaneCommandCfg, .out = &options);
    (void)mmgr_line_finish(&options);
    TEST_ASSERT_EQUAL_STRING(",\"exceptions\":[],\"stepping\":{\"mine_only\":false,\"skip\":[\"lib/*\",\"vendor/*\"]}",
                             text);
    const char *const wrong[1] = {"some"};
    TEST_ASSERT_EQUAL_INT(0, command_run("stepping", wrong, 1u));
}

void test_a_value_retained_compares_with_the_value_now(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    const char *const words[1] = {"count"};
    TEST_ASSERT_EQUAL_INT(1, command_run("variable-retain", words, 1u));
    CLI_TEST_ASSERT_TEXT("Retained count = 3", console_back(0u)->text, console_back(0u)->text_length);
    TEST_ASSERT_EQUAL_INT(1, command_run("variable-compare", words, 1u));
    CLI_TEST_ASSERT_TEXT("count = 3, the same as the retained value", console_back(0u)->text,
                         console_back(0u)->text_length);
    const char *const other[2] = {"count", "items"};
    TEST_ASSERT_EQUAL_INT(1, command_run("variable-compare", other, 2u));
    CLI_TEST_ASSERT_TEXT("No value of that name is retained.", console_back(0u)->text, console_back(0u)->text_length);
}

void test_a_variable_watched_goes_by_the_scope_that_holds_it(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    const char *const words[1] = {"count"};
    TEST_ASSERT_EQUAL_INT(1, command_run("break-on-value-change", words, 1u));
    TEST_ASSERT_EQUAL_STRING("count", s_watched);
    TEST_ASSERT_EQUAL_INT64(10LL, s_watched_reference);
    const char *const missing[1] = {"nothing"};
    TEST_ASSERT_EQUAL_INT(0, command_run("break-on-value-change", missing, 1u));
    const char *const bytes[2] = {"0x1000", "4"};
    TEST_ASSERT_EQUAL_INT(1, command_run("add-data-breakpoint-at-address", bytes, 2u));
    TEST_ASSERT_EQUAL_STRING("0x1000", s_watched);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_watched_bytes);
}

void test_the_code_of_a_python_frame_is_its_bytecode_and_of_another_its_instructions(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_INT(1, command_run("open-disassembly-view", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("src/prog.py", s_bytecode_path);
    TEST_ASSERT_EQUAL_UINT(10u, s_bytecode_line);
    CLI_TEST_ASSERT_TEXT("0  LOAD_FAST count", console_back(0u)->text, console_back(0u)->text_length);
    CLI_TEST_ASSERT_TEXT("inner", console_back(1u)->text, console_back(1u)->text_length);
    const char *const third[1] = {"2"};
    TEST_ASSERT_EQUAL_INT(1, command_run("frame-code", third, 1u));
    CLI_TEST_ASSERT_TEXT("The adapter gives no code for that frame.", console_back(0u)->text,
                         console_back(0u)->text_length);
}

void test_the_values_through_a_run_go_a_line_each(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    const char *const words[1] = {"count"};
    TEST_ASSERT_EQUAL_INT(1, command_run("variable-history", words, 1u));
    CLI_TEST_ASSERT_TEXT("step 4, line 11: 1", console_back(1u)->text, console_back(1u)->text_length);
    CLI_TEST_ASSERT_TEXT("step 9, line 12: 3", console_back(0u)->text, console_back(0u)->text_length);
}
