// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_paths.c: the calls of servers_paths.h, with the steps that only they take
#include "servers_paths.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/container/container.h"
#include "../../../../includes/develop/servers/lsp.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/overseer.h"
#include "../../../../includes/program/machine/settings.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/keyed.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../builds/builds.h"
#include "../builds/compile_db.h"
#include "../code/python_paths.h"
#include "../code/schema.h"
#include "../machine/trust.h"
#include "../toolchains/checkers.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "embed_types.h"
#include "servers_changed.h"
#include "servers_checkers.h"
#include "servers_launch.h"
#include "servers_messages.h"
#include "servers_plugin_list.h"

void servers_id_get(const ServersPathLanguageCtx *args)
{
    const char *const dot =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .byte = '.');
    const char *const slash =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .byte = '/');
    const char *const back =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .byte = '\\');
    const int named =
        (dot != EMBED_NULL) && ((slash == EMBED_NULL) || (dot > slash)) && ((back == EMBED_NULL) || (dot > back));
    char extension[32] = {0};
    if (named)
    {
        (void)EMBED_CALL(text_out_capacity.lowered_into, TextOutCapacityCfg, .out_capacity = extension,
                         .capacity = EMBED_SIZEOF(extension), .text = dot + 1);
    }
    VerbaLinea line = {args->id_out, NAME_MAX_LEN, 0ULL};
    for (unsigned int at = 0u; at < args->spec_read->ids; at += 1u)
    {
        if (cellul.eq(
                &(CatenaFinitaCfg){.src = args->spec_read->id_extension[at], .other = extension, .cap = POOL_BYTES}))
        {
            mmgr_line_put(&line, args->spec_read->id_name[at]);
            (void)mmgr_line_finish(&line);
            return;
        }
    }
    mmgr_line_put(&line, args->language);
    (void)mmgr_line_finish(&line);
}

unsigned long long servers_hash_get(const ServersReadStateCtx *args)
{
    unsigned long long hash = 14695981039346656037ULL;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        hash = (hash ^ (unsigned char)args->text[at]) * 1099511628211ULL;
    }
    return hash;
}

void servers_uri_get(const ServersPathUriCtx *args)
{
    const char *path = args->path;
    char *uri = args->uri_out;
    EMBED_CALL(lsp_capacity_path.uri_get, LspCapacityPathCfg, .path = path, .uri_out = uri, .capacity = PATH_MAX_LEN);
}

void servers_key_get(const ServersPathKeyCtx *args)
{
    char *key = args->key_out;
    char uri[PATH_MAX_LEN];
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = args->path, .uri_out = uri);
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .key = key);
}

void servers_tree_path(const ServersPathErrMsgCtx *args)
{
    char full_path[PATH_MAX_LEN];
    char full_tree[PATH_MAX_LEN];
    if ((args->tree == EMBED_NULL) || (args->tree[0] == '\0'))
    {
        mmgr_line_put(args->out, args->path);
        return;
    }
    const char *const integer = EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                           .path = args->path, .full = full_path, .capacity = EMBED_SIZEOF(full_path))
                                    ? full_path
                                    : args->path;
    const char *const top = EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = args->tree,
                                       .full = full_tree, .capacity = EMBED_SIZEOF(full_tree))
                                ? full_tree
                                : args->tree;
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = top, .cap = POOL_BYTES});
    const int under =
        EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = integer, .other_pointer = top, .size = length) &&
        ((integer[length] == '\0') || (integer[length] == '/') || (integer[length] == '\\'));
    // a file of a folder mounted beside the tree goes by its mount's name
    const Mounts mounts = capacity_names_internal.mounts();
    int mounted = 0;
    for (unsigned int at = 0u; !under && !mounted && (at < mounts.count); at += 1u)
    {
        // each mount read out of the process's cell
        Mount mount;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = mounts.cell,
                                                                     .offset = (embed_word)at * EMBED_SIZEOF(Mount),
                                                                     .dst = &mount,
                                                                     .bytes = EMBED_SIZEOF(mount)});
        const embed_word base = cellul.len(&(CatenaFinitaCfg){.src = mount.path, .cap = PATH_MAX_LEN});
        mounted =
            EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = integer, .other_pointer = mount.path, .size = base) &&
            ((integer[base] == '\0') || (integer[base] == '/') || (integer[base] == '\\'));
    }
    if (!under && !mounted)
    {
        mmgr_line_put(args->out, integer);
        return;
    }
    char relative[PATH_MAX_LEN];
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = top, .path = integer, .relative_out = relative);
    mmgr_line_put(args->out, relative);
}

// the path of a pair of the findings, and its URI and key, each into a capacity sized for PATH_MAX_LEN. 1, or 0
// where the pair names no path
int servers_findings_file_get(const ServersFindingsCtx *args)
{
    char *uri = args->uri;
    char *key = args->key;
    unsigned long long size = 0ULL;
    const char *const named =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &args->found->json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                      .json_read = &args->found->json, .array = args->pair, .index = 0u),
                   .length_pointer = &size);
    char path[PATH_MAX_LEN];
    if ((named == EMBED_NULL) || (size >= EMBED_SIZEOF(path)))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = path, .src = named, .bytes = (embed_word)size});
    path[size] = '\0';
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = path, .uri_out = uri);
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .key = key);
    return 1;
}

void servers_reread_open(const ServersServerCommandCtx *args)
{
    unsigned long long size = 0ULL;
    char *const open =
        EMBED_CALL(lsp_size.open_uris_alloc, LspSizeCfg, .lsp = args->server, .size = &size, .owner = g_servers_owner);
    for (unsigned long long at = 0ULL; (open != EMBED_NULL) && (at < size);
         at += cellul.len(&(CatenaFinitaCfg){.src = open + at, .cap = POOL_BYTES}) + 1u)
    {
        const char *const uri = open + at;
        char path[PATH_MAX_LEN];
        if (!EMBED_CALL(servers_uri_internal.check_open, ServersUriCtx, .uri = uri) &&
            EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = uri,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .path_out = path))
        {
            char quiet[256];
            VerbaLinea ignored = {quiet, EMBED_SIZEOF(quiet), 0ULL};
            (void)EMBED_CALL(lsp_err_msg_text.read_again, LspErrMsgTextCfg, .lsp = args->server, .path = path,
                             .err_msg = &ignored);
        }
    }
    g_platform_guard->buf_release(open, g_servers_owner);
}
