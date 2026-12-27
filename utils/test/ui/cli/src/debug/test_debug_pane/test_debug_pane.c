// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_pane.c: the cases of one source, named below.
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

void test_a_stop_reads_the_frames_the_first_chosen(void)
{
    const DebugSink sink = EMBED_CALL(debug_pane_view.sink, DebugPaneViewCfg, .root = CHECK_ROOT);
    sink.emit(&(DebugEventCfg){.context = sink.context,
                               .session = CHECK_SESSION,
                               .event = "stopped",
                               .body = "{\"reason\":\"breakpoint\",\"threadId\":7}",
                               .size = 36ULL});
    TEST_ASSERT_EQUAL_UINT64(5ULL, EMBED_CALL(debug_pane_view.deadline_ms, DebugPaneViewCfg, .now_ms = 5ULL));
    TEST_ASSERT_EQUAL_INT(1, settled(EMBED_CALL(debug_pane_view.step, DebugPaneViewCfg, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(debug_pane_view.deadline_ms, DebugPaneViewCfg, .now_ms = 6ULL));
    TEST_ASSERT_EQUAL_INT(0, settled(EMBED_CALL(debug_pane_view.step, DebugPaneViewCfg, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_UINT(3u, rows_of(DEBUG_VIEW_FRAMES));
    DebugPaneRow top;
    row_of(DEBUG_VIEW_FRAMES, 0u, &top);
    TEST_ASSERT_EQUAL_UINT(DEBUG_ROW_FRAME, top.type);
    CLI_TEST_ASSERT_TEXT("inner", top.text, top.text_length);
    CLI_TEST_ASSERT_TEXT("prog.py:12", top.second, top.second_length);
    CLI_TEST_ASSERT_TEXT("src/prog.py", top.third, top.third_length);
    TEST_ASSERT_EQUAL_UINT(11u, top.line);
    TEST_ASSERT_EQUAL_INT(1, top.current);
    TEST_ASSERT_EQUAL_INT(0, row_at(DEBUG_VIEW_FRAMES, 1u)->current);
    DebugPaneRow fileless;
    row_of(DEBUG_VIEW_FRAMES, 2u, &fileless);
    CLI_TEST_ASSERT_TEXT("<module>", fileless.text, fileless.text_length);
    TEST_ASSERT_EQUAL_UINT64(0ULL, fileless.second_length);
    const DebugPaneStatus status = status_of();
    CLI_TEST_ASSERT_TEXT("Stopped at a breakpoint, prog.py:12", status.text, status.length);
    TEST_ASSERT_EQUAL_INT(0, status.failed);
}

void test_the_bar_flags_follow_the_session(void)
{
    TEST_ASSERT_EQUAL_INT(1, event_read("initialized", ""));
    const DebugPaneStatus running = status_of();
    CLI_TEST_ASSERT_TEXT("Running prog.py under debugpy", running.text, running.length);
    TEST_ASSERT_EQUAL_INT(1, item_of(DEBUG_STEP_PAUSE).enabled);
    TEST_ASSERT_EQUAL_INT(0, item_of(DEBUG_STEP_CONTINUE).enabled);
    TEST_ASSERT_EQUAL_INT(1, item_of(DEBUG_STEP_STOP).enabled);
    TEST_ASSERT_EQUAL_INT(0, item_of(DEBUG_STEP_RESTART).enabled);
    DebugPaneRow frames;
    row_of(DEBUG_VIEW_FRAMES, 0u, &frames);
    CLI_TEST_ASSERT_TEXT("The program runs.", frames.text, frames.text_length);
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_INT(0, item_of(DEBUG_STEP_PAUSE).enabled);
    TEST_ASSERT_EQUAL_INT(1, item_of(DEBUG_STEP_CONTINUE).enabled);
    TEST_ASSERT_EQUAL_INT(1, item_of(DEBUG_STEP_OVER).enabled);
    TEST_ASSERT_EQUAL_INT(1, item_of(DEBUG_STEP_INTO).enabled);
    TEST_ASSERT_EQUAL_INT(1, item_of(DEBUG_STEP_OUT).enabled);
    TEST_ASSERT_EQUAL_INT(0, item_of(DEBUG_STEP_BACK).enabled);
    TEST_ASSERT_EQUAL_INT(0, item_of(DEBUG_STEP_BACKWARD).displayed);
    s_step_back = 1;
    EMBED_CALL(debug_pane_view.begin, DebugPaneViewCfg, .root = CHECK_ROOT, .requests = &s_requests);
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_INT(1, item_of(DEBUG_STEP_BACK).displayed);
    TEST_ASSERT_EQUAL_INT(1, item_of(DEBUG_STEP_BACKWARD).enabled);
}

void test_continued_exited_and_terminated_change_the_rows_and_the_status_line(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_INT(1, event_read("continued", "{\"threadId\":7}"));
    TEST_ASSERT_EQUAL_UINT(DEBUG_ROW_NOTICE, row_at(DEBUG_VIEW_FRAMES, 0u)->type);
    TEST_ASSERT_EQUAL_UINT(DEBUG_ROW_NOTICE, row_at(DEBUG_VIEW_VARIABLES, 0u)->type);
    const DebugPaneStatus running = status_of();
    CLI_TEST_ASSERT_TEXT("Running prog.py under debugpy", running.text, running.length);
    TEST_ASSERT_EQUAL_INT(1, event_read("exited", "{\"exitCode\":2}"));
    DebugPaneRow exited;
    row_of(DEBUG_VIEW_CONSOLE, 0u, &exited);
    TEST_ASSERT_EQUAL_UINT(DEBUG_LINE_CONSOLE, exited.line_type);
    CLI_TEST_ASSERT_TEXT("prog.py exited with code 2.", exited.text, exited.text_length);
    TEST_ASSERT_EQUAL_INT(1, event_read("terminated", "{}"));
    const DebugPaneStatus ended = status_of();
    CLI_TEST_ASSERT_TEXT("Ended", ended.text, ended.length);
    DebugPaneRow frames;
    row_of(DEBUG_VIEW_FRAMES, 0u, &frames);
    CLI_TEST_ASSERT_TEXT("The call stack shows when the program stops.", frames.text, frames.text_length);
    TEST_ASSERT_EQUAL_INT(0, item_of(DEBUG_STEP_PAUSE).enabled);
}

void test_the_view_displayed_and_the_labels(void)
{
    TEST_ASSERT_EQUAL_UINT(DEBUG_VIEW_FRAMES, EMBED_CALL(debug_pane_view.view, DebugPaneViewCfg, .at = 0u));
    EMBED_CALL(debug_pane_view.view_set, DebugPaneViewCfg, .view = DEBUG_VIEW_CONSOLE);
    TEST_ASSERT_EQUAL_UINT(DEBUG_VIEW_CONSOLE, EMBED_CALL(debug_pane_view.view, DebugPaneViewCfg, .at = 0u));
    EMBED_CALL(debug_pane_view.view_set, DebugPaneViewCfg, .view = DEBUG_VIEWS);
    TEST_ASSERT_EQUAL_UINT(DEBUG_VIEW_CONSOLE, EMBED_CALL(debug_pane_view.view, DebugPaneViewCfg, .at = 0u));
    const char *const labels[DEBUG_VIEWS] = {"Frames", "Variables", "Console"};
    for (unsigned int view = 0u; view < DEBUG_VIEWS; view += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const label =
            EMBED_CALL(debug_pane_view.label, DebugPaneViewCfg, .view = view, .length_out = &length);
        CLI_TEST_ASSERT_TEXT(labels[view], label, length);
    }
}
