// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_running.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_running.c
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
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_events[16][4096];

static unsigned int s_event_count;

static CliServersSink s_sink;

static char s_passed_on[256];

static unsigned long long s_passed_on_at;

static unsigned int s_check_moves;

static unsigned long long s_check_done;

static unsigned long long s_check_total;

// an event received recorded as `event json`
static void event_recorded(const CliEachEventJsonSizeCfg *args)
{
    if (s_event_count < 16u)
    {
        VerbaLinea line = {s_events[s_event_count], sizeof(s_events[0]), 0ULL};
        mmgr_line_put(&line, args->event);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put_n(&line, args->json, args->size);
        (void)mmgr_line_finish(&line);
        s_event_count += 1u;
    }
}

// a file's diagnostics passed on, how many counted after those passed on before, a comma between
static void diagnostics_counted(const CliServerDiagnosticsCfg *args)
{
    VerbaLinea line = {s_passed_on, sizeof(s_passed_on), s_passed_on_at};
    mmgr_line_put(&line, (line.at > 0ULL) ? "," : "");
    mmgr_line_decimal(&line, args->count, 1u);
    s_passed_on_at = line.at;
    (void)mmgr_line_finish(&line);
}

// the progress of the tree's check, at its last move
static void check_counted(const CliServerCheckCfg *args)
{
    s_check_moves += 1u;
    s_check_done = args->done;
    s_check_total = args->total;
}

void setUp(void)
{
    cli_unity_begun();
    s_sink = (CliServersSink){.emit = event_recorded, .diagnostics = diagnostics_counted, .check_moved = check_counted};
    s_event_count = 0u;
    s_check_moves = 0u;
}

void tearDown(void)
{
}

void test_with_no_server_and_no_panel_nothing_checks_nothing_is_due_and_the_tools_for_a_language_are_counted(void)
{
    static char s_tools[4][CLI_NAME_MAX_LEN];
    const char *const languages[1] = {"c"};
    TEST_ASSERT_FALSE(cli_servers_checking());
    TEST_ASSERT_FALSE(cli_servers_problems_checking());
    cli_servers_panels_hide();
    TEST_ASSERT_EQUAL_UINT64(0ULL, cli_servers_panels_due_ms());
    TEST_ASSERT_FALSE(cli_servers_panels_step());
    const unsigned int count = EMBED_CALL(cli_servers_capacity.tools_for, CliServersCapacityCfg, .languages = languages,
                                          .count = 1u, .tools = s_tools, .capacity = 4u);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(1u, count);
    TEST_ASSERT_NOT_EQUAL(0, s_tools[0][0]);
    cli_servers_forget_tokens();
    cli_servers_stop_all();
    TEST_ASSERT_FALSE(cli_servers_checking());
}
