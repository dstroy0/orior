// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_recording_answer.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/recording_replay.c
//
// The replay is the tree's own, over a recorded run of a module that calls grow twice, and the second call raises. The
// messages to the client and the stops sent to it are the case's, which record them
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/debug/dap.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the messages sent to the client and the stops' reasons, each after a `|`
static char s_sent[2048];

static void sent(const char *text, unsigned long long size)
{
    VerbaLinea line = {s_sent, EMBED_SIZEOF(s_sent), CLI_UNITY_LENGTH(s_sent)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put_n(&line, text, size);
    (void)mmgr_line_finish(&line);
}

static int message_send_given(const DapMessageCfg *args)
{
    sent(args->message, args->size);
    return 1;
}

static const DapMessageNs s_test_message = {.send = message_send_given};

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
typedef struct CliRecordingDapReasonCtx CliRecordingDapReasonCtx;
static void(cli_replay_stopped_send)(const CliRecordingDapReasonCtx *args);

// the source compiled here, with the case's messages to the client
#define dap_message s_test_message
#define cli_replay_stopped_send(args_) cli_replay_stopped_send_source(args_)
#include "ui/cli/src/debug/recording_replay.c"
#include "ui/cli/src/debug/recording_replay_read.c"
#undef cli_replay_stopped_send
#undef dap_message

static void cli_replay_stopped_send(const CliRecordingDapReasonCtx *args)
{
    sent(args->reason, CLI_UNITY_LENGTH(args->reason));
}

// ---- the fixture ----

static char s_body[8192];
static char s_why[ERR_MSG_MAX_LEN];

void setUp(void)
{
    // the recorder's lines for a function `grow` called twice from the module, and its second call raises. The module
    // then deletes its name a. Last, a call whose caller, frame 9, has no record, as a run recorded from its middle
    static const char s_lines[] =
        "[\"thread\",1,\"MainThread\"]\n[\"file\",0,\"a.py\"]\n[\"call\",1,0,0,\"<module>\",1]\n"
        "[\"line\",1,1,{},[]]\n[\"line\",1,5,{},[]]\n[\"call\",2,1,0,\"grow\",1]\n[\"line\",2,2,{\"n\":\"1\"},[]]\n"
        "[\"line\",2,3,{\"n\":\"2\"},[]]\n[\"return\",2,\"2\"]\n[\"line\",1,6,{\"a\":\"2\"},[]]\n"
        "[\"call\",3,1,0,\"grow\",1]\n[\"line\",3,2,{\"n\":\"2\"},[]]\n[\"line\",3,3,{\"n\":\"3\"},[]]\n"
        "[\"raise\",3,3,\"ValueError\",\"too big\"]\n[\"return\",3,\"None\"]\n[\"line\",1,7,{\"b\":\"3\"},[]]\n"
        "[\"line\",1,8,{},[\"a\"]]\n[\"call\",4,9,0,\"orphan\",1]\n[\"line\",4,1,{},[]]\n"
        "[\"end\",0]\n";
    char dir[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    cli_unity_begun();
    cli_unity_folder("recording_answer", dir);
    cli_unity_file(dir, "r.jsonl", s_lines);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "r.jsonl", .joined = path);
    EMBED_CALL(cli_recording_path_internal.read, CliRecordingPathCtx, .path = path);
    memor.cpy(&(MemoriaCfg){.dst = s_cli_replay->root, .src = "/tree", .bytes = 6u});
    s_cli_replay->break_file_count = 0u;
    s_cli_replay->on_raised = 0;
    s_cli_replay->at = 0u;
    s_sent[0] = '\0';
}

void tearDown(void)
{
    cli_recording_let_go();
}

// the command `command` with the JSON arguments `arguments` answered: what the call returns. Its body goes into
// s_body and its why into s_why
static int answered(const char *command, const char *arguments)
{
    unsigned int root = JSON_NONE;
    const Json *const json = cli_unity_parsed(arguments, CLI_UNITY_LENGTH(arguments), &root);
    VerbaLinea body = {s_body, EMBED_SIZEOF(s_body), 0ULL};
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int answer = cli_replay_answer(&(CliRecordingDapCtx){
        .dap = EMBED_NULL, .err_msg = &err_msg, .json = json, .command = command, .arguments = root, .body = &body});
    (void)mmgr_line_finish(&body);
    (void)mmgr_line_finish(&err_msg);
    return answer;
}

// ---- the threads, a pause and a run still recorded ----

void test_the_threads_are_the_recorded_ones_and_the_main_thread_where_none_was_recorded(void)
{
    TEST_ASSERT_TRUE(answered("threads", "{}"));
    TEST_ASSERT_EQUAL_STRING("{\"threads\":[{\"id\":1,\"name\":\"MainThread\"}]}", s_body);
    const unsigned int threads = s_cli_replay->recording.thread_count;
    s_cli_replay->recording.thread_count = 0u;
    TEST_ASSERT_TRUE(answered("threads", "{}"));
    s_cli_replay->recording.thread_count = threads;
    TEST_ASSERT_EQUAL_STRING("{\"threads\":[{\"id\":1,\"name\":\"MainThread\"}]}", s_body);
    TEST_ASSERT_TRUE(answered("pause", "{}"));
    TEST_ASSERT_EQUAL_STRING("null", s_body);
}

void test_a_run_still_recorded_answers_nothing_but_its_threads(void)
{
    const unsigned int steps = s_cli_replay->recording.step_count;
    s_cli_replay->recording.step_count = 0u;
    const int answer = answered("stackTrace", "{}");
    s_cli_replay->recording.step_count = steps;
    TEST_ASSERT_FALSE(answer);
    TEST_ASSERT_EQUAL_STRING(command_line_message("recording-answer.run-still-being-recorded"), s_why);
}

// ---- the stack, the scopes and the names ----

void test_a_stack_holds_each_frame_of_the_thread_at_its_own_step(void)
{
    s_cli_replay->at = 3u;
    TEST_ASSERT_TRUE(answered("stackTrace", "{\"threadId\":1}"));
    CLI_TEST_ASSERT_CONTAINS("\"totalFrames\":2}", s_body);
    // no thread named is the replay's own, and a thread with no step stays at the replay's step
    TEST_ASSERT_TRUE(answered("stackTrace", "{}"));
    CLI_TEST_ASSERT_CONTAINS("\"totalFrames\":2}", s_body);
    TEST_ASSERT_TRUE(answered("stackTrace", "{\"threadId\":99}"));
    CLI_TEST_ASSERT_CONTAINS("\"totalFrames\":2}", s_body);
}

void test_the_scopes_hold_the_frames_locals_and_its_names_come_with_their_values(void)
{
    s_cli_replay->at = 7u;
    TEST_ASSERT_TRUE(answered("scopes", "{\"frameId\":1}"));
    CLI_TEST_ASSERT_CONTAINS("\"name\":\"Locals\"", s_body);
    TEST_ASSERT_TRUE(answered("variables", "{\"variablesReference\":1}"));
    TEST_ASSERT_EQUAL_STRING("{\"variables\":[{\"name\":\"a\",\"value\":\"2\",\"type\":\"\",\"variablesReference\":0},"
                             "{\"name\":\"b\",\"value\":\"3\",\"type\":\"\",\"variablesReference\":0}]}",
                             s_body);
    // a reference that is no frame, and none, read as the frame 0
    TEST_ASSERT_TRUE(answered("variables", "{\"variablesReference\":99999}"));
    TEST_ASSERT_TRUE(answered("variables", "{}"));
    CLI_TEST_ASSERT_CONTAINS("{\"variables\":[", s_body);
}

void test_a_name_is_looked_up_in_its_frame_then_in_the_module_and_one_not_recorded_says_so(void)
{
    s_cli_replay->at = 6u;
    TEST_ASSERT_TRUE(answered("evaluate", "{\"expression\":\" n \",\"frameId\":3}"));
    TEST_ASSERT_EQUAL_STRING("{\"result\":\"3\",\"type\":\"\",\"variablesReference\":0}", s_body);
    // a of the module, looked up from the frame of grow
    TEST_ASSERT_TRUE(answered("evaluate", "{\"expression\":\"a\",\"frameId\":3}"));
    TEST_ASSERT_EQUAL_STRING("{\"result\":\"2\",\"type\":\"\",\"variablesReference\":0}", s_body);
    TEST_ASSERT_FALSE(answered("evaluate", "{\"expression\":\"zz\",\"frameId\":3}"));
    CLI_TEST_ASSERT_CONTAINS("zz", s_why);
    TEST_ASSERT_FALSE(answered("evaluate", "{\"expression\":\"m\",\"frameId\":3}"));
    // a caller with no record holds no names to look in
    s_cli_replay->at = 9u;
    TEST_ASSERT_FALSE(answered("evaluate", "{\"expression\":\"m\",\"frameId\":4}"));
    // an expression that is no string looks up the empty name
    TEST_ASSERT_FALSE(answered("evaluate", "{\"expression\":7}"));
}

// ---- the exception, the moves, the history and a step gone to ----

void test_the_exception_is_the_one_raised_at_the_step_and_another_step_has_none(void)
{
    s_cli_replay->at = 6u;
    TEST_ASSERT_TRUE(answered("exceptionInfo", "{}"));
    TEST_ASSERT_EQUAL_STRING("{\"exceptionId\":\"ValueError\",\"description\":\"too big\",\"breakMode\":\"always\"}",
                             s_body);
    s_cli_replay->at = 2u;
    TEST_ASSERT_FALSE(answered("exceptionInfo", "{}"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("recording-answer.no-exception-raised-step"), s_why);
}

void test_each_move_tells_the_client_the_run_went_on_and_then_where_it_stopped(void)
{
    static const char *const s_moves[6] = {"next", "stepIn", "stepOut", "stepBack", "reverseContinue", "continue"};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        s_sent[0] = '\0';
        TEST_ASSERT_TRUE_MESSAGE(answered(s_moves[at], "{}"), s_moves[at]);
        TEST_ASSERT_EQUAL_STRING("{\"allThreadsContinued\":true}", s_body);
        CLI_TEST_ASSERT_CONTAINS("\"event\":\"continued\"", s_sent);
    }
}

void test_a_names_history_lists_its_changes_before_and_after_the_step(void)
{
    // the two values of n in the first grow, both before the step
    s_cli_replay->at = 3u;
    TEST_ASSERT_TRUE(answered("orior/history", "{\"name\":\"n\",\"frameId\":2}"));
    CLI_TEST_ASSERT_CONTAINS("\"value\":\"1\",\"before\":true}", s_body);
    CLI_TEST_ASSERT_CONTAINS("\"value\":\"2\",\"before\":true}", s_body);
    CLI_TEST_ASSERT_CONTAINS("],\"at\":3}", s_body);
    // a of the module, set before the step and deleted after it
    s_cli_replay->at = 7u;
    TEST_ASSERT_TRUE(answered("orior/history", "{\"name\":\"a\",\"frameId\":1}"));
    CLI_TEST_ASSERT_CONTAINS("\"value\":\"2\",\"before\":true}", s_body);
    CLI_TEST_ASSERT_CONTAINS("\"value\":null,\"before\":false}", s_body);
}

void test_a_step_gone_to_stops_there_and_one_past_the_run_says_so(void)
{
    TEST_ASSERT_TRUE(answered("orior/goto", "{\"step\":5}"));
    TEST_ASSERT_EQUAL_UINT(5u, s_cli_replay->at);
    TEST_ASSERT_EQUAL_STRING("|goto", s_sent);
    TEST_ASSERT_FALSE(answered("orior/goto", "{\"step\":99}"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("recording-answer.no-such-step"), s_why);
    TEST_ASSERT_FALSE(answered("orior/goto", "{}"));
    TEST_ASSERT_FALSE(answered("attach", "{}"));
    CLI_TEST_ASSERT_CONTAINS("attach", s_why);
}
