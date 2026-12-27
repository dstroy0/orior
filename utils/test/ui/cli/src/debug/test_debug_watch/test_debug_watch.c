// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_watch.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_session.c
//
// The session and its adapter are the case's. The adapter answers what data a name watches with the case's JSON, and
// the session holds no room for a data breakpoint
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "includes/develop/debug/debug.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/debug/debug_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the session that each call takes
static CliDebugSession s_session;

static CliDebugSession *take_given(const CliDebugErrMsgIdCtx *args)
{
    (void)args;
    return &s_session;
}

// the adapter's answer to dataBreakpointInfo, as JSON
static char s_info[NAME_MAX_LEN * 3u];

static int request_given(const CliDebugSessionCommandCtx *args)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    args->answer->root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                    .json = &args->answer->json, .text = s_info, .size = CLI_UNITY_LENGTH(s_info),
                                    .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_debug_owner);
    return args->answer->root != JSON_NONE;
}

static void let_go_given(const CliDebugSessionErrMsgCtx *args)
{
    (void)args;
}

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
static CliDebugSession *(cli_debug_alloc)(const CliDebugErrMsgIdCtx *args);
static int(cli_debug_request)(const CliDebugSessionCommandCtx *args);
static void(cli_debug_let_go)(const CliDebugSessionErrMsgCtx *args);

// the source compiled here, with the case's session and adapter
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

// ---- the fixture ----

static char s_out[256];
static VerbaLinea s_out_line;
static char s_error[512];
static VerbaLinea s_err_msg;

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_session, .val = 0, .bytes = EMBED_SIZEOF(s_session)});
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_session.program, .src = "debugpy", .cap = EMBED_SIZEOF(s_session.program)});
    s_out_line = (VerbaLinea){s_out, EMBED_SIZEOF(s_out), 0ULL};
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    s_error[0] = '\0';
}

void tearDown(void)
{
}

// a watch of `name`: what it returns, why into s_error
static int watched(const char *name)
{
    const int done = debug_watch_data(
        &(DebugOutCfg){.out = &s_out_line, .err_msg = &s_err_msg, .id = 1ULL, .reference = 0LL, .name = name});
    (void)mmgr_line_finish(&s_err_msg);
    return done;
}

// the adapter's answer, a dataId of `size` bytes of 'd'
static void answers_id_of(unsigned int size)
{
    VerbaLinea line = {s_info, EMBED_SIZEOF(s_info), 0ULL};
    mmgr_line_put(&line, "{\"dataId\":\"");
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        mmgr_line_ch(&line, 'd');
    }
    mmgr_line_put(&line, "\",\"description\":\"x\"}");
    (void)mmgr_line_finish(&line);
}

// ---- the cases ----

void test_a_data_id_past_its_room_watches_nothing_and_says_why(void)
{
    answers_id_of(NAME_MAX_LEN);
    TEST_ASSERT_FALSE(watched("x"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug-watch.data-id-too-long"), s_error);
}

void test_a_data_id_that_fits_goes_on_to_the_breakpoints_set(void)
{
    // the session holds no room for a data breakpoint, and so the watch stops there
    answers_id_of(NAME_MAX_LEN - 1u);
    TEST_ASSERT_FALSE(watched("x"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug-watch.session-already-watches-maximum"), s_error);
}

void test_an_answer_with_no_data_id_gives_the_adapters_reason(void)
{
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_info, .src = "{\"description\":\"no watch here\"}", .cap = EMBED_SIZEOF(s_info)});
    TEST_ASSERT_FALSE(watched("x"));
    TEST_ASSERT_EQUAL_STRING("no watch here", s_error);
}
