// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_recording_request.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/recording_replay.c
//
// The client is the case's. It hands the replay each request, and the case keeps each message that the replay sends
#include "includes/base/pool/pool.h"
#include "includes/develop/debug/dap.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/debug/recording.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the messages sent to the client, each after a `|`
static char s_sent[1u << 14u];

static int message_send_given(const DapMessageCfg *args)
{
    VerbaLinea line = {s_sent, EMBED_SIZEOF(s_sent), CLI_UNITY_LENGTH(s_sent)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put_n(&line, args->message, args->size);
    (void)mmgr_line_finish(&line);
    return 1;
}

static const DapMessageNs s_test_message = {.send = message_send_given};

// the source compiled here, with the case's client
#define dap_message s_test_message
#include "ui/cli/src/debug/recording_replay.c"
#include "ui/cli/src/debug/recording_replay_read.c"
#undef dap_message

// ---- the fixture ----

void setUp(void)
{
    cli_unity_begun();
    s_sent[0] = '\0';
    TEST_ASSERT_TRUE(cli_replay_lock());
}

void tearDown(void)
{
}

// the request `text` served: whether the replay goes on
static int served(const char *text)
{
    return cli_recording_serve(
        &(DapServeCfg){.context = EMBED_NULL, .dap = EMBED_NULL, .request = text, .size = CLI_UNITY_LENGTH(text)});
}

// a request `{"seq":1,"type":"request","command":<command>,"arguments":<arguments>}` into `out`
static const char *request_of(char *out, unsigned long long capacity, const char *command, const char *arguments)
{
    VerbaLinea line = {out, capacity, 0ULL};
    mmgr_line_put(&line, "{\"seq\":1,\"type\":\"request\",\"command\":\"");
    mmgr_line_put(&line, command);
    mmgr_line_put(&line, "\",\"arguments\":");
    mmgr_line_put(&line, arguments);
    mmgr_line_ch(&line, '}');
    (void)mmgr_line_finish(&line);
    return out;
}

// a text of `size` bytes of `byte` into `out`
static const char *long_of(char *out, unsigned int size, char byte)
{
    memor.set(&(MemoriaCfg){.dst = out, .val = byte, .bytes = size});
    out[size] = '\0';
    return out;
}

// ---- the cases ----

void test_a_command_past_its_room_gets_an_answer_that_fails_and_says_why(void)
{
    static char s_command[CLI_RECORDING_COMMAND + 1u];
    static char s_request[CLI_RECORDING_COMMAND * 2u];
    TEST_ASSERT_TRUE(
        served(request_of(s_request, EMBED_SIZEOF(s_request), long_of(s_command, CLI_RECORDING_COMMAND, 'c'), "{}")));
    CLI_TEST_ASSERT_CONTAINS("\"success\":false,\"message\":\"the request names a command longer than any the replay "
                             "answers\"",
                             s_sent);
    // a command one byte shorter fits, and the replay answers it as one that it does not know
    s_sent[0] = '\0';
    TEST_ASSERT_TRUE(served(
        request_of(s_request, EMBED_SIZEOF(s_request), long_of(s_command, CLI_RECORDING_COMMAND - 1u, 'c'), "{}")));
    TEST_ASSERT_FALSE(CLI_UNITY_LENGTH(s_sent) == 0u);
    CLI_TEST_ASSERT_NOT_CONTAINS("longer than any", s_sent);
}

void test_a_launch_keeps_its_program_and_python_and_sends_initialized(void)
{
    TEST_ASSERT_TRUE(served("{\"seq\":2,\"type\":\"request\",\"command\":\"launch\",\"arguments\":{\"program\":"
                            "\"main.py\",\"python\":\"/usr/bin/python3\"}}"));
    TEST_ASSERT_EQUAL_STRING("main.py", s_cli_replay->program);
    TEST_ASSERT_EQUAL_STRING("/usr/bin/python3", s_cli_replay->python);
    CLI_TEST_ASSERT_CONTAINS("\"command\":\"launch\",\"success\":true", s_sent);
    CLI_TEST_ASSERT_CONTAINS("\"event\":\"initialized\"", s_sent);
    // a launch with neither leaves both empty
    s_sent[0] = '\0';
    TEST_ASSERT_TRUE(served("{\"seq\":3,\"type\":\"request\",\"command\":\"launch\",\"arguments\":{}}"));
    TEST_ASSERT_EQUAL_STRING("", s_cli_replay->program);
    TEST_ASSERT_EQUAL_STRING("", s_cli_replay->python);
}

void test_a_launch_whose_program_or_python_passes_a_paths_room_fails_and_keeps_neither(void)
{
    static char s_path[PATH_MAX_LEN + 1u];
    static char s_arguments[PATH_MAX_LEN * 2u];
    static char s_request[PATH_MAX_LEN * 3u];
    (void)long_of(s_path, PATH_MAX_LEN, '/');
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        s_sent[0] = '\0';
        VerbaLinea arguments = {s_arguments, EMBED_SIZEOF(s_arguments), 0ULL};
        mmgr_line_put(&arguments, "{\"program\":\"");
        mmgr_line_put(&arguments, (at == 0u) ? s_path : "main.py");
        mmgr_line_put(&arguments, "\",\"python\":\"");
        mmgr_line_put(&arguments, (at == 1u) ? s_path : "py");
        mmgr_line_put(&arguments, "\"}");
        (void)mmgr_line_finish(&arguments);
        TEST_ASSERT_TRUE(served(request_of(s_request, EMBED_SIZEOF(s_request), "launch", s_arguments)));
        CLI_TEST_ASSERT_CONTAINS("\"command\":\"launch\",\"success\":false", s_sent);
        CLI_TEST_ASSERT_CONTAINS(command_line_message("recording.launch-path-too-long"), s_sent);
        CLI_TEST_ASSERT_NOT_CONTAINS("initialized", s_sent);
        TEST_ASSERT_EQUAL_STRING("", s_cli_replay->program);
        TEST_ASSERT_EQUAL_STRING("", s_cli_replay->python);
    }
}
