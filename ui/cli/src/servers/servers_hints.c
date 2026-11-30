// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_hints.c: what a server can do, as its capabilities name it. Also the spans that Expand Selection steps
// through, the tree's, read off the editor's text by the roles that its grammar names (symbols_spans.c).
//
// Then the hints that a server writes in the text and not into it. Each has its place, its text, and its type: 1 a
// type, 2 a parameter's name, and 0 any other. It also has whether a space is before it and after it.
//
// The editor asks the tree alone about a file that its server gets as slices. Its hints are the names of the parameters
// that its calls' arguments go to (symbols_hints.c).
#include "../code/symbols.h"
#include "../command_line/callback_cfg.h"
#include "../editor/document.h"
#include "servers_internal.h"

typedef struct
{
    CliLsp *server;
    const char *name;
    const char *uri;
    VerbaLinea *params;
    const CliJson *json;
    unsigned int label;
    VerbaLinea *out;
    const char *path;
    unsigned int from;
    unsigned int to;
    VerbaLinea *err_msg;
    CliJson *capabilities_tree;
} ServersHintsCtx;
// the capability `name` of the server read into the tree of the call: its node
EMBED_INLINE unsigned int hints_capability(const ServersHintsCtx *args)
{
    const char *name = args->name;
    // the capabilities copied into a cell of this call, and the tree takes its own copy of the text
    unsigned long long length = 0ULL;
    (void)EMBED_CALL(cli_lsp_size_type.capabilities, CliLspSizeTypeCfg, .lsp_read = args->server, .size = &length);
    char *const capabilities = g_platform_guard->temporary_buf_alloc(length + 1ULL, g_cli_servers_owner);
    if (capabilities == NULL)
    {
        return CLI_JSON_NONE;
    }
    (void)EMBED_CALL(cli_lsp_size_type.capabilities, CliLspSizeTypeCfg, .lsp_read = args->server, .size = &length,
                     .out = capabilities, .capacity = length + 1ULL);
    char quiet[256];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    const unsigned int root =
        EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                   .json = args->capabilities_tree, .text = capabilities, .size = length, .nodes_more = 0u,
                   .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_servers_owner);
    g_platform_guard->persistent_buf_release(capabilities, g_cli_servers_owner);
    return EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->capabilities_tree,
                      .object = root, .name = name);
}

int cli_servers_capable(const CliServersServerCtx *args)
{
    // the server's capabilities read into a tree of this call, taken to their size
    CliJson capabilities_record;
    memor.set(&(MemoriaCfg){.dst = &capabilities_record, .val = 0, .bytes = sizeof(capabilities_record)});
    CliJson *const capabilities_tree = &capabilities_record;
    const unsigned int member = EMBED_CALL(hints_capability, ServersHintsCtx, .capabilities_tree = capabilities_tree,
                                           .server = args->server, .name = args->name);
    const int capable = (member != CLI_JSON_NONE) &&
                        !EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                    .json_read = capabilities_tree, .node = member, .type = CFG_JSON_NULL) &&
                        !EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                    .json_read = capabilities_tree, .node = member, .type = CFG_JSON_FALSE);
    g_platform_guard->persistent_buf_release(capabilities_tree->node,
                                             mmgr_owner_of_buf(platform_pool_series(), capabilities_tree->node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = capabilities_tree,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return capable;
}

int cli_servers_capable_true(const CliServersServerCtx *args)
{
    // the server's capabilities read into a tree of this call, taken to their size
    CliJson capabilities_record;
    memor.set(&(MemoriaCfg){.dst = &capabilities_record, .val = 0, .bytes = sizeof(capabilities_record)});
    CliJson *const capabilities_tree = &capabilities_record;
    const unsigned int member = EMBED_CALL(hints_capability, ServersHintsCtx, .capabilities_tree = capabilities_tree,
                                           .server = args->server, .name = args->name);
    const int capable =
        EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = capabilities_tree,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                      .json_read = capabilities_tree, .object = member, .name = args->inner),
                   .type = CFG_JSON_TRUE);
    g_platform_guard->persistent_buf_release(capabilities_tree->node,
                                             mmgr_owner_of_buf(platform_pool_series(), capabilities_tree->node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = capabilities_tree,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return capable;
}

int cli_servers_capable_command(const CliServersServerCommandCtx *args)
{
    // the server's capabilities read into a tree of this call, taken to their size
    CliJson capabilities_record;
    memor.set(&(MemoriaCfg){.dst = &capabilities_record, .val = 0, .bytes = sizeof(capabilities_record)});
    CliJson *const capabilities_tree = &capabilities_record;
    const unsigned int member = EMBED_CALL(hints_capability, ServersHintsCtx, .capabilities_tree = capabilities_tree,
                                           .server = args->server, .name = "executeCommandProvider");
    const unsigned int commands = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                             .json_read = capabilities_tree, .object = member, .name = "commands");
    int list_entries = 0;
    for (unsigned int one = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                       .json_read = capabilities_tree, .node = commands, .type = CFG_JSON_ARRAY)
                                ? capabilities_tree->node[commands].first
                                : CLI_JSON_NONE;
         !list_entries && (one != CLI_JSON_NONE); one = capabilities_tree->node[one].next)
    {
        const char *const name = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                            .json_read = capabilities_tree, .node = one, .length_pointer = NULL);
        list_entries =
            (name != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = name, .other = args->command, .cap = CLI_POOL_BYTES});
    }
    g_platform_guard->persistent_buf_release(capabilities_tree->node,
                                             mmgr_owner_of_buf(platform_pool_series(), capabilities_tree->node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = capabilities_tree,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return list_entries;
}

// The tree's spans in their write: where they go, and whether one is there
typedef struct
{
    VerbaLinea *out;
    int written;
} CliServersSpanned;

// a span the tree gives written as `[from, to]`, after the others
static void hints_span_write(const CliSpannedCfg *args)
{
    CliServersSpanned *const spanned = (CliServersSpanned *)args->context;
    mmgr_line_put(spanned->out, spanned->written ? ",[" : "[");
    EMBED_CALL(cli_edits_position.text_position_write, CliEditsPositionCfg,
               .place = (CliTextPosition){args->from.line, args->from.col}, .out = spanned->out);
    mmgr_line_ch(spanned->out, ',');
    EMBED_CALL(cli_edits_position.text_position_write, CliEditsPositionCfg,
               .place = (CliTextPosition){args->to.line, args->to.col}, .out = spanned->out);
    mmgr_line_ch(spanned->out, ']');
    spanned->written = 1;
}

// The spans a selection ask reads: the ask, the spans written, and whether the read worked
typedef struct
{
    const CliServersPathErrMsgOutCtx *ask;
    CliServersSpanned spanned;
    int done;
} HintsSelection;

// the spans that hold the ask's selection read off a text and written
static void hints_selection_spans(const CliEachTextLengthCfg *args)
{
    HintsSelection *const selection = (HintsSelection *)args->context;
    const CliServersPathErrMsgOutCtx *const ask = selection->ask;
    selection->done =
        EMBED_CALL(cli_symbols_path_text_size_context_err_msg_from_symbol_position.spans,
                   CliSymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg, .path = ask->path, .text = args->text,
                   .size = args->length, .from_symbol_position = (CliSymbolPosition){ask->from.line, ask->from.col},
                   .to_symbol_position = (CliSymbolPosition){ask->to.line, ask->to.col},
                   .each_spanned = hints_span_write, .context = &selection->spanned, .err_msg = ask->err_msg);
}

int cli_servers_selection(const CliServersPathErrMsgOutCtx *args)
{
    HintsSelection selection = {args, {args->out, 0}, 1};
    mmgr_line_ch(args->out, '[');
    if ((args->key == NULL) || !EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = args->key,
                                           .each = hints_selection_spans, .context = &selection))
    {
        unsigned long long size = 0ULL;
        char *const text = EMBED_CALL(cli_servers_path_size_type_internal.text_alloc, CliServersPathSizeTypeCtx,
                                      .path = args->path, .size_pointer = &size);
        if (text != NULL)
        {
            EMBED_CALL(hints_selection_spans, CliEachTextLengthCfg, .context = &selection, .text = text,
                       .length = size);
        }
        g_platform_guard->persistent_buf_release(text, g_cli_servers_owner);
    }
    mmgr_line_ch(args->out, ']');
    return selection.done;
}

// The tree's hints in their write: where they go, and whether one is there
typedef struct
{
    VerbaLinea *out;
    int written;
} CliServersHinted;
