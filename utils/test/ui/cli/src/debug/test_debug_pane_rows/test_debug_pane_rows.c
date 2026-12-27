// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_pane_rows.c: the cases of one source, named below.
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

static char s_lines[1u << 16u];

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

// `text` typed into the field and Enter pressed
static void entered(const char *text)
{
    EMBED_CALL(debug_pane_input.type, DebugPaneInputCfg, .text = text, .size = CLI_UNITY_LENGTH(text));
    TEST_ASSERT_EQUAL_INT(
        1, settled(EMBED_CALL(debug_pane_input.key, DebugPaneInputCfg, .name = "Enter", .root = CHECK_ROOT)));
}

void test_a_frame_in_the_tree_opens_at_its_line_and_one_outside_does_not(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    DebugPaneOpen open = {EMBED_NULL, 0u, 0};
    TEST_ASSERT_EQUAL_INT(1, settled(EMBED_CALL(debug_pane_view.press, DebugPaneViewCfg, .view = DEBUG_VIEW_FRAMES,
                                                .at = 0u, .open_out = &open, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_STRING("src/prog.py", open.path);
    TEST_ASSERT_EQUAL_UINT(11u, open.line);
    TEST_ASSERT_EQUAL_INT(1, open.placed);
    TEST_ASSERT_EQUAL_INT(0, settled(EMBED_CALL(debug_pane_view.press, DebugPaneViewCfg, .view = DEBUG_VIEW_FRAMES,
                                                .at = 1u, .open_out = &open, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_INT(1, row_at(DEBUG_VIEW_FRAMES, 1u)->current);
    TEST_ASSERT_EQUAL_INT(0, row_at(DEBUG_VIEW_FRAMES, 0u)->current);
    TEST_ASSERT_EQUAL_INT(0, settled(EMBED_CALL(debug_pane_view.press, DebugPaneViewCfg, .view = DEBUG_VIEW_FRAMES,
                                                .at = 2u, .open_out = &open, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_INT(0, settled(EMBED_CALL(debug_pane_view.press, DebugPaneViewCfg, .view = DEBUG_VIEW_FRAMES,
                                                .at = 3u, .open_out = &open, .root = CHECK_ROOT)));
}

void test_the_first_scope_is_open_and_the_rest_closed(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_UINT(4u, rows_of(DEBUG_VIEW_VARIABLES));
    DebugPaneRow locals;
    row_of(DEBUG_VIEW_VARIABLES, 0u, &locals);
    TEST_ASSERT_EQUAL_UINT(DEBUG_ROW_SCOPE, locals.type);
    CLI_TEST_ASSERT_TEXT("Locals", locals.text, locals.text_length);
    TEST_ASSERT_EQUAL_INT(1, locals.opens);
    TEST_ASSERT_EQUAL_INT(1, locals.open);
    DebugPaneRow count;
    row_of(DEBUG_VIEW_VARIABLES, 1u, &count);
    TEST_ASSERT_EQUAL_UINT(DEBUG_ROW_VARIABLE, count.type);
    TEST_ASSERT_EQUAL_UINT(1u, count.depth);
    CLI_TEST_ASSERT_TEXT("count", count.text, count.text_length);
    CLI_TEST_ASSERT_TEXT("3", count.second, count.second_length);
    CLI_TEST_ASSERT_TEXT("int", count.third, count.third_length);
    TEST_ASSERT_EQUAL_INT(0, count.opens);
    DebugPaneRow items;
    row_of(DEBUG_VIEW_VARIABLES, 2u, &items);
    TEST_ASSERT_EQUAL_INT(1, items.opens);
    TEST_ASSERT_EQUAL_INT(0, items.open);
    DebugPaneRow globals;
    row_of(DEBUG_VIEW_VARIABLES, 3u, &globals);
    CLI_TEST_ASSERT_TEXT("Globals", globals.text, globals.text_length);
    TEST_ASSERT_EQUAL_INT(0, globals.open);
}

void test_a_variable_opens_closes_and_stays_open_over_a_new_stop(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_INT(1, settled(EMBED_CALL(debug_pane_view.toggle, DebugPaneViewCfg, .view = DEBUG_VIEW_VARIABLES,
                                                .at = 2u, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_UINT(6u, rows_of(DEBUG_VIEW_VARIABLES));
    TEST_ASSERT_EQUAL_INT(1, row_at(DEBUG_VIEW_VARIABLES, 2u)->open);
    DebugPaneRow child;
    row_of(DEBUG_VIEW_VARIABLES, 4u, &child);
    TEST_ASSERT_EQUAL_UINT(2u, child.depth);
    CLI_TEST_ASSERT_TEXT("1", child.text, child.text_length);
    CLI_TEST_ASSERT_TEXT("2", child.second, child.second_length);
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    TEST_ASSERT_EQUAL_UINT(6u, rows_of(DEBUG_VIEW_VARIABLES));
    TEST_ASSERT_EQUAL_INT(1, settled(EMBED_CALL(debug_pane_view.toggle, DebugPaneViewCfg, .view = DEBUG_VIEW_VARIABLES,
                                                .at = 2u, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_UINT(4u, rows_of(DEBUG_VIEW_VARIABLES));
    TEST_ASSERT_EQUAL_INT(1, settled(EMBED_CALL(debug_pane_view.toggle, DebugPaneViewCfg, .view = DEBUG_VIEW_VARIABLES,
                                                .at = 0u, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_UINT(2u, rows_of(DEBUG_VIEW_VARIABLES));
    TEST_ASSERT_EQUAL_INT(0, row_at(DEBUG_VIEW_VARIABLES, 0u)->open);
    TEST_ASSERT_EQUAL_INT(1, settled(EMBED_CALL(debug_pane_view.toggle, DebugPaneViewCfg, .view = DEBUG_VIEW_VARIABLES,
                                                .at = 1u, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_UINT(3u, rows_of(DEBUG_VIEW_VARIABLES));
    TEST_ASSERT_EQUAL_INT(0, settled(EMBED_CALL(debug_pane_view.toggle, DebugPaneViewCfg, .view = DEBUG_VIEW_VARIABLES,
                                                .at = 2u, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_INT(0, settled(EMBED_CALL(debug_pane_view.toggle, DebugPaneViewCfg, .view = DEBUG_VIEW_FRAMES,
                                                .at = 0u, .root = CHECK_ROOT)));
}

void test_a_watch_is_evaluated_and_its_box_takes_it_out(void)
{
    TEST_ASSERT_EQUAL_INT(1, stop_read());
    EMBED_CALL(debug_pane_view.view_set, DebugPaneViewCfg, .view = DEBUG_VIEW_VARIABLES);
    DebugPaneField field;
    EMBED_CALL(debug_pane_input.field, DebugPaneInputCfg, .field_out = &field);
    TEST_ASSERT_EQUAL_INT(1, field.displayed);
    CLI_TEST_ASSERT_TEXT("Add a watch: an expression, then Enter", field.placeholder, field.placeholder_length);
    EMBED_CALL(debug_pane_input.type, DebugPaneInputCfg, .text = "  cou", .size = 5ULL);
    EMBED_CALL(debug_pane_input.type, DebugPaneInputCfg, .text = "ntx ", .size = 4ULL);
    TEST_ASSERT_EQUAL_INT(1, settled(EMBED_CALL(debug_pane_input.key, DebugPaneInputCfg, .name = "Backspace")));
    TEST_ASSERT_EQUAL_INT(1, settled(EMBED_CALL(debug_pane_input.key, DebugPaneInputCfg, .name = "Backspace")));
    EMBED_CALL(debug_pane_input.field, DebugPaneInputCfg, .field_out = &field);
    CLI_TEST_ASSERT_TEXT("  count", field.text, field.length);
    TEST_ASSERT_EQUAL_INT(0, settled(EMBED_CALL(debug_pane_input.key, DebugPaneInputCfg, .name = "Tab")));
    TEST_ASSERT_EQUAL_INT(
        1, settled(EMBED_CALL(debug_pane_input.key, DebugPaneInputCfg, .name = "Enter", .root = CHECK_ROOT)));
    EMBED_CALL(debug_pane_input.field, DebugPaneInputCfg, .field_out = &field);
    TEST_ASSERT_EQUAL_UINT64(0ULL, field.length);
    TEST_ASSERT_EQUAL_UINT(5u, rows_of(DEBUG_VIEW_VARIABLES));
    DebugPaneRow watch;
    row_of(DEBUG_VIEW_VARIABLES, 0u, &watch);
    TEST_ASSERT_EQUAL_UINT(DEBUG_ROW_WATCH, watch.type);
    CLI_TEST_ASSERT_TEXT("count", watch.text, watch.text_length);
    CLI_TEST_ASSERT_TEXT("3", watch.second, watch.second_length);
    TEST_ASSERT_EQUAL_INT(0, watch.failed);
    entered("missing");
    DebugPaneRow refused;
    row_of(DEBUG_VIEW_VARIABLES, 1u, &refused);
    TEST_ASSERT_EQUAL_UINT(DEBUG_ROW_WATCH, refused.type);
    TEST_ASSERT_EQUAL_INT(1, refused.failed);
    CLI_TEST_ASSERT_TEXT("name 'missing' is not defined", refused.second, refused.second_length);
    TEST_ASSERT_EQUAL_INT(1, settled(EMBED_CALL(debug_pane_view.toggle, DebugPaneViewCfg, .view = DEBUG_VIEW_VARIABLES,
                                                .at = 0u, .root = CHECK_ROOT)));
    TEST_ASSERT_EQUAL_UINT(5u, rows_of(DEBUG_VIEW_VARIABLES));
    DebugPaneRow left;
    row_of(DEBUG_VIEW_VARIABLES, 0u, &left);
    CLI_TEST_ASSERT_TEXT("missing", left.text, left.text_length);
}

void test_the_console_runs_a_piece_on_into_its_line(void)
{
    TEST_ASSERT_EQUAL_INT(1, event_read("output", "{\"category\":\"stdout\",\"output\":\"abc\"}"));
    TEST_ASSERT_EQUAL_INT(1, event_read("output", "{\"output\":\"def\\nnext\"}"));
    TEST_ASSERT_EQUAL_INT(1, event_read("output", "{\"category\":\"stderr\",\"output\":\"oops\\n\"}"));
    TEST_ASSERT_EQUAL_INT(1, event_read("output", "{\"category\":\"telemetry\",\"output\":\"hidden\\n\"}"));
    TEST_ASSERT_EQUAL_UINT(3u, rows_of(DEBUG_VIEW_CONSOLE));
    DebugPaneRow first;
    row_of(DEBUG_VIEW_CONSOLE, 0u, &first);
    TEST_ASSERT_EQUAL_UINT(DEBUG_ROW_LINE, first.type);
    TEST_ASSERT_EQUAL_UINT(DEBUG_LINE_STDOUT, first.line_type);
    CLI_TEST_ASSERT_TEXT("abcdef", first.text, first.text_length);
    DebugPaneRow next;
    row_of(DEBUG_VIEW_CONSOLE, 1u, &next);
    CLI_TEST_ASSERT_TEXT("next", next.text, next.text_length);
    DebugPaneRow error;
    row_of(DEBUG_VIEW_CONSOLE, 2u, &error);
    TEST_ASSERT_EQUAL_UINT(DEBUG_LINE_STDERR, error.line_type);
    TEST_ASSERT_EQUAL_INT(1, error.failed);
    CLI_TEST_ASSERT_TEXT("oops", error.text, error.text_length);
}

void test_the_console_drops_its_oldest_line_past_its_max(void)
{
    VerbaLinea lines = {s_lines, EMBED_SIZEOF(s_lines), 0ULL};
    mmgr_line_put(&lines, "{\"output\":\"");
    for (unsigned int at = 0u; at <= DEBUG_CONSOLE_LINES; at += 1u)
    {
        mmgr_line_put(&lines, "line ");
        mmgr_line_decimal(&lines, at, 1u);
        mmgr_line_put(&lines, "\\n");
    }
    mmgr_line_put(&lines, "\"}");
    TEST_ASSERT_TRUE(mmgr_line_ok(&lines));
    (void)mmgr_line_finish(&lines);
    TEST_ASSERT_EQUAL_INT(1, event_read("output", s_lines));
    TEST_ASSERT_EQUAL_UINT(DEBUG_CONSOLE_LINES, rows_of(DEBUG_VIEW_CONSOLE));
    DebugPaneRow oldest;
    row_of(DEBUG_VIEW_CONSOLE, 0u, &oldest);
    CLI_TEST_ASSERT_TEXT("line 1", oldest.text, oldest.text_length);
    DebugPaneRow newest;
    row_of(DEBUG_VIEW_CONSOLE, DEBUG_CONSOLE_LINES - 1u, &newest);
    CLI_TEST_ASSERT_TEXT("line 5000", newest.text, newest.text_length);
    TEST_ASSERT_EQUAL_INT(1, event_read("output", "{\"output\":\"last\\n\"}"));
    DebugPaneRow moved;
    row_of(DEBUG_VIEW_CONSOLE, 0u, &moved);
    CLI_TEST_ASSERT_TEXT("line 2", moved.text, moved.text_length);
    DebugPaneRow last;
    row_of(DEBUG_VIEW_CONSOLE, DEBUG_CONSOLE_LINES - 1u, &last);
    CLI_TEST_ASSERT_TEXT("last", last.text, last.text_length);
}
