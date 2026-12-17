// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_hints.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_hints.c
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Stand-ins take a server's capabilities, the document's text and the file's, and the tree's spans. They also take the
// server that owns a file, its references, its requests and their answer, and the pool's next temporary cell

// the server's capabilities, the document's text, NULL for none, and the file's text, NULL for none
static const char *s_capabilities;
static const char *s_document;
static const char *s_file;
// whether the spans' read fails, whether the file goes as slices, the server that owns it, NULL for none
static int s_spans_failed;
static int s_sliced;
static CliLsp *s_owner;
// whether the request fails, the answer's text, the references given back, and whether the pool refuses its next
// temporary cell
static int s_request_failed;
static const char *s_answer;
static unsigned int s_unrefs;
static int s_temporary_refused;

static const char *capabilities_given(const CliLspSizeTypeCfg *args)
{
    const unsigned long long size = (s_capabilities != NULL) ? CLI_UNITY_LENGTH(s_capabilities) : 0ULL;
    *args->size = size;
    if ((args->out != NULL) && (args->capacity > size))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->out, .src = s_capabilities, .bytes = size});
        args->out[size] = '\0';
    }
    return "";
}

static const CliLspSizeTypeNs s_test_size_type = {.capabilities = capabilities_given, .pid = cli_lsp_pid};

static int text_each_given(const CliDocumentKeyCfg *args)
{
    if (s_document == NULL)
    {
        return 0;
    }
    args->each(
        &(CliEachTextLengthCfg){.context = args->context, .text = s_document, .length = CLI_UNITY_LENGTH(s_document)});
    return 1;
}

static const CliDocumentKeyNs s_test_key = {
    .lines_read = cli_document_lines_read, .lines_each = cli_document_lines_each, .text_each = text_each_given};

// the tree's spans of a selection: two, from the ask's place outward
static int spans_given(const CliSymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg *args)
{
    if (s_spans_failed)
    {
        return 0;
    }
    args->each_spanned(&(CliSpannedCfg){.context = args->context, .from = {1u, 2u}, .to = {1u, 5u}});
    args->each_spanned(&(CliSpannedCfg){.context = args->context, .from = {0u, 0u}, .to = {3u, 0u}});
    return 1;
}

static const CliSymbolsPathTextSizeContextErrMsgFromSymbolPositionNs s_test_spans = {.spans = spans_given};

static char *text_alloc_given(const CliServersPathSizeTypeCtx *args)
{
    if (s_file == NULL)
    {
        return NULL;
    }
    const unsigned long long size = CLI_UNITY_LENGTH(s_file);
    char *const text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_servers_owner);
    memor.cpy(&(MemoriaCfg){.dst = text, .src = s_file, .bytes = size + 1ULL});
    *args->size_pointer = size;
    return text;
}

static const CliServersPathSizeTypeInternalNs s_test_text = {.text_alloc = text_alloc_given};

static int slice_given(const CliServersPathLspCtx *args)
{
    (void)args;
    return s_sliced;
}

static CliLsp *owner_given(const CliServersPathLspCtx *args)
{
    (void)args;
    return s_owner;
}

static const CliServersPathLspNs s_test_path_lsp = {.owner_get = cli_servers_owner_get,
                                                    .owner_start = cli_servers_owner_start,
                                                    .owner_answering = owner_given,
                                                    .language_forgotten = cli_servers_language_forgotten,
                                                    .stop_later = cli_servers_stop_later,
                                                    .slice = slice_given,
                                                    .slice_close = cli_servers_slice_close,
                                                    .plugins_close = cli_servers_plugins_close,
                                                    .check_allocs = cli_servers_check_allocs};

static void request_edge_given(const CliServersCtx *args)
{
    (void)args;
}

static const CliServersNsTable s_test_servers = {.slicing = cli_servers_slicing,
                                                 .request_begin = request_edge_given,
                                                 .request_end = request_edge_given,
                                                 .request_note = request_edge_given};

static int request_given(const CliServersErrMsgCtx *args)
{
    if (s_request_failed)
    {
        return 0;
    }
    *args->answer = (CliLspAnswer){NULL, s_answer, CLI_UNITY_LENGTH(s_answer), 0};
    return 1;
}

static const CliServersErrMsgNsTable s_test_request = {.request = request_given};

static void unref_given(const CliLspContextCfg *args)
{
    (void)args;
    s_unrefs += 1u;
}

static const CliLspContextNs s_test_lsp = {.ref = cli_lsp_ref,
                                           .unref = unref_given,
                                           .alive = cli_lsp_alive,
                                           .stop = cli_lsp_stop,
                                           .kill = cli_lsp_kill,
                                           .open_each = cli_lsp_open_each};

// whether the text of a request's params has room for a byte only, as a pool that gives no first cell leaves it
static int s_params_cramped;

static void text_begun_given(PlatformText *text, unsigned long long max, unsigned int place, int tier)
{
    platform_text_begun(text, s_params_cramped ? 1ULL : max, place, tier);
}

// The test's guard: the pool's, which refuses its next temporary cell where the case asks
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    if (s_temporary_refused)
    {
        s_temporary_refused = 0;
        return NULL;
    }
    return g_platform_guard->temporary_buf_alloc(size, owner);
}

// the source compiled here, with the test's server, texts, spans, requests and guard
#define cli_lsp_size_type s_test_size_type
#define cli_document_key s_test_key
#define cli_symbols_path_text_size_context_err_msg_from_symbol_position s_test_spans
#define cli_servers_path_size_type_internal s_test_text
#define cli_servers_path_lsp_internal s_test_path_lsp
#define cli_servers_internal s_test_servers
#define cli_servers_err_msg_internal s_test_request
#define cli_lsp_context s_test_lsp
#define g_platform_guard s_test_guard
#define platform_text_begun text_begun_given
#include "ui/cli/src/servers/servers_hints.c"
#undef cli_lsp_size_type
#undef cli_document_key
#undef cli_symbols_path_text_size_context_err_msg_from_symbol_position
#undef cli_servers_path_size_type_internal
#undef cli_servers_path_lsp_internal
#undef cli_servers_internal
#undef cli_servers_err_msg_internal
#undef cli_lsp_context
#undef g_platform_guard
#undef platform_text_begun

// a server's place, which the stand-ins read nothing from
static char s_server_place;
static CliLsp *const s_server = (CliLsp *)(void *)&s_server_place;

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_capabilities = NULL;
    s_document = NULL;
    s_file = NULL;
    s_spans_failed = 0;
    s_sliced = 0;
    s_owner = s_server;
    s_request_failed = 0;
    s_answer = "null";
    s_unrefs = 0u;
    s_temporary_refused = 0;
    s_params_cramped = 0;
}

void tearDown(void)
{
}

// ---- what a server can do, the spans of a selection, and the hints ----

static const char s_capable[] =
    "{\"inlayHintProvider\":true,\"nothing\":null,\"off\":false,\"executeCommandProvider\":{\"commands\":[\"a\",5,"
    "\"b\"]},\"renameProvider\":{\"prepareProvider\":true},\"listless\":{\"commands\":{}}}";

// whether the server can `name`, `inner` within it where given
static int capable(const char *name, const char *inner)
{
    return (inner == NULL)
               ? cli_servers_capable(&(CliServersServerCtx){.server = s_server, .name = name})
               : cli_servers_capable_true(&(CliServersServerCtx){.server = s_server, .name = name, .inner = inner});
}

void test_a_server_can_what_its_capabilities_name_and_not_what_they_set_null_or_false(void)
{
    s_capabilities = s_capable;
    TEST_ASSERT_TRUE(capable("inlayHintProvider", NULL));
    TEST_ASSERT_FALSE(capable("nothing", NULL));
    TEST_ASSERT_FALSE(capable("off", NULL));
    TEST_ASSERT_FALSE(capable("missing", NULL));
    TEST_ASSERT_TRUE(capable("renameProvider", "prepareProvider"));
    TEST_ASSERT_FALSE(capable("renameProvider", "other"));
    // the commands it runs, which a list of no names does not hold
    TEST_ASSERT_TRUE(cli_servers_capable_command(&(CliServersServerCommandCtx){.server = s_server, .command = "b"}));
    TEST_ASSERT_FALSE(cli_servers_capable_command(&(CliServersServerCommandCtx){.server = s_server, .command = "c"}));
    s_capabilities = "{\"executeCommandProvider\":{\"commands\":{}}}";
    TEST_ASSERT_FALSE(cli_servers_capable_command(&(CliServersServerCommandCtx){.server = s_server, .command = "a"}));
    // a cell the pool refuses can nothing
    s_capabilities = s_capable;
    s_temporary_refused = 1;
    TEST_ASSERT_FALSE(capable("inlayHintProvider", NULL));
}

static char s_spans[256];

// the spans of the selection from 1:2 to 1:5 of the view under `key`, written into s_spans: whether the read worked
static int selected(const char *key)
{
    VerbaLinea out = {s_spans, sizeof(s_spans), 0ULL};
    char why[128];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int done = cli_servers_selection(&(CliServersPathErrMsgOutCtx){
        .path = "a.c", .key = key, .from = {1u, 2u}, .to = {1u, 5u}, .out = &out, .err_msg = &err_msg});
    (void)mmgr_line_finish(&out);
    return done;
}

void test_the_spans_of_a_selection_come_from_the_view_or_else_the_file(void)
{
    // the view's text, then the file's where the view has none or no key names it
    s_document = "int a;\n";
    TEST_ASSERT_TRUE(selected("view"));
    TEST_ASSERT_EQUAL_STRING("[[{\"line\":1,\"col\":2},{\"line\":1,\"col\":5}],[{\"line\":0,\"col\":0},"
                             "{\"line\":3,\"col\":0}]]",
                             s_spans);
    s_document = NULL;
    s_file = "int a;\n";
    TEST_ASSERT_TRUE(selected("view"));
    TEST_ASSERT_TRUE(selected(NULL));
    // no text gives no span, and a read of the spans that fails says so
    s_file = NULL;
    TEST_ASSERT_TRUE(selected(NULL));
    TEST_ASSERT_EQUAL_STRING("[]", s_spans);
    s_file = "int a;\n";
    s_spans_failed = 1;
    TEST_ASSERT_FALSE(selected(NULL));
}

// The hints that the server gives, each its line, column, text, type and spaces, one after another
static char s_hinted[1024];
static unsigned int s_hints;

static void hinted(const CliHintedCfg *args)
{
    VerbaLinea line = {s_hinted, sizeof(s_hinted), CLI_UNITY_LENGTH(s_hinted)};
    mmgr_line_decimal(&line, args->line, 1u);
    mmgr_line_ch(&line, ':');
    mmgr_line_decimal(&line, args->col, 1u);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put_n(&line, args->name, args->length);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, args->type, 1u);
    mmgr_line_put(&line, args->before ? "<" : "");
    mmgr_line_put(&line, args->after ? ">" : "");
    mmgr_line_ch(&line, ';');
    (void)mmgr_line_finish(&line);
    s_hints += 1u;
}

// the hints of the lines 0 to 9 of a.c: whether the server answered
static int hints(void)
{
    s_hinted[0] = '\0';
    s_hints = 0u;
    return cli_servers_hints(&(CliServersHintsCfg){.path = "a.c", .from = 0u, .to = 9u, .each_hinted = hinted});
}

void test_the_hints_a_server_gives_are_its_labels_at_their_places_with_their_types(void)
{
    // a file of slices, a file of no server, and a server that gives no hints ask nothing
    s_sliced = 1;
    TEST_ASSERT_FALSE(hints());
    s_sliced = 0;
    s_owner = NULL;
    TEST_ASSERT_FALSE(hints());
    s_owner = s_server;
    s_capabilities = "{}";
    TEST_ASSERT_FALSE(hints());
    TEST_ASSERT_EQUAL_UINT(1u, s_unrefs);
    // a request that fails
    s_capabilities = s_capable;
    s_request_failed = 1;
    TEST_ASSERT_FALSE(hints());
    s_request_failed = 0;
    // an answer that is no list gives none
    TEST_ASSERT_TRUE(hints());
    TEST_ASSERT_EQUAL_UINT(0u, s_hints);
    // a label of text, one of parts with their values, one of no text, and a kind past the protocol's
    s_answer = "[{\"position\":{\"line\":2,\"character\":4},\"label\":\"int\",\"kind\":1,\"paddingLeft\":true},"
               "{\"position\":{\"line\":3,\"character\":1},\"label\":[{\"value\":\"a\"},{\"tooltip\":\"t\"},{\"value\":"
               "\"b\"}],\"kind\":2,\"paddingRight\":true},"
               "{\"position\":{\"line\":4,\"character\":0},\"label\":5},"
               "{\"position\":{\"line\":5,\"character\":0},\"label\":\"x\",\"kind\":9}]";
    TEST_ASSERT_TRUE(hints());
    TEST_ASSERT_EQUAL_UINT(3u, s_hints);
    TEST_ASSERT_EQUAL_STRING("2:4 int 1<;3:1 ab 2>;5:0 x 0;", s_hinted);
    // a label past a hint's room, and an answer that is no JSON, give none
    s_answer = "[{\"position\":{\"line\":2,\"character\":4},\"label\":\"a label of more bytes than the room of a hint, "
               "which is sixty-four\"}]";
    TEST_ASSERT_TRUE(hints());
    TEST_ASSERT_EQUAL_UINT(0u, s_hints);
    s_answer = "not json";
    TEST_ASSERT_TRUE(hints());
    TEST_ASSERT_EQUAL_UINT(0u, s_hints);
    // params that do not fit their text ask nothing
    s_params_cramped = 1;
    TEST_ASSERT_FALSE(hints());
}
