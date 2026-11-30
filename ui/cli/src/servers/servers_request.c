// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_request.c: what the server of a file answers about a place in it. It answers a hover, the definitions, and
// the completions, with orior's own reading of a build file or JSON first. It answers every usage of a symbol, with its
// line's text read from its file once. It also answers whether the symbol takes a rename, the edits that rename it, and
// the signature of the call that the cursor is in.
//
// An answer asked for while no server has the file open is none. A usage, a rename and what it would change differ:
// they report that there is no server to query.
//
// The editor asks the tree alone about a file that its server gets as slices. Its definition, references and renames
// are the tree's (code/references.c). Its completions are the names that the tree has in effect at the place
// (symbols_complete.c). What the tree does not answer is none.
#include "../builds/builds.h"
#include "../code/schema.h"
#include "../code/symbols.h"
#include "../command_line/callback_cfg.h"
#include "../command_line/pool.h"
#include "servers_internal.h"

#include "../text/text.h"

typedef struct
{
    const char *path;
    VerbaLinea *err_msg;
    CliLsp *server;
    CliServersReadState *read_state;
    const char *method;
    unsigned int line;
    unsigned int col;
    const char *added;
    unsigned long long wait;
    int *requested;
    VerbaLinea *out;
    unsigned int one;
    char *path_out;
    CliTextPosition *from;
    CliTextPosition *to;
    unsigned int all;
    const char *file;
    unsigned long long size;
    unsigned int *at;
    unsigned long long *start;
    const CellOwner *owner;
    CliCompletions *items_found;
} ServersRequestCtx;
// `method` sent to `server` about `line`, `col` of `path`, `added` after the place, the answer read into `read_state`:
// its root, or CLI_JSON_NONE with why given, where `requested` is 0
EMBED_INLINE unsigned int request_read(const ServersRequestCtx *args)
{
    CliLsp *server = args->server;
    CliServersReadState *read_state = args->read_state;
    const char *method = args->method;
    const char *path = args->path;
    unsigned int line = args->line;
    unsigned int col = args->col;
    const char *added = args->added;
    unsigned long long wait = args->wait;
    int *requested = args->requested;
    VerbaLinea *err_msg = args->err_msg;
    CliLspAnswer answer;
    *requested = EMBED_CALL(cli_servers_path_internal.request_at, CliServersPathCtx, .server = server, .method = method,
                            .path = path, .line = line, .col = col, .added = added, .wait = wait, .answer = &answer,
                            .err_msg = err_msg);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
    return *requested ? EMBED_CALL(cli_servers_read_state_answer_internal.answer_read, CliServersReadStateAnswerCtx,
                                   .read_state = read_state, .answer = &answer)
                      : CLI_JSON_NONE;
}

int cli_servers_hover(const CliServersPathOutCfg *args)
{
    // what the server answers, read into a tree of this call
    CliServersReadState quick_record;
    memor.set(&(MemoriaCfg){.dst = &quick_record, .val = 0, .bytes = sizeof(quick_record)});
    CliServersReadState *const quick = &quick_record;
    CliLsp *const server =
        EMBED_CALL(cli_servers_path_lsp_internal.owner_answering, CliServersPathLspCtx, .path = args->path);
    if (server == NULL)
    {
        return 1;
    }
    EMBED_CALL(cli_servers_read_state_answer_internal.read_state_begin, CliServersReadStateAnswerCtx,
               .read_state = quick);
    int requested = 0;
    const unsigned int root = EMBED_CALL(request_read, ServersRequestCtx, .server = server, .read_state = quick,
                                         .method = "textDocument/hover", .path = args->path, .line = args->line,
                                         .col = args->col, .added = NULL, .wait = CLI_SERVERS_REQUEST_TIMEOUT_MS,
                                         .requested = &requested, .err_msg = args->err_msg);
    if (requested)
    {
        const unsigned long long capacity =
            EMBED_CALL(cli_json_tree_node_out.json_write_capacity, CliJsonTreeNodeOutCfg, .json_read = &quick->json);
        char *const displayed = g_platform_guard->temporary_buf_alloc(capacity, g_cli_servers_owner);
        VerbaLinea markdown = mmgr_line_over(displayed, capacity);
        EMBED_CALL(cli_servers_json_out_internal.markdown_get, CliServersJsonOutCtx, .json = &quick->json,
                   .contents = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                          .json_read = &quick->json, .object = root, .name = "contents"),
                   .out = &markdown);
        const unsigned long long size = mmgr_line_ok(&markdown) ? markdown.at : 0ULL;
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = (size > 0ULL) ? displayed : "",
                   .size = size, .from_u64s = &from, .to_u64s = &to);
        if (to > from)
        {
            mmgr_line_put_n(args->out, displayed, size);
        }
        g_platform_guard->persistent_buf_release(displayed, g_cli_servers_owner);
    }
    g_platform_guard->persistent_buf_release(quick->json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), quick->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&quick->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return requested;
}

// the completions read into one cell of `owner`, each text ended by a 0: the cell, or NULL where the cells cannot meet
// it
EMBED_INLINE CliServerItems *request_items_alloc(const ServersRequestCtx *args)
{
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; at < args->items_found->count; at += 1u)
    {
        const CliCompletion *const one = &args->items_found->item[at];
        bytes += (unsigned long long)one->label_size + one->detail_size + one->insert_size + 3ULL +
                 cellul.len(&(CatenaFinitaCfg){.src = one->type, .cap = CLI_POOL_BYTES}) + 1ULL;
    }
    CliServerItems *const items = g_platform_guard->temporary_buf_alloc(
        sizeof(*items) + (args->items_found->count * sizeof(CliServerItem)) + bytes, args->owner);
    if (items == NULL)
    {
        return NULL;
    }
    items->count = args->items_found->count;
    items->item = (CliServerItem *)(void *)(items + 1);
    char *text = (char *)(void *)(items->item + args->items_found->count);
    for (unsigned int at = 0u; at < args->items_found->count; at += 1u)
    {
        const CliCompletion *const one = &args->items_found->item[at];
        CliServerItem *const item = &items->item[at];
        item->snippet = one->snippet;
        item->label = text;
        memor.cpy(&(MemoriaCfg){.dst = text, .src = args->items_found->text + one->label_at, .bytes = one->label_size});
        text[one->label_size] = '\0';
        text += one->label_size + 1ULL;
        item->detail = text;
        memor.cpy(
            &(MemoriaCfg){.dst = text, .src = args->items_found->text + one->detail_at, .bytes = one->detail_size});
        text[one->detail_size] = '\0';
        text += one->detail_size + 1ULL;
        item->insert = text;
        memor.cpy(
            &(MemoriaCfg){.dst = text, .src = args->items_found->text + one->insert_at, .bytes = one->insert_size});
        text[one->insert_size] = '\0';
        text += one->insert_size + 1ULL;
        const unsigned long long type = cellul.len(&(CatenaFinitaCfg){.src = one->type, .cap = CLI_POOL_BYTES}) + 1ULL;
        item->type = text;
        memor.cpy(&(MemoriaCfg){.dst = text, .src = one->type, .bytes = type});
        text += type;
    }
    return items;
}

// a name that the tree completes a word with, put among the completions as what it is. A type that the tree names keeps
// one of the fixed words below, and `word` stands for one that it does not name. The words are static, because an item
// saves its type by pointer
static void request_tree_item(const CliDeclaredCfg *args)
{
    // Explicit cast reads the context as the completions of the ask
    CliCompletions *const items_found = (CliCompletions *)args->context;
    const char *type = args->type;
    static const char *const s_types[8] = {"function", "constant", "class",     "method",
                                           "module",   "variable", "parameter", "local"};
    const char *named = "word";
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        named = cellul.eq(&(CatenaFinitaCfg){.src = type, .other = s_types[at], .cap = CLI_POOL_BYTES}) ? s_types[at]
                                                                                                        : named;
    }
    (void)EMBED_CALL(cli_edits_items.completion_append, CliEditsItemsCfg, .items = items_found, .label = args->name,
                     .label_size = args->length, .type = named, .detail = "", .detail_size = 0ULL, .insert = args->name,
                     .insert_size = args->length, .snippet = 0);
}

// the names the tree completes the word at `line`, `col` of the file at `path` with, the editor's text of it read,
// put among the completions
EMBED_INLINE void request_tree_complete(const ServersRequestCtx *args)
{
    const char *path = args->path;
    unsigned int line = args->line;
    unsigned int col = args->col;
    CliServersTree servers_tree;
    cli_servers_tree_read(&servers_tree);
    const char *const tree = servers_tree.checked_root;
    char own[CLI_PATH_MAX_LEN];
    VerbaLinea own_line = {own, sizeof(own), 0ULL};
    EMBED_CALL(cli_servers_path_err_msg_internal.tree_path, CliServersPathErrMsgCtx, .tree = tree, .path = path,
               .out = &own_line);
    unsigned long long size = 0ULL;
    char *const text = (mmgr_line_finish(&own_line) != 0ULL)
                           ? EMBED_CALL(cli_servers_path_size_type_internal.text_alloc, CliServersPathSizeTypeCtx,
                                        .path = path, .size_pointer = &size)
                           : NULL;
    char quiet[256];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    if (text != NULL)
    {
        (void)EMBED_CALL(cli_symbols_path_text_size.complete, CliSymbolsPathTextSizeCfg, .path = own, .text = text,
                         .size = size, .line = line, .col = col, .each_declared = request_tree_item,
                         .context = args->items_found, .err_msg = &err_msg);
    }
    g_platform_guard->persistent_buf_release(text, g_cli_servers_owner);
}

CliServerItems *cli_servers_items_alloc(const CliServersAskCfg *args)
{
    // what the server answers, read into a tree of this call
    CliServersReadState quick_record;
    memor.set(&(MemoriaCfg){.dst = &quick_record, .val = 0, .bytes = sizeof(quick_record)});
    CliServersReadState *const quick = &quick_record;
    // the completions that the ask gathers, a cell of the temporary tier of this call
    CliCompletions *const items_found =
        g_platform_guard->temporary_buf_alloc(sizeof(*items_found), g_cli_servers_owner);
    if (items_found == NULL)
    {
        return NULL;
    }
    const char *path = args->path;
    unsigned int line = args->line;
    unsigned int col = args->col;
    EMBED_CALL(cli_servers_read_state_answer_internal.read_state_begin, CliServersReadStateAnswerCtx,
               .read_state = quick);
    EMBED_CALL(cli_edits_items.completions_begin, CliEditsItemsCfg, .items = items_found);
    // the tree completes a file that its server gets as a slice
    if (EMBED_CALL(cli_servers_path_lsp_internal.slice, CliServersPathLspCtx, .path = path))
    {
        EMBED_CALL(request_tree_complete, ServersRequestCtx, .items_found = items_found, .path = path, .line = line,
                   .col = col);
    }
    if (EMBED_CALL(cli_servers_path_size_root_sink_internal.own_reads, CliServersPathSizeRootSinkCtx, .path = path))
    {
        CliServersTree servers_tree;
        cli_servers_tree_read(&servers_tree);
        const char *const root = servers_tree.checked_root;
        unsigned long long size = 0ULL;
        char *const text = (root[0] != '\0')
                               ? EMBED_CALL(cli_servers_path_size_type_internal.text_alloc, CliServersPathSizeTypeCtx,
                                            .path = path, .size_pointer = &size)
                               : NULL;
        if ((text != NULL) && (EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = path) != 0u))
        {
            EMBED_CALL(cli_builds_path.build_complete, CliBuildsPathCfg, .root = root, .path = path, .text = text,
                       .size = size, .line = line, .col = col, .items = items_found);
        }
        else if (text != NULL)
        {
            EMBED_CALL(cli_schema_line.complete, CliSchemaLineCfg, .path = path, .text = text, .size = size,
                       .line = line, .col = col, .items = items_found);
        }
        g_platform_guard->persistent_buf_release(text, g_cli_servers_owner);
    }
    CliLsp *const server =
        EMBED_CALL(cli_servers_path_lsp_internal.owner_answering, CliServersPathLspCtx, .path = path);
    int requested = 1;
    if (server != NULL)
    {
        const unsigned long long before = args->err_msg->at;
        const unsigned int root = EMBED_CALL(
            request_read, ServersRequestCtx, .server = server, .read_state = quick, .method = "textDocument/completion",
            .path = path, .line = line, .col = col, .added = "\"context\":{\"triggerKind\":1}",
            .wait = CLI_SERVERS_REQUEST_TIMEOUT_MS, .requested = &requested, .err_msg = args->err_msg);
        if (!requested && (items_found->count > 0u))
        {
            args->err_msg->at = before;
            requested = 1;
        }
        const CliJson *const json = &quick->json;
        const unsigned int items = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                              .json_read = json, .node = root, .type = CFG_JSON_ARRAY)
                                       ? root
                                       : EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                    .json_read = json, .object = root, .name = "items");
        for (unsigned int one = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                           .node = items, .type = CFG_JSON_ARRAY)
                                    ? json->node[items].first
                                    : CLI_JSON_NONE;
             one != CLI_JSON_NONE; one = json->node[one].next)
        {
            EMBED_CALL(cli_servers_json_one_internal.item_get, CliServersJsonOneCtx, .json = json, .one = one,
                       .items = items_found);
        }
    }
    CliServerItems *const answered =
        requested ? EMBED_CALL(request_items_alloc, ServersRequestCtx, .items_found = items_found, .owner = args->owner)
                  : NULL;
    g_platform_guard->persistent_buf_release(quick->json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), quick->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&quick->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    g_platform_guard->persistent_buf_release(items_found, g_cli_servers_owner);
    return answered;
}

int cli_servers_signature_read(const CliServersAskCfg *args)
{
    // what the server answers, read into a tree of this call
    CliServersReadState quick_record;
    memor.set(&(MemoriaCfg){.dst = &quick_record, .val = 0, .bytes = sizeof(quick_record)});
    CliServersReadState *const quick = &quick_record;
    CliLsp *const server =
        EMBED_CALL(cli_servers_path_lsp_internal.owner_answering, CliServersPathLspCtx, .path = args->path);
    if (server == NULL)
    {
        return 0;
    }
    EMBED_CALL(cli_servers_read_state_answer_internal.read_state_begin, CliServersReadStateAnswerCtx,
               .read_state = quick);
    int requested = 0;
    const unsigned int root = EMBED_CALL(request_read, ServersRequestCtx, .server = server, .read_state = quick,
                                         .method = "textDocument/signatureHelp", .path = args->path, .line = args->line,
                                         .col = args->col, .added = NULL, .wait = CLI_SERVERS_REQUEST_TIMEOUT_MS,
                                         .requested = &requested, .err_msg = args->err_msg);
    const int written =
        requested && EMBED_CALL(cli_servers_json_out_help_internal.signature_get, CliServersJsonOutHelpCtx,
                                .json = &quick->json, .help = root, .store = args->store);
    g_platform_guard->persistent_buf_release(quick->json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), quick->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&quick->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return written;
}
