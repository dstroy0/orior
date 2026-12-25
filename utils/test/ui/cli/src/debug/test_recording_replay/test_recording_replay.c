// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_recording_replay.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/recording_replay.c
//
// Its cases come from the first suite test_recording.
//
// test_recording.c: a recorded run stores each line with its frame's depth and values. A stack places each caller at
// its line. A name's history lists each line that changed it. Steps go over, into, out and back. Continue and reverse
// continue stop at breakpoints and raises.
#include "includes/base/callback_cfg/callback_cfg.h"
#include "ui/cli/src/debug/recording_replay.c"
#include "ui/cli/src/debug/recording_replay_read.c"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// `how` from step `at` goes to `step` for the reason `reason`
static void assert_goes(unsigned int step, const char *reason, unsigned int at, const char *how)
{
    s_cli_replay->at = at;
    unsigned int went = 0u;
    const char *const why =
        EMBED_CALL(cli_recording_how_internal.replay_go, CliRecordingHowCtx, .how = how, .step_pointer = &went);
    TEST_ASSERT_EQUAL_UINT(step, went);
    TEST_ASSERT_EQUAL_STRING(reason, why);
}

// a breakpoint set on line 2 of the recorded file
static void breakpoint_set(void)
{
    char key[PATH_MAX_LEN];
    EMBED_CALL(cli_recording_path_internal.replay_key, CliRecordingPathCtx, .path = "/tree/a.py", .key = key);
    memor.cpy(&(MemoriaCfg){.dst = s_cli_replay->break_files[0], .src = key, .bytes = CLI_UNITY_LENGTH(key) + 1ULL});
    s_cli_replay->break_lines[0][0] = 2u;
    s_cli_replay->break_count[0] = 1u;
    s_cli_replay->break_file_count = 1u;
}

void setUp(void)
{
    // the recorder's lines for a function `grow` called twice from the module
    static const char s_lines[] =
        "[\"thread\",1,\"MainThread\"]\n[\"file\",0,\"a.py\"]\n[\"call\",1,0,0,\"<module>\",1]\n"
        "[\"line\",1,1,{},[]]\n[\"line\",1,5,{},[]]\n[\"call\",2,1,0,\"grow\",1]\n[\"line\",2,2,{\"n\":\"1\"},[]]\n"
        "[\"line\",2,3,{\"n\":\"2\"},[]]\n[\"return\",2,\"2\"]\n[\"line\",1,6,{\"a\":\"2\"},[]]\n"
        "[\"call\",3,1,0,\"grow\",1]\n[\"line\",3,2,{\"n\":\"2\"},[]]\n[\"line\",3,3,{\"n\":\"3\"},[]]\n"
        "[\"raise\",3,3,\"ValueError\",\"too big\"]\n[\"return\",3,\"None\"]\n[\"line\",1,7,{\"b\":\"3\"},[]]\n"
        "[\"end\",0]\n";
    char dir[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    cli_unity_begun();
    cli_unity_folder("recording", dir);
    cli_unity_file(dir, "r.jsonl", s_lines);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "r.jsonl", .joined = path);
    EMBED_CALL(cli_recording_path_internal.read, CliRecordingPathCtx, .path = path);
    memor.cpy(&(MemoriaCfg){.dst = s_cli_replay->root, .src = "/tree", .bytes = 6u});
    s_cli_replay->break_file_count = 0u;
    s_cli_replay->on_raised = 0;
}

void tearDown(void)
{
    cli_recording_let_go();
}

void test_the_runs_exit_code_is_recorded(void)
{
    TEST_ASSERT_TRUE(s_cli_replay->recording.has_code);
    TEST_ASSERT_EQUAL_INT64(0LL, s_cli_replay->recording.code);
}

void test_next_steps_over_a_call(void)
{
    assert_goes(4u, "step", 1u, "next");
}

void test_step_in_enters_a_call(void)
{
    assert_goes(2u, "step", 1u, "stepIn");
}

void test_step_out_leaves_a_call(void)
{
    assert_goes(4u, "step", 3u, "stepOut");
}

void test_step_back_goes_over_a_call_backward(void)
{
    assert_goes(1u, "step", 4u, "stepBack");
}

void test_next_at_the_last_step_ends(void)
{
    assert_goes(7u, "end", 7u, "next");
}

void test_continue_stops_at_a_breakpoint(void)
{
    breakpoint_set();
    assert_goes(2u, "breakpoint", 0u, "continue");
}

void test_continue_stops_at_the_next_breakpoint(void)
{
    breakpoint_set();
    assert_goes(5u, "breakpoint", 2u, "continue");
}

void test_reverse_continue_stops_at_a_breakpoint(void)
{
    breakpoint_set();
    assert_goes(5u, "breakpoint", 7u, "reverseContinue");
}

void test_continue_stops_at_a_raise_where_requested(void)
{
    breakpoint_set();
    s_cli_replay->on_raised = 1;
    assert_goes(6u, "exception", 5u, "continue");
}
