// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_request.c: what the server of a file answers about a place in it. It answers a hover, the definitions, and
// the completions, with orior's own reading of a build file or JSON first. It answers every usage of a symbol, with its
// line's text read from its file once. It also answers whether the symbol takes a rename, the edits that rename it, and
// the signature of the call that the cursor is in.
//
// An answer asked for while no server has the file open is none. A usage, a rename and what it would change differ:
// they report that there is no server to query.
//
// The editor asks the tree alone about a file that its server gets as slices. Its definition, references and renames
// are the tree's (code/cli_references.c). Its completions are the names that the tree has in effect at the place
// (symbols_complete.c). What the tree does not answer is none.
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../builds/builds.h"
#include "../code/schema.h"

#include "../../../../includes/text/text.h"

typedef struct
{
    const char *path;
    VerbaLinea *err_msg;
    Lsp *server;
    ServersReadState *read_state;
    const char *method;
    unsigned int line;
    unsigned int col;
    const char *added;
    unsigned long long wait;
    int *requested;
    VerbaLinea *out;
    unsigned int one;
    char *path_out;
    TextPosition *from;
    TextPosition *to;
    unsigned int all;
    const char *file;
    unsigned long long size;
    unsigned int *at;
    unsigned long long *start;
    const CellOwner *owner;
    Completions *items_found;
} ServersRequestCtx;
// `method` sent to `server` about `line`, `col` of `path`, `added` after the place, the answer read into `read_state`:
// its root, or JSON_NONE with why given, where `requested` is 0
EMBED_INLINE unsigned int request_read(const ServersRequestCtx *args)
{
    Lsp *server = args->server;
    ServersReadState *read_state = args->read_state;
    const char *method = args->method;
    const char *path = args->path;
    unsigned int line = args->line;
    unsigned int col = args->col;
    const char *added = args->added;
    unsigned long long wait = args->wait;
    int *requested = args->requested;
    VerbaLinea *err_msg = args->err_msg;
    LspAnswer answer;
    *requested =
        EMBED_CALL(servers_path_internal.request_at, ServersPathCtx, .server = server, .method = method, .path = path,
                   .line = line, .col = col, .added = added, .wait = wait, .answer = &answer, .err_msg = err_msg);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
    return *requested ? EMBED_CALL(servers_read_state_answer_internal.answer_read, ServersReadStateAnswerCtx,
                                   .read_state = read_state, .answer = &answer)
                      : JSON_NONE;
}

int servers_hover(const ServersPathOutCfg *args)
{
    // what the server answers, read into a tree of this call
    ServersReadState quick_record;
    memor.set(&(MemoriaCfg){.dst = &quick_record, .val = 0, .bytes = EMBED_SIZEOF(quick_record)});
    ServersReadState *const quick = &quick_record;
    Lsp *const server = EMBED_CALL(servers_path_lsp_internal.owner_answering, ServersPathLspCtx, .path = args->path);
    if (server == EMBED_NULL)
    {
        return 1;
    }
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx, .read_state = quick);
    int requested = 0;
    const unsigned int root = EMBED_CALL(request_read, ServersRequestCtx, .server = server, .read_state = quick,
                                         .method = "textDocument/hover", .path = args->path, .line = args->line,
                                         .col = args->col, .added = EMBED_NULL, .wait = SERVERS_REQUEST_TIMEOUT_MS,
                                         .requested = &requested, .err_msg = args->err_msg);
    if (requested)
    {
        const unsigned long long capacity =
            EMBED_CALL(json_tree_node_out.json_write_capacity, JsonTreeNodeOutCfg, .json_read = &quick->json);
        char *const displayed = g_platform_guard->temporary_buf_alloc(capacity, g_servers_owner);
        VerbaLinea markdown = mmgr_line_over(displayed, capacity);
        EMBED_CALL(servers_json_out_internal.markdown_get, ServersJsonOutCtx, .json = &quick->json,
                   .contents = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &quick->json,
                                          .object = root, .name = "contents"),
                   .out = &markdown);
        const unsigned long long size = mmgr_line_ok(&markdown) ? markdown.at : 0ULL;
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = (size > 0ULL) ? displayed : "", .size = size,
                   .from_u64s = &from, .to_u64s = &to);
        if (to > from)
        {
            mmgr_line_put_n(args->out, displayed, size);
        }
        g_platform_guard->buf_release(displayed, g_servers_owner);
    }
    g_platform_guard->buf_release(quick->json.node, mmgr_owner_of_buf(platform_pool_series(), quick->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&quick->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return requested;
}

// the completions read into one cell of `owner`, each text ended by a 0: the cell, or EMBED_NULL where the cells cannot
// meet it
EMBED_INLINE ServerItems *request_items_alloc(const ServersRequestCtx *args)
{
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; at < args->items_found->count; at += 1u)
    {
        const Completion *const one = &args->items_found->item[at];
        bytes += (unsigned long long)one->label_size + one->detail_size + one->insert_size + 3ULL +
                 cellul.len(&(CatenaFinitaCfg){.src = one->type, .cap = POOL_BYTES}) + 1ULL;
    }
    ServerItems *const items = g_platform_guard->temporary_buf_alloc(
        EMBED_SIZEOF(*items) + (args->items_found->count * EMBED_SIZEOF(ServerItem)) + bytes, args->owner);
    if (items == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    items->count = args->items_found->count;
    items->item = (ServerItem *)(void *)(items + 1);
    char *text = (char *)(void *)(items->item + args->items_found->count);
    for (unsigned int at = 0u; at < args->items_found->count; at += 1u)
    {
        const Completion *const one = &args->items_found->item[at];
        ServerItem *const item = &items->item[at];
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
        const unsigned long long type = cellul.len(&(CatenaFinitaCfg){.src = one->type, .cap = POOL_BYTES}) + 1ULL;
        item->type = text;
        memor.cpy(&(MemoriaCfg){.dst = text, .src = one->type, .bytes = type});
        text += type;
    }
    return items;
}

// a name that the tree completes a word with, put among the completions as what it is. A type that the tree names keeps
// one of the fixed words below, and `word` stands for one that it does not name. The words are static, because an item
// saves its type by pointer
static void request_tree_item(const DeclaredCfg *args)
{
    // Explicit cast reads the context as the completions of the ask
    Completions *const items_found = (Completions *)args->context;
    const char *type = args->type;
    static const char *const s_types[8] = {"function", "constant", "class",     "method",
                                           "module",   "variable", "parameter", "local"};
    const char *named = "word";
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        named =
            cellul.eq(&(CatenaFinitaCfg){.src = type, .other = s_types[at], .cap = POOL_BYTES}) ? s_types[at] : named;
    }
    (void)EMBED_CALL(edits_items.completion_append, EditsItemsCfg, .items = items_found, .label = args->name,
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
    ServersTree servers_tree;
    servers_tree_read(&servers_tree);
    const char *const tree = servers_tree.checked_root;
    char own[PATH_MAX_LEN];
    VerbaLinea own_line = {own, EMBED_SIZEOF(own), 0ULL};
    EMBED_CALL(servers_path_err_msg_internal.tree_path, ServersPathErrMsgCtx, .tree = tree, .path = path,
               .out = &own_line);
    unsigned long long size = 0ULL;
    char *const text = (mmgr_line_finish(&own_line) != 0ULL)
                           ? EMBED_CALL(servers_path_size_type_internal.text_alloc, ServersPathSizeTypeCtx,
                                        .path = path, .size_pointer = &size)
                           : EMBED_NULL;
    char quiet[256];
    VerbaLinea err_msg = {quiet, EMBED_SIZEOF(quiet), 0ULL};
    if (text != EMBED_NULL)
    {
        (void)EMBED_CALL(symbols_path_text_size.complete, SymbolsPathTextSizeCfg, .path = own, .text = text,
                         .size = size, .line = line, .col = col, .each_declared = request_tree_item,
                         .context = args->items_found, .err_msg = &err_msg);
    }
    g_platform_guard->buf_release(text, g_servers_owner);
}

ServerItems *servers_items_alloc(const ServersAskCfg *args)
{
    // what the server answers, read into a tree of this call
    ServersReadState quick_record;
    memor.set(&(MemoriaCfg){.dst = &quick_record, .val = 0, .bytes = EMBED_SIZEOF(quick_record)});
    ServersReadState *const quick = &quick_record;
    // the completions that the ask gathers, a cell of the temporary tier of this call
    Completions *const items_found = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*items_found), g_servers_owner);
    if (items_found == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const char *path = args->path;
    unsigned int line = args->line;
    unsigned int col = args->col;
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx, .read_state = quick);
    EMBED_CALL(edits_items.completions_begin, EditsItemsCfg, .items = items_found);
    // the tree completes a file that its server gets as a slice
    if (EMBED_CALL(servers_path_lsp_internal.slice, ServersPathLspCtx, .path = path))
    {
        EMBED_CALL(request_tree_complete, ServersRequestCtx, .items_found = items_found, .path = path, .line = line,
                   .col = col);
    }
    if (EMBED_CALL(servers_path_size_root_sink_internal.own_reads, ServersPathSizeRootSinkCtx, .path = path))
    {
        ServersTree servers_tree;
        servers_tree_read(&servers_tree);
        const char *const root = servers_tree.checked_root;
        unsigned long long size = 0ULL;
        char *const text = (root[0] != '\0') ? EMBED_CALL(servers_path_size_type_internal.text_alloc,
                                                          ServersPathSizeTypeCtx, .path = path, .size_pointer = &size)
                                             : EMBED_NULL;
        if ((text != EMBED_NULL) && (EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = path) != 0u))
        {
            EMBED_CALL(cli_builds_path.build_complete, CliBuildsPathCfg, .root = root, .path = path, .text = text,
                       .size = size, .line = line, .col = col, .items = items_found);
        }
        else if (text != EMBED_NULL)
        {
            EMBED_CALL(cli_schema_line.complete, CliSchemaLineCfg, .path = path, .text = text, .size = size,
                       .line = line, .col = col, .items = items_found);
        }
        g_platform_guard->buf_release(text, g_servers_owner);
    }
    Lsp *const server = EMBED_CALL(servers_path_lsp_internal.owner_answering, ServersPathLspCtx, .path = path);
    int requested = 1;
    if (server != EMBED_NULL)
    {
        const unsigned long long before = args->err_msg->at;
        const unsigned int root = EMBED_CALL(
            request_read, ServersRequestCtx, .server = server, .read_state = quick, .method = "textDocument/completion",
            .path = path, .line = line, .col = col, .added = "\"context\":{\"triggerKind\":1}",
            .wait = SERVERS_REQUEST_TIMEOUT_MS, .requested = &requested, .err_msg = args->err_msg);
        if (!requested && (items_found->count > 0u))
        {
            args->err_msg->at = before;
            requested = 1;
        }
        const Json *const json = &quick->json;
        const unsigned int items = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                              .node = root, .type = CFG_JSON_ARRAY)
                                       ? root
                                       : EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                    .object = root, .name = "items");
        for (unsigned int one = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                           .node = items, .type = CFG_JSON_ARRAY)
                                    ? json->node[items].first
                                    : JSON_NONE;
             one != JSON_NONE; one = json->node[one].next)
        {
            EMBED_CALL(servers_json_one_internal.item_get, ServersJsonOneCtx, .json = json, .one = one,
                       .items = items_found);
        }
    }
    ServerItems *const answered =
        requested ? EMBED_CALL(request_items_alloc, ServersRequestCtx, .items_found = items_found, .owner = args->owner)
                  : EMBED_NULL;
    g_platform_guard->buf_release(quick->json.node, mmgr_owner_of_buf(platform_pool_series(), quick->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&quick->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(items_found, g_servers_owner);
    return answered;
}

int servers_signature_read(const ServersAskCfg *args)
{
    // what the server answers, read into a tree of this call
    ServersReadState quick_record;
    memor.set(&(MemoriaCfg){.dst = &quick_record, .val = 0, .bytes = EMBED_SIZEOF(quick_record)});
    ServersReadState *const quick = &quick_record;
    Lsp *const server = EMBED_CALL(servers_path_lsp_internal.owner_answering, ServersPathLspCtx, .path = args->path);
    if (server == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx, .read_state = quick);
    int requested = 0;
    const unsigned int root = EMBED_CALL(request_read, ServersRequestCtx, .server = server, .read_state = quick,
                                         .method = "textDocument/signatureHelp", .path = args->path, .line = args->line,
                                         .col = args->col, .added = EMBED_NULL, .wait = SERVERS_REQUEST_TIMEOUT_MS,
                                         .requested = &requested, .err_msg = args->err_msg);
    const int written = requested && EMBED_CALL(servers_json_out_help_internal.signature_get, ServersJsonOutHelpCtx,
                                                .json = &quick->json, .help = root, .store = args->store);
    g_platform_guard->buf_release(quick->json.node, mmgr_owner_of_buf(platform_pool_series(), quick->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&quick->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return written;
}
