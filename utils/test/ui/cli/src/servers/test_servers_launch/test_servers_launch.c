// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_launch.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_launch.c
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

void test_the_projects_a_server_is_sent_are_found_to_six_folders_down_in_order(void)
{
    static const char *const s_created[6] = {"b/Cargo.toml",       "a/x/Cargo.toml",
                                             "target/Cargo.toml",  "c/d/e/f/g/h/i/Cargo.toml",
                                             ".hidden/Cargo.toml", "Cargo.toml"};
    static const char *const s_found[3] = {"Cargo.toml", "a/x/Cargo.toml", "b/Cargo.toml"};
    char root[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char list_entries[4096];
    char required[4096];
    cli_unity_folder("servers_projects", root);
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = s_created[at], .joined = path);
        for (char *step = path + CLI_UNITY_LENGTH(root) + 1u; step[0] != '\0'; step += 1)
        {
            if (step[0] == '/')
            {
                step[0] = '\0';
                (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
                step[0] = '/';
            }
        }
        TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                            .path = path, .bytes = "", .size = 0ULL),
                                 s_created[at]);
    }
    VerbaLinea out = {list_entries, sizeof(list_entries), 0ULL};
    EMBED_CALL(cli_servers_root_out_internal.projects_in, CliServersRootOutCtx, .root = root, .name = "Cargo.toml",
               .out = &out);
    VerbaLinea want = {required, sizeof(required), 0ULL};
    mmgr_line_ch(&want, '[');
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = s_found[at], .joined = path);
        mmgr_line_put(&want, (at > 0u) ? "," : "");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &want,
                   .text_bytes = (const unsigned char *)path, .length = CLI_UNITY_LENGTH(path));
    }
    mmgr_line_ch(&want, ']');
    (void)mmgr_line_finish(&want);
    CLI_TEST_ASSERT_TEXT(required, list_entries, out.at);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_servers_launch_owner));
}
