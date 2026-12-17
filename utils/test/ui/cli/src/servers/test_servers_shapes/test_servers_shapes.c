// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_shapes.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_shapes.c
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

static CliCompletions s_items;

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

void test_params_that_did_not_fit_their_line_are_refused_with_no_server_reached(void)
{
    char params_text[4];
    char why[128];
    VerbaLinea params = {params_text, sizeof(params_text), 0ULL};
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliLspAnswer answer;
    mmgr_line_put(&params, "{\"longer\":1}");
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_err_msg_internal.request, CliServersErrMsgCtx, .server = NULL,
                                 .method = "textDocument/hover", .params = &params, .wait = 0ULL, .answer = &answer,
                                 .err_msg = &err_msg));
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, err_msg.at);
    TEST_ASSERT_NULL(answer.message);
}

void test_a_hover_of_markdown_reads_as_markdown(void)
{
    const unsigned int read = text_parsed("{\"type\":\"markdown\",\"value\":\"**x**\"}");
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_servers_json_out_internal.markdown_get, CliServersJsonOutCtx, .json = s_json, .contents = read,
               .out = &out);
    CLI_TEST_ASSERT_TEXT("**x**", s_out, out.at);
}

void test_a_hover_of_code_and_words_reads_as_markdown(void)
{
    const unsigned int read = text_parsed("[{\"language\":\"cpp\",\"value\":\"int x\"},\"a note\"]");
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_servers_json_out_internal.markdown_get, CliServersJsonOutCtx, .json = s_json, .contents = read,
               .out = &out);
    CLI_TEST_ASSERT_TEXT("```cpp\nint x\n```\n\na note", s_out, out.at);
}

void test_a_completion_is_named_by_what_it_inserts(void)
{
    const unsigned int read =
        text_parsed("{\"label\":\" printf(const char *, ...)\",\"type\":3,\"detail\":\"int\",\"filterText\":"
                    "\"printf\",\"insertText\":\"printf\"}");
    EMBED_CALL(cli_edits_items.completions_begin, CliEditsItemsCfg, .items = &s_items);
    EMBED_CALL(cli_servers_json_one_internal.item_get, CliServersJsonOneCtx, .json = s_json, .one = read,
               .items = &s_items);
    const CliCompletion *const item = &s_items.item[0];
    TEST_ASSERT_EQUAL_UINT(1u, s_items.count);
    TEST_ASSERT_TRUE(cli_unity_completes(&s_items, "printf"));
    TEST_ASSERT_EQUAL_STRING("function", item->type);
    CLI_TEST_ASSERT_TEXT("int printf(const char *, ...)", s_items.text + item->detail_at, item->detail_size);
}
