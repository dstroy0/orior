// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_changed.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_changed.c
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

// how far the tree's check has gone, as it last moved
static void check_counted(const CliServerCheckCfg *args)
{
    s_check_moves += 1u;
    s_check_done = args->done;
    s_check_total = args->total;
}

// whether a line of `text` names the stem `stem`
static int text_names(const char *text, const char *stem)
{
    const char *line = text;
    while (line[0] != '\0')
    {
        const char *const newline = cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = CLI_POOL_BYTES, .byte = '\n'});
        const char *const end = (newline != NULL) ? newline : (line + CLI_UNITY_LENGTH(line));
        // a line's end is at or past its start
        if (EMBED_CALL(cli_servers_size_length_internal.line_names, CliServersSizeLengthCtx, .line_text = line,
                       .length = (unsigned long long)(end - line), .stem = stem, .size = CLI_UNITY_LENGTH(stem)))
        {
            return 1;
        }
        line = (end[0] != '\0') ? (end + 1) : end;
    }
    return 0;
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

void test_an_include_names_a_file(void)
{
    TEST_ASSERT_TRUE(text_names("#include \"shape.h\"\nint x;\n", "shape"));
}

void test_a_longer_name_and_a_comment_do_not_name_a_file(void)
{
    TEST_ASSERT_FALSE(text_names("#include \"shapes.h\"\n/* shape */\n", "shape"));
}

void test_an_import_names_a_module(void)
{
    TEST_ASSERT_TRUE(text_names("import os\nfrom geometry.shape import area\n", "shape"));
}

void test_a_name_set_does_not_name_a_module(void)
{
    TEST_ASSERT_FALSE(text_names("shape = 1\n", "shape"));
}
