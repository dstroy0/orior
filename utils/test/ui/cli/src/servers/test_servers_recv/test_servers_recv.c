// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_recv.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_recv.c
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

static char s_out[1u << 16u];

static char s_events[16][4096];

static unsigned int s_event_count;

static const CliJson *s_json;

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

// `text` read into the shared tree: its root
static unsigned int text_parsed(const char *text)
{
    unsigned int read = CLI_JSON_NONE;
    s_json = cli_unity_parsed(text, CLI_UNITY_LENGTH(text), &read);
    return read;
}

// what a server sends on its own received, its answer in s_out
static const char *server_requested(const char *method, const char *params)
{
    VerbaLinea answer = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_lsp_recv.recv, CliLspRecvCfg, .context = (void *)&s_sink, .method = method, .params = params,
               .size = CLI_UNITY_LENGTH(params), .answer = &answer);
    (void)mmgr_line_finish(&answer);
    return s_out;
}

// the count of the items of the array `member` of what was received at `at`, its event after the first space
static unsigned int event_items(unsigned int at, const char *member)
{
    const char *const json = cellul.chr(&(CatenaFinitaCfg){.src = s_events[at], .cap = CLI_POOL_BYTES, .byte = ' '});
    const unsigned int read = text_parsed((json != NULL) ? json + 1 : "null");
    const unsigned int array = (member != NULL) ? EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                             .json_read = s_json, .object = read, .name = member)
                                                : read;
    return EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = s_json, .node = array,
                      .type = CFG_JSON_ARRAY)
               ? s_json->node[array].count
               : 0u;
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

void test_a_setting_orior_does_not_send_is_left_to_the_servers_default(void)
{
    TEST_ASSERT_EQUAL_STRING("[null,null]", server_requested("workspace/configuration", "{\"items\":[{},{}]}"));
}

void test_the_settings_on_by_default_stay_on(void)
{
    const unsigned int python = text_parsed(server_requested(
        "workspace/configuration", "{\"items\":[{\"section\":\"python\"},{\"section\":\"python.analysis\"}]}"));
    const unsigned int analysis =
        EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                   .object = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                        .json_read = s_json, .array = python, .index = 0u),
                   .name = "analysis");
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = s_json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                      .object = analysis, .name = "useLibraryCodeForTypes"),
                   .type = CFG_JSON_TRUE));
}

void test_pythons_analysis_is_alike_either_way(void)
{
    char first[4096];
    char second[4096];
    const unsigned int python = text_parsed(server_requested(
        "workspace/configuration", "{\"items\":[{\"section\":\"python\"},{\"section\":\"python.analysis\"}]}"));
    const unsigned int analysis =
        EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                   .object = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                        .json_read = s_json, .array = python, .index = 0u),
                   .name = "analysis");
    VerbaLinea one = {first, sizeof(first), 0ULL};
    VerbaLinea two = {second, sizeof(second), 0ULL};
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = s_json, .node = analysis,
               .out = &one, .indent = 0u, .sorted = 1);
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = s_json,
               .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = s_json,
                                  .array = python, .index = 1u),
               .out = &two, .indent = 0u, .sorted = 1);
    TEST_ASSERT_EQUAL_UINT64(one.at, two.at);
    TEST_ASSERT_EQUAL_MEMORY(first, second, one.at);
}

void test_an_edit_the_server_requests_is_applied_and_passed_on(void)
{
    TEST_ASSERT_EQUAL_STRING("{\"applied\":true}", server_requested("workspace/applyEdit",
                                                                    "{\"edit\":{\"changes\":{\"file:///t/a.c\":[]}}}"));
    TEST_ASSERT_EQUAL_UINT(1u, s_event_count);
    TEST_ASSERT_TRUE(
        cellul.starts(&(CatenaFinitaCfg){.src = s_events[0], .other = "lsp-edits ", .cap = CLI_POOL_BYTES}));
    TEST_ASSERT_EQUAL_UINT(1u, event_items(0u, NULL));
}
