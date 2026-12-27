// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_hints.c: what a server can do, as its capabilities name it. Also the spans that Expand Selection steps
// through, the tree's, read off the editor's text by the roles that its grammar names (symbols_spans.c).
//
// Then the hints that a server writes in the text and not into it. Each has its place, its text, and its type: 1 a
// type, 2 a parameter's name, and 0 any other. It also has whether a space is before it and after it.
//
// The editor asks the tree alone about a file that its server gets as slices. Its hints are the names of the parameters
// that its calls' arguments go to (symbols.c).
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/servers/servers_internal.h"

typedef struct
{
    Lsp *server;
    const char *name;
    const char *uri;
    VerbaLinea *params;
    const Json *json;
    unsigned int label;
    VerbaLinea *out;
    const char *path;
    unsigned int from;
    unsigned int to;
    VerbaLinea *err_msg;
    Json *capabilities_tree;
} ServersHintsCtx;
// the capability `name` of the server read into the tree of the call: its node
EMBED_INLINE unsigned int hints_capability(const ServersHintsCtx *args)
{
    const char *name = args->name;
    // the capabilities copied into a cell of this call, and the tree takes its own copy of the text
    unsigned long long length = 0ULL;
    (void)EMBED_CALL(lsp_size_type.capabilities, LspSizeTypeCfg, .lsp_read = args->server, .size = &length);
    char *const capabilities = g_platform_guard->temporary_buf_alloc(length + 1ULL, g_servers_owner);
    if (capabilities == EMBED_NULL)
    {
        return JSON_NONE;
    }
    (void)EMBED_CALL(lsp_size_type.capabilities, LspSizeTypeCfg, .lsp_read = args->server, .size = &length,
                     .out = capabilities, .capacity = length + 1ULL);
    char quiet[256];
    VerbaLinea err_msg = {quiet, EMBED_SIZEOF(quiet), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = args->capabilities_tree,
                   .text = capabilities, .size = length, .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg,
                   .owner = g_servers_owner);
    g_platform_guard->buf_release(capabilities, g_servers_owner);
    return EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->capabilities_tree,
                      .object = root, .name = name);
}

int servers_capable(const ServersServerCtx *args)
{
    // the server's capabilities read into a tree of this call, taken to their size
    Json capabilities_record;
    memor.set(&(MemoriaCfg){.dst = &capabilities_record, .val = 0, .bytes = EMBED_SIZEOF(capabilities_record)});
    Json *const capabilities_tree = &capabilities_record;
    const unsigned int member = EMBED_CALL(hints_capability, ServersHintsCtx, .capabilities_tree = capabilities_tree,
                                           .server = args->server, .name = args->name);
    const int capable = (member != JSON_NONE) &&
                        !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = capabilities_tree,
                                    .node = member, .type = CFG_JSON_NULL) &&
                        !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = capabilities_tree,
                                    .node = member, .type = CFG_JSON_FALSE);
    g_platform_guard->buf_release(capabilities_tree->node,
                                  mmgr_owner_of_buf(platform_pool_series(), capabilities_tree->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = capabilities_tree,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return capable;
}

int servers_capable_true(const ServersServerCtx *args)
{
    // the server's capabilities read into a tree of this call, taken to their size
    Json capabilities_record;
    memor.set(&(MemoriaCfg){.dst = &capabilities_record, .val = 0, .bytes = EMBED_SIZEOF(capabilities_record)});
    Json *const capabilities_tree = &capabilities_record;
    const unsigned int member = EMBED_CALL(hints_capability, ServersHintsCtx, .capabilities_tree = capabilities_tree,
                                           .server = args->server, .name = args->name);
    const int capable =
        EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = capabilities_tree,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = capabilities_tree,
                                      .object = member, .name = args->inner),
                   .type = CFG_JSON_TRUE);
    g_platform_guard->buf_release(capabilities_tree->node,
                                  mmgr_owner_of_buf(platform_pool_series(), capabilities_tree->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = capabilities_tree,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return capable;
}

int servers_capable_command(const ServersServerCommandCtx *args)
{
    // the server's capabilities read into a tree of this call, taken to their size
    Json capabilities_record;
    memor.set(&(MemoriaCfg){.dst = &capabilities_record, .val = 0, .bytes = EMBED_SIZEOF(capabilities_record)});
    Json *const capabilities_tree = &capabilities_record;
    const unsigned int member = EMBED_CALL(hints_capability, ServersHintsCtx, .capabilities_tree = capabilities_tree,
                                           .server = args->server, .name = "executeCommandProvider");
    const unsigned int commands = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                             .json_read = capabilities_tree, .object = member, .name = "commands");
    int list_entries = 0;
    for (unsigned int one = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = capabilities_tree,
                                       .node = commands, .type = CFG_JSON_ARRAY)
                                ? capabilities_tree->node[commands].first
                                : JSON_NONE;
         !list_entries && (one != JSON_NONE); one = capabilities_tree->node[one].next)
    {
        const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                            .json_read = capabilities_tree, .node = one, .length_pointer = EMBED_NULL);
        list_entries = (name != EMBED_NULL) &&
                       cellul.eq(&(CatenaFinitaCfg){.src = name, .other = args->command, .cap = POOL_BYTES});
    }
    g_platform_guard->buf_release(capabilities_tree->node,
                                  mmgr_owner_of_buf(platform_pool_series(), capabilities_tree->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = capabilities_tree,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return list_entries;
}

// The tree's spans in their write: where they go, and whether one is there
typedef struct
{
    VerbaLinea *out;
    int written;
} CliServersSpanned;

// a span the tree gives written as `[from, to]`, after the others
static void hints_span_write(const SpannedCfg *args)
{
    CliServersSpanned *const spanned = (CliServersSpanned *)args->context;
    mmgr_line_put(spanned->out, spanned->written ? ",[" : "[");
    EMBED_CALL(edits_position.text_position_write, EditsPositionCfg,
               .place = (TextPosition){args->from.line, args->from.col}, .out = spanned->out);
    mmgr_line_ch(spanned->out, ',');
    EMBED_CALL(edits_position.text_position_write, EditsPositionCfg,
               .place = (TextPosition){args->to.line, args->to.col}, .out = spanned->out);
    mmgr_line_ch(spanned->out, ']');
    spanned->written = 1;
}

// The spans a selection ask reads: the ask, the spans written, and whether the read worked
typedef struct
{
    const ServersPathErrMsgOutCtx *ask;
    CliServersSpanned spanned;
    int done;
} HintsSelection;

// the spans that hold the ask's selection read off a text and written
static void hints_selection_spans(const EachTextLengthCfg *args)
{
    HintsSelection *const selection = (HintsSelection *)args->context;
    const ServersPathErrMsgOutCtx *const ask = selection->ask;
    selection->done =
        EMBED_CALL(symbols_path_text_size_context_err_msg_from_symbol_position.spans,
                   SymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg, .path = ask->path, .text = args->text,
                   .size = args->length, .from_symbol_position = (SymbolPosition){ask->from.line, ask->from.col},
                   .to_symbol_position = (SymbolPosition){ask->to.line, ask->to.col}, .each_spanned = hints_span_write,
                   .context = &selection->spanned, .err_msg = ask->err_msg);
}

int servers_selection(const ServersPathErrMsgOutCtx *args)
{
    HintsSelection selection = {args, {args->out, 0}, 1};
    mmgr_line_ch(args->out, '[');
    if ((args->key == EMBED_NULL) || !EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key,
                                                 .each = hints_selection_spans, .context = &selection))
    {
        unsigned long long size = 0ULL;
        char *const text = EMBED_CALL(servers_path_size_type_internal.text_alloc, ServersPathSizeTypeCtx,
                                      .path = args->path, .size_pointer = &size);
        if (text != EMBED_NULL)
        {
            EMBED_CALL(hints_selection_spans, EachTextLengthCfg, .context = &selection, .text = text, .length = size);
        }
        g_platform_guard->buf_release(text, g_servers_owner);
    }
    mmgr_line_ch(args->out, ']');
    return selection.done;
}

// The text of a hint's label `label` of `json` put on `out`. A label is a string, or a list of parts, each with its
// value
EMBED_INLINE void hints_label_put(const ServersHintsCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                        .json_read = args->json, .node = args->label, .length_pointer = &length);
    if (text != EMBED_NULL)
    {
        mmgr_line_put_n(args->out, text, length);
        return;
    }
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = args->label,
                    .type = CFG_JSON_ARRAY))
    {
        return;
    }
    for (unsigned int at = 0u; at < args->json->node[args->label].count; at += 1u)
    {
        const unsigned int part = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                             .json_read = args->json, .array = args->label, .index = at);
        const char *const value =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                          .object = part, .name = "value"),
                       .length_pointer = &length);
        if (value != EMBED_NULL)
        {
            mmgr_line_put_n(args->out, value, length);
        }
    }
}

// whether the member `name` of the hint `label` of `json` is true
EMBED_INLINE int hints_true(const ServersHintsCtx *args)
{
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->label, .name = args->name),
                      .type = CFG_JSON_TRUE);
}

// the request of the hints on the lines `from` to `to` of the file at `path`, its URI `uri`, written on `params`
EMBED_INLINE void hints_params_put(const ServersHintsCtx *args)
{
    mmgr_line_put(args->params, "{\"textDocument\":{\"uri\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->params, .text = args->uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->uri, .cap = PATH_MAX_LEN * 3u}));
    mmgr_line_put(args->params, "},\"range\":{\"start\":{\"line\":");
    mmgr_line_decimal(args->params, args->from, 1u);
    mmgr_line_put(args->params, ",\"character\":0},\"end\":{\"line\":");
    mmgr_line_decimal(args->params, args->to + 1u, 1u);
    mmgr_line_put(args->params, ",\"character\":0}}}");
}

int servers_hints(const ServersHintsCfg *args)
{
    if (EMBED_CALL(servers_path_lsp_internal.slice, ServersPathLspCtx, .path = args->path))
    {
        return 0;
    }
    Lsp *const server = EMBED_CALL(servers_path_lsp_internal.owner_answering, ServersPathLspCtx, .path = args->path);
    if (server == EMBED_NULL)
    {
        return 0;
    }
    if (!EMBED_CALL(servers_server_internal.capable, ServersServerCtx, .server = server, .name = "inlayHintProvider"))
    {
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
        return 0;
    }
    char uri[PATH_MAX_LEN * 3u];
    EMBED_CALL(lsp_capacity_path.uri_get, LspCapacityPathCfg, .path = args->path, .uri_out = uri,
               .capacity = EMBED_SIZEOF(uri));
    PlatformText params;
    platform_text_begun(&params, SERVERS_ANSWER, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(hints_params_put, ServersHintsCtx, .params = &params.line, .uri = uri, .from = args->from,
               .to = args->to);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, EMBED_SIZEOF(why), 0ULL};
    LspAnswer answer;
    EMBED_CALL(servers_internal.request_begin, ServersCtx, .server_read = server);
    const int requested = mmgr_line_ok(&params.line) &&
                          EMBED_CALL(servers_err_msg_internal.request, ServersErrMsgCtx, .server = server,
                                     .method = "textDocument/inlayHint", .params = &params.line,
                                     .wait = SERVERS_REQUEST_TIMEOUT_MS, .answer = &answer, .err_msg = &ignored);
    EMBED_CALL(servers_internal.request_end, ServersCtx, .server_read = server);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
    platform_text_ended(&params);
    if (!requested)
    {
        return 0;
    }
    // the answer read into a tree of this call, and each hint in it given with its text
    ServersReadState read_state;
    memor.set(&(MemoriaCfg){.dst = &read_state, .val = 0, .bytes = EMBED_SIZEOF(read_state)});
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx,
               .read_state = &read_state);
    const Json *const json = &read_state.json;
    const unsigned int array = EMBED_CALL(servers_read_state_answer_internal.answer_read, ServersReadStateAnswerCtx,
                                          .read_state = &read_state, .answer = &answer);
    const int listed = (array != JSON_NONE) && EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                                          .json_read = json, .node = array, .type = CFG_JSON_ARRAY);
    for (unsigned int at = 0u; listed && (at < json->node[array].count); at += 1u)
    {
        const unsigned int hint = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = array, .index = at);
        char text[HINT_TEXT];
        VerbaLinea label = {text, EMBED_SIZEOF(text), 0ULL};
        EMBED_CALL(hints_label_put, ServersHintsCtx, .json = json, .out = &label,
                   .label = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                       .object = hint, .name = "label"));
        const TextPosition place =
            EMBED_CALL(servers_json_node_otherwise_internal.place, ServersJsonNodeOtherwiseCtx, .json = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = hint, .name = "position"));
        // a type is 1 or 2 in the protocol, and the call reads any other as 0
        const unsigned long long type =
            EMBED_CALL(servers_json_node_otherwise_internal.integer, ServersJsonNodeOtherwiseCtx, .json = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = hint, .name = "kind"),
                       .otherwise = 0ULL);
        if (mmgr_line_ok(&label) && (label.at != 0ULL))
        {
            EMBED_CALL(
                args->each_hinted, HintedCfg, .context = args->context, .line = place.line, .col = place.col,
                .name = text, .length = label.at, .type = (type <= HINT_PARAMETER) ? (unsigned int)type : 0u,
                .before = EMBED_CALL(hints_true, ServersHintsCtx, .json = json, .label = hint, .name = "paddingLeft"),
                .after = EMBED_CALL(hints_true, ServersHintsCtx, .json = json, .label = hint, .name = "paddingRight"));
        }
    }
    g_platform_guard->buf_release(read_state.json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), read_state.json.node));
    return 1;
}
