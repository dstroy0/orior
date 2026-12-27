// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// json_taken.c: a JSON tree in a cell of its own, sized to the text that the call reads it from. The call counts its
// tokens before the read. The nodes and texts are one cell, and the tokens a cell given back as the read ends
#include "embed_types.h"
#include "json_tree.h"

#include "../../base/pool/pool.h"
#include "../messages/messages.h"
#include "../text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

typedef struct
{
    Json *json;
    unsigned int nodes_max;
    unsigned long long text_max;
    const CellOwner *owner;
    const char *text;
    unsigned long long size;
    unsigned int nodes_more;
    unsigned long long text_more;
    VerbaLinea *err_msg;
} JsonTakenCtx;

unsigned int json_tree_json_tokens_count(const JsonTreeTextCfg *args)
{
    // a text far below what an embed_word counts
    return cfg_json_tokens_counted(args->text, (embed_word)args->size);
}

// the tree's capacity reserved as json_tree_json_reserve says, its cell taken for `owner` from the temporary tier
EMBED_INLINE int json_reserved_in(const JsonTakenCtx *args)
{
    Json *json = args->json;
    unsigned int nodes_max = args->nodes_max;
    unsigned long long text_max = args->text_max;
    const unsigned long long nodes_bytes = (unsigned long long)nodes_max * EMBED_SIZEOF(JsonTreeJsonNode);
    const unsigned long long bytes = nodes_bytes + text_max + 1ULL;
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (cell != EMBED_NULL)
    {
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json,
                   .node_json_node_pointer = (JsonTreeJsonNode *)cell, .nodes_max = nodes_max,
                   .text_out = (char *)(cell + nodes_bytes), .text_max = text_max + 1ULL);
    }
    else
    {
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json,
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    }
    return cell != EMBED_NULL;
}

int json_tree_json_reserve(const JsonTreeNodesMaxCfg *args)
{
    return EMBED_CALL(json_reserved_in, JsonTakenCtx, .json = args->json, .nodes_max = args->nodes_max,
                      .text_max = args->text_max, .owner = args->owner);
}

int json_tree_json_stored(const JsonTreeStoredCfg *args)
{
    const Json *const json = args->json_read;
    const unsigned long long nodes_bytes = (unsigned long long)json->nodes * EMBED_SIZEOF(JsonTreeJsonNode);
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(nodes_bytes + json->used + 1ULL, args->owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    if (json->nodes > 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = json->node, .bytes = nodes_bytes});
    }
    if (json->used > 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = nodes_bytes, .src = json->text, .bytes = json->used});
    }
    const char zero = '\0';
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = nodes_bytes + json->used, .src = &zero, .bytes = 1ULL});
    json_stored_release(&(JsonStoredCfg){.stored = args->stored});
    *args->stored = (JsonStored){cell, args->owner, json->nodes, json->used};
    return 1;
}

int json_tree_json_pinned(const JsonTreeStoredCfg *args)
{
    const JsonStored *const stored = args->stored_read;
    if ((stored->cell == EMBED_NULL) ||
        !EMBED_CALL(json_reserved_in, JsonTakenCtx, .json = args->json, .nodes_max = stored->nodes,
                    .text_max = stored->used, .owner = stored->owner))
    {
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = args->json,
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        return 0;
    }
    const unsigned long long nodes_bytes = (unsigned long long)stored->nodes * EMBED_SIZEOF(JsonTreeJsonNode);
    if (stored->nodes > 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = stored->cell, .offset = 0ULL, .dst = args->json->node, .bytes = nodes_bytes});
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = stored->cell, .offset = nodes_bytes, .dst = args->json->text, .bytes = stored->used + 1ULL});
    args->json->nodes = stored->nodes;
    args->json->used = stored->used;
    return 1;
}

void json_stored_release(const JsonStoredCfg *args)
{
    if (args->stored->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->stored->cell, args->stored->owner);
    }
    args->stored->cell = EMBED_NULL;
    args->stored->nodes = 0u;
    args->stored->used = 0ULL;
}

int json_tree_json_capacity(const JsonTreeNodesCfg *args)
{
    const int fits = (((unsigned long long)args->json->nodes + args->nodes) <= args->json->nodes_max) &&
                     ((args->json->used + args->text_u64) <= args->json->text_max);
    args->json->full = args->json->full || !fits;
    return fits;
}

void json_tree_json_clear(const JsonTreeCfg *args)
{
    args->json->nodes = 0u;
    args->json->used = 0ULL;
    args->json->full = 0;
}

// the tree read as json_tree_json_alloc reads it, its own cell taken as json_reserved_in takes it
EMBED_INLINE unsigned int json_alloc_in(const JsonTakenCtx *args)
{
    Json *json = args->json;
    const char *text = args->text;
    unsigned long long size = args->size;
    VerbaLinea *err_msg = args->err_msg;
    // the tree begun empty before any take: a take refused leaves a tree with no cell for its holder to give back
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int tokens_max =
        EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = text, .size = size) + 1u;
    CfgJsonToken *const tokens =
        g_platform_guard->temporary_buf_alloc((unsigned long long)tokens_max * EMBED_SIZEOF(CfgJsonToken), args->owner);
    if ((tokens == EMBED_NULL) ||
        !EMBED_CALL(json_reserved_in, JsonTakenCtx, .json = json, .nodes_max = tokens_max + args->nodes_more,
                    .text_max = size + args->text_more, .owner = args->owner))
    {
        g_platform_guard->buf_release(tokens, args->owner);
        mmgr_line_put(err_msg, command_line_message("json-taken.not-enough-memory-read"));
        return JSON_NONE;
    }
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg, .json = json, .text = text,
                   .size = size, .tokens = tokens, .tokens_max = tokens_max, .err_msg = err_msg);
    g_platform_guard->buf_release(tokens, args->owner);
    return root;
}

unsigned int json_tree_json_alloc(const JsonTreeTextSizeErrMsgCfg *args)
{
    return EMBED_CALL(json_alloc_in, JsonTakenCtx, .json = args->json, .text = args->text, .size = args->size,
                      .nodes_more = args->nodes_more, .text_more = args->text_more, .err_msg = args->err_msg,
                      .owner = args->owner);
}

void json_tree_json_extent(const JsonTreeNodeNodesCfg *args)
{
    unsigned int *nodes = args->nodes_pointer;
    unsigned long long *text = args->text_u64s;
    if ((args->node == JSON_NONE) || (args->node >= args->json_read->nodes))
    {
        return;
    }
    const JsonTreeJsonNode *const one = &args->json_read->node[args->node];
    *nodes += 1u;
    *text += ((one->type == CFG_JSON_STRING) || (one->type == CFG_JSON_NUMBER)) ? (one->length + 1ULL) : 0ULL;
    for (unsigned int child = one->first; (child != JSON_NONE) && (child < args->json_read->nodes);
         child = args->json_read->node[child].next)
    {
        // the call stores a member's key again where it copies the member
        *text += (one->type == CFG_JSON_OBJECT)
                     ? (cellul.len(&(CatenaFinitaCfg){.src = args->json_read->text + args->json_read->node[child].key,
                                                      .cap = POOL_BYTES}) +
                        1ULL)
                     : 0ULL;
        EMBED_CALL(json_tree_node_nodes.json_extent, JsonTreeNodeNodesCfg, .json_read = args->json_read, .node = child,
                   .nodes_pointer = nodes, .text_u64s = text);
    }
}

unsigned int json_tree_json_file_alloc(const JsonTreeErrMsgCfg *args)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->path,
                                                  .size_pointer = &size, .owner = g_text_owner);
    if (bytes == EMBED_NULL)
    {
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = args->json,
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        command_line_message_put(&(MessageCfg){.id = "pages.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return JSON_NONE;
    }
    // the tree stores its texts of its own, and the call lets the file go as the read ends
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = args->json,
                   .text = (const char *)bytes, .size = size, .nodes_more = args->nodes_more,
                   .text_more = args->text_more, .err_msg = args->err_msg, .owner = args->owner);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_text_owner);
    return root;
}
