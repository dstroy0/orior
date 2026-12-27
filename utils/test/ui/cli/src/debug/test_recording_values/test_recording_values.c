// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_recording_values.c: the cases of one source, named below.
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

static char s_seen[512];

static VerbaLinea s_seen_line = {s_seen, EMBED_SIZEOF(s_seen), 0ULL};

// the values of frame `serial` as step `at` was about to run, `name=value` joined by `|`, are `required`
static void assert_values(const char *required, unsigned int serial, unsigned int at)
{
    CliRecordedValue *values = EMBED_NULL;
    const unsigned int count = EMBED_CALL(cli_recording_at_internal.values, CliRecordingAtCtx, .serial = serial,
                                          .at = at, .reserved = &values, .max = 8u, .owner = g_checks_owner);
    char text[256];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        mmgr_line_put(&line, (each > 0u) ? "|" : "");
        mmgr_line_put(&line, values[each].name);
        mmgr_line_ch(&line, '=');
        mmgr_line_put(&line, values[each].value);
    }
    g_platform_guard->buf_release(values, g_checks_owner);
    CLI_TEST_ASSERT_TEXT(required, text, line.at);
}

// the stack at `at`, `frame:step` joined by `|`, is `required`
static void assert_stack(const char *required, unsigned int at)
{
    unsigned int frames[8][2];
    const unsigned int count = EMBED_CALL(cli_recording_at_frames_internal.stack, CliRecordingAtFramesCtx, .at = at,
                                          .frames = frames, .capacity = 8u);
    char text[128];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        mmgr_line_put(&line, (each > 0u) ? "|" : "");
        mmgr_line_decimal(&line, frames[each][0], 1u);
        mmgr_line_ch(&line, ':');
        mmgr_line_decimal(&line, frames[each][1], 1u);
    }
    CLI_TEST_ASSERT_TEXT(required, text, line.at);
}

// a change of a name recorded, `step:line:value` after the others
static void name_changed(const EachStepLineValueCfg *args)
{
    mmgr_line_put(&s_seen_line, (s_seen_line.at > 0ULL) ? "|" : "");
    mmgr_line_decimal(&s_seen_line, args->step, 1u);
    mmgr_line_ch(&s_seen_line, ':');
    mmgr_line_decimal(&s_seen_line, args->line, 1u);
    mmgr_line_ch(&s_seen_line, ':');
    mmgr_line_put(&s_seen_line, (args->value != EMBED_NULL) ? args->value : "");
}

// the history of `name` in frame `serial` is `required`
static void assert_history(const char *required, unsigned int serial, const char *name)
{
    s_seen_line.at = 0ULL;
    EMBED_CALL(cli_recording_serial_internal.history, CliRecordingSerialCtx, .serial = serial, .name = name,
               .each = name_changed, .context = EMBED_NULL);
    CLI_TEST_ASSERT_TEXT(required, s_seen, s_seen_line.at);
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

void test_a_frames_names_are_recorded_with_their_values(void)
{
    assert_values("a=2|b=3", 1u, 7u);
}

void test_each_frame_has_its_own_values(void)
{
    assert_values("n=2", 2u, 3u);
}

void test_a_stack_positions_each_caller_at_its_line(void)
{
    assert_stack("2:3|1:1", 3u);
}

void test_a_stack_has_only_its_own_frame_once_the_call_returned(void)
{
    assert_stack("1:4", 4u);
}

void test_a_names_history_lists_each_line_that_changed_it(void)
{
    // the call sets n at the first line, then line 2 sets its second value
    assert_history("2:2:1|2:2:2", 2u, "n");
}

void test_a_names_history_is_of_its_own_frame(void)
{
    assert_history("1:5:2", 1u, "a");
}

void test_a_value_past_its_room_shows_cut_and_a_name_past_its_room_keeps_no_value(void)
{
    // a step that changes a name past its room, and the name v to a value past its room
    static char s_lines[PATH_MAX_LEN * 4u];
    VerbaLinea line = {s_lines, EMBED_SIZEOF(s_lines), 0ULL};
    mmgr_line_put(
        &line,
        "[\"thread\",1,\"MainThread\"]\n[\"file\",0,\"a.py\"]\n[\"call\",1,0,0,\"<module>\",1]\n[\"line\",1,1,{\"");
    for (unsigned int at = 0u; at < 256u; at += 1u)
    {
        mmgr_line_ch(&line, 'n');
    }
    mmgr_line_put(&line, "\":\"1\",\"v\":\"");
    for (unsigned int at = 0u; at < 2100u; at += 1u)
    {
        mmgr_line_ch(&line, 'w');
    }
    mmgr_line_put(&line, "\"},[]]\n[\"line\",1,2,{},[]]\n[\"end\",0]\n");
    (void)mmgr_line_finish(&line);
    char dir[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    cli_recording_let_go();
    cli_unity_folder("recording_long", dir);
    cli_unity_file(dir, "r.jsonl", s_lines);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "r.jsonl", .joined = path);
    EMBED_CALL(cli_recording_path_internal.read, CliRecordingPathCtx, .path = path);
    CliRecordedValue *values = EMBED_NULL;
    const unsigned int count = EMBED_CALL(cli_recording_at_internal.values, CliRecordingAtCtx, .serial = 1u, .at = 0u,
                                          .reserved = &values, .max = 8u, .owner = g_checks_owner);
    TEST_ASSERT_EQUAL_UINT(1u, count);
    TEST_ASSERT_EQUAL_STRING("v", values[0].name);
    TEST_ASSERT_EQUAL_UINT64(
        EMBED_SIZEOF(values[0].value) - 1u,
        cellul.len(&(CatenaFinitaCfg){.src = values[0].value, .cap = EMBED_SIZEOF(values[0].value)}));
    g_platform_guard->buf_release(values, g_checks_owner);
}
