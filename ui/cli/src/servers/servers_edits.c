// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_edits.c: a server's workspace edit written as each file's edits. They go in a cell counted to the edit's
// files and edits before the call reads them. An edit of a file that its server gets as a slice is an edit of the file
// that its lines came from. One on a bracket that the slice closes is none
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/develop/servers/servers_internal.h"

// One edit of a workspace edit: the file it changes, its span, the node of its text, and its place among the edits
typedef struct
{
    unsigned int file;
    TextPosition from;
    TextPosition to;
    unsigned int text;
    unsigned int order;
} CliServersEdit;
// The edits of one workspace edit and the paths of its files, `edit_capacity` and `file_capacity` of them in one cell
typedef struct
{
    CliServersEdit *edit;
    unsigned int edits;
    unsigned int edit_capacity;
    char (*edited)[PATH_MAX_LEN];
    unsigned int files;
    unsigned int file_capacity;
} CliServersEditing;
// the max files one workspace edit changes
#define CLI_SERVERS_EDITED 1024u

typedef struct
{
    const Json *json;
    unsigned int edits;
    unsigned int before;
    CliServersEditing *editing;
    const char *path;
    const char *uri;
    unsigned long long length;
    TextPosition one;
    TextPosition other;
    unsigned int edit;
} ServersEditsCtx;
// the edits of an array, TEXT_EDITS at max counted with those before
EMBED_INLINE unsigned int edits_on_count(const ServersEditsCtx *args)
{
    const Json *json = args->json;
    unsigned int count = args->before;
    for (unsigned int one = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                       .node = args->edits, .type = CFG_JSON_ARRAY)
                                ? json->node[args->edits].first
                                : JSON_NONE;
         (one != JSON_NONE) && (count < TEXT_EDITS); one = json->node[one].next)
    {
        count += 1u;
    }
    return count;
}

// the place of the file at `path` among those edited, put after them where it is not among them. `file_capacity` where
// no capacity for it remains
EMBED_INLINE unsigned int edits_file(const ServersEditsCtx *args)
{
    unsigned int file = 0u;
    while ((file < args->editing->files) &&
           (!cellul.eq(&(CatenaFinitaCfg){.src = args->editing->edited[file], .other = args->path, .cap = POOL_BYTES})))
    {
        file += 1u;
    }
    if (file == args->editing->files)
    {
        if (args->editing->files == args->editing->file_capacity)
        {
            return args->editing->file_capacity;
        }
        memor.cpy(&(MemoriaCfg){.dst = args->editing->edited[file],
                                .src = args->path,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u});
        args->editing->files += 1u;
    }
    return file;
}

// the edits of `edits` for the file of `uri`, `length` bytes, put after those stored
static void edits_add(const ServersEditsCtx *args)
{
    const Json *json = args->json;
    const char *uri = args->uri;
    unsigned long long length = args->length;
    unsigned int edits = args->edits;
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = uri, .length = length, .path_out = path))
    {
        return;
    }
    const unsigned int file = EMBED_CALL(edits_file, ServersEditsCtx, .editing = args->editing, .path = path);
    if (file == args->editing->file_capacity)
    {
        return;
    }
    for (unsigned int one = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                       .node = edits, .type = CFG_JSON_ARRAY)
                                ? json->node[edits].first
                                : JSON_NONE;
         (one != JSON_NONE) && (args->editing->edits < args->editing->edit_capacity); one = json->node[one].next)
    {
        const unsigned int range = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = one, .name = "range");
        TextPosition from =
            EMBED_CALL(servers_json_node_otherwise_internal.place, ServersJsonNodeOtherwiseCtx, .json = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = range, .name = "start"));
        TextPosition to =
            EMBED_CALL(servers_json_node_otherwise_internal.place, ServersJsonNodeOtherwiseCtx, .json = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = range, .name = "end"));
        // an edit of a slice is an edit of the file its lines came from, a span's lines located together in both
        char moved[PATH_MAX_LEN];
        const unsigned int rows = (to.line > from.line) ? (to.line - from.line) : 0u;
        const int where = EMBED_CALL(servers_path_line_from_internal.slice_out, ServersPathLineFromCtx, .path = path,
                                     .line_pointer = &from.line, .from_capacity = moved);
        to.line = from.line + rows;
        const unsigned int target =
            (where == 2) ? EMBED_CALL(edits_file, ServersEditsCtx, .editing = args->editing, .path = moved) : file;
        if ((where == 0) || (target == args->editing->file_capacity))
        {
            continue;
        }
        args->editing->edit[args->editing->edits] =
            (CliServersEdit){target, from, to,
                             EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                        .object = one, .name = "newText"),
                             args->editing->edits};
        args->editing->edits += 1u;
    }
}

// two places in the order they are in a text
EMBED_INLINE int edits_position_order(const ServersEditsCtx *args)
{
    if (args->one.line != args->other.line)
    {
        return (args->one.line < args->other.line) ? -1 : 1;
    }
    if (args->one.col < args->other.col)
    {
        return -1;
    }
    if (args->one.col > args->other.col)
    {
        return 1;
    }
    return 0;
}

// two edits by their file, then their span, then the order that the server gave them in
static int edits_order(const void *one, const void *other)
{
    const CliServersEdit *const left = one;
    const CliServersEdit *const right = other;
    if (left->file != right->file)
    {
        return (left->file < right->file) ? -1 : 1;
    }
    const int from = EMBED_CALL(edits_position_order, ServersEditsCtx, .one = left->from, .other = right->from);
    if (from != 0)
    {
        return from;
    }
    const int to = EMBED_CALL(edits_position_order, ServersEditsCtx, .one = left->to, .other = right->to);
    if (to != 0)
    {
        return to;
    }
    return (left->order < right->order) ? -1 : 1;
}

// the capacity that the edits of `edits` for the file of `uri`, `length` bytes, take, counted with that before. That is
// one file. In a file that its server gets as a slice, it is a file more for each edit. Each edit there can be on a
// line of another file
EMBED_INLINE void edits_capacity_count(const ServersEditsCtx *args)
{
    const char *uri = args->uri;
    unsigned long long length = args->length;
    const unsigned int before = args->editing->edit_capacity;
    args->editing->edit_capacity = EMBED_CALL(edits_on_count, ServersEditsCtx, .json = args->json, .edits = args->edits,
                                              .before = args->editing->edit_capacity);
    char path[PATH_MAX_LEN];
    const int sliced =
        EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = uri, .length = length, .path_out = path) &&
        EMBED_CALL(servers_path_lsp_internal.slice, ServersPathLspCtx, .path = path);
    const unsigned int files =
        args->editing->file_capacity + 1u + (sliced ? (args->editing->edit_capacity - before) : 0u);
    args->editing->file_capacity = (files < CLI_SERVERS_EDITED) ? files : CLI_SERVERS_EDITED;
}

// each file's edits of a workspace edit put into `editing`, from its document changes or its changes. Where `editing`
// has no capacity, the call only counts them, and its capacities are the counts after
static void edits_walk(const ServersEditsCtx *args)
{
    const Json *json = args->json;
    const int counting = (args->editing->edit == EMBED_NULL);
    const unsigned int document_changes = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                     .object = args->edit, .name = "documentChanges");
    const unsigned int changes = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = args->edit, .name = "changes");
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = document_changes,
                   .type = CFG_JSON_ARRAY))
    {
        for (unsigned int change = json->node[document_changes].first; change != JSON_NONE;
             change = json->node[change].next)
        {
            unsigned long long length = 0ULL;
            const char *const uri = EMBED_CALL(
                json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                   .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                        .json_read = json, .object = change, .name = "textDocument"),
                                   .name = "uri"),
                .length_pointer = &length);
            const unsigned int edits = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                  .object = change, .name = "edits");
            if ((uri != EMBED_NULL) && counting)
            {
                EMBED_CALL(edits_capacity_count, ServersEditsCtx, .editing = args->editing, .json = json, .uri = uri,
                           .length = length, .edits = edits);
            }
            else if (uri != EMBED_NULL)
            {
                EMBED_CALL(edits_add, ServersEditsCtx, .editing = args->editing, .json = json, .uri = uri,
                           .length = length, .edits = edits);
            }
        }
    }
    else if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = changes,
                        .type = CFG_JSON_OBJECT))
    {
        for (unsigned int change = json->node[changes].first; change != JSON_NONE; change = json->node[change].next)
        {
            const char *const uri = json->text + json->node[change].key;
            if (counting)
            {
                EMBED_CALL(edits_capacity_count, ServersEditsCtx, .editing = args->editing, .json = json, .uri = uri,
                           .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .edits = change);
                continue;
            }
            EMBED_CALL(edits_add, ServersEditsCtx, .editing = args->editing, .json = json, .uri = uri,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .edits = change);
        }
    }
}

void servers_workspace_edit_get(const ServersJsonTreeOutCtx *args)
{
    unsigned int edit = args->edit;
    CliServersEditing editing = {EMBED_NULL, 0u, 0u, EMBED_NULL, 0u, 0u};
    EMBED_CALL(edits_walk, ServersEditsCtx, .editing = &editing, .json = args->json, .edit = edit);
    // the edits, on a boundary of their own, and the paths after them
    const unsigned long long edit_bytes = (unsigned long long)editing.edit_capacity * EMBED_SIZEOF(CliServersEdit);
    char *const cell = g_platform_guard->temporary_buf_alloc(
        edit_bytes + ((unsigned long long)editing.file_capacity * PATH_MAX_LEN) + 1ULL, g_servers_edits_owner);
    if (cell != EMBED_NULL)
    {
        editing.edit = (CliServersEdit *)(void *)cell;
        editing.edited = (char (*)[PATH_MAX_LEN])(void *)(cell + edit_bytes);
        EMBED_CALL(edits_walk, ServersEditsCtx, .editing = &editing, .json = args->json, .edit = edit);
        EMBED_CALL(sort_records, SortRecordsCfg, .base = editing.edit, .count = editing.edits,
                   .size = EMBED_SIZEOF(editing.edit[0]), .order = edits_order);
    }
    mmgr_line_ch(args->out, '[');
    unsigned int at = 0u;
    for (unsigned int file = 0u; file < editing.files; file += 1u)
    {
        mmgr_line_put(args->out, (file > 0u) ? ",{\"path\":" : "{\"path\":");
        EMBED_CALL(servers_path_err_msg_internal.path_write, ServersPathErrMsgCtx, .tree = args->tree,
                   .path = editing.edited[file], .out = args->out);
        mmgr_line_put(args->out, ",\"edits\":[");
        for (unsigned int first = at; (at < editing.edits) && (editing.edit[at].file == file); at += 1u)
        {
            unsigned long long size = 0ULL;
            const char *const text =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                           .node = editing.edit[at].text, .length_pointer = &size);
            const TextEdit one = {editing.edit[at].from, editing.edit[at].to, (text != EMBED_NULL) ? text : "", size};
            mmgr_line_put(args->out, (at > first) ? "," : "");
            EMBED_CALL(text_edits.text_edit_write, EditsCfg, .edit = &one, .out = args->out);
        }
        mmgr_line_put(args->out, "]}");
    }
    mmgr_line_ch(args->out, ']');
    g_platform_guard->buf_release(cell, g_servers_edits_owner);
}
