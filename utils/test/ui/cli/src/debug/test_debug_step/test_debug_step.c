// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_step.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_step.c
//
// The sessions, their adapters and lldb are stand-ins. A session is one of three of the case: the Python session 1,
// the native session 2 under it, and another session 3. The answers of the adapters are texts of the case. The temp
// folder that lldb's script lands in is a folder of the case
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/debug/dap.h"
#include "ui/cli/src/debug/debug_internal.h"
#include "ui/cli/src/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// each call that the parts took, after a `|`
static char s_said[4096];

static void said(const char *word)
{
    VerbaLinea line = {s_said, sizeof(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

static void said_id(const char *word, unsigned long long id)
{
    VerbaLinea line = {s_said, sizeof(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, word);
    mmgr_line_decimal(&line, id, 1u);
    (void)mmgr_line_finish(&line);
}

// the sessions: 1 the Python, 2 the native one under it, 3 another. The session that `take` refuses, 0 for none, and
// the native session of each, by id
static CliDebugSession s_sessions[4];
static unsigned long long s_take_refused;
static unsigned long long s_native_of[4];

static CliDebugSession *take_given(const CliDebugErrMsgIdCtx *args)
{
    said_id("take:", args->id);
    if ((args->id == 0ULL) || (args->id > 3ULL) || (args->id == s_take_refused))
    {
        mmgr_line_put(args->err_msg, "no session");
        return NULL;
    }
    return &s_sessions[args->id];
}

static CliDebugSession *native_get_given(const CliDebugErrMsgIdCtx *args)
{
    const unsigned long long native = (args->id <= 3ULL) ? s_native_of[args->id] : 0ULL;
    return (native != 0ULL) ? &s_sessions[native] : NULL;
}

static void let_go_given(const CliDebugSessionErrMsgCtx *args)
{
    said_id("let-go:", args->session->info.id);
}

// lldb: whether its script loads, and whether a command runs and what it answers
static int s_script_loads;
static int s_command_runs;
static const char *s_command_answer;

static int lldb_script_given(const CliDebugSessionErrMsgCtx *args)
{
    said_id("script:", args->session->info.id);
    if (!s_script_loads)
    {
        mmgr_line_put(args->err_msg, "no script");
    }
    return s_script_loads;
}

static int lldb_command_given(const CliDebugSessionErrMsgCtx *args)
{
    said("command");
    said(args->text);
    if (!s_command_runs)
    {
        mmgr_line_put(args->err_msg, "no command");
        return 0;
    }
    mmgr_line_put(args->out, s_command_answer);
    return 1;
}

// the request of a session: its arguments, and the body it answers, NULL for none
static char s_arguments[1024];
static const char *s_reply;

static int request_given(const CliDebugSessionCommandCtx *args)
{
    said(args->command);
    VerbaLinea arguments = {s_arguments, sizeof(s_arguments), 0ULL};
    mmgr_line_put_n(&arguments, args->answer->args.line.out, args->answer->args.line.at);
    (void)mmgr_line_finish(&arguments);
    platform_text_reset(&args->answer->args);
    if (s_reply == NULL)
    {
        mmgr_line_put(args->err_msg, "no answer");
        return 0;
    }
    args->answer->root = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                    .json = &args->answer->json, .text = s_reply, .size = CLI_UNITY_LENGTH(s_reply),
                                    .nodes_more = 0u, .text_more = 0ULL, .err_msg = args->err_msg,
                                    .owner = g_cli_debug_owner);
    return args->answer->root != CLI_JSON_NONE;
}

static void answer_free_given(const CliDebugSessionCommandCtx *args)
{
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = args->answer);
}

// the adapter: whether it answers a request that the step waits on, and whether it takes one that the step does not
static int s_dap_answers;
static int s_dap_sends;

static int dap_request_given(const CliDapErrMsgCfg *args)
{
    said("request:");
    said(args->command);
    said(args->arguments);
    args->answer->message = NULL;
    if (!s_dap_answers)
    {
        mmgr_line_put(args->err_msg, "unanswered");
    }
    return s_dap_answers;
}

static int dap_send_given(const CliDapErrMsgCommandCfg *args)
{
    said("send:");
    said(args->command);
    *args->seq_pointer = 7ULL;
    if (!s_dap_sends)
    {
        mmgr_line_put(args->err_msg, "unsent");
    }
    return s_dap_sends;
}

static void forgotten_given(const CliDapErrMsgCommandSeqCfg *args)
{
    said_id("forgotten:", args->seq);
}

// the step that a step across ends with: whether it steps
static int s_steps;

static int step_given(const CliDebugOutErrMsgIdThreadHowCfg *args)
{
    said_id("step:", args->id);
    said(args->how);
    return s_steps;
}

// the temp folder, a folder of the case
static char s_temporary[CLI_PATH_MAX_LEN];

static void temp_folder_given(const CliFolderCtx *args)
{
    memor.cpy(&(MemoriaCfg){
        .dst = args->folder_out, .src = s_temporary, .bytes = CLI_UNITY_LENGTH(s_temporary) + 1ULL});
}

// a job of the sessions, run at once
static void run_given(void (*run)(void *context), void *context)
{
    said("job");
    run(context);
}

static const CliDebugErrMsgIdNs s_test_id = {.take = take_given, .native_get = native_get_given};
static const CliDebugSessionErrMsgNs s_test_session = {
    .let_go = let_go_given, .lldb_command = lldb_command_given, .lldb_script = lldb_script_given};
static const CliDebugSessionCommandNs s_test_command = {.request = request_given, .answer_free = answer_free_given};
static const CliDapErrMsgNs s_test_dap = {.request = dap_request_given};
static const CliDapErrMsgCommandNs s_test_send = {.send = dap_send_given};
static const CliDapErrMsgCommandSeqNs s_test_seq = {.forgotten = forgotten_given};
static const CliDebugOutErrMsgIdThreadHowNs s_test_step = {.step = step_given};
static const CliFolderNs s_test_folder = {.temp_folder = temp_folder_given};

#define cli_debug_err_msg_id_internal s_test_id
#define cli_debug_session_err_msg_internal s_test_session
#define cli_debug_session_command_internal s_test_command
#define cli_dap_err_msg s_test_dap
#define cli_dap_err_msg_command s_test_send
#define cli_dap_err_msg_command_seq s_test_seq
#define cli_debug_out_err_msg_id_thread_how s_test_step
#define cli_folder_internal s_test_folder
#define cli_debug_run run_given
#include "ui/cli/src/debug/debug_step.c"
#undef cli_debug_err_msg_id_internal
#undef cli_debug_session_err_msg_internal
#undef cli_debug_session_command_internal
#undef cli_dap_err_msg
#undef cli_dap_err_msg_command
#undef cli_dap_err_msg_command_seq
#undef cli_debug_out_err_msg_id_thread_how
#undef cli_folder_internal
#undef cli_debug_run

// ---- the fixture ----

static char s_out_buf[1024];
static char s_why_buf[1024];
static VerbaLinea s_out;
static VerbaLinea s_why;

// the step `how` of session `id`'s thread 5: what the call answers
static int stepped(unsigned long long id, const char *how)
{
    const int done = cli_debug_step(
        &(CliDebugOutErrMsgIdThreadHowCfg){.out = &s_out, .err_msg = &s_why, .id = id, .thread = 5LL, .how = how});
    (void)mmgr_line_finish(&s_out);
    (void)mmgr_line_finish(&s_why);
    return done;
}

// the step across of session `id` in the tree `/tree`: what the call answers
static int stepped_across(unsigned long long id)
{
    const int done = cli_debug_step_across(
        &(CliDebugRootOutErrMsgCfg){.root = "/tree", .out = &s_out, .err_msg = &s_why, .id = id, .thread = 5LL});
    (void)mmgr_line_finish(&s_why);
    return done;
}

// lldb's command `text` run: what the call answers
static int commanded(const char *text)
{
    const int done = cli_debug_lldb_command(
        &(CliDebugSessionErrMsgCtx){.session = &s_sessions[2], .err_msg = &s_why, .out = &s_out, .text = text});
    (void)mmgr_line_finish(&s_out);
    (void)mmgr_line_finish(&s_why);
    return done;
}

// orior's script loaded in lldb: what the call answers
static int scripted(void)
{
    const int done =
        cli_debug_lldb_script(&(CliDebugSessionErrMsgCtx){.session = &s_sessions[2], .err_msg = &s_why});
    (void)mmgr_line_finish(&s_why);
    return done;
}

// the stack of the native session, whose caller's source is `path`, its JSON text with no quotes
static const char *stack_of(const char *path)
{
    static char s_stack[512];
    VerbaLinea line = {s_stack, sizeof(s_stack), 0ULL};
    mmgr_line_put(&line, "{\"stackFrames\":[{\"id\":1},{\"id\":2,\"source\":{\"path\":\"");
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, "\"}}]}");
    (void)mmgr_line_finish(&line);
    return s_stack;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("debug_step", s_temporary);
    memor.set(&(MemoriaCfg){.dst = s_sessions, .val = 0, .bytes = sizeof(s_sessions)});
    for (unsigned int id = 1u; id < 4u; id += 1u)
    {
        s_sessions[id].info.id = id;
    }
    s_sessions[2].info.has_parent = 1;
    s_sessions[2].info.parent = 1ULL;
    s_take_refused = 0ULL;
    s_native_of[0] = 0ULL;
    s_native_of[1] = 2ULL;
    s_native_of[2] = 0ULL;
    s_native_of[3] = 0ULL;
    s_script_loads = 1;
    s_command_runs = 1;
    s_command_answer = "1";
    s_reply = NULL;
    s_arguments[0] = '\0';
    s_dap_answers = 1;
    s_dap_sends = 1;
    s_steps = 1;
    s_said[0] = '\0';
    s_out = (VerbaLinea){s_out_buf, sizeof(s_out_buf), 0ULL};
    s_why = (VerbaLinea){s_why_buf, sizeof(s_why_buf), 0ULL};
}

void tearDown(void)
{
}

// ---- cli_debug_lldb_command ----

void test_an_lldb_command_is_evaluated_in_the_repl_and_its_answer_given_whole(void)
{
    s_reply = "{\"result\":\"  frame #0\\n\"}";
    TEST_ASSERT_TRUE(commanded("bt"));
    TEST_ASSERT_EQUAL_STRING("{\"expression\":\"`bt\",\"context\":\"repl\"}", s_arguments);
    TEST_ASSERT_EQUAL_STRING("  frame #0\n", s_out_buf);
    TEST_ASSERT_EQUAL_STRING("", s_why_buf);
    TEST_ASSERT_EQUAL_STRING("|evaluate", s_said);
}

void test_an_lldb_command_that_lldb_reports_failed_gives_its_error_trimmed(void)
{
    s_reply = "{\"result\":\" \\terror: no such command\\n\"}";
    TEST_ASSERT_FALSE(commanded("nonsense"));
    TEST_ASSERT_EQUAL_STRING("error: no such command", s_why_buf);
    TEST_ASSERT_EQUAL_STRING("", s_out_buf);
}

void test_an_lldb_answer_short_blank_or_missing_is_no_failure(void)
{
    s_reply = "{\"result\":\"error\"}";
    TEST_ASSERT_TRUE(commanded("x"));
    TEST_ASSERT_EQUAL_STRING("error", s_out_buf);
    s_out.at = 0ULL;
    s_reply = "{\"result\":\" \\n \"}";
    TEST_ASSERT_TRUE(commanded("x"));
    TEST_ASSERT_EQUAL_STRING(" \n ", s_out_buf);
    s_out.at = 0ULL;
    s_reply = "{}";
    TEST_ASSERT_TRUE(commanded("x"));
    TEST_ASSERT_EQUAL_STRING("", s_out_buf);
}

void test_an_lldb_command_whose_request_fails_gives_why(void)
{
    TEST_ASSERT_FALSE(commanded("bt"));
    TEST_ASSERT_EQUAL_STRING("no answer", s_why_buf);
}

// ---- cli_debug_lldb_script ----

void test_orior_s_script_is_written_and_imported_once(void)
{
    TEST_ASSERT_TRUE(scripted());
    char script[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_temporary, .relative = "orior-lldb", .joined = folder);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "orior_lldb.py", .joined = script);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = script));
    CLI_TEST_ASSERT_CONTAINS("|command|command script import \"", s_said);
    CLI_TEST_ASSERT_CONTAINS("orior_lldb.py\"", s_said);
    TEST_ASSERT_EQUAL_UINT32(1u, EMBED_ATOMIC_LOAD(&s_sessions[2].scripted));
    s_said[0] = '\0';
    TEST_ASSERT_TRUE(scripted());
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

void test_a_script_lldb_does_not_import_leaves_the_session_unscripted(void)
{
    s_command_runs = 0;
    TEST_ASSERT_FALSE(scripted());
    TEST_ASSERT_EQUAL_STRING("no command", s_why_buf);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_sessions[2].scripted));
}

void test_a_script_whose_folder_or_file_cannot_be_made_says_where(void)
{
    // a file where the script's folder goes
    cli_unity_file(s_temporary, "orior-lldb", "a file");
    TEST_ASSERT_FALSE(scripted());
    CLI_TEST_ASSERT_CONTAINS("orior_lldb.py", s_why_buf);
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

void test_a_script_whose_file_cannot_be_written_says_where(void)
{
    // a folder where the script goes
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_folder("debug_step/orior-lldb/orior_lldb.py", folder);
    TEST_ASSERT_FALSE(scripted());
    TEST_ASSERT_EQUAL_STRING("", s_said);
    char script[CLI_PATH_MAX_LEN];
    char expected[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea line = {expected, sizeof(expected), 0ULL};
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_temporary, .relative = "orior-lldb/orior_lldb.py",
               .joined = script);
    cli_message_put(&(CliMessageCfg){.id = "debug-step.cannot-write-lldb-script",
                                     .out = &line,
                                     .names = (const char *const[]){"script"},
                                     .values = (const char *const[]){script},
                                     .count = 1u});
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_why_buf);
}

// ---- cli_debug_step ----

void test_a_word_that_is_not_a_step_is_refused(void)
{
    TEST_ASSERT_FALSE(stepped(1ULL, "jump"));
    TEST_ASSERT_EQUAL_STRING("jump is not a step", s_why_buf);
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

void test_a_step_of_a_session_that_is_not_there_fails(void)
{
    TEST_ASSERT_FALSE(stepped(9ULL, "next"));
    TEST_ASSERT_EQUAL_STRING("no session", s_why_buf);
}

void test_a_step_of_a_session_with_no_native_one_waits_for_its_answer(void)
{
    TEST_ASSERT_TRUE(stepped(3ULL, "next"));
    TEST_ASSERT_EQUAL_STRING("null", s_out_buf);
    TEST_ASSERT_EQUAL_STRING("|take:3|request:|next|{\"threadId\":5}|let-go:3", s_said);
}

void test_a_step_whose_answer_does_not_come_fails(void)
{
    s_dap_answers = 0;
    TEST_ASSERT_FALSE(stepped(3ULL, "next"));
    TEST_ASSERT_EQUAL_STRING("", s_out_buf);
    TEST_ASSERT_EQUAL_STRING("unanswered", s_why_buf);
}

void test_a_step_of_a_session_a_native_one_debugs_too_is_sent_and_not_waited_on(void)
{
    TEST_ASSERT_TRUE(stepped(1ULL, "stepIn"));
    TEST_ASSERT_EQUAL_STRING("|take:1|send:|stepIn|forgotten:7|let-go:2|let-go:1", s_said);
    s_said[0] = '\0';
    s_out.at = 0ULL;
    s_dap_sends = 0;
    TEST_ASSERT_FALSE(stepped(1ULL, "stepIn"));
    TEST_ASSERT_EQUAL_STRING("|take:1|send:|stepIn|let-go:2|let-go:1", s_said);
    TEST_ASSERT_EQUAL_STRING("unsent", s_why_buf);
}

void test_a_pause_waits_for_its_answer_whatever_debugs_the_process(void)
{
    TEST_ASSERT_TRUE(stepped(1ULL, "pause"));
    TEST_ASSERT_EQUAL_STRING("|take:1|request:|pause|{\"threadId\":5}|let-go:1", s_said);
}

void test_a_step_out_of_the_native_session_into_the_python_lets_the_c_run_and_pauses_the_python(void)
{
    s_reply = stack_of("<frozen>");
    TEST_ASSERT_TRUE(stepped(2ULL, "stepOut"));
    TEST_ASSERT_EQUAL_STRING("null", s_out_buf);
    TEST_ASSERT_EQUAL_STRING("|take:2|let-go:2|stackTrace|take:1|request:|continue|{\"threadId\":5}|send:|pause|"
                             "forgotten:7|let-go:1|let-go:2",
                             s_said);
    TEST_ASSERT_EQUAL_STRING("{\"threadId\":5,\"startFrame\":0,\"levels\":200}", s_arguments);
}

void test_a_step_out_whose_caller_has_no_file_leaves_for_the_python(void)
{
    s_reply = "{\"stackFrames\":[{\"id\":1},{\"id\":2}]}";
    TEST_ASSERT_TRUE(stepped(2ULL, "stepOut"));
    CLI_TEST_ASSERT_CONTAINS("|stackTrace|take:1|", s_said);
    s_said[0] = '\0';
    s_out.at = 0ULL;
    s_reply = "{\"stackFrames\":[{\"id\":1}]}";
    TEST_ASSERT_TRUE(stepped(2ULL, "stepOut"));
    CLI_TEST_ASSERT_CONTAINS("|stackTrace|take:1|", s_said);
}

void test_a_step_out_whose_caller_is_a_file_steps_out_in_the_c(void)
{
    char file[CLI_PATH_MAX_LEN];
    cli_unity_file(s_temporary, "caller.c", "int x;\n");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_temporary, .relative = "caller.c", .joined = file);
    for (char *at = file; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    s_reply = stack_of(file);
    TEST_ASSERT_TRUE(stepped(2ULL, "stepOut"));
    TEST_ASSERT_EQUAL_STRING("|take:2|let-go:2|stackTrace|request:|stepOut|{\"threadId\":5}|let-go:2", s_said);
}

void test_a_step_out_whose_stack_does_not_come_fails(void)
{
    TEST_ASSERT_FALSE(stepped(2ULL, "stepOut"));
    TEST_ASSERT_EQUAL_STRING("", s_out_buf);
    TEST_ASSERT_EQUAL_STRING("|take:2|let-go:2|stackTrace|let-go:2", s_said);
    TEST_ASSERT_EQUAL_STRING("no answer", s_why_buf);
}

void test_a_step_out_into_a_python_that_is_gone_or_does_not_answer_fails(void)
{
    s_reply = stack_of("<frozen>");
    s_take_refused = 1ULL;
    TEST_ASSERT_FALSE(stepped(2ULL, "stepOut"));
    TEST_ASSERT_EQUAL_STRING("|take:2|let-go:2|stackTrace|take:1|let-go:2", s_said);
    s_take_refused = 0ULL;
    s_said[0] = '\0';
    s_dap_answers = 0;
    TEST_ASSERT_FALSE(stepped(2ULL, "stepOut"));
    TEST_ASSERT_EQUAL_STRING("|take:2|let-go:2|stackTrace|take:1|request:|continue|{\"threadId\":5}|let-go:1|let-go:2",
                             s_said);
    s_said[0] = '\0';
    s_dap_answers = 1;
    s_dap_sends = 0;
    TEST_ASSERT_FALSE(stepped(2ULL, "stepOut"));
    CLI_TEST_ASSERT_CONTAINS("|send:|pause|let-go:1|let-go:2", s_said);
}

void test_a_step_out_of_a_session_with_no_parent_steps_as_usual(void)
{
    TEST_ASSERT_TRUE(stepped(3ULL, "stepOut"));
    TEST_ASSERT_EQUAL_STRING("|take:3|request:|stepOut|{\"threadId\":5}|let-go:3", s_said);
}

void test_a_step_out_of_a_session_whose_parent_debugs_another_native_one_steps_as_usual(void)
{
    s_sessions[3].info.has_parent = 1;
    s_sessions[3].info.parent = 1ULL;
    TEST_ASSERT_TRUE(stepped(3ULL, "stepOut"));
    TEST_ASSERT_EQUAL_STRING("|take:3|let-go:2|request:|stepOut|{\"threadId\":5}|let-go:3", s_said);
}

// ---- cli_debug_step_across ----

void test_a_step_across_marks_both_sessions_where_the_script_set_a_breakpoint(void)
{
    s_command_answer = " 3\n";
    TEST_ASSERT_TRUE(stepped_across(1ULL));
    CLI_TEST_ASSERT_CONTAINS("|take:1|script:2|command|script print(orior_lldb.across(lldb.debugger.GetSelectedTarget(), "
                             "\"/tree\", \"",
                             s_said);
    CLI_TEST_ASSERT_CONTAINS("|job|let-go:2|let-go:1|step:1|stepIn", s_said);
    TEST_ASSERT_TRUE(s_sessions[1].has_across);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_sessions[1].across);
    TEST_ASSERT_TRUE(s_sessions[2].has_across);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_sessions[2].across);
}

void test_a_step_across_that_set_no_breakpoint_marks_nothing(void)
{
    static const char *const s_counts[] = {"0", "", "  ", "3x", "12345678901234567890"};
    for (unsigned int at = 0u; at < (sizeof(s_counts) / sizeof(s_counts[0])); at += 1u)
    {
        s_said[0] = '\0';
        s_command_answer = s_counts[at];
        TEST_ASSERT_TRUE(stepped_across(1ULL));
        CLI_TEST_ASSERT_NOT_CONTAINS("|job", s_said);
        CLI_TEST_ASSERT_CONTAINS("|let-go:2|let-go:1|step:1|stepIn", s_said);
    }
    TEST_ASSERT_FALSE(s_sessions[1].has_across);
}

void test_a_step_across_with_no_native_session_steps_in(void)
{
    s_native_of[1] = 0ULL;
    s_steps = 0;
    TEST_ASSERT_FALSE(stepped_across(1ULL));
    TEST_ASSERT_EQUAL_STRING("|take:1|let-go:1|step:1|stepIn", s_said);
}

void test_a_step_across_whose_script_or_command_fails_lets_both_go(void)
{
    s_script_loads = 0;
    TEST_ASSERT_FALSE(stepped_across(1ULL));
    TEST_ASSERT_EQUAL_STRING("|take:1|script:2|let-go:2|let-go:1", s_said);
    TEST_ASSERT_EQUAL_STRING("no script", s_why_buf);
    s_script_loads = 1;
    s_command_runs = 0;
    s_said[0] = '\0';
    TEST_ASSERT_FALSE(stepped_across(1ULL));
    CLI_TEST_ASSERT_CONTAINS("|let-go:2|let-go:1", s_said);
    CLI_TEST_ASSERT_NOT_CONTAINS("step:", s_said);
}

void test_a_step_across_of_a_session_that_is_not_there_fails(void)
{
    TEST_ASSERT_FALSE(stepped_across(9ULL));
    TEST_ASSERT_EQUAL_STRING("|take:9", s_said);
}
