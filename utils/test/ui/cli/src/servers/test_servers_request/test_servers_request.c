// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_request.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_request.c
//
// The server of the file, its answer, the editor's text and the tree are stand-ins. So are orior's completers of a
// build file and of JSON, and the tree's names. The answers are texts of the case, read as a real request reads them.
// The pool's temporary cells are a stand-in that refuses the one that a case names
#include "ui/cli/src/builds/builds.h"
#include "ui/cli/src/code/schema.h"
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "ui/cli/src/text/edits.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// each call that the parts took, after a `|`
static char s_said[4096];

static void said(const char *text)
{
    VerbaLinea line = {s_said, sizeof(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

// the server of the file, none where `s_served` is 0, and its answer, none where `s_answer` is NULL
static int s_served;
static int s_sliced;
static const char *s_answer;
static CliLsp *const s_server = (CliLsp *)(void *)&s_served;

static CliLsp *owner_answering_given(const CliServersPathLspCtx *args)
{
    (void)args;
    return s_served ? s_server : NULL;
}

static int slice_given(const CliServersPathLspCtx *args)
{
    (void)args;
    return s_sliced;
}

static int request_at_given(const CliServersPathCtx *args)
{
    TEST_ASSERT_EQUAL_PTR(s_server, args->server);
    said(args->method);
    if (args->added != NULL)
    {
        said(args->added);
    }
    args->answer->message = NULL;
    if (s_answer == NULL)
    {
        mmgr_line_put(args->err_msg, "no answer");
        return 0;
    }
    args->answer->text = s_answer;
    args->answer->size = CLI_UNITY_LENGTH(s_answer);
    return 1;
}

static void unref_given(const CliLspContextCfg *args)
{
    TEST_ASSERT_EQUAL_PTR(s_server, args->lsp);
    said("unref");
}

// the tree, its path of the file, and the editor's text of the file, none where it is NULL
static const char *s_tree;
static const char *s_tree_path;
static const char *s_text;

static void tree_read_given(CliServersTree *tree)
{
    memor.set(&(MemoriaCfg){.dst = tree, .val = 0, .bytes = sizeof(*tree)});
    memor.cpy(&(MemoriaCfg){.dst = tree->checked_root, .src = s_tree, .bytes = CLI_UNITY_LENGTH(s_tree) + 1ULL});
}

static void tree_path_given(const CliServersPathErrMsgCtx *args)
{
    mmgr_line_put(args->out, s_tree_path);
}

static char *text_alloc_given(const CliServersPathSizeTypeCtx *args)
{
    (void)args;
    if (s_text == NULL)
    {
        return NULL;
    }
    const unsigned long long size = CLI_UNITY_LENGTH(s_text);
    char *const text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_servers_owner);
    memor.cpy(&(MemoriaCfg){.dst = text, .src = s_text, .bytes = size + 1ULL});
    *args->size_pointer = size;
    return text;
}

// whether orior reads the file itself, and whether it is a build file
static int s_own_reads;
static unsigned int s_build_type;

static int own_reads_given(const CliServersPathSizeRootSinkCtx *args)
{
    (void)args;
    return s_own_reads;
}

static unsigned int build_type_get_given(const CliBuildsPathCfg *args)
{
    (void)args;
    return s_build_type;
}

// an item appended to `items` with `label` and `type`
static void item_appended(CliCompletions *items, const char *label, const char *type)
{
    (void)EMBED_CALL(cli_edits_items.completion_append, CliEditsItemsCfg, .items = items, .label = label,
                     .label_size = CLI_UNITY_LENGTH(label), .type = type, .detail = "d", .detail_size = 1ULL,
                     .insert = label, .insert_size = CLI_UNITY_LENGTH(label), .snippet = 1);
}

static void build_complete_given(const CliBuildsPathCfg *args)
{
    said("build");
    TEST_ASSERT_EQUAL_STRING(s_tree, args->root);
    item_appended(args->items, "target_link_libraries", "function");
}

static void schema_complete_given(const CliSchemaLineCfg *args)
{
    said("schema");
    item_appended(args->items, "\"name\"", "property");
}

// The tree's names at the place: one of a kind that it names, and one of a kind that it does not. The declared names'
// call passes each
static int symbols_complete_given(const CliSymbolsPathTextSizeCfg *args)
{
    said("symbols");
    said(args->path);
    args->each_declared(&(CliDeclaredCfg){.context = args->context, .name = "grow", .length = 4ULL, .type = "function"});
    args->each_declared(&(CliDeclaredCfg){.context = args->context, .name = "x", .length = 1ULL, .type = "label"});
    return 1;
}

// the pool's temporary cells, the one at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CliServersPathLspNs s_test_lsp = {.owner_answering = owner_answering_given, .slice = slice_given};
static const CliServersPathNsTable s_test_request = {.request_at = request_at_given};
static const CliLspContextNs s_test_context = {.unref = unref_given};
static const CliServersPathErrMsgNs s_test_tree_path = {.tree_path = tree_path_given};
static const CliServersPathSizeTypeInternalNs s_test_text = {.text_alloc = text_alloc_given};
static const CliServersPathSizeRootSinkNs s_test_own = {.own_reads = own_reads_given};
static const CliBuildsPathNs s_test_builds = {.build_type_get = build_type_get_given,
                                             .build_complete = build_complete_given};
static const CliSchemaLineNs s_test_schema = {.complete = schema_complete_given};
static const CliSymbolsPathTextSizeNs s_test_symbols = {.complete = symbols_complete_given};

#define cli_servers_path_lsp_internal s_test_lsp
#define cli_servers_path_internal s_test_request
#define cli_lsp_context s_test_context
#define cli_servers_path_err_msg_internal s_test_tree_path
#define cli_servers_path_size_type_internal s_test_text
#define cli_servers_path_size_root_sink_internal s_test_own
#define cli_builds_path s_test_builds
#define cli_schema_line s_test_schema
#define cli_symbols_path_text_size s_test_symbols
#define cli_servers_tree_read tree_read_given
#define g_platform_guard s_test_guard
#include "ui/cli/src/servers/servers_request.c"
#undef cli_servers_path_lsp_internal
#undef cli_servers_path_internal
#undef cli_lsp_context
#undef cli_servers_path_err_msg_internal
#undef cli_servers_path_size_type_internal
#undef cli_servers_path_size_root_sink_internal
#undef cli_builds_path
#undef cli_schema_line
#undef cli_symbols_path_text_size
#undef cli_servers_tree_read
#undef g_platform_guard

// ---- the fixture ----

static char s_out_buf[1024];
static char s_why_buf[1024];
static VerbaLinea s_out;
static VerbaLinea s_why;

// the hover at line 3, col 4 of `/tree/a.py`: what the call answers
static int hovered(void)
{
    const int answered = cli_servers_hover(
        &(CliServersPathOutCfg){.path = "/tree/a.py", .out = &s_out, .err_msg = &s_why, .line = 3u, .col = 4u});
    (void)mmgr_line_finish(&s_out);
    (void)mmgr_line_finish(&s_why);
    return answered;
}

// the completions at line 3, col 4 of `/tree/a.py`, a cell of the servers' owner or NULL
static CliServerItems *completed(void)
{
    CliServerItems *const items = cli_servers_items_alloc(&(CliServersAskCfg){
        .path = "/tree/a.py", .line = 3u, .col = 4u, .owner = g_cli_servers_owner, .err_msg = &s_why});
    (void)mmgr_line_finish(&s_why);
    return items;
}

// whether `items` holds an item `label` of `type`, with the detail and insert that the case's items carry
static int item_held(const CliServerItems *items, const char *label, const char *type)
{
    for (unsigned int at = 0u; at < items->count; at += 1u)
    {
        const CliServerItem *const item = &items->item[at];
        if (cellul.eq(&(CatenaFinitaCfg){.src = item->label, .other = label, .cap = CLI_POOL_BYTES}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = item->type, .other = type, .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    cli_unity_begun();
    s_said[0] = '\0';
    s_served = 1;
    s_sliced = 0;
    s_answer = NULL;
    s_tree = "/tree";
    s_tree_path = "a.py";
    s_text = "import os\n";
    s_own_reads = 0;
    s_build_type = 0u;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    s_out = (VerbaLinea){s_out_buf, sizeof(s_out_buf), 0ULL};
    s_why = (VerbaLinea){s_why_buf, sizeof(s_why_buf), 0ULL};
}

void tearDown(void)
{
}

// ---- cli_servers_hover ----

void test_a_hover_gives_the_markdown_of_the_server(void)
{
    s_answer = "{\"contents\":{\"kind\":\"markdown\",\"value\":\"**int** x\"}}";
    TEST_ASSERT_TRUE(hovered());
    TEST_ASSERT_EQUAL_STRING("**int** x", s_out_buf);
    TEST_ASSERT_EQUAL_STRING("|textDocument/hover|unref", s_said);
}

void test_a_hover_of_blank_or_no_contents_gives_nothing(void)
{
    s_answer = "{\"contents\":\"  \\n \"}";
    TEST_ASSERT_TRUE(hovered());
    TEST_ASSERT_EQUAL_STRING("", s_out_buf);
    s_answer = "null";
    TEST_ASSERT_TRUE(hovered());
    TEST_ASSERT_EQUAL_STRING("", s_out_buf);
}

void test_a_hover_whose_cell_the_pool_refuses_gives_nothing(void)
{
    s_answer = "{\"contents\":\"x\"}";
    s_refused = 1u;
    TEST_ASSERT_TRUE(hovered());
    TEST_ASSERT_EQUAL_STRING("", s_out_buf);
}

void test_a_hover_with_no_server_is_none_and_one_unanswered_says_why(void)
{
    s_served = 0;
    TEST_ASSERT_TRUE(hovered());
    TEST_ASSERT_EQUAL_STRING("", s_said);
    s_served = 1;
    TEST_ASSERT_FALSE(hovered());
    TEST_ASSERT_EQUAL_STRING("no answer", s_why_buf);
    TEST_ASSERT_EQUAL_STRING("|textDocument/hover|unref", s_said);
}

// ---- cli_servers_items_alloc ----

void test_completions_come_from_the_server_as_a_list_or_its_items(void)
{
    s_answer = "[{\"label\":\"alpha\"},{\"label\":\"beta\"}]";
    CliServerItems *items = completed();
    TEST_ASSERT_NOT_NULL(items);
    TEST_ASSERT_EQUAL_UINT(2u, items->count);
    TEST_ASSERT_EQUAL_STRING("alpha", items->item[0].label);
    TEST_ASSERT_EQUAL_STRING("beta", items->item[1].label);
    TEST_ASSERT_EQUAL_STRING("|textDocument/completion|\"context\":{\"triggerKind\":1}|unref", s_said);
    g_platform_guard->buf_release(items, g_cli_servers_owner);
    s_answer = "{\"isIncomplete\":false,\"items\":[{\"label\":\"gamma\"}]}";
    items = completed();
    TEST_ASSERT_EQUAL_UINT(1u, items->count);
    TEST_ASSERT_EQUAL_STRING("gamma", items->item[0].label);
    g_platform_guard->buf_release(items, g_cli_servers_owner);
    s_answer = "{\"items\":null}";
    items = completed();
    TEST_ASSERT_EQUAL_UINT(0u, items->count);
    g_platform_guard->buf_release(items, g_cli_servers_owner);
}

void test_the_tree_completes_a_sliced_file_with_its_names(void)
{
    s_sliced = 1;
    s_served = 0;
    CliServerItems *const items = completed();
    TEST_ASSERT_NOT_NULL(items);
    TEST_ASSERT_EQUAL_UINT(2u, items->count);
    TEST_ASSERT_TRUE(item_held(items, "grow", "function"));
    TEST_ASSERT_TRUE(item_held(items, "x", "word"));
    TEST_ASSERT_EQUAL_STRING("grow", items->item[0].insert);
    TEST_ASSERT_EQUAL_STRING("", items->item[0].detail);
    TEST_ASSERT_FALSE(items->item[0].snippet);
    TEST_ASSERT_EQUAL_STRING("|symbols|a.py", s_said);
    g_platform_guard->buf_release(items, g_cli_servers_owner);
}

void test_a_sliced_file_with_no_tree_path_or_no_text_has_no_names(void)
{
    s_sliced = 1;
    s_served = 0;
    s_text = NULL;
    CliServerItems *items = completed();
    TEST_ASSERT_EQUAL_UINT(0u, items->count);
    g_platform_guard->buf_release(items, g_cli_servers_owner);
    static char s_long[CLI_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'p', .bytes = sizeof(s_long) - 1u});
    s_long[sizeof(s_long) - 1u] = '\0';
    s_tree_path = s_long;
    s_text = "import os\n";
    items = completed();
    TEST_ASSERT_EQUAL_UINT(0u, items->count);
    TEST_ASSERT_EQUAL_STRING("", s_said);
    g_platform_guard->buf_release(items, g_cli_servers_owner);
}

void test_orior_completes_a_build_file_or_json_that_it_reads_itself(void)
{
    s_served = 0;
    s_own_reads = 1;
    s_build_type = 1u;
    CliServerItems *items = completed();
    TEST_ASSERT_EQUAL_UINT(1u, items->count);
    TEST_ASSERT_EQUAL_STRING("target_link_libraries", items->item[0].label);
    TEST_ASSERT_EQUAL_STRING("function", items->item[0].type);
    TEST_ASSERT_EQUAL_STRING("d", items->item[0].detail);
    TEST_ASSERT_TRUE(items->item[0].snippet);
    g_platform_guard->buf_release(items, g_cli_servers_owner);
    s_build_type = 0u;
    items = completed();
    TEST_ASSERT_EQUAL_UINT(1u, items->count);
    TEST_ASSERT_EQUAL_STRING("\"name\"", items->item[0].label);
    TEST_ASSERT_EQUAL_STRING("|build|schema", s_said);
    g_platform_guard->buf_release(items, g_cli_servers_owner);
}

void test_a_file_orior_reads_with_no_tree_or_no_text_is_not_completed_by_orior(void)
{
    s_served = 0;
    s_own_reads = 1;
    s_tree = "";
    CliServerItems *items = completed();
    TEST_ASSERT_EQUAL_UINT(0u, items->count);
    g_platform_guard->buf_release(items, g_cli_servers_owner);
    s_tree = "/tree";
    s_text = NULL;
    items = completed();
    TEST_ASSERT_EQUAL_UINT(0u, items->count);
    TEST_ASSERT_EQUAL_STRING("", s_said);
    g_platform_guard->buf_release(items, g_cli_servers_owner);
}

void test_a_server_that_does_not_answer_keeps_orior_s_completions_and_drops_its_why(void)
{
    s_own_reads = 1;
    CliServerItems *const items = completed();
    TEST_ASSERT_NOT_NULL(items);
    TEST_ASSERT_EQUAL_UINT(1u, items->count);
    TEST_ASSERT_EQUAL_STRING("", s_why_buf);
    g_platform_guard->buf_release(items, g_cli_servers_owner);
}

void test_a_server_that_does_not_answer_with_no_other_completion_gives_none_and_why(void)
{
    TEST_ASSERT_NULL(completed());
    TEST_ASSERT_EQUAL_STRING("no answer", s_why_buf);
}

void test_completions_whose_cells_the_pool_refuses_are_none(void)
{
    s_served = 0;
    s_refused = 1u;
    TEST_ASSERT_NULL(completed());
    s_refused = 2u;
    s_taken = 0u;
    TEST_ASSERT_NULL(completed());
}

// ---- cli_servers_signature_read ----

void test_a_signature_is_written_from_the_server_s_answer(void)
{
    static CliSignatureStore s_store;
    s_answer = "{\"signatures\":[{\"label\":\"grow(n)\",\"parameters\":[{\"label\":\"n\"}]}],\"activeSignature\":0,"
               "\"activeParameter\":0}";
    TEST_ASSERT_TRUE(cli_servers_signature_read(
        &(CliServersAskCfg){.path = "/tree/a.py", .line = 3u, .col = 4u, .err_msg = &s_why, .store = &s_store}));
    TEST_ASSERT_EQUAL_STRING("grow(n)", s_store.label);
    TEST_ASSERT_EQUAL_STRING("|textDocument/signatureHelp|unref", s_said);
}

void test_no_signature_comes_from_no_server_no_answer_or_none_given(void)
{
    static CliSignatureStore s_store;
    const CliServersAskCfg ask = {.path = "/tree/a.py", .line = 3u, .col = 4u, .err_msg = &s_why, .store = &s_store};
    s_served = 0;
    TEST_ASSERT_FALSE(cli_servers_signature_read(&ask));
    TEST_ASSERT_EQUAL_STRING("", s_said);
    s_served = 1;
    TEST_ASSERT_FALSE(cli_servers_signature_read(&ask));
    s_answer = "{\"signatures\":[]}";
    TEST_ASSERT_FALSE(cli_servers_signature_read(&ask));
}
