// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_requests.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_session.c
#include "includes/base/pool/pool.h"
#include "ui/cli/src/debug/debug_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The session that the test's take gives, and whether it gives one. Also how many times the call let it go
static CliDebugSession s_session;
static int s_session_found;
static unsigned int s_let_gos;
// What the test's adapter answers, EMBED_NULL for a request that fails. Also the command sent last and its arguments
static const char *s_reply;
static char s_command[64];
static char s_args[512];

static CliDebugSession *take_given(const CliDebugErrMsgIdCtx *args)
{
    if (!s_session_found)
    {
        mmgr_line_put(args->err_msg, "no such session");
        return EMBED_NULL;
    }
    return &s_session;
}

static void let_go_given(const CliDebugSessionErrMsgCtx *args)
{
    TEST_ASSERT_EQUAL_PTR(&s_session, args->session);
    s_let_gos += 1u;
}

// the request kept as sent, and the test's reply read into the answer's tree as the session reads an adapter's
static int request_given(const CliDebugSessionCommandCtx *args)
{
    CliDebugAnswer *const answer = args->answer;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_command, .src = args->command, .cap = EMBED_SIZEOF(s_command)});
    const unsigned long long written = platform_text_size(&answer->args);
    VerbaLinea sent = {s_args, EMBED_SIZEOF(s_args), 0ULL};
    mmgr_line_put_n(&sent, (written > 0ULL) ? answer->args.cell : "{}", (written > 0ULL) ? written : 2ULL);
    (void)mmgr_line_finish(&sent);
    platform_text_reset(&answer->args);
    if (s_reply == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, "the adapter stopped");
        return 0;
    }
    g_platform_guard->buf_release(answer->json.node, mmgr_owner_of_buf(platform_pool_series(), answer->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&answer->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    answer->root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &answer->json,
                              .text = s_reply, .size = CLI_UNITY_LENGTH(s_reply), .nodes_more = 0u, .text_more = 0ULL,
                              .err_msg = args->err_msg, .owner = g_debug_owner);
    return answer->root != JSON_NONE;
}

// whether each stand-in below reads the tree's own part, for the cases of the first suite test_debug. A macro's own
// name in its body stays the tree's
static int s_tree_own;

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
static CliDebugSession *(cli_debug_alloc)(const CliDebugErrMsgIdCtx *args);
static int(cli_debug_request)(const CliDebugSessionCommandCtx *args);
static void(cli_debug_let_go)(const CliDebugSessionErrMsgCtx *args);

// the source compiled here, with the test's session, adapter and let-go
#define cli_debug_alloc(args_) cli_debug_alloc_source(args_)
#define cli_debug_request(args_) cli_debug_request_source(args_)
#define cli_debug_let_go(args_) cli_debug_let_go_source(args_)
#include "ui/cli/src/debug/debug_session.c"
#include "ui/cli/src/debug/debug_session_launch.c"
#include "ui/cli/src/debug/debug_session_processes.c"
#include "ui/cli/src/debug/debug_session_requests.c"
#undef cli_debug_alloc
#undef cli_debug_request
#undef cli_debug_let_go
#include "includes/develop/runner/runner.h"
#include "includes/develop/toolchains/toolchains.h"
#include "ui/cli/src/debug/debug_start.h"
#include "ui/cli/src/debug/profile.h"
#include "ui/cli/src/tests/test_runs.h"

static CliDebugSession *cli_debug_alloc(const CliDebugErrMsgIdCtx *args)
{
    return s_tree_own ? cli_debug_alloc_source(args) : take_given(args);
}

static int cli_debug_request(const CliDebugSessionCommandCtx *args)
{
    return s_tree_own ? cli_debug_request_source(args) : request_given(args);
}

static void cli_debug_let_go(const CliDebugSessionErrMsgCtx *args)
{
    if (s_tree_own)
    {
        cli_debug_let_go_source(args);
        return;
    }
    let_go_given(args);
}

// what a call wrote, and what it says of why it failed
static char s_written[2048];
static VerbaLinea s_out = {s_written, EMBED_SIZEOF(s_written), 0ULL};
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

// the text of what `line` holds, ended
static const char *text_of(VerbaLinea *line)
{
    (void)mmgr_line_finish(line);
    return line->out;
}

// a path written as the window writes one: between angle brackets, with the context's text before it
static void path_named(const DebugPathWrittenCfg *args)
{
    mmgr_line_put(args->out, (const char *)args->context);
    mmgr_line_ch(args->out, '<');
    mmgr_line_put(args->out, args->path);
    mmgr_line_ch(args->out, '>');
}

static void debug_requests_set_up(void)
{
    s_tree_own = 0;
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_session, .val = 0, .bytes = EMBED_SIZEOF(s_session)});
    s_session_found = 1;
    s_let_gos = 0u;
    s_reply = "{}";
    s_command[0] = '\0';
    s_args[0] = '\0';
    s_out.at = 0ULL;
    s_written[0] = '\0';
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

static void debug_requests_tear_down(void)
{
    cli_unity_parsed_released();
    cli_unity_pool_emptied();
}

// each call of the source made once on session 1, with what each needs. Its results, 1 or 0, into `results`
static void every_call_made(int results[12])
{
    unsigned int root = 0u;
    const Json *const json = cli_unity_parsed("[\"uncaught\"]", 12ULL, &root);
    results[0] = EMBED_CALL(debug_exceptions, DebugJsonCfg, .json = json, .on = root, .out = &s_out, .err_msg = &s_err,
                            .id = 1ULL);
    results[1] = EMBED_CALL(debug_raise, DebugOutErrMsgIdThreadHowCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL,
                            .thread = 1LL);
    results[2] = EMBED_CALL(debug_threads, DebugOutErrMsgIdStepCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL);
    results[3] =
        EMBED_CALL(debug_stack, DebugOutErrMsgIdThreadCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL, .thread = 1LL);
    results[4] =
        EMBED_CALL(debug_scopes, DebugOutErrMsgCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL, .frame = 1LL);
    results[5] =
        EMBED_CALL(debug_variables, DebugOutCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL, .reference = 1LL);
    results[6] = EMBED_CALL(debug_evaluate, DebugOutErrMsgCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL,
                            .expression = "x", .context_text = "watch");
    results[7] =
        EMBED_CALL(debug_history, DebugOutErrMsgIdCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL, .name = "x");
    results[8] = EMBED_CALL(debug_debug_goto, DebugOutErrMsgIdStepCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL,
                            .step = 1ULL);
    results[9] = EMBED_CALL(debug_memory, DebugOutErrMsgIdReferenceOffsetCfg, .out = &s_out, .err_msg = &s_err,
                            .id = 1ULL, .reference_text = "0x10", .count = 1ULL);
    results[10] = EMBED_CALL(debug_instructions, DebugOutErrMsgIdReferenceCfg, .out = &s_out, .err_msg = &s_err,
                             .id = 1ULL, .reference_text = "0x10", .count_i64 = 1LL);
    results[11] = 0;
}

void test_each_call_on_a_session_that_is_not_there_fails_with_why(void)
{
    s_session_found = 0;
    int results[12];
    every_call_made(results);
    for (unsigned int at = 0u; at < 11u; at += 1u)
    {
        TEST_ASSERT_FALSE(results[at]);
    }
    TEST_ASSERT_EQUAL_STRING("", s_command);
    TEST_ASSERT_EQUAL_UINT(0u, s_let_gos);
    TEST_ASSERT_TRUE(
        cellul.starts(&(CatenaFinitaCfg){.src = text_of(&s_err), .cap = POOL_BYTES, .other = "no such session"}));
}

void test_each_call_whose_request_fails_lets_the_session_go_with_why(void)
{
    s_reply = EMBED_NULL;
    int results[12];
    every_call_made(results);
    for (unsigned int at = 0u; at < 11u; at += 1u)
    {
        TEST_ASSERT_FALSE(results[at]);
    }
    TEST_ASSERT_EQUAL_UINT(11u, s_let_gos);
    TEST_ASSERT_EQUAL_STRING("", text_of(&s_out));
}

void test_each_call_on_an_empty_answer_writes_what_it_falls_back_to(void)
{
    int results[12];
    every_call_made(results);
    for (unsigned int at = 0u; at < 11u; at += 1u)
    {
        TEST_ASSERT_TRUE(results[at]);
    }
    TEST_ASSERT_EQUAL_UINT(11u, s_let_gos);
    TEST_ASSERT_EQUAL_STRING("null"
                             "{\"id\":\"\",\"description\":\"\",\"stack\":\"\"}"
                             "[]"
                             "[]"
                             "[]"
                             "[]"
                             "{\"name\":\"x\",\"value\":\"\",\"type\":\"\",\"reference\":0,\"memory\":null}"
                             "[]"
                             "null"
                             "{\"address\":\"0x10\",\"bytes\":[],\"unreadable\":0}"
                             "[]",
                             text_of(&s_out));
}

void test_the_exceptions_named_are_sent_and_turned_on_and_the_rest_off(void)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_session.info.filters[0].filter, .src = "uncaught", .cap = 64u});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_session.info.filters[1].filter, .src = "raised", .cap = 64u});
    s_session.info.filters[1].on = 1;
    s_session.info.filter_count = 2u;
    unsigned int root = 0u;
    const char on[] = "[\"uncaught\",3]";
    const Json *const json = cli_unity_parsed(on, EMBED_SIZEOF(on) - 1u, &root);
    TEST_ASSERT_TRUE(EMBED_CALL(debug_exceptions, DebugJsonCfg, .json = json, .on = root, .out = &s_out,
                                .err_msg = &s_err, .id = 1ULL));
    TEST_ASSERT_EQUAL_STRING("setExceptionBreakpoints", s_command);
    TEST_ASSERT_EQUAL_STRING("{\"filters\":[\"uncaught\",3]}", s_args);
    TEST_ASSERT_TRUE(s_session.info.filters[0].on);
    TEST_ASSERT_FALSE(s_session.info.filters[1].on);
    TEST_ASSERT_EQUAL_STRING("null", text_of(&s_out));
}

void test_the_exception_stopped_on_gives_its_id_description_and_stack(void)
{
    s_reply = "{\"exceptionId\":\"ValueError\",\"description\":\"bad\",\"details\":{\"stackTrace\":\"at f\"}}";
    TEST_ASSERT_TRUE(EMBED_CALL(debug_raise, DebugOutErrMsgIdThreadHowCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL,
                                .thread = -2LL));
    TEST_ASSERT_EQUAL_STRING("exceptionInfo", s_command);
    TEST_ASSERT_EQUAL_STRING("{\"threadId\":-2}", s_args);
    TEST_ASSERT_EQUAL_STRING("{\"id\":\"ValueError\",\"description\":\"bad\",\"stack\":\"at f\"}", text_of(&s_out));
}

void test_the_threads_are_written_with_their_ids_and_names(void)
{
    s_reply = "{\"threads\":[{\"id\":1,\"name\":\"main\"},{\"id\":2}]}";
    TEST_ASSERT_TRUE(EMBED_CALL(debug_threads, DebugOutErrMsgIdStepCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL));
    TEST_ASSERT_EQUAL_STRING("threads", s_command);
    TEST_ASSERT_EQUAL_STRING("{}", s_args);
    TEST_ASSERT_EQUAL_STRING("[{\"id\":1,\"name\":\"main\"},{\"id\":2,\"name\":\"\"}]", text_of(&s_out));
}

void test_a_stack_writes_each_frame_with_its_place_counted_from_zero(void)
{
    s_reply = "{\"stackFrames\":[{\"id\":1,\"name\":\"f\",\"source\":{\"path\":\"/a.c\"},\"line\":3,\"column\":2,"
              "\"instructionPointerReference\":\"0x10\"},{\"id\":2,\"name\":\"g\",\"line\":0}]}";
    TEST_ASSERT_TRUE(EMBED_CALL(debug_stack, DebugOutErrMsgIdThreadCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL,
                                .thread = 4LL));
    TEST_ASSERT_EQUAL_STRING("stackTrace", s_command);
    TEST_ASSERT_EQUAL_STRING("{\"threadId\":4,\"startFrame\":0,\"levels\":200}", s_args);
    TEST_ASSERT_EQUAL_STRING("[{\"id\":1,\"name\":\"f\",\"path\":\"/a.c\",\"line\":2,\"col\":1,\"ip\":\"0x10\"},"
                             "{\"id\":2,\"name\":\"g\",\"path\":null,\"line\":0,\"col\":0,\"ip\":null}]",
                             text_of(&s_out));
}

void test_a_stack_writes_each_path_as_the_caller_names_it(void)
{
    s_reply = "{\"stackFrames\":[{\"id\":1,\"source\":{\"path\":\"/a.c\"}}]}";
    TEST_ASSERT_TRUE(EMBED_CALL(debug_stack, DebugOutErrMsgIdThreadCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL,
                                .named = path_named, .context = "at "));
    TEST_ASSERT_EQUAL_STRING("[{\"id\":1,\"name\":\"\",\"path\":at </a.c>,\"line\":0,\"col\":0,\"ip\":null}]",
                             text_of(&s_out));
}

void test_the_scopes_of_a_frame_are_written_with_whether_each_is_expensive(void)
{
    s_reply = "{\"scopes\":[{\"name\":\"Locals\",\"variablesReference\":5,\"expensive\":true},{\"name\":\"Globals\"}]}";
    TEST_ASSERT_TRUE(
        EMBED_CALL(debug_scopes, DebugOutErrMsgCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL, .frame = 4LL));
    TEST_ASSERT_EQUAL_STRING("scopes", s_command);
    TEST_ASSERT_EQUAL_STRING("{\"frameId\":4}", s_args);
    TEST_ASSERT_EQUAL_STRING("[{\"name\":\"Locals\",\"reference\":5,\"expensive\":true},"
                             "{\"name\":\"Globals\",\"reference\":0,\"expensive\":false}]",
                             text_of(&s_out));
}

void test_the_variables_are_written_with_a_result_where_they_have_no_value(void)
{
    s_reply = "{\"variables\":[{\"name\":\"x\",\"value\":\"1\",\"type\":\"int\",\"variablesReference\":3,"
              "\"memoryReference\":\"0x1\"},{\"name\":\"y\",\"result\":\"2\"}]}";
    TEST_ASSERT_TRUE(
        EMBED_CALL(debug_variables, DebugOutCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL, .reference = 3LL));
    TEST_ASSERT_EQUAL_STRING("variables", s_command);
    TEST_ASSERT_EQUAL_STRING("{\"variablesReference\":3}", s_args);
    TEST_ASSERT_EQUAL_STRING("[{\"name\":\"x\",\"value\":\"1\",\"type\":\"int\",\"reference\":3,\"memory\":\"0x1\"},"
                             "{\"name\":\"y\",\"value\":\"2\",\"type\":\"\",\"reference\":0,\"memory\":null}]",
                             text_of(&s_out));
}

void test_an_expression_is_evaluated_in_the_frame_chosen_and_named_as_written(void)
{
    s_reply = "{\"result\":\"3\",\"type\":\"int\"}";
    TEST_ASSERT_TRUE(EMBED_CALL(debug_evaluate, DebugOutErrMsgCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL,
                                .expression = "a+b", .context_text = "hover", .has_frame = 1, .frame = 9LL));
    TEST_ASSERT_EQUAL_STRING("evaluate", s_command);
    TEST_ASSERT_EQUAL_STRING("{\"expression\":\"a+b\",\"context\":\"hover\",\"frameId\":9}", s_args);
    TEST_ASSERT_EQUAL_STRING("{\"name\":\"a+b\",\"value\":\"3\",\"type\":\"int\",\"reference\":0,\"memory\":null}",
                             text_of(&s_out));
}

void test_an_expression_with_no_frame_chosen_leaves_the_frame_out(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(debug_evaluate, DebugOutErrMsgCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL,
                                .expression = "g", .context_text = "repl"));
    TEST_ASSERT_EQUAL_STRING("{\"expression\":\"g\",\"context\":\"repl\"}", s_args);
}

void test_a_names_history_writes_each_change_with_its_step_place_and_value(void)
{
    s_reply = "{\"changes\":[{\"step\":4,\"line\":2,\"path\":\"/a.c\",\"value\":\"1\",\"before\":true},{\"step\":5}]}";
    TEST_ASSERT_TRUE(EMBED_CALL(debug_history, DebugOutErrMsgIdCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL,
                                .frame = 3LL, .name = "x"));
    TEST_ASSERT_EQUAL_STRING("orior/history", s_command);
    TEST_ASSERT_EQUAL_STRING("{\"frameId\":3,\"name\":\"x\"}", s_args);
    TEST_ASSERT_EQUAL_STRING("[{\"step\":4,\"line\":1,\"path\":\"/a.c\",\"value\":\"1\",\"before\":true},"
                             "{\"step\":5,\"line\":0,\"path\":\"\",\"value\":null,\"before\":false}]",
                             text_of(&s_out));
}

void test_a_names_history_writes_each_path_as_the_caller_names_it(void)
{
    s_reply = "{\"changes\":[{\"step\":1,\"path\":\"/b.c\"}]}";
    TEST_ASSERT_TRUE(EMBED_CALL(debug_history, DebugOutErrMsgIdCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL,
                                .name = "y", .named = path_named, .context = ""));
    TEST_ASSERT_EQUAL_STRING("[{\"step\":1,\"line\":0,\"path\":</b.c>,\"value\":null,\"before\":false}]",
                             text_of(&s_out));
}

void test_a_step_gone_to_is_sent_by_its_number(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(debug_debug_goto, DebugOutErrMsgIdStepCfg, .out = &s_out, .err_msg = &s_err, .id = 1ULL,
                                .step = 7ULL));
    TEST_ASSERT_EQUAL_STRING("orior/goto", s_command);
    TEST_ASSERT_EQUAL_STRING("{\"step\":7}", s_args);
    TEST_ASSERT_EQUAL_STRING("null", text_of(&s_out));
}

void test_memory_read_writes_its_address_its_bytes_decoded_and_what_was_unreadable(void)
{
    s_reply = "{\"address\":\"0x20\",\"data\":\"AQID\",\"unreadableBytes\":2}";
    TEST_ASSERT_TRUE(EMBED_CALL(debug_memory, DebugOutErrMsgIdReferenceOffsetCfg, .out = &s_out, .err_msg = &s_err,
                                .id = 1ULL, .reference_text = "0x10", .offset = -1LL, .count = 3ULL));
    TEST_ASSERT_EQUAL_STRING("readMemory", s_command);
    TEST_ASSERT_EQUAL_STRING("{\"memoryReference\":\"0x10\",\"offset\":-1,\"count\":3}", s_args);
    TEST_ASSERT_EQUAL_STRING("{\"address\":\"0x20\",\"bytes\":[1,2,3],\"unreadable\":2}", text_of(&s_out));
}

void test_the_instructions_are_written_with_their_lines_counted_from_zero_or_null(void)
{
    s_reply = "{\"instructions\":[{\"address\":\"0x1\",\"instruction\":\"nop\",\"instructionBytes\":\"90\","
              "\"symbol\":\"main\",\"line\":5},{\"address\":\"0x2\",\"line\":0},{\"address\":\"0x3\"}]}";
    TEST_ASSERT_TRUE(EMBED_CALL(debug_instructions, DebugOutErrMsgIdReferenceCfg, .out = &s_out, .err_msg = &s_err,
                                .id = 1ULL, .reference_text = "0x1", .offset = -2LL, .count_i64 = 3LL));
    TEST_ASSERT_EQUAL_STRING("disassemble", s_command);
    TEST_ASSERT_EQUAL_STRING(
        "{\"memoryReference\":\"0x1\",\"instructionOffset\":-2,\"instructionCount\":3,\"resolveSymbols\":true}",
        s_args);
    TEST_ASSERT_EQUAL_STRING("[{\"address\":\"0x1\",\"text\":\"nop\",\"bytes\":\"90\",\"symbol\":\"main\",\"line\":4},"
                             "{\"address\":\"0x2\",\"text\":\"\",\"bytes\":\"\",\"symbol\":\"\",\"line\":0},"
                             "{\"address\":\"0x3\",\"text\":\"\",\"bytes\":\"\",\"symbol\":\"\",\"line\":null}]",
                             text_of(&s_out));
}

// ---- the cases of the first suite test_debug ----

static char debug_s_out[1u << 20u];

static void debug_set_up(void)
{
    s_tree_own = 1;
    cli_unity_begun();
}

static void debug_tear_down(void)
{
}

void test_a_frame_counts_its_line_from_zero(void)
{
    static const char s_frame[] = "{\"id\":7,\"name\":\"main\",\"source\":{\"path\":\"/t/a.c\"},\"line\":6,\"column\":"
                                  "13,\"instructionPointerReference\":\"0x1000\"}";
    unsigned int read = JSON_NONE;
    const Json *const json = cli_unity_parsed(s_frame, EMBED_SIZEOF(s_frame) - 1u, &read);
    VerbaLinea out = {debug_s_out, EMBED_SIZEOF(debug_s_out), 0ULL};
    EMBED_CALL(cli_debug_out_internal.frame_write, CliDebugOutCtx, .json = json, .frame = read, .named = EMBED_NULL,
               .context = EMBED_NULL, .out = &out);
    CLI_TEST_ASSERT_TEXT("{\"id\":7,\"name\":\"main\",\"path\":\"/t/a.c\",\"line\":5,\"col\":12,\"ip\":\"0x1000\"}",
                         debug_s_out, out.at);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_debug_requests[] = {
    "test_a_names_history_writes_each_change_with_its_step_place_and_value",
    "test_a_names_history_writes_each_path_as_the_caller_names_it",
    "test_a_stack_writes_each_frame_with_its_place_counted_from_zero",
    "test_a_stack_writes_each_path_as_the_caller_names_it",
    "test_a_step_gone_to_is_sent_by_its_number",
    "test_an_expression_is_evaluated_in_the_frame_chosen_and_named_as_written",
    "test_an_expression_with_no_frame_chosen_leaves_the_frame_out",
    "test_each_call_on_a_session_that_is_not_there_fails_with_why",
    "test_each_call_on_an_empty_answer_writes_what_it_falls_back_to",
    "test_each_call_whose_request_fails_lets_the_session_go_with_why",
    "test_memory_read_writes_its_address_its_bytes_decoded_and_what_was_unreadable",
    "test_the_exception_stopped_on_gives_its_id_description_and_stack",
    "test_the_exceptions_named_are_sent_and_turned_on_and_the_rest_off",
    "test_the_instructions_are_written_with_their_lines_counted_from_zero_or_null",
    "test_the_scopes_of_a_frame_are_written_with_whether_each_is_expensive",
    "test_the_threads_are_written_with_their_ids_and_names",
    "test_the_variables_are_written_with_a_result_where_they_have_no_value",
    EMBED_NULL};
static const char *const s_fixture_debug[] = {"test_a_frame_counts_its_line_from_zero", EMBED_NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_debug_requests))
    {
        debug_requests_set_up();
    }
    if (fixture_holds(s_fixture_debug))
    {
        debug_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_debug_requests))
    {
        debug_requests_tear_down();
    }
    if (fixture_holds(s_fixture_debug))
    {
        debug_tear_down();
    }
}
