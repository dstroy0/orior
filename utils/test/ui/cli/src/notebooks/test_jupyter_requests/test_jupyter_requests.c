// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_jupyter_requests.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/notebooks/jupyter_requests.c
//
// The calls to the system are stand-ins, each of which records what it gets after a `|`. They end the kernel's process
// and its children, and wait on it and poll it. They remove its connection file and close its event. The send of a
// message's frames and the wake that a reply rings are stand-ins too. So are the text of the kernel's spec, its signal,
// and the wait on its end.
//
// The send can answer its request at once, and the wake can answer it as the call waits. Thus the suite starts no
// kernel
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/command_line/cli_internal_calls.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/notebooks/jupyter.h"
#include "ui/cli/src/notebooks/jupyter_internal.h"
#include "ui/query/src/query_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_said[4096];

static void said(const char *word, const char *text)
{
    VerbaLinea line = {s_said, sizeof(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, word);
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

static CliKernel s_kernel;

// whether a send goes, whether it answers its request at once, and whether the wake answers it
static int s_send_ok;
static int s_send_answers;
static int s_wake_answers;
// what the poll and the wait on the end give, and what the kernel's spec names its interrupt and the signal gives
static int s_polled;
static int s_ended_within;
static const char *s_interrupt_mode;
static int s_signal_ok;

// the request that waits answered, its reply written
static void answered(void)
{
    for (unsigned int at = 0u; at < CLI_KERNEL_WAITERS; at += 1u)
    {
        CliKernelWaiter *const waiter = &s_kernel.waiters[at];
        if (waiter->waiting)
        {
            mmgr_line_put(waiter->reply, "{\"status\":\"ok\"}");
            EMBED_ATOMIC_STORE(&waiter->answered, 1u);
        }
    }
}

static int frames_send_given(const CliJupyterKernelCtx *args)
{
    said((args->socket == &s_kernel.control) ? "control:" : "shell:", args->msg_type);
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(args->content), args->length);
    said("", args->content);
    if (s_send_ok && s_send_answers)
    {
        answered();
    }
    return s_send_ok;
}

static unsigned int wake_read_given(const CliWakeCtx *args)
{
    (void)args;
    return 0u;
}

static int wake_wait_given(const CliWakeCtx *args)
{
    (void)args;
    if (s_wake_answers)
    {
        said("woken", "");
        answered();
    }
    return 1;
}

static void children_end_given(const CliJupyterSystemCtx *args)
{
    (void)args;
    said("children", "");
}

static int signal_given(const CliJupyterSystemCtx *args)
{
    (void)args;
    said("signal", "");
    if (!s_signal_ok)
    {
        mmgr_line_put(args->err_msg, "no signal");
    }
    return s_signal_ok;
}

static void kill_given(const CliColsCtx *args)
{
    (void)args;
    said("kill", "");
}

static long long wait_given(const CliSpawnedCtx *args)
{
    (void)args;
    said("wait", "");
    return 3LL;
}

static int poll_given(const CliSpawnedCtx *args)
{
    said("poll", "");
    *args->code = 9LL;
    return s_polled;
}

static int remove_given(const QueryPathSecondsCtx *args)
{
    said("remove:", args->path);
    return 1;
}

static void event_close_given(const CliEventCtx *args)
{
    char number[24];
    VerbaLinea line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal(&line, args->event, 1u);
    (void)mmgr_line_finish(&line);
    said("close:", number);
}

static const char *kernel_text_given(const CliJupyterSpecCtx *args)
{
    (void)args;
    return s_interrupt_mode;
}

static int ended_within_given(const PlatformProgram *program, unsigned long long microseconds)
{
    (void)program;
    char number[24];
    VerbaLinea line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal(&line, microseconds, 1u);
    (void)mmgr_line_finish(&line);
    said("ended within:", number);
    return s_ended_within;
}

static const CliJupyterKernelNs s_test_kernel = {.kernel_frames_send = frames_send_given};
static const CliWakeNs s_test_wake = {.wake_read = wake_read_given, .wake_wait_seen_for = wake_wait_given};
static const CliJupyterSystemNs s_test_system = {.children_end = children_end_given, .interrupt = signal_given};
static const CliColsNs s_test_cols = {.spawn_kill = kill_given};
static const CliSpawnedNs s_test_spawned = {.spawn_wait = wait_given, .spawn_poll = poll_given};
static const QueryPathSecondsNs s_test_paths = {.remove = remove_given};
static const CliEventNs s_test_event = {.event_close = event_close_given};
static const CliJupyterSpecNs s_test_spec = {.kernel_text = kernel_text_given};

#define cli_jupyter_kernel_internal s_test_kernel
#define cli_wake_internal s_test_wake
#define cli_jupyter_system s_test_system
#define cli_cols_internal s_test_cols
#define cli_spawned_internal s_test_spawned
#define query_path_seconds_internal s_test_paths
#define cli_event_internal s_test_event
#define cli_jupyter_spec_internal s_test_spec
#define platform_program_ended_within ended_within_given
#include "ui/cli/src/notebooks/jupyter_requests.c"
#undef cli_jupyter_kernel_internal
#undef cli_wake_internal
#undef cli_jupyter_system
#undef cli_cols_internal
#undef cli_spawned_internal
#undef query_path_seconds_internal
#undef cli_event_internal
#undef cli_jupyter_spec_internal
#undef platform_program_ended_within

// ---- the kernel ----

static char s_content[CLI_KERNEL_CONTENT];
static char s_why[256];
static VerbaLinea s_err_msg;
static char s_reply_text[256];
static VerbaLinea s_reply;

static const char *why(void)
{
    (void)mmgr_line_finish(&s_err_msg);
    return s_why;
}

static int requested(const char *channel, unsigned long long wait)
{
    return EMBED_CALL(cli_jupyter_request, CliJupyterErrMsgCfg, .kernel = &s_kernel, .channel = channel,
                      .msg_type = "kernel_info_request", .content = "{}", .length = 2ULL, .wait = wait,
                      .reply = &s_reply, .err_msg = &s_err_msg);
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = s_kernel.waiters, .val = 0, .bytes = sizeof(s_kernel.waiters)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_kernel.session, .src = "s1", .cap = sizeof(s_kernel.session)});
    s_kernel.content = s_content;
    s_kernel.ended = 0;
    s_kernel.code = 0LL;
    s_kernel.spawned.process = 7ULL;
    s_kernel.connection[0] = '\0';
    s_kernel.interrupt_event = 0ULL;
    s_said[0] = '\0';
    s_send_ok = 1;
    s_send_answers = 1;
    s_wake_answers = 0;
    s_polled = 0;
    s_ended_within = 0;
    s_interrupt_mode = "signal";
    s_signal_ok = 1;
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    s_why[0] = '\0';
    s_reply = (VerbaLinea){s_reply_text, sizeof(s_reply_text), 0ULL};
    s_reply_text[0] = '\0';
}

void tearDown(void)
{
}

// ---- cli_kernel_end ----

void test_a_kernel_that_runs_is_ended_with_its_children(void)
{
    EMBED_CALL(cli_kernel_end, CliJupyterAtCtx, .kernel = &s_kernel);
    TEST_ASSERT_EQUAL_STRING("|children|kill|wait", s_said);
    TEST_ASSERT_TRUE(s_kernel.ended);
    TEST_ASSERT_EQUAL_INT64(3LL, s_kernel.code);
}

void test_a_kernel_ended_or_never_started_is_left(void)
{
    s_kernel.ended = 1;
    EMBED_CALL(cli_kernel_end, CliJupyterAtCtx, .kernel = &s_kernel);
    s_kernel.ended = 0;
    s_kernel.spawned.process = 0ULL;
    EMBED_CALL(cli_kernel_end, CliJupyterAtCtx, .kernel = &s_kernel);
    TEST_ASSERT_EQUAL_STRING("", s_said);
    TEST_ASSERT_FALSE(s_kernel.ended);
}

// ---- cli_kernel_forgotten ----

void test_a_kernel_forgotten_loses_its_connection_file_and_its_event(void)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_kernel.connection, .src = "/run/k.json", .cap = CLI_PATH_MAX_LEN});
    s_kernel.interrupt_event = 42ULL;
    EMBED_CALL(cli_kernel_forgotten, CliJupyterAtCtx, .kernel = &s_kernel);
    TEST_ASSERT_EQUAL_STRING("|remove:/run/k.json|close:42", s_said);
    TEST_ASSERT_EQUAL_STRING("", s_kernel.connection);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_kernel.interrupt_event);
    s_said[0] = '\0';
    EMBED_CALL(cli_kernel_forgotten, CliJupyterAtCtx, .kernel = &s_kernel);
    TEST_ASSERT_EQUAL_STRING("|close:0", s_said);
}

// ---- cli_jupyter_send ----

void test_a_message_goes_on_the_channel_named(void)
{
    char id[CLI_KERNEL_ID];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_jupyter_send, CliJupyterErrMsgKernelCfg, .kernel = &s_kernel, .channel = "control",
                                .msg_type = "a", .content = "{}", .length = 2ULL, .id = id, .err_msg = &s_err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_jupyter_send, CliJupyterErrMsgKernelCfg, .kernel = &s_kernel, .channel = "shell",
                                .msg_type = "b", .content = "{}", .length = 2ULL, .id = id, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_STRING("|control:a|{}|shell:b|{}", s_said);
    CLI_TEST_ASSERT_CONTAINS("s1_", id);
}

void test_a_message_that_does_not_go_says_so(void)
{
    char id[CLI_KERNEL_ID];
    s_send_ok = 0;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_jupyter_send, CliJupyterErrMsgKernelCfg, .kernel = &s_kernel, .channel = "shell",
                                 .msg_type = "b", .content = "{}", .length = 2ULL, .id = id, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_STRING("cannot write to the socket of the kernel", why());
}

// ---- cli_jupyter_request ----

void test_a_request_answered_gives_its_reply(void)
{
    TEST_ASSERT_TRUE(requested("shell", 5000ULL));
    TEST_ASSERT_EQUAL_STRING("{\"status\":\"ok\"}", s_reply_text);
    TEST_ASSERT_FALSE(s_kernel.waiters[0].waiting);
}

void test_a_request_answered_as_it_waits_gives_its_reply(void)
{
    s_send_answers = 0;
    s_wake_answers = 1;
    TEST_ASSERT_TRUE(requested("control", 60000ULL));
    TEST_ASSERT_EQUAL_STRING("|control:kernel_info_request|{}|woken", s_said);
}

void test_a_request_not_answered_in_its_wait_says_so(void)
{
    s_send_answers = 0;
    TEST_ASSERT_FALSE(requested("shell", 20ULL));
    TEST_ASSERT_EQUAL_STRING("the kernel did not answer kernel_info_request", why());
    TEST_ASSERT_FALSE(s_kernel.waiters[0].waiting);
}

void test_a_request_that_does_not_go_says_so(void)
{
    s_send_ok = 0;
    TEST_ASSERT_FALSE(requested("shell", 5000ULL));
    TEST_ASSERT_EQUAL_STRING("cannot write to the socket of the kernel", why());
}

void test_a_request_with_every_waiter_taken_says_so(void)
{
    for (unsigned int at = 0u; at < CLI_KERNEL_WAITERS; at += 1u)
    {
        s_kernel.waiters[at].waiting = 1;
    }
    TEST_ASSERT_FALSE(requested("shell", 5000ULL));
    TEST_ASSERT_EQUAL_STRING("no more requests wait on the kernel at once", why());
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

// ---- cli_jupyter_execute ----

void test_code_runs_as_an_execute_request(void)
{
    char id[CLI_KERNEL_ID];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_jupyter_execute, CliJupyterErrMsgKernelLengthCfg, .kernel = &s_kernel,
                                .code = "print(\"hi\")", .length = 11ULL, .id = id, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_STRING(
        "|shell:execute_request|{\"code\":\"print(\\\"hi\\\")\",\"silent\":false,\"store_history\":"
        "true,\"user_expressions\":{},\"allow_stdin\":false,\"stop_on_error\":true}",
        s_said);
}

void test_code_larger_than_the_content_is_refused(void)
{
    static char s_code[CLI_KERNEL_CONTENT];
    memor.set(&(MemoriaCfg){.dst = s_code, .val = 'x', .bytes = sizeof(s_code)});
    char id[CLI_KERNEL_ID];
    TEST_ASSERT_FALSE(EMBED_CALL(cli_jupyter_execute, CliJupyterErrMsgKernelLengthCfg, .kernel = &s_kernel,
                                 .code = s_code, .length = sizeof(s_code), .id = id, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_STRING("the code is larger than impero supports", why());
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

// ---- cli_jupyter_interrupt ----

void test_a_kernel_interrupted_by_message_gets_a_request_on_control(void)
{
    s_interrupt_mode = "message";
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_jupyter_interrupt, CliJupyterErrMsgKernelFileCfg, .kernel = &s_kernel, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_STRING("|control:interrupt_request|{}", s_said);
}

void test_a_kernel_interrupted_by_signal_gets_the_systems(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_jupyter_interrupt, CliJupyterErrMsgKernelFileCfg, .kernel = &s_kernel, .err_msg = &s_err_msg));
    s_signal_ok = 0;
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_jupyter_interrupt, CliJupyterErrMsgKernelFileCfg, .kernel = &s_kernel, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_STRING("|signal|signal", s_said);
    TEST_ASSERT_EQUAL_STRING("no signal", why());
}

// ---- cli_jupyter_alive ----

void test_a_kernel_lives_until_its_poll_finds_it_ended(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_jupyter_alive, CliJupyterErrMsgCfg, .kernel = &s_kernel));
    s_polled = 1;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_jupyter_alive, CliJupyterErrMsgCfg, .kernel = &s_kernel));
    TEST_ASSERT_TRUE(s_kernel.ended);
    TEST_ASSERT_EQUAL_INT64(9LL, s_kernel.code);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_jupyter_alive, CliJupyterErrMsgCfg, .kernel = &s_kernel));
    TEST_ASSERT_EQUAL_STRING("|poll|poll", s_said);
}

// ---- cli_jupyter_stop ----

void test_a_kernel_that_stops_in_its_wait_is_forgotten(void)
{
    s_ended_within = 1;
    s_polled = 1;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_jupyter_stop, CliJupyterErrMsgCfg, .kernel = &s_kernel, .wait = 3ULL));
    TEST_ASSERT_EQUAL_STRING("|control:shutdown_request|{\"restart\":false}|ended within:3000|poll|close:0", s_said);
}

void test_a_kernel_that_ended_before_is_forgotten(void)
{
    s_kernel.ended = 1;
    s_send_ok = 0;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_jupyter_stop, CliJupyterErrMsgCfg, .kernel = &s_kernel, .wait = 3ULL));
    TEST_ASSERT_EQUAL_STRING("|control:shutdown_request|{\"restart\":false}|close:0", s_said);
}

void test_a_kernel_that_does_not_stop_is_ended(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_jupyter_stop, CliJupyterErrMsgCfg, .kernel = &s_kernel, .wait = 1ULL));
    TEST_ASSERT_EQUAL_STRING(
        "|control:shutdown_request|{\"restart\":false}|ended within:1000|children|kill|wait|close:0", s_said);
}

void test_a_kernel_whose_end_its_poll_does_not_see_is_ended(void)
{
    s_ended_within = 1;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_jupyter_stop, CliJupyterErrMsgCfg, .kernel = &s_kernel, .wait = 1ULL));
    TEST_ASSERT_EQUAL_STRING(
        "|control:shutdown_request|{\"restart\":false}|ended within:1000|poll|children|kill|wait|close:0", s_said);
}
