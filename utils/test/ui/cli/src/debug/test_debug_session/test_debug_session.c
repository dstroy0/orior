// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_session.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_session.c
#include "includes/base/pool/pool.h"
#include "includes/develop/debug/dap_internal.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/debug/debug_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// how many times the call referenced, let go of and stopped an adapter
static unsigned int s_refs;
static unsigned int s_unrefs;
static unsigned int s_stops;
// What the adapter answers a request, EMBED_NULL for one that fails. Also the command and arguments that the call sent
// last
static const char *s_reply;
static char s_command[64];
static char s_arguments[256];
// whether a thread starts, and whether the pool refuses a pass
static int s_thread_runs;
static int s_pass_refused;

static void ref_given(const DapCfg *args)
{
    (void)args;
    s_refs += 1u;
}

static void unref_given(const DapCfg *args)
{
    (void)args;
    s_unrefs += 1u;
}

static void stop_given(const DapCfg *args)
{
    (void)args;
    s_stops += 1u;
}

static int request_given(const DapErrMsgCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_command, .src = args->command, .cap = EMBED_SIZEOF(s_command)});
    VerbaLinea sent = {s_arguments, EMBED_SIZEOF(s_arguments), 0ULL};
    mmgr_line_put_n(&sent, args->arguments, args->length);
    (void)mmgr_line_finish(&sent);
    if (s_reply == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, "the adapter stopped");
        return 0;
    }
    const unsigned long long size = CLI_UNITY_LENGTH(s_reply);
    char *const message = g_platform_guard->persistent_buf_alloc(size + 1ULL, g_debug_owner);
    TEST_ASSERT_NOT_NULL(message);
    memor.cpy(&(MemoriaCfg){.dst = message, .src = s_reply, .bytes = size + 1ULL});
    *args->answer = (LspAnswer){message, message, size, 0};
    return 1;
}

// whether a session leaves the list as the call lists it, as an end on another thread takes it off
static int s_unlisted;

static void full_given(const JupyterRootCtx *args)
{
    VerbaLinea line = {args->joined, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->relative);
    (void)mmgr_line_finish(&line);
}

static int thread_given(const ThreadCtx *args)
{
    (void)args;
    return s_thread_runs;
}

static int pass_given(PlatformPoolPass *pass)
{
    return s_pass_refused ? 0 : platform_pool_pass_entered(pass);
}

static const DapNsTable s_test_dap = {
    .ref = ref_given, .unref = unref_given, .complaint = dap_complaint, .stop = stop_given};
static const DapErrMsgNs s_test_request = {.request = request_given};
static const RootNs s_test_root = {.full = full_given};
static const ThreadNs s_test_threads = {.thread_start = thread_given};

// whether each stand-in below reads the tree's own part, for the cases of the first suite test_debug. A macro's own
// name in its body stays the tree's
static int s_tree_own;

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
static int(cli_debug_allocs)(const CliDebugFileCtx *args);

// the source compiled here, with the test's adapter, its request, files, root, thread and pool
#define debug_dap (*(s_tree_own ? &debug_dap : &s_test_dap))
#define dap_err_msg (*(s_tree_own ? &dap_err_msg : &s_test_request))
#define root_internal (*(s_tree_own ? &root_internal : &s_test_root))
#define thread_internal (*(s_tree_own ? &thread_internal : &s_test_threads))
#define platform_pool_pass_entered (s_tree_own ? platform_pool_pass_entered : pass_given)
#define cli_debug_allocs(args_) cli_debug_allocs_source(args_)
#include "ui/cli/src/debug/debug_session.c"
#include "ui/cli/src/debug/debug_session_launch.c"
#include "ui/cli/src/debug/debug_session_processes.c"
#include "ui/cli/src/debug/debug_session_requests.c"
#undef cli_debug_allocs
#include "includes/develop/runner/runner.h"
#include "includes/develop/toolchains/toolchains.h"
#include "ui/cli/src/debug/debug_start.h"
#include "ui/cli/src/debug/profile.h"
#include "ui/cli/src/tests/test_runs.h"
#undef debug_dap
#undef dap_err_msg
#undef root_internal
#undef thread_internal
#undef platform_pool_pass_entered

// A file that a session's language debugs: a file of the language's name after its dot. Where the case asks, every
// session leaves the list here, after the call listed the first
static int cli_debug_allocs(const CliDebugFileCtx *args)
{
    const char *const dot = cellul.chr(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES, .byte = '.'});
    for (unsigned int at = 0u; s_unlisted && (at < CLI_DEBUG_SESSIONS); at += 1u)
    {
        s_cli_debug.sessions[at].list_entries = 0;
    }
    return (dot != EMBED_NULL) &&
           cellul.eq(&(CatenaFinitaCfg){.src = dot + 1, .other = args->language, .cap = POOL_BYTES});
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

// a place taken and listed as session `id` in `language`
static CliDebugSession *listed(unsigned long long id, const char *language)
{
    CliDebugSession *const session = cli_debug_position();
    TEST_ASSERT_NOT_NULL(session);
    session->list_entries = 1;
    session->info.id = id;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = session->info.language, .src = language, .cap = NAME_MAX_LEN});
    return session;
}

static void debug_session_set_up(void)
{
    s_tree_own = 0;
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = s_cli_debug.sessions, .val = 0, .bytes = EMBED_SIZEOF(s_cli_debug.sessions)});
    s_refs = 0u;
    s_unrefs = 0u;
    s_stops = 0u;
    s_reply = "{}";
    s_command[0] = '\0';
    s_arguments[0] = '\0';
    s_thread_runs = 0;
    s_pass_refused = 0;
    s_unlisted = 0;
    s_out.at = 0ULL;
    s_written[0] = '\0';
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

static void debug_session_tear_down(void)
{
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        EMBED_CALL(cli_debug_lists_released, CliDebugSessionErrMsgCtx, .session = &s_cli_debug.sessions[at]);
    }
    cli_unity_parsed_released();
    cli_unity_pool_emptied();
}

void test_a_place_is_taken_with_its_lists_until_every_place_is_in_use(void)
{
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        CliDebugSession *const session = cli_debug_position();
        TEST_ASSERT_NOT_NULL(session);
        TEST_ASSERT_TRUE(session->reserved);
        TEST_ASSERT_EQUAL_UINT(1u, session->users);
        TEST_ASSERT_EQUAL_UINT(CLI_DEBUG_POSITIONED, session->positioned_capacity);
        TEST_ASSERT_EQUAL_UINT(CLI_DEBUG_DATA, session->data_capacity);
    }
    TEST_ASSERT_NULL(cli_debug_position());
}

void test_the_lists_of_a_place_go_back_whole_and_twice_is_none(void)
{
    CliDebugSession *const session = cli_debug_position();
    EMBED_CALL(cli_debug_lists_released, CliDebugSessionErrMsgCtx, .session = session);
    TEST_ASSERT_NULL(session->positioned_cell);
    TEST_ASSERT_NULL(session->data_cell);
    TEST_ASSERT_EQUAL_UINT(0u, session->positioned_capacity);
    EMBED_CALL(cli_debug_lists_released, CliDebugSessionErrMsgCtx, .session = session);
}

void test_a_listed_session_is_taken_by_its_number_and_its_adapter_referenced(void)
{
    (void)listed(7ULL, "c");
    CliDebugSession *const session = listed(9ULL, "c");
    TEST_ASSERT_EQUAL_PTR(session, EMBED_CALL(cli_debug_alloc, CliDebugErrMsgIdCtx, .id = 9ULL, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_UINT(2u, session->users);
    TEST_ASSERT_EQUAL_UINT(1u, s_refs);
}

void test_a_session_that_is_not_listed_is_not_taken(void)
{
    CliDebugSession *const unlisted = cli_debug_position();
    unlisted->info.id = 3ULL;
    TEST_ASSERT_NULL(EMBED_CALL(cli_debug_alloc, CliDebugErrMsgIdCtx, .id = 3ULL, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug-session.session-ended"), text_of(&s_err));
}

void test_the_last_use_of_a_session_off_the_list_whose_adapter_ended_frees_its_place(void)
{
    CliDebugSession *const session = listed(4ULL, "c");
    session->users = 2u;
    // still listed, its adapter not ended, and used: the place stays
    EMBED_CALL(cli_debug_let_go, CliDebugSessionErrMsgCtx, .session = session);
    TEST_ASSERT_TRUE(session->reserved);
    session->list_entries = 0;
    EMBED_CALL(cli_debug_let_go, CliDebugSessionErrMsgCtx, .session = session);
    TEST_ASSERT_TRUE(session->reserved);
    session->users = 1u;
    session->adapter_ended = 1;
    session->list_entries = 1;
    EMBED_CALL(cli_debug_let_go, CliDebugSessionErrMsgCtx, .session = session);
    TEST_ASSERT_TRUE(session->reserved);
    session->users = 1u;
    session->list_entries = 0;
    EMBED_CALL(cli_debug_let_go, CliDebugSessionErrMsgCtx, .session = session);
    TEST_ASSERT_FALSE(session->reserved);
    TEST_ASSERT_NULL(session->positioned_cell);
    TEST_ASSERT_EQUAL_UINT(4u, s_unrefs);
}

void test_the_native_code_of_a_session_is_its_child_in_another_language_with_a_process(void)
{
    CliDebugSession *const python = listed(2ULL, "python");
    python->info.has_parent = 1;
    python->info.parent = 1ULL;
    python->info.has_process = 1;
    CliDebugSession *const no_process = listed(3ULL, "c");
    no_process->info.has_parent = 1;
    no_process->info.parent = 1ULL;
    CliDebugSession *const other_parent = listed(4ULL, "c");
    other_parent->info.has_parent = 1;
    other_parent->info.parent = 9ULL;
    other_parent->info.has_process = 1;
    TEST_ASSERT_NULL(EMBED_CALL(cli_debug_native_get, CliDebugErrMsgIdCtx, .id = 1ULL, .err_msg = &s_err));
    CliDebugSession *const native = &s_cli_debug.sessions[1];
    native->info.has_process = 1;
    TEST_ASSERT_EQUAL_PTR(native, EMBED_CALL(cli_debug_native_get, CliDebugErrMsgIdCtx, .id = 1ULL, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_UINT(1u, s_refs);
    // the call passes over an unlisted session and one with no parent
    native->list_entries = 0;
    (void)listed(5ULL, "c");
    TEST_ASSERT_NULL(EMBED_CALL(cli_debug_native_get, CliDebugErrMsgIdCtx, .id = 1ULL, .err_msg = &s_err));
}

// a request of `command` sent on a new answer whose arguments are `arguments`: what the request answers. The answer
// goes back after it
static int requested(const char *command, const char *arguments, unsigned int *root)
{
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    mmgr_line_put(&answer->args.line, arguments);
    const int answered = EMBED_CALL(cli_debug_request, CliDebugSessionCommandCtx, .session = &s_cli_debug.sessions[0],
                                    .command = command, .answer = answer, .wait = 1000ULL, .err_msg = &s_err);
    *root = answer->root;
    EMBED_CALL(cli_debug_answer_free, CliDebugSessionCommandCtx, .answer = answer);
    return answered;
}

void test_a_request_sends_its_arguments_and_reads_its_answer(void)
{
    s_reply = "{\"ok\":true}";
    unsigned int root = JSON_NONE;
    TEST_ASSERT_TRUE(requested("pause", "{\"threadId\":1}", &root));
    TEST_ASSERT_EQUAL_STRING("pause", s_command);
    TEST_ASSERT_EQUAL_STRING("{\"threadId\":1}", s_arguments);
    TEST_ASSERT_NOT_EQUAL_UINT(JSON_NONE, root);
}

void test_a_request_with_no_arguments_sends_an_empty_object(void)
{
    unsigned int root = JSON_NONE;
    TEST_ASSERT_TRUE(requested("threads", "", &root));
    TEST_ASSERT_EQUAL_STRING("{}", s_arguments);
}

void test_a_request_that_the_adapter_fails_or_answers_with_no_json_fails(void)
{
    unsigned int root = JSON_NONE;
    s_reply = EMBED_NULL;
    TEST_ASSERT_FALSE(requested("threads", "", &root));
    TEST_ASSERT_EQUAL_STRING("the adapter stopped", text_of(&s_err));
    s_reply = "{nope";
    TEST_ASSERT_FALSE(requested("threads", "", &root));
    TEST_ASSERT_EQUAL_UINT(JSON_NONE, root);
}

void test_a_request_whose_arguments_pass_their_line_is_not_sent(void)
{
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    for (unsigned long long at = 0ULL; at <= CLI_DEBUG_ARGS; at += 1024ULL)
    {
        static char kilobyte[1025];
        memor.set(&(MemoriaCfg){.dst = kilobyte, .val = 'x', .bytes = 1024u});
        mmgr_line_put(&answer->args.line, kilobyte);
    }
    TEST_ASSERT_FALSE(EMBED_CALL(cli_debug_request, CliDebugSessionCommandCtx, .session = &s_cli_debug.sessions[0],
                                 .command = "evaluate", .answer = answer, .wait = 1000ULL, .err_msg = &s_err));
    EMBED_CALL(cli_debug_answer_free, CliDebugSessionCommandCtx, .answer = answer);
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug-session.arguments-request-too-large"), text_of(&s_err));
    TEST_ASSERT_EQUAL_STRING("", s_command);
}

void test_what_a_session_is_is_written_with_its_filters_and_capabilities(void)
{
    CliDebugInfo info;
    memor.set(&(MemoriaCfg){.dst = &info, .val = 0, .bytes = EMBED_SIZEOF(info)});
    info.id = 3ULL;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = info.name, .src = "a.py", .cap = EMBED_SIZEOF(info.name)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = info.tool, .src = "Python", .cap = EMBED_SIZEOF(info.tool)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = info.language, .src = "python", .cap = EMBED_SIZEOF(info.language)});
    info.has_parent = 1;
    info.parent = 1ULL;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = info.filters[0].filter, .src = "raised", .cap = 64u});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = info.filters[0].label, .src = "Raised", .cap = 64u});
    info.filters[0].on = 1;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = info.filters[1].filter, .src = "uncaught", .cap = 64u});
    info.filter_count = 2u;
    info.conditions = 1;
    info.data = 1;
    info.has_process = 1;
    info.process = 77u;
    info.step_back = 1;
    info.recorded = 1;
    EMBED_CALL(cli_debug_info_write, CliDebugInfoCtx, .info = &info, .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("{\"id\":3,\"name\":\"a.py\",\"tool\":\"Python\",\"language\":\"python\",\"parent\":1,"
                             "\"filters\":[{\"filter\":\"raised\",\"label\":\"Raised\",\"on\":true},{\"filter\":"
                             "\"uncaught\",\"label\":\"\",\"on\":false}],\"conditions\":true,\"hits\":false,\"logs\":"
                             "false,\"memory\":false,\"disassembly\":false,\"exception_info\":false,\"data\":true,"
                             "\"process\":77,\"step_back\":true,\"recorded\":true}",
                             text_of(&s_out));
}

void test_a_session_with_no_parent_or_process_writes_null_for_each(void)
{
    CliDebugInfo info;
    memor.set(&(MemoriaCfg){.dst = &info, .val = 0, .bytes = EMBED_SIZEOF(info)});
    EMBED_CALL(cli_debug_info_write, CliDebugInfoCtx, .info = &info, .out = &s_out);
    TEST_ASSERT_TRUE(
        cellul.find(&(CatenaFinitaCfg){
            .src = text_of(&s_out), .cap = POOL_BYTES, .other = "\"parent\":null", .other_cap = POOL_BYTES}) !=
        EMBED_NULL);
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){.src = s_written,
                                                    .cap = POOL_BYTES,
                                                    .other = "\"process\":null,\"step_back\":false,\"recorded\":false}",
                                                    .other_cap = POOL_BYTES}) != EMBED_NULL);
}

void test_the_listed_sessions_are_written_in_the_order_they_started(void)
{
    EMBED_CALL(debug_sessions, DebugOutErrMsgIdStepCfg, .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("[]", text_of(&s_out));
    TEST_ASSERT_FALSE(debug_running());
    (void)listed(3ULL, "c");
    (void)listed(1ULL, "c");
    (void)listed(2ULL, "c");
    CliDebugSession *const unlisted = cli_debug_position();
    unlisted->info.id = 4ULL;
    TEST_ASSERT_TRUE(debug_running());
    s_out.at = 0ULL;
    EMBED_CALL(debug_sessions, DebugOutErrMsgIdStepCfg, .out = &s_out);
    const char *const written = text_of(&s_out);
    const char *const one = cellul.find(
        &(CatenaFinitaCfg){.src = written, .cap = POOL_BYTES, .other = "{\"id\":1,", .other_cap = POOL_BYTES});
    const char *const two = cellul.find(
        &(CatenaFinitaCfg){.src = written, .cap = POOL_BYTES, .other = "{\"id\":2,", .other_cap = POOL_BYTES});
    const char *const three = cellul.find(
        &(CatenaFinitaCfg){.src = written, .cap = POOL_BYTES, .other = "{\"id\":3,", .other_cap = POOL_BYTES});
    TEST_ASSERT_NOT_NULL(one);
    TEST_ASSERT_TRUE((one < two) && (two < three));
    TEST_ASSERT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = written, .cap = POOL_BYTES, .other = "{\"id\":4,", .other_cap = POOL_BYTES}));
}

// the breakpoints asked for, as the window gives them: three lines
static const Json *asked(unsigned int *breakpoints)
{
    const char text[] = "[{\"line\":10},{\"line\":11},{\"line\":12}]";
    return cli_unity_parsed(text, EMBED_SIZEOF(text) - 1u, breakpoints);
}

void test_a_files_breakpoints_are_set_and_each_answer_paired_with_its_request(void)
{
    CliDebugSession *const session = listed(1ULL, "c");
    s_reply = "{\"breakpoints\":[{\"id\":5,\"line\":3,\"verified\":true},{\"line\":0},{\"id\":\"x\"}]}";
    unsigned int breakpoints = 0u;
    const Json *const json = asked(&breakpoints);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_debug_set, CliDebugSessionCtx, .session = session, .file = "/r/a.c", .json = json,
                                .breakpoints = breakpoints, .out = &s_out, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("setBreakpoints", s_command);
    TEST_ASSERT_TRUE(cellul.starts(&(CatenaFinitaCfg){
        .src = s_arguments, .cap = POOL_BYTES, .other = "{\"source\":{\"path\":\"/r/a.c\"},\"breakpoints\":"}));
    // the line the adapter placed it at, else the line asked, and whether the adapter verified each
    TEST_ASSERT_EQUAL_STRING("[[2,true],[0,false],[12,false]]", text_of(&s_out));
    TEST_ASSERT_EQUAL_UINT(1u, session->positioned_count);
}

void test_breakpoints_past_a_sessions_list_are_not_kept(void)
{
    CliDebugSession *const session = listed(1ULL, "c");
    session->positioned_count = session->positioned_capacity;
    s_reply = "{\"breakpoints\":[{\"id\":5}]}";
    unsigned int breakpoints = 0u;
    const Json *const json = asked(&breakpoints);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_debug_set, CliDebugSessionCtx, .session = session, .file = "/r/a.c", .json = json,
                                .breakpoints = breakpoints, .out = &s_out, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_UINT(CLI_DEBUG_POSITIONED, session->positioned_count);
}

void test_breakpoints_the_adapter_does_not_set_fail(void)
{
    CliDebugSession *const session = listed(1ULL, "c");
    s_reply = EMBED_NULL;
    unsigned int breakpoints = 0u;
    const Json *const json = asked(&breakpoints);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_debug_set, CliDebugSessionCtx, .session = session, .file = "/r/a.c", .json = json,
                                 .breakpoints = breakpoints, .out = &s_out, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("", text_of(&s_out));
}

void test_a_files_breakpoints_go_to_each_session_of_its_language_and_report_the_first(void)
{
    (void)listed(1ULL, "c");
    (void)listed(2ULL, "c");
    (void)listed(3ULL, "py");
    (void)cli_debug_position();
    s_reply = "{\"breakpoints\":[{\"line\":1,\"verified\":true}]}";
    unsigned int breakpoints = 0u;
    const Json *const json = asked(&breakpoints);
    EMBED_CALL(debug_breakpoints, DebugRootJsonCfg, .root = "/r", .path = "a.c", .json = json,
               .breakpoints = breakpoints, .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("[[0,true]]", text_of(&s_out));
    TEST_ASSERT_EQUAL_STRING(
        "{\"source\":{\"path\":\"/r/a.c\"},\"breakpoints\":[{\"line\":11},{\"line\":12},{\"line\":13}]}", s_arguments);
    TEST_ASSERT_EQUAL_UINT(2u, s_refs);
    TEST_ASSERT_EQUAL_UINT(2u, s_unrefs);
}

void test_a_file_that_no_session_sets_writes_null(void)
{
    (void)listed(1ULL, "c");
    unsigned int breakpoints = 0u;
    const Json *const json = asked(&breakpoints);
    EMBED_CALL(debug_breakpoints, DebugRootJsonCfg, .root = "/r", .path = "a.py", .json = json,
               .breakpoints = breakpoints, .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("null", text_of(&s_out));
    s_reply = EMBED_NULL;
    s_out.at = 0ULL;
    EMBED_CALL(debug_breakpoints, DebugRootJsonCfg, .root = "/r", .path = "a.c", .json = json,
               .breakpoints = breakpoints, .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("null", text_of(&s_out));
}

void test_a_session_that_leaves_the_list_after_the_call_listed_it_is_passed_over(void)
{
    (void)listed(1ULL, "c");
    unsigned int breakpoints = 0u;
    const Json *const json = asked(&breakpoints);
    s_unlisted = 1;
    EMBED_CALL(debug_breakpoints, DebugRootJsonCfg, .root = "/r", .path = "a.c", .json = json,
               .breakpoints = breakpoints, .out = &s_out);
    TEST_ASSERT_EQUAL_STRING("null", text_of(&s_out));
    TEST_ASSERT_EQUAL_STRING("", s_command);
}

void test_the_process_a_session_reports_is_kept_with_it(void)
{
    CliDebugSession *const session = listed(6ULL, "c");
    (void)listed(7ULL, "c");
    // a place of the same number that the list does not hold
    CliDebugSession *const unlisted = cli_debug_position();
    unlisted->info.id = 6ULL;
    EMBED_CALL(debug_process, DebugCfg, .id = 6ULL, .pid = 4242u);
    TEST_ASSERT_TRUE(session->info.has_process);
    TEST_ASSERT_EQUAL_UINT(4242u, session->info.process);
    TEST_ASSERT_FALSE(s_cli_debug.sessions[1].info.has_process);
    TEST_ASSERT_FALSE(unlisted->info.has_process);
}

void test_an_end_takes_the_session_off_the_list_and_gives_its_use_back(void)
{
    CliDebugSession *const session = listed(6ULL, "c");
    EMBED_CALL(debug_end, DebugCfg, .id = 6ULL);
    TEST_ASSERT_FALSE(session->list_entries);
    TEST_ASSERT_EQUAL_UINT(1u, s_unrefs);
    TEST_ASSERT_EQUAL_UINT(0u, session->users);
    // an end of no session listed ends nothing
    EMBED_CALL(debug_end, DebugCfg, .id = 6ULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_unrefs);
}

void test_an_end_whose_thread_starts_gives_its_use_back_there(void)
{
    CliDebugSession *const session = listed(6ULL, "c");
    s_thread_runs = 1;
    EMBED_CALL(debug_end, DebugCfg, .id = 6ULL);
    TEST_ASSERT_FALSE(session->list_entries);
    TEST_ASSERT_EQUAL_UINT(0u, s_unrefs);
    TEST_ASSERT_EQUAL_PTR(session, session->provider.context);
}

void test_an_end_after_the_pool_closed_gives_nothing_back(void)
{
    CliDebugSession *const session = listed(6ULL, "c");
    s_pass_refused = 1;
    EMBED_CALL(debug_end, DebugCfg, .id = 6ULL);
    TEST_ASSERT_EQUAL_UINT(0u, s_unrefs);
    TEST_ASSERT_EQUAL_UINT(1u, session->users);
}

void test_a_stop_ends_the_session_and_every_session_it_started(void)
{
    (void)listed(1ULL, "c");
    CliDebugSession *const child = listed(2ULL, "c");
    child->info.has_parent = 1;
    child->info.parent = 1ULL;
    CliDebugSession *const grandchild = listed(3ULL, "c");
    grandchild->info.has_parent = 1;
    grandchild->info.parent = 2ULL;
    CliDebugSession *const other = listed(4ULL, "c");
    EMBED_CALL(debug_stop, DebugCfg, .id = 1ULL);
    TEST_ASSERT_EQUAL_UINT(3u, s_stops);
    TEST_ASSERT_EQUAL_UINT(3u, s_unrefs);
    TEST_ASSERT_FALSE(grandchild->list_entries);
    TEST_ASSERT_TRUE(other->list_entries);
}

void test_a_stop_of_every_session_ends_each_listed(void)
{
    (void)listed(1ULL, "c");
    (void)listed(2ULL, "c");
    (void)cli_debug_position();
    debug_stop_all();
    TEST_ASSERT_EQUAL_UINT(2u, s_stops);
    TEST_ASSERT_EQUAL_UINT(2u, s_unrefs);
    TEST_ASSERT_FALSE(debug_running());
}

// the helper that gives one answer back after a pause, which the case's thread waits on
static CliDebugAnswer *s_held;

static void helper_frees(void *context)
{
    (void)context;
    platform_paused(50ULL);
    EMBED_CALL(cli_debug_answer_free, CliDebugSessionCommandCtx, .answer = s_held);
}

void test_an_answer_past_every_place_waits_until_one_is_given_back(void)
{
    CliDebugAnswer *held[CLI_DEBUG_ANSWERS];
    for (unsigned int at = 0u; at < CLI_DEBUG_ANSWERS; at += 1u)
    {
        held[at] = cli_debug_answer_alloc();
    }
    s_held = held[0];
    Thread helper = {helper_frees, EMBED_NULL};
    TEST_ASSERT_TRUE(thread_job_start(&(ThreadCtx){.thread = &helper}));
    CliDebugAnswer *const next = cli_debug_answer_alloc();
    thread_job_waited(&(ThreadCtx){.thread = &helper});
    TEST_ASSERT_EQUAL_PTR(held[0], next);
    EMBED_CALL(cli_debug_answer_free, CliDebugSessionCommandCtx, .answer = next);
    for (unsigned int at = 1u; at < CLI_DEBUG_ANSWERS; at += 1u)
    {
        EMBED_CALL(cli_debug_answer_free, CliDebugSessionCommandCtx, .answer = held[at]);
    }
}

void test_the_use_of_a_place_that_was_freed_frees_nothing_more(void)
{
    CliDebugSession *const session = &s_cli_debug.sessions[2];
    session->users = 1u;
    EMBED_CALL(cli_debug_let_go, CliDebugSessionErrMsgCtx, .session = session);
    TEST_ASSERT_FALSE(session->reserved);
    TEST_ASSERT_EQUAL_UINT(0u, session->users);
}

void test_an_answer_of_more_breakpoints_than_a_list_holds_keeps_the_lists_max(void)
{
    CliDebugSession *const session = listed(1ULL, "c");
    static char reply[1u << 17u];
    VerbaLinea line = {reply, EMBED_SIZEOF(reply), 0ULL};
    mmgr_line_put(&line, "{\"breakpoints\":[");
    for (unsigned int at = 0u; at < CLI_DEBUG_POSITIONED + 4u; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? ",{\"id\":1}" : "{\"id\":1}");
    }
    mmgr_line_put(&line, "]}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    s_reply = reply;
    unsigned int breakpoints = 0u;
    const Json *const json = asked(&breakpoints);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_debug_set, CliDebugSessionCtx, .session = session, .file = "/r/a.c", .json = json,
                                .breakpoints = breakpoints, .out = &s_out, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_UINT(CLI_DEBUG_POSITIONED, session->positioned_count);
}

void test_a_place_whose_lists_find_no_cells_is_taken_with_none(void)
{
    // the movable cells taken until none stays, then one of the first list's size given back
    static const CarcerMovableEntry *taken[1u << 16u];
    const unsigned long long positioned = (unsigned long long)CLI_DEBUG_POSITIONED * EMBED_SIZEOF(long long);
    unsigned int count = 0u;
    while ((count < (1u << 16u)) &&
           ((taken[count] = g_platform_guard->movable_buf_alloc(positioned, g_debug_owner)) != EMBED_NULL))
    {
        count += 1u;
    }
    TEST_ASSERT_TRUE(count > 0u);
    CliDebugSession *const none = cli_debug_position();
    TEST_ASSERT_NULL(none->positioned_cell);
    TEST_ASSERT_EQUAL_UINT(0u, none->positioned_capacity);
    count -= 1u;
    (void)g_platform_guard->movable_buf_release(taken[count], g_debug_owner);
    CliDebugSession *const half = cli_debug_position();
    TEST_ASSERT_NULL(half->data_cell);
    TEST_ASSERT_NULL(half->positioned_cell);
    TEST_ASSERT_EQUAL_UINT(0u, half->data_capacity);
    while (count > 0u)
    {
        count -= 1u;
        (void)g_platform_guard->movable_buf_release(taken[count], g_debug_owner);
    }
}

void test_a_session_off_the_list_whose_adapter_ended_stays_while_it_is_used(void)
{
    CliDebugSession *const session = listed(4ULL, "c");
    session->list_entries = 0;
    session->adapter_ended = 1;
    session->users = 2u;
    EMBED_CALL(cli_debug_let_go, CliDebugSessionErrMsgCtx, .session = session);
    TEST_ASSERT_TRUE(session->reserved);
    TEST_ASSERT_EQUAL_UINT(1u, session->users);
}

// ---- the cases of the first suite test_debug ----

// a session's place with 100 breakpoints and a start planned on it
static CliDebugSession *position_planned(void)
{
    static const char s_start[] = "{\"type\":\"record\",\"path\":\"x.py\"}";
    static CliDebugPlan s_plan;
    CliDebugSession *const place = cli_debug_position();
    TEST_ASSERT_NOT_NULL(place);
    for (long long number = 0LL; number < 100LL; number += 1LL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = place->positioned_cell,
                                .offset = (unsigned long long)place->positioned_count * EMBED_SIZEOF(number),
                                .src = &number,
                                .bytes = EMBED_SIZEOF(number)});
        place->positioned_count += 1u;
    }
    unsigned int read = JSON_NONE;
    const Json *const json = cli_unity_parsed(s_start, EMBED_SIZEOF(s_start) - 1u, &read);
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(cli_debug_start_table.debug_plan, CliDebugStartCfg, .place = place, .root = ".", .json = json,
                     .start = read, .options = JSON_NONE, .plan = &s_plan, .err_msg = &err_msg);
    return place;
}

// `place` freed under the debugger's lock
static void position_freed(CliDebugSession *place)
{
    EMBED_CALL(cli_debug_session_err_msg_internal.lists_released, CliDebugSessionErrMsgCtx, .session = place);
    json_stored_release(&(JsonStoredCfg){.stored = &place->start});
    place->reserved = 0;
}

static void debug_set_up(void)
{
    s_tree_own = 1;
    cli_unity_begun();
}

static void debug_tear_down(void)
{
}

void test_a_positions_breakpoints_are_in_one_cell_of_the_max_it_accepts(void)
{
    CliDebugSession *const place = position_planned();
    TEST_ASSERT_EQUAL_UINT(100u, place->positioned_count);
    TEST_ASSERT_EQUAL_UINT(CLI_DEBUG_POSITIONED, place->positioned_capacity);
    long long placed = 0LL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = place->positioned_cell,
                                                                 .offset = 99ULL * EMBED_SIZEOF(placed),
                                                                 .dst = &placed,
                                                                 .bytes = EMBED_SIZEOF(placed)});
    TEST_ASSERT_EQUAL_INT64(99LL, placed);
    position_freed(place);
}

void test_a_positions_start_is_a_tree_of_its_own(void)
{
    CliDebugSession *const place = position_planned();
    TEST_ASSERT_NOT_NULL(place->start.cell);
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_in_use(g_debug_owner));
    position_freed(place);
}

void test_all_of_a_position_is_released_as_it_is_freed(void)
{
    CliDebugSession *const place = position_planned();
    position_freed(place);
    TEST_ASSERT_FALSE(place->reserved);
    TEST_ASSERT_NULL(place->positioned_cell);
    TEST_ASSERT_NULL(place->start.cell);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_debug_owner));
}

void test_with_no_session_nothing_runs_and_a_stop_of_every_session_and_of_the_profile_changes_nothing(void)
{
    debug_stop_all();
    TEST_ASSERT_FALSE(debug_running());
    debug_stop_all();
    cli_profile_stop();
    TEST_ASSERT_FALSE(debug_running());
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_debug_session[] = {
    "test_a_file_that_no_session_sets_writes_null",
    "test_a_files_breakpoints_are_set_and_each_answer_paired_with_its_request",
    "test_a_files_breakpoints_go_to_each_session_of_its_language_and_report_the_first",
    "test_a_listed_session_is_taken_by_its_number_and_its_adapter_referenced",
    "test_a_place_is_taken_with_its_lists_until_every_place_is_in_use",
    "test_a_place_whose_lists_find_no_cells_is_taken_with_none",
    "test_a_request_sends_its_arguments_and_reads_its_answer",
    "test_a_request_that_the_adapter_fails_or_answers_with_no_json_fails",
    "test_a_request_whose_arguments_pass_their_line_is_not_sent",
    "test_a_request_with_no_arguments_sends_an_empty_object",
    "test_a_session_off_the_list_whose_adapter_ended_stays_while_it_is_used",
    "test_a_session_that_is_not_listed_is_not_taken",
    "test_a_session_that_leaves_the_list_after_the_call_listed_it_is_passed_over",
    "test_a_session_with_no_parent_or_process_writes_null_for_each",
    "test_a_stop_ends_the_session_and_every_session_it_started",
    "test_a_stop_of_every_session_ends_each_listed",
    "test_an_answer_of_more_breakpoints_than_a_list_holds_keeps_the_lists_max",
    "test_an_answer_past_every_place_waits_until_one_is_given_back",
    "test_an_end_after_the_pool_closed_gives_nothing_back",
    "test_an_end_takes_the_session_off_the_list_and_gives_its_use_back",
    "test_an_end_whose_thread_starts_gives_its_use_back_there",
    "test_breakpoints_past_a_sessions_list_are_not_kept",
    "test_breakpoints_the_adapter_does_not_set_fail",
    "test_the_last_use_of_a_session_off_the_list_whose_adapter_ended_frees_its_place",
    "test_the_listed_sessions_are_written_in_the_order_they_started",
    "test_the_lists_of_a_place_go_back_whole_and_twice_is_none",
    "test_the_native_code_of_a_session_is_its_child_in_another_language_with_a_process",
    "test_the_process_a_session_reports_is_kept_with_it",
    "test_the_use_of_a_place_that_was_freed_frees_nothing_more",
    "test_what_a_session_is_is_written_with_its_filters_and_capabilities",
    EMBED_NULL};
static const char *const s_fixture_debug[] = {
    "test_a_positions_breakpoints_are_in_one_cell_of_the_max_it_accepts", "test_a_positions_start_is_a_tree_of_its_own",
    "test_all_of_a_position_is_released_as_it_is_freed",
    "test_with_no_session_nothing_runs_and_a_stop_of_every_session_and_of_the_profile_changes_nothing", EMBED_NULL};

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
    if (fixture_holds(s_fixture_debug_session))
    {
        debug_session_set_up();
    }
    if (fixture_holds(s_fixture_debug))
    {
        debug_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_debug_session))
    {
        debug_session_tear_down();
    }
    if (fixture_holds(s_fixture_debug))
    {
        debug_tear_down();
    }
}
