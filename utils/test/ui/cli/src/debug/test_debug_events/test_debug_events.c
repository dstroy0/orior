// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_events.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_session.c
//
// A session of the case gets each event. The sessions' jobs run at once on the case's thread. The native session of a
// step across, lldb's answer, the let-go of a session and the thread of a clear are stand-ins. So are the pool's pass
// and its temporary cells, which refuse the one that a case names. The sink of the session records each event passed
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/debug/debug_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// each call that the parts took, after a `|`
static char s_said[8192];

static void said(const char *word, const char *text, unsigned long long size)
{
    VerbaLinea line = {s_said, EMBED_SIZEOF(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, word);
    mmgr_line_put_n(&line, text, size);
    (void)mmgr_line_finish(&line);
}

// the native session of a step across, none where `s_native_there` is 0
static CliDebugSession s_native;
static int s_native_there;

// These stand-ins run inside a pass of the pool, which a failed assert would leave entered and the run's close would
// wait on. Thus they record what they get, and the cases assert on it
static CliDebugSession *take_given(const CliDebugErrMsgIdCtx *args)
{
    char id[24];
    VerbaLinea line = {id, EMBED_SIZEOF(id), 0ULL};
    mmgr_line_decimal(&line, args->id, 1u);
    said("take:", id, line.at);
    return s_native_there ? &s_native : EMBED_NULL;
}

static int request_given(const CliDebugSessionCommandCtx *args)
{
    said((args->session == &s_native) ? "request:" : "request of another:", args->command,
         CLI_UNITY_LENGTH(args->command));
    said("", args->answer->args.line.out, args->answer->args.line.at);
    return 1;
}

static void let_go_given(const CliDebugSessionErrMsgCtx *args)
{
    said((args->session == &s_native) ? "let-go" : "let-go of another", "", 0ULL);
}

static void lists_released_given(const CliDebugSessionErrMsgCtx *args)
{
    (void)args;
    said("released", "", 0ULL);
}

// whether a thread starts; a thread that starts is kept, and the case runs it
static int s_thread_starts;

static int thread_start_given(const ThreadCtx *args)
{
    (void)args;
    said("thread", "", 0ULL);
    return s_thread_starts;
}

// whether the pool refuses a pass, and the temporary cell at count `s_refused`, none where it is 0
static int s_pass_refused;
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static int pass_entered_given(PlatformPoolPass *pass)
{
    return s_pass_refused ? 0 : platform_pool_pass_entered(pass);
}

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const ThreadNs s_test_thread = {.thread_start = thread_start_given};

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
static CliDebugSession *(cli_debug_alloc)(const CliDebugErrMsgIdCtx *args);
static int(cli_debug_request)(const CliDebugSessionCommandCtx *args);
static void(cli_debug_let_go)(const CliDebugSessionErrMsgCtx *args);
static void(cli_debug_lists_released)(const CliDebugSessionErrMsgCtx *args);

#define thread_internal s_test_thread
#define platform_pool_pass_entered pass_entered_given
#define g_platform_guard s_test_guard
#define cli_debug_alloc(args_) cli_debug_alloc_source(args_)
#define cli_debug_request(args_) cli_debug_request_source(args_)
#define cli_debug_let_go(args_) cli_debug_let_go_source(args_)
#define cli_debug_lists_released(args_) cli_debug_lists_released_source(args_)
#include "ui/cli/src/debug/debug_session.c"
#include "ui/cli/src/debug/debug_session_launch.c"
#include "ui/cli/src/debug/debug_session_processes.c"
#include "ui/cli/src/debug/debug_session_requests.c"
#undef cli_debug_alloc
#undef cli_debug_request
#undef cli_debug_let_go
#undef cli_debug_lists_released
#undef thread_internal
#undef platform_pool_pass_entered
#undef g_platform_guard

static CliDebugSession *cli_debug_alloc(const CliDebugErrMsgIdCtx *args)
{
    return take_given(args);
}

static int cli_debug_request(const CliDebugSessionCommandCtx *args)
{
    return request_given(args);
}

static void cli_debug_let_go(const CliDebugSessionErrMsgCtx *args)
{
    let_go_given(args);
}

static void cli_debug_lists_released(const CliDebugSessionErrMsgCtx *args)
{
    lists_released_given(args);
}

// ---- the fixture ----

static CliDebugSession s_session;
static char s_emitted[8192];
static const CarcerMovableEntry *s_positioned;

// an event the session passed on, after a `|`: its session's number, its name and its body
static void emitted(const DebugEventCfg *args)
{
    TEST_ASSERT_NULL(args->context);
    VerbaLinea line = {s_emitted, EMBED_SIZEOF(s_emitted), CLI_UNITY_LENGTH(s_emitted)};
    mmgr_line_ch(&line, '|');
    mmgr_line_decimal(&line, args->session, 1u);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, args->event);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put_n(&line, args->body, args->size);
    (void)mmgr_line_finish(&line);
}

// the event `event` with the body `body` received
static void received(const char *event, const char *body)
{
    cli_debug_event(&s_session, event, body, CLI_UNITY_LENGTH(body));
}

// the breakpoints that the reader placed, by their numbers
static void placed(const long long *numbers, unsigned int count)
{
    s_positioned = g_platform_guard->movable_buf_alloc(8u * 4u, g_debug_owner);
    TEST_ASSERT_NOT_NULL(s_positioned);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_positioned, .offset = at * 8u, .src = &numbers[at], .bytes = 8u});
    }
    s_session.positioned_cell = s_positioned;
    s_session.positioned_count = count;
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_session, .val = 0, .bytes = EMBED_SIZEOF(s_session)});
    s_session.info.id = 4u;
    s_session.sink = (DebugSink){emitted, EMBED_NULL};
    s_session.reserved = 1;
    s_said[0] = '\0';
    s_emitted[0] = '\0';
    s_native_there = 1;
    s_thread_starts = 0;
    s_pass_refused = 0;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    s_positioned = EMBED_NULL;
}

void tearDown(void)
{
    if (s_positioned != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_positioned, g_debug_owner);
    }
}

// ---- cli_debug_event ----

void test_an_initialized_adapter_marks_the_session_and_passes_the_event_on(void)
{
    received("initialized", "{}");
    TEST_ASSERT_EQUAL_UINT32(1u, EMBED_ATOMIC_LOAD(&s_session.initialized));
    TEST_ASSERT_EQUAL_STRING("|4 initialized {}", s_emitted);
}

void test_a_process_event_records_the_process_that_the_adapter_debugs(void)
{
    received("process", "{\"name\":\"a\",\"systemProcessId\":4242}");
    TEST_ASSERT_EQUAL_UINT64(4242ULL, EMBED_ATOMIC_LOAD(&s_session.pid));
    received("process", "{\"name\":\"a\"}");
    TEST_ASSERT_EQUAL_UINT64(4242ULL, EMBED_ATOMIC_LOAD(&s_session.pid));
}

// ---- step_across_clear, across_clearing_job and across_cleared_job ----

void test_a_stop_ends_a_step_across_and_takes_its_breakpoints_away(void)
{
    s_session.has_across = 1;
    s_session.across = 9ULL;
    received("stopped", "{\"reason\":\"step\"}");
    TEST_ASSERT_EQUAL_STRING(
        "|thread|take:9|request:evaluate|{\"expression\":\"`breakpoint delete --force orior_across\","
        "\"context\":\"repl\"}|let-go",
        s_said);
    TEST_ASSERT_FALSE(s_session.has_across);
    TEST_ASSERT_FALSE(s_session.clearing);
    TEST_ASSERT_EQUAL_UINT(0u, s_session.users);
    TEST_ASSERT_EQUAL_STRING("|4 stopped {\"reason\":\"step\"}", s_emitted);
}

void test_a_clear_on_its_own_thread_runs_as_the_thread_starts(void)
{
    s_session.has_across = 1;
    s_session.across = 9ULL;
    s_thread_starts = 1;
    received("stopped", "{}");
    TEST_ASSERT_EQUAL_STRING("|thread", s_said);
    TEST_ASSERT_TRUE(s_session.clearing);
    TEST_ASSERT_EQUAL_UINT(1u, s_session.users);
    s_session.clearer.run(s_session.clearer.context);
    TEST_ASSERT_FALSE(s_session.clearing);
    TEST_ASSERT_EQUAL_UINT(0u, s_session.users);
}

void test_a_stop_with_no_step_across_or_one_already_clearing_clears_nothing(void)
{
    received("stopped", "{}");
    s_session.has_across = 1;
    s_session.clearing = 1;
    received("stopped", "{}");
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

void test_a_clear_with_no_native_session_or_no_pass_of_the_pool_sends_nothing(void)
{
    s_session.has_across = 1;
    s_session.across = 9ULL;
    s_native_there = 0;
    received("stopped", "{}");
    TEST_ASSERT_EQUAL_STRING("|thread|take:9", s_said);
    TEST_ASSERT_EQUAL_UINT(0u, s_session.users);
    // a pool that closed lets the clear go, and the session stays in use
    s_session.has_across = 1;
    s_pass_refused = 1;
    received("stopped", "{}");
    TEST_ASSERT_EQUAL_UINT(1u, s_session.users);
    TEST_ASSERT_TRUE(s_session.clearing);
}

void test_the_last_clear_of_a_session_whose_adapter_ended_frees_its_place(void)
{
    s_session.has_across = 1;
    s_session.adapter_ended = 1;
    received("stopped", "{}");
    CLI_TEST_ASSERT_CONTAINS("|let-go|released", s_said);
    TEST_ASSERT_FALSE(s_session.reserved);
    // a session still listed, or still used, keeps its place
    s_said[0] = '\0';
    s_session.reserved = 1;
    s_session.has_across = 1;
    s_session.list_entries = 1;
    received("stopped", "{}");
    CLI_TEST_ASSERT_NOT_CONTAINS("released", s_said);
    s_session.list_entries = 0;
    s_session.has_across = 1;
    s_session.users = 1u;
    received("stopped", "{}");
    CLI_TEST_ASSERT_NOT_CONTAINS("released", s_said);
    TEST_ASSERT_TRUE(s_session.reserved);
}

// ---- adapter_ended_job ----

void test_an_adapter_that_stops_frees_the_session_s_place_once_nothing_uses_it(void)
{
    received("adapterStopped", "{}");
    TEST_ASSERT_TRUE(s_session.adapter_ended);
    TEST_ASSERT_EQUAL_STRING("|released", s_said);
    TEST_ASSERT_FALSE(s_session.reserved);
    s_said[0] = '\0';
    s_session.reserved = 1;
    s_session.users = 1u;
    received("adapterStopped", "{}");
    s_session.users = 0u;
    s_session.list_entries = 1;
    received("adapterStopped", "{}");
    TEST_ASSERT_EQUAL_STRING("", s_said);
    TEST_ASSERT_TRUE(s_session.reserved);
}

// ---- data_stop_rewritten and stop_rewritten_run ----

void test_a_stop_at_a_breakpoint_the_reader_did_not_place_is_a_data_breakpoint_s_stop(void)
{
    static const long long s_numbers[2] = {1LL, 2LL};
    placed(s_numbers, 2u);
    EMBED_ATOMIC_STORE(&s_session.watching, 1u);
    received("stopped", "{\"reason\":\"breakpoint\",\"threadId\":1,\"hitBreakpointIds\":[\"x\",3]}");
    CLI_TEST_ASSERT_CONTAINS("\"reason\":\"data breakpoint\"", s_emitted);
    CLI_TEST_ASSERT_CONTAINS(command_line_message("debug-events.data-changed"), s_emitted);
    CLI_TEST_ASSERT_CONTAINS("\"threadId\":1", s_emitted);
}

void test_a_stop_at_a_breakpoint_the_reader_placed_or_with_none_stays_as_it_came(void)
{
    static const long long s_numbers[2] = {1LL, 3LL};
    placed(s_numbers, 2u);
    EMBED_ATOMIC_STORE(&s_session.watching, 1u);
    static const char s_hit[] = "{\"reason\":\"breakpoint\",\"hitBreakpointIds\":[3]}";
    received("stopped", s_hit);
    static const char s_none[] = "{\"reason\":\"breakpoint\",\"hitBreakpointIds\":[\"x\"]}";
    received("stopped", s_none);
    received("stopped", "{\"reason\":\"breakpoint\"}");
    TEST_ASSERT_EQUAL_STRING("|4 stopped {\"reason\":\"breakpoint\",\"hitBreakpointIds\":[3]}|4 stopped "
                             "{\"reason\":\"breakpoint\",\"hitBreakpointIds\":[\"x\"]}|4 stopped "
                             "{\"reason\":\"breakpoint\"}",
                             s_emitted);
}

void test_a_stop_of_another_reason_or_unwatched_or_not_json_stays_as_it_came(void)
{
    EMBED_ATOMIC_STORE(&s_session.watching, 1u);
    received("stopped", "{\"reason\":\"step\",\"hitBreakpointIds\":[7]}");
    received("stopped", "{\"hitBreakpointIds\":[7]}");
    received("stopped", "not json");
    EMBED_ATOMIC_STORE(&s_session.watching, 0u);
    received("stopped", "{\"reason\":\"breakpoint\",\"hitBreakpointIds\":[7]}");
    TEST_ASSERT_EQUAL_STRING("|4 stopped {\"reason\":\"step\",\"hitBreakpointIds\":[7]}|4 stopped "
                             "{\"hitBreakpointIds\":[7]}|4 stopped not json|4 stopped "
                             "{\"reason\":\"breakpoint\",\"hitBreakpointIds\":[7]}",
                             s_emitted);
}

void test_a_stop_whose_rewrite_cell_the_pool_refuses_stays_as_it_came(void)
{
    EMBED_ATOMIC_STORE(&s_session.watching, 1u);
    s_refused = 1u;
    received("stopped", "{\"reason\":\"breakpoint\",\"hitBreakpointIds\":[7]}");
    TEST_ASSERT_EQUAL_STRING("|4 stopped {\"reason\":\"breakpoint\",\"hitBreakpointIds\":[7]}", s_emitted);
}
