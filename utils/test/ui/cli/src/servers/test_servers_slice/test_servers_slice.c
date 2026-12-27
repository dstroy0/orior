// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_slice.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_slice.c
//
// Its cases come from the first suite test_servers.
//
// test_servers.c: the projects a server is sent are found to six folders down, in order; a check stopped releases its
// files waiting and reports it is done; clangd serves C and names CUDA files as CUDA; the box of rust's server reads
// cargo's folder, runs rustup's and names the setting of its builds' folder; rust-analyzer and pyright find a type
// error in their boxes, which needs the folders of their toolchains; a hover reads as Markdown in each
// shape; a workspace edit reads in either shape; edits are written by UTF-16 columns and preserve line ends; a
// signature names each parameter by its span; a server requesting settings is sent its defaults; a file the check
// releases stores its diagnostics and wakes its checker; a file names another in its includes and imports only; a
// report of an attribute names it and its class; a completion is named by what it inserts; and the check slices a file
// a view's height at a time
#include "embed_atomic.h"
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/servers/servers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_events[16][4096];

static unsigned int s_event_count;

static ServersSink s_sink;

static char s_passed_on[256];

static unsigned long long s_passed_on_at;

static unsigned int s_check_moves;

static unsigned long long s_check_done;

static unsigned long long s_check_total;

// an event received recorded as `event json`
static void event_recorded(const EachEventJsonSizeCfg *args)
{
    if (s_event_count < 16u)
    {
        VerbaLinea line = {s_events[s_event_count], EMBED_SIZEOF(s_events[0]), 0ULL};
        mmgr_line_put(&line, args->event);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put_n(&line, args->json, args->size);
        (void)mmgr_line_finish(&line);
        s_event_count += 1u;
    }
}

// a file's diagnostics passed on, how many counted after those passed on before, a comma between
static void diagnostics_counted(const ServerDiagnosticsCfg *args)
{
    VerbaLinea line = {s_passed_on, EMBED_SIZEOF(s_passed_on), s_passed_on_at};
    mmgr_line_put(&line, (line.at > 0ULL) ? "," : "");
    mmgr_line_decimal(&line, args->count, 1u);
    s_passed_on_at = line.at;
    (void)mmgr_line_finish(&line);
}

// the progress of the tree's check, at its last move
static void check_counted(const ServerCheckCfg *args)
{
    s_check_moves += 1u;
    s_check_done = args->done;
    s_check_total = args->total;
}

void setUp(void)
{
    cli_unity_begun();
    s_sink = (ServersSink){.emit = event_recorded, .diagnostics = diagnostics_counted, .check_moved = check_counted};
    s_event_count = 0u;
    s_check_moves = 0u;
}

void tearDown(void)
{
}

// the windows the check's slicing cut a file into, each its first and last line
#define SLICE_WINDOWS_MAX 8u

static unsigned int s_windows;

static unsigned int s_window_first[SLICE_WINDOWS_MAX];

static unsigned int s_window_last[SLICE_WINDOWS_MAX];

static int window_recorded(const ServersWindowCfg *args)
{
    if (s_windows < SLICE_WINDOWS_MAX)
    {
        s_window_first[s_windows] = args->first;
        s_window_last[s_windows] = args->last;
    }
    s_windows += 1u;
    return 1;
}

void test_the_check_slices_a_file_a_viewports_height_at_a_time(void)
{
    // a C file of 150 lines: a function whose body runs past two windows
    static char text[8192];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "int body(int n)\n{\n");
    for (unsigned int at = 0u; at < 147u; at += 1u)
    {
        mmgr_line_put(&line, "    n += 1;\n");
    }
    mmgr_line_put(&line, "}\n");
    const unsigned long long size = mmgr_line_finish(&line);
    char tree[PATH_MAX_LEN];
    cli_unity_folder("servers_slices", tree);
    cli_unity_file(tree, "long.c", text);
    s_windows = 0u;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int cut = EMBED_CALL(servers_path_size_root_err_msg_internal.slices_cut, ServersPathSizeRootErrMsgCtx,
                               .path = "long.c", .size = size, .root = tree, .err_msg = &err_msg, .text = text,
                               .window = window_recorded, .context = EMBED_NULL);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(cut, why);
    // a window is a view's height, 64 lines, the last one whole past the file's end
    TEST_ASSERT_EQUAL_UINT(3u, s_windows);
    TEST_ASSERT_EQUAL_UINT(0u, s_window_first[0]);
    TEST_ASSERT_EQUAL_UINT(63u, s_window_last[0]);
    TEST_ASSERT_EQUAL_UINT(64u, s_window_first[1]);
    TEST_ASSERT_EQUAL_UINT(127u, s_window_last[1]);
    TEST_ASSERT_EQUAL_UINT(128u, s_window_first[2]);
    TEST_ASSERT_EQUAL_UINT(191u, s_window_last[2]);
}
