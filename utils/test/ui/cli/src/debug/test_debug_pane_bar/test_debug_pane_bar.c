// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_pane_bar.c: the cases of one source, named below.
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
#include "includes/program/command_line/commands.h"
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

static void silence_kept(void);

static int evaluated(const DebugOutErrMsgCfg *args)
{
    silence_kept();
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->expression, .other = "count", .cap = 64ULL}))
    {
        mmgr_line_put(args->err_msg, "name 'missing' is not defined");
        return 0;
    }
    mmgr_line_put(args->out, "{\"name\":\"count\",\"value\":\"3\",\"type\":\"int\",\"reference\":0,\"memory\":null}");
    return 1;
}

// the stand-ins of the requests wait while this is 1, as a debugger that does not answer
static embed_atomic_u32 s_silent;

static void silence_kept(void)
{
    while (EMBED_ATOMIC_LOAD(&s_silent) != 0u)
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
}

static int stepped(const DebugOutErrMsgIdThreadHowCfg *args)
{
    silence_kept();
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
    EMBED_ATOMIC_STORE(&s_silent, 0u);
    s_sent[0] = '\0';
    s_watched[0] = '\0';
    s_watched_reference = 0LL;
    s_watched_bytes = 0ULL;
    s_bytecode_path[0] = '\0';
    s_bytecode_line = 0u;
    // the catalog read once, as the window reads it, for the keys that the opening sentence names
    static int s_catalog_read;
    if (!s_catalog_read)
    {
        char why[512];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        s_catalog_read = EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg);
        TEST_ASSERT_TRUE(s_catalog_read);
    }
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

static DebugBarItem item_of(unsigned int at)
{
    DebugBarItem item;
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(debug_pane_bar.item, DebugPaneBarCfg, .at = at, .item = &item));
    return item;
}

static DebugPaneStatus status_of(void)
{
    DebugPaneStatus status;
    EMBED_CALL(debug_pane_bar.status, DebugPaneBarCfg, .status_out = &status);
    return status;
}

// `text` typed into the field and Enter pressed
static void entered(const char *text)
{
    EMBED_CALL(debug_pane_input.type, DebugPaneInputCfg, .text = text, .size = CLI_UNITY_LENGTH(text));
    TEST_ASSERT_EQUAL_INT(
        1, settled(EMBED_CALL(debug_pane_input.key, DebugPaneInputCfg, .name = "Enter", .root = CHECK_ROOT)));
}

void test_with_no_session_the_views_show_their_notices_and_no_step_acts(void)
{
    TEST_ASSERT_EQUAL_UINT(1u, rows_of(DEBUG_VIEW_FRAMES));
    DebugPaneRow frames;
    row_of(DEBUG_VIEW_FRAMES, 0u, &frames);
    TEST_ASSERT_EQUAL_UINT(DEBUG_ROW_NOTICE, frames.type);
    CLI_TEST_ASSERT_TEXT("The call stack shows when the program stops.", frames.text, frames.text_length);
    TEST_ASSERT_EQUAL_UINT(1u, rows_of(DEBUG_VIEW_VARIABLES));
    DebugPaneRow variables;
    row_of(DEBUG_VIEW_VARIABLES, 0u, &variables);
    CLI_TEST_ASSERT_TEXT("Variables show here when the program stops.", variables.text, variables.text_length);
    TEST_ASSERT_EQUAL_UINT(0u, rows_of(DEBUG_VIEW_CONSOLE));
    DebugPaneRow none;
    TEST_ASSERT_EQUAL_INT(
        0, EMBED_CALL(debug_pane_view.row, DebugPaneViewCfg, .view = DEBUG_VIEW_FRAMES, .at = 1u, .row = &none));
    const DebugPaneStatus status = status_of();
    CLI_TEST_ASSERT_TEXT("Debug File (Shift+F9) starts the debugger for the file in the editor.", status.text,
                         status.length);
    for (unsigned int at = 0u; at < DEBUG_STEPS; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, item_of(at).enabled);
        TEST_ASSERT_EQUAL_INT(0,
                              settled(EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .at = at, .root = CHECK_ROOT)));
    }
    TEST_ASSERT_EQUAL_INT(0, item_of(DEBUG_STEP_BACK).displayed);
    TEST_ASSERT_EQUAL_INT(1, item_of(DEBUG_STEP_CONTINUE).displayed);
    const DebugBarItem item = item_of(DEBUG_STEP_OVER);
    CLI_TEST_ASSERT_TEXT("Step Over", item.label, item.label_length);
    TEST_ASSERT_EQUAL_STRING("step-over", item.command);
    TEST_ASSERT_EQUAL_STRING("F10", item.keys);
    DebugBarItem past;
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(debug_pane_bar.item, DebugPaneBarCfg, .at = DEBUG_STEPS, .item = &past));
}

void test_enter_in_the_console_evaluates_in_the_chosen_frame(void)
{
    EMBED_CALL(debug_pane_view.view_set, DebugPaneViewCfg, .view = DEBUG_VIEW_CONSOLE);
    entered("x");
    TEST_ASSERT_EQUAL_UINT(2u, rows_of(DEBUG_VIEW_CONSOLE));
    DebugPaneRow typed;
    row_of(DEBUG_VIEW_CONSOLE, 0u, &typed);
    TEST_ASSERT_EQUAL_UINT(DEBUG_LINE_INPUT, typed.line_type);
    CLI_TEST_ASSERT_TEXT("> x", typed.text, typed.text_length);
    DebugPaneRow none;
    row_of(DEBUG_VIEW_CONSOLE, 1u, &none);
    CLI_TEST_ASSERT_TEXT("Nothing is being debugged.", none.text, none.text_length);
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    DebugPaneField field;
    EMBED_CALL(debug_pane_input.field, DebugPaneInputCfg, .field_out = &field);
    CLI_TEST_ASSERT_TEXT("Evaluate in the chosen frame, then Enter", field.placeholder, field.placeholder_length);
    entered("count");
    DebugPaneRow result;
    row_of(DEBUG_VIEW_CONSOLE, 3u, &result);
    TEST_ASSERT_EQUAL_UINT(DEBUG_LINE_RESULT, result.line_type);
    CLI_TEST_ASSERT_TEXT("3", result.text, result.text_length);
    entered("missing");
    DebugPaneRow refused;
    row_of(DEBUG_VIEW_CONSOLE, 5u, &refused);
    TEST_ASSERT_EQUAL_UINT(DEBUG_LINE_STDERR, refused.line_type);
    CLI_TEST_ASSERT_TEXT("name 'missing' is not defined", refused.text, refused.text_length);
    EMBED_CALL(debug_pane_view.view_set, DebugPaneViewCfg, .view = DEBUG_VIEW_FRAMES);
    EMBED_CALL(debug_pane_input.field, DebugPaneInputCfg, .field_out = &field);
    TEST_ASSERT_EQUAL_INT(0, field.displayed);
    TEST_ASSERT_EQUAL_INT(0, settled(EMBED_CALL(debug_pane_input.key, DebugPaneInputCfg, .name = "Enter")));
}

void test_each_step_reaches_its_request(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_INT(
        1, settled(EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .at = DEBUG_STEP_CONTINUE, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_STRING("continue", s_how);
    TEST_ASSERT_EQUAL_INT(1, row_at(DEBUG_VIEW_FRAMES, 0u)->type == DEBUG_ROW_NOTICE);
    TEST_ASSERT_EQUAL_INT(1, item_of(DEBUG_STEP_PAUSE).enabled);
    TEST_ASSERT_EQUAL_INT(
        1, settled(EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .at = DEBUG_STEP_PAUSE, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_STRING("pause", s_how);
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_INT(
        1, settled(EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .at = DEBUG_STEP_OVER, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_STRING("next", s_how);
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_INT(
        1, settled(EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .at = DEBUG_STEP_OUT, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_STRING("stepOut", s_how);
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_INT(
        1, settled(EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .at = DEBUG_STEP_INTO, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_STRING("across", s_how);
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    s_refused = 1;
    TEST_ASSERT_EQUAL_INT(
        1, settled(EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .at = DEBUG_STEP_CONTINUE, .root = CHECK_ROOT)));
    DebugPaneRow refused;
    row_of(DEBUG_VIEW_CONSOLE, rows_of(DEBUG_VIEW_CONSOLE) - 1u, &refused);
    TEST_ASSERT_EQUAL_UINT(DEBUG_LINE_STDERR, refused.line_type);
    CLI_TEST_ASSERT_TEXT("the adapter refused the step", refused.text, refused.text_length);
    TEST_ASSERT_EQUAL_UINT(3u, rows_of(DEBUG_VIEW_FRAMES));
    TEST_ASSERT_EQUAL_INT(
        1, settled(EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .at = DEBUG_STEP_STOP, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_UINT(1u, s_stops);
    const DebugPaneStatus ended = status_of();
    CLI_TEST_ASSERT_TEXT("Ended", ended.text, ended.length);
    TEST_ASSERT_EQUAL_INT(0, item_of(DEBUG_STEP_STOP).enabled);
}

// one event of the suite's session and one step, with no wait for the requests
static void event_stepped(const char *event, const char *body)
{
    const DebugSink sink = EMBED_CALL(debug_pane_view.sink, DebugPaneViewCfg, .root = CHECK_ROOT);
    sink.emit(&(DebugEventCfg){.context = sink.context,
                               .session = CHECK_SESSION,
                               .event = event,
                               .body = body,
                               .size = CLI_UNITY_LENGTH(body)});
    (void)EMBED_CALL(debug_pane_view.step, DebugPaneViewCfg, .root = CHECK_ROOT, .now_ms = 1ULL);
}

void test_a_debugger_that_does_not_answer_holds_no_call_of_the_pane(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    EMBED_ATOMIC_STORE(&s_silent, 1u);
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .at = DEBUG_STEP_CONTINUE, .root = CHECK_ROOT));
    // the call is back, the program shows as running, and the request goes on
    TEST_ASSERT_TRUE(EMBED_CALL(debug_pane_view.waits, DebugPaneViewCfg, .at = 0u));
    const DebugPaneStatus running = status_of();
    CLI_TEST_ASSERT_TEXT("Running prog.py under debugpy", running.text, running.length);
    TEST_ASSERT_EQUAL_INT(0, item_of(DEBUG_STEP_CONTINUE).enabled);
    // output of the program still comes in, and an expression waits its turn
    event_stepped("output", "{\"output\":\"still here\\n\"}");
    CLI_TEST_ASSERT_TEXT("still here", row_at(DEBUG_VIEW_CONSOLE, 0u)->text,
                         row_at(DEBUG_VIEW_CONSOLE, 0u)->text_length);
    EMBED_CALL(debug_pane_view.view_set, DebugPaneViewCfg, .view = DEBUG_VIEW_CONSOLE);
    EMBED_CALL(debug_pane_input.type, DebugPaneInputCfg, .text = "count", .size = 5ULL);
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(debug_pane_input.key, DebugPaneInputCfg, .name = "Enter", .root = CHECK_ROOT));
    CLI_TEST_ASSERT_TEXT("> count", row_at(DEBUG_VIEW_CONSOLE, 1u)->text, row_at(DEBUG_VIEW_CONSOLE, 1u)->text_length);
    TEST_ASSERT_EQUAL_UINT(2u, rows_of(DEBUG_VIEW_CONSOLE));
    // Stop does not wait for the requests before it
    TEST_ASSERT_EQUAL_INT(1,
                          EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .at = DEBUG_STEP_STOP, .root = CHECK_ROOT));
    const unsigned long long until = clock_milliseconds() + 10000ULL;
    while ((s_stops == 0u) && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    TEST_ASSERT_EQUAL_UINT(1u, s_stops);
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&s_silent));
    EMBED_ATOMIC_STORE(&s_silent, 0u);
    (void)settled(1);
    // the answers come in their order after the silence
    TEST_ASSERT_EQUAL_STRING("continue", s_how);
    CLI_TEST_ASSERT_TEXT("3", row_at(DEBUG_VIEW_CONSOLE, 2u)->text, row_at(DEBUG_VIEW_CONSOLE, 2u)->text_length);
}

void test_a_step_refused_after_a_new_stop_leaves_the_new_stop(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    EMBED_ATOMIC_STORE(&s_silent, 1u);
    s_refused = 1;
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .at = DEBUG_STEP_CONTINUE, .root = CHECK_ROOT));
    event_stepped("stopped", "{\"reason\":\"step\",\"threadId\":7}");
    // the notice of the views is the status line until the frames come
    const DebugPaneStatus stop = status_of();
    CLI_TEST_ASSERT_TEXT(stop.text, row_at(DEBUG_VIEW_FRAMES, 0u)->text, row_at(DEBUG_VIEW_FRAMES, 0u)->text_length);
    TEST_ASSERT_EQUAL_UINT(DEBUG_ROW_NOTICE, row_at(DEBUG_VIEW_FRAMES, 0u)->type);
    EMBED_ATOMIC_STORE(&s_silent, 0u);
    (void)settled(1);
    TEST_ASSERT_EQUAL_UINT(3u, rows_of(DEBUG_VIEW_FRAMES));
    TEST_ASSERT_EQUAL_INT(1, item_of(DEBUG_STEP_CONTINUE).enabled);
    CLI_TEST_ASSERT_TEXT("the adapter refused the step", row_at(DEBUG_VIEW_CONSOLE, 0u)->text,
                         row_at(DEBUG_VIEW_CONSOLE, 0u)->text_length);
}
