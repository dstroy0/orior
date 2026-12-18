// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_recv.c: what a server sends unprompted, and the answer where it requests. The call stores a file's
// diagnostics and passes them on, a sliced file's moved to its own lines first. It skips them where they come empty for
// a file that the tree's check lets go. It skips them too where they are of a slice that it got before its last. It
// also skips them where they
// are a window's of a file that the check gathers them for.
//
// It passes on an edit that the server requests, and marks it to make. It leaves each setting that the server requests
// to its own default but Python's. Also its hints and its tokens, requested again.
//
// Python's settings name the tree's environment's Python, where the tree has one. As its analysis, they name the
// folders that the tree's scripts put on `sys.path` as they run, for the call to find their imports. Pyright requests
// the analysis within `python`, and other servers for `python.analysis` alone. A setting that the analysis leaves out
// counts as off, and the call gives the ones on by default
#include "../code/python_paths.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "../../../../includes/servers/servers_internal.h"

// the max folders that the analysis gets
#define CLI_SERVERS_EXTRA_PATHS 256u

typedef struct
{
    const char *text;
    unsigned long long length;
    const ServersSink *sink;
    const char *params;
    unsigned long long size;
    const Json *json;
    unsigned int item;
    VerbaLinea *answer;
} ServersRecvCtx;
// whether `length` bytes of JSON contain an array with no items
EMBED_INLINE int recv_empty_array(const ServersRecvCtx *args)
{
    const char *text = args->text;
    unsigned long long at =
        EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = text, .size = args->length);
    if ((at == args->length) || (text[at] != '['))
    {
        return 0;
    }
    at += 1ULL;
    at +=
        EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = text + at, .size = args->length - at);
    return (at < args->length) && (text[at] == ']');
}

// a file's diagnostics stored, by its key with its URI, and passed on whole
EMBED_INLINE void recv_diagnostics(const ServersRecvCtx *args)
{
    const ServersSink *sink = args->sink;
    const char *params = args->params;
    unsigned long long size = args->size;
    unsigned long long uri_at = 0ULL;
    unsigned long long uri_length = 0ULL;
    unsigned long long all_at = 0ULL;
    unsigned long long all_length = 0ULL;
    char uri[PATH_MAX_LEN];
    if (!EMBED_CALL(lsp_body.member, LspBodyCfg, .body = params, .size_value = size, .name = "uri",
                    .start = &uri_at, .length_pointer = &uri_length) ||
        !EMBED_CALL(lsp_body.member, LspBodyCfg, .body = params, .size_value = size, .name = "diagnostics",
                    .start = &all_at, .length_pointer = &all_length) ||
        !EMBED_CALL(lsp_capacity.string, LspCapacityCfg, .text = params + uri_at, .length = uri_length,
                    .out_capacity = uri, .capacity = sizeof(uri)))
    {
        return;
    }
    const char *all = params + all_at;
    const unsigned long long lead =
        EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = all, .size = all_length);
    if ((lead == all_length) || (all[lead] != '['))
    {
        return;
    }
    // a sliced file's diagnostics are of its slice, and are on the file's own lines once moved there
    const unsigned long long uri_size = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES});
    char path[PATH_MAX_LEN];
    const int sliced =
        EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = uri, .length = uri_size, .path_out = path) &&
        EMBED_CALL(servers_path_lsp_internal.slice, ServersPathLspCtx, .path = path);
    char *const mapped = sliced
                             ? EMBED_CALL(servers_path_size_internal.slice_diagnostics, ServersPathSizeCtx,
                                          .path = path, .params_text = params, .params_size = size, .all = all,
                                          .size = all_length, .mapped_size = &all_length, .owner = g_servers_owner)
                             : NULL;
    if (sliced && (mapped == NULL))
    {
        return;
    }
    all = sliced ? mapped : all;
    char key[PATH_MAX_LEN];
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = uri, .length = uri_size, .key = key);
    if ((EMBED_CALL(recv_empty_array, ServersRecvCtx, .text = all, .length = all_length) &&
         EMBED_CALL(servers_key_checker_internal.letting_go, ServersKeyCheckerCtx, .key = key)) ||
        EMBED_CALL(servers_size_key_internal.gather, ServersSizeKeyCtx, .key = key, .all = all,
                   .size = all_length))
    {
        g_platform_guard->buf_release(mapped, g_servers_owner);
        return;
    }
    EMBED_CALL(servers_key_checker_internal.wake, ServersKeyCheckerCtx, .key = key);
    (void)EMBED_CALL(servers_store_put, KeyedKeyAdjacentCfg, .keyed_out = &g_servers_published, .key = key,
                     .adjacent_value = uri, .text = all, .size_value = all_length);
    g_platform_guard->buf_release(mapped, g_servers_owner);
    EMBED_CALL(servers_sink_key_internal.emit_file, ServersSinkKeyCtx, .key = key, .uri = uri, .sink = sink);
}

// an edit the server requests passed on as each file's edits
EMBED_INLINE void recv_edit(const ServersRecvCtx *args)
{
    // what the call receives, read into a tree of this call
    ServersReadState read_state_record;
    memor.set(&(MemoriaCfg){.dst = &read_state_record, .val = 0, .bytes = sizeof(read_state_record)});
    ServersReadState *const read_state_read = &read_state_record;
    unsigned long long size = args->size;
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx,
               .read_state = read_state_read);
    const unsigned int root = EMBED_CALL(servers_read_state_internal.read, ServersReadStateCtx,
                                         .read_state = read_state_read, .text = args->params, .size = size);
    PlatformText edits;
    platform_text_begun(&edits, SERVERS_ANSWER, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(servers_json_tree_out_internal.workspace_edit_get, ServersJsonTreeOutCtx,
               .json = &read_state_read->json,
               .edit = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                  .json_read = &read_state_read->json, .object = root, .name = "edit"),
               .tree = args->sink->tree, .out = &edits.line);
    if (mmgr_line_ok(&edits.line) && (args->sink->emit != NULL))
    {
        EMBED_CALL(args->sink->emit, EachEventJsonSizeCfg, .context = args->sink->context, .event = "lsp-edits",
                   .json = edits.cell, .size = platform_text_size(&edits));
    }
    platform_text_ended(&edits);
    g_platform_guard->buf_release(read_state_read->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), read_state_read->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&read_state_read->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

// One folder of the analysis written: where the call writes it, and whether it wrote one
typedef struct
{
    VerbaLinea *answer;
    int written;
} CliRecvPaths;

// a folder the tree's scripts put on `sys.path` written as a JSON string after those written
static void recv_path(const EachPathCfg *args)
{
    CliRecvPaths *const paths = args->context;
    mmgr_line_put(paths->answer, paths->written ? "," : "");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = paths->answer,
               .text_bytes = (const unsigned char *)args->path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}));
    paths->written = 1;
}

// Python's analysis for the item `item` requests of: the folders the scripts of its tree put on `sys.path`
EMBED_INLINE void recv_analysis(const ServersRecvCtx *args)
{
    const Json *json = args->json;
    unsigned long long length = 0ULL;
    const char *const scope =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->item, .name = "scopeUri"),
                   .length_pointer = &length);
    char root[PATH_MAX_LEN];
    mmgr_line_put(args->answer, "{\"autoImportCompletions\":true,\"autoSearchPaths\":true,\"extraPaths\":[");
    CliRecvPaths paths = {args->answer, 0};
    if ((scope != NULL) &&
        EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = scope, .length = length, .path_out = root))
    {
        (void)EMBED_CALL(cli_python_paths_table.python_paths, CliPythonPathsCfg, .root = root,
                         .max = CLI_SERVERS_EXTRA_PATHS, .each = recv_path, .context = &paths);
    }
    mmgr_line_put(args->answer, "],\"useLibraryCodeForTypes\":true}");
}

// each setting the server requests: Python's and its analysis given, every other left to its own default
EMBED_INLINE void recv_configuration(const ServersRecvCtx *args)
{
    // what the call receives, read into a tree of this call
    ServersReadState read_state_record;
    memor.set(&(MemoriaCfg){.dst = &read_state_record, .val = 0, .bytes = sizeof(read_state_record)});
    ServersReadState *const read_state_read = &read_state_record;
    unsigned long long size = args->size;
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx,
               .read_state = read_state_read);
    const Json *const json = &read_state_read->json;
    const unsigned int items =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                   .object = EMBED_CALL(servers_read_state_internal.read, ServersReadStateCtx,
                                        .read_state = read_state_read, .text = args->params, .size = size),
                   .name = "items");
    TreeEnvironment environment_read;
    const int python =
        EMBED_CALL(toolchains_table.environment, ToolchainsCfg, .environment_out = &environment_read) &&
        environment_read.has_python;
    mmgr_line_ch(args->answer, '[');
    int first = 1;
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = items, .type = CFG_JSON_ARRAY)
                                 ? json->node[items].first
                                 : JSON_NONE;
         item != JSON_NONE; item = json->node[item].next)
    {
        mmgr_line_put(args->answer, first ? "" : ",");
        first = 0;
        unsigned long long length = 0ULL;
        const char *const section =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = item, .name = "section"),
                       .length_pointer = &length);
        if ((section != NULL) && (length == 6ULL) &&
            (memor.cmp(&(MemoriaCfg){.src = section, .other = "python", .bytes = 6u}) == 0))
        {
            mmgr_line_put(args->answer, "{\"analysis\":");
            EMBED_CALL(recv_analysis, ServersRecvCtx, .json = json, .item = item, .answer = args->answer);
            if (python)
            {
                mmgr_line_put(args->answer, ",\"defaultInterpreterPath\":");
                EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->answer,
                           .text_bytes = (const unsigned char *)environment_read.python,
                           .length =
                               cellul.len(&(CatenaFinitaCfg){.src = environment_read.python, .cap = POOL_BYTES}));
                mmgr_line_put(args->answer, ",\"pythonPath\":");
                EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->answer,
                           .text_bytes = (const unsigned char *)environment_read.python,
                           .length =
                               cellul.len(&(CatenaFinitaCfg){.src = environment_read.python, .cap = POOL_BYTES}));
            }
            mmgr_line_ch(args->answer, '}');
        }
        else if ((section != NULL) && (length == 15ULL) &&
                 (memor.cmp(&(MemoriaCfg){.src = section, .other = "python.analysis", .bytes = 15u}) == 0))
        {
            EMBED_CALL(recv_analysis, ServersRecvCtx, .json = json, .item = item, .answer = args->answer);
        }
        else
        {
            mmgr_line_put(args->answer, "null");
        }
    }
    mmgr_line_ch(args->answer, ']');
    g_platform_guard->buf_release(read_state_read->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), read_state_read->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&read_state_read->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

const char *const g_servers_methods[SERVERS_METHODS] = {
    "textDocument/publishDiagnostics",
    "workspace/applyEdit",
    "workspace/configuration",
    "workspace/inlayHint/refresh",
    "workspace/semanticTokens/refresh",
    "window/workDoneProgress/create",
    "$/progress",
    "window/logMessage",
    "window/showMessage",
};

void servers_recv(const LspRecvCfg *args)
{
    const char *params = args->params;
    unsigned long long size = args->size;
    VerbaLinea *answer = args->answer;
    const ServersSink *const sink = args->context;
    if (cellul.eq(
            &(CatenaFinitaCfg){.src = args->method, .other = "textDocument/publishDiagnostics", .cap = POOL_BYTES}))
    {
        EMBED_CALL(recv_diagnostics, ServersRecvCtx, .sink = sink, .params = params, .size = size);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->method, .other = "workspace/applyEdit", .cap = POOL_BYTES}))
    {
        EMBED_CALL(recv_edit, ServersRecvCtx, .sink = sink, .params = params, .size = size);
        mmgr_line_put(answer, "{\"applied\":true}");
    }
    else if (cellul.eq(
                 &(CatenaFinitaCfg){.src = args->method, .other = "workspace/configuration", .cap = POOL_BYTES}))
    {
        EMBED_CALL(recv_configuration, ServersRecvCtx, .params = params, .size = size, .answer = answer);
    }
    else if ((cellul.eq(&(CatenaFinitaCfg){
                 .src = args->method, .other = "workspace/inlayHint/refresh", .cap = POOL_BYTES})) &&
             (sink->emit != NULL))
    {
        EMBED_CALL(sink->emit, EachEventJsonSizeCfg, .context = sink->context, .event = "lsp-hints", .json = "null",
                   .size = 4ULL);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){
                 .src = args->method, .other = "workspace/semanticTokens/refresh", .cap = POOL_BYTES}))
    {
        servers_forget_tokens();
        if (sink->emit != NULL)
        {
            EMBED_CALL(sink->emit, EachEventJsonSizeCfg, .context = sink->context, .event = "lsp-parse",
                       .json = "null", .size = 4ULL);
        }
    }
}
