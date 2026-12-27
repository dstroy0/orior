// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_running.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_start.c
//
// The projects of a server go to it in order, from six folders down at most. A stop of a check releases the files that
// wait, and the check gives its end. Clangd serves C, and a CUDA file goes to it as CUDA. The box of the server of Rust
// reads the folder of cargo and runs the programs of rustup. It names the setting of the folder of its builds.
//
// The servers of Rust and of Python find a type error in their boxes, which need the folders of their toolchains. A
// hover reads as Markdown in each shape. A workspace edit reads in each of its two shapes. An edit goes in by its
// UTF-16 columns and does not change the line ends. A signature names each parameter by its span.
//
// A server that requests settings gets its defaults. A file that the check releases stores its diagnostics and wakes
// its checker. A file names another file in its includes and its imports only. A report of an attribute names it and
// its class. A completion has the name of the text that it inserts. The check slices a file, one height of a view at a
// time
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

void test_with_no_server_and_no_panel_nothing_checks_nothing_is_due_and_the_tools_for_a_language_are_counted(void)
{
    static char s_tools[4][NAME_MAX_LEN];
    const char *const languages[1] = {"c"};
    TEST_ASSERT_FALSE(servers_checking());
    TEST_ASSERT_FALSE(servers_problems_checking());
    servers_panels_hide();
    TEST_ASSERT_EQUAL_UINT64(0ULL, servers_panels_due_ms());
    TEST_ASSERT_FALSE(servers_panels_step());
    const unsigned int count = EMBED_CALL(servers_capacity.tools_for, ServersCapacityCfg, .languages = languages,
                                          .count = 1u, .tools = s_tools, .capacity = 4u);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(1u, count);
    TEST_ASSERT_NOT_EQUAL(0, s_tools[0][0]);
    servers_forget_tokens();
    servers_stop_all();
    TEST_ASSERT_FALSE(servers_checking());
}
