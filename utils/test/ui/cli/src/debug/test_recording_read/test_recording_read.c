// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_recording_read.c: the cases of one source, named below.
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

void test_each_line_is_recorded_with_its_frames_depth(void)
{
    static const unsigned int s_depths[8] = {1u, 1u, 2u, 2u, 1u, 2u, 2u, 1u};
    const CliRecording *const found = &s_cli_replay->recording;
    TEST_ASSERT_EQUAL_UINT(8u, found->step_count);
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(s_depths[at], cli_recording_step(&(CliRecordingIndexCtx){.index = at}).depth);
    }
}

void test_a_raise_is_recorded_at_its_step(void)
{
    TEST_ASSERT_EQUAL_UINT(1u, s_cli_replay->recording.raised_count);
    TEST_ASSERT_EQUAL_UINT(6u, cli_recording_raise(&(CliRecordingIndexCtx){.index = 0u}).step);
}
