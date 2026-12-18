// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_findings.c: a checker's findings stored by file, each file's findings by the checkers' ids in order. Also the
// diagnostics of each file whose findings from that checker changed, passed on whole
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/servers/servers_internal.h"

typedef struct
{
    unsigned int pair;
    char *uri;
    char *key;
    const char *key_read;
    const char *uri_read;
    const char *id;
    unsigned int items;
    ServersReadState *found;
} ServersFindingsCtx;
// the path of a pair of the findings, and its URI and key, each into a capacity sized for PATH_MAX_LEN. 1, or 0
// where the pair names no path
EMBED_INLINE int findings_file_get(const ServersFindingsCtx *args)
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
    if ((named == NULL) || (size >= sizeof(path)))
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

// the findings `items` of the checker `id` stored for the file of `key` and `uri`. 1 where they changed. The call reads
// the file's entry into a tree with capacity over for the findings copied in, their key, and an object. It makes that
// object where the store has none. Then it writes the entry into a cell of the max that the tree writes to
EMBED_INLINE int findings_append_run(const ServersFindingsCtx *args)
{
    const char *key = args->key_read;
    const unsigned int place =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &g_servers_checked, .key = key);
    KeyedEntry one = {0};
    if (place != KEYED_NONE)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_servers_checked.page[place / KEYED_PAGE],
                                .offset = (embed_word)(place % KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
    }
    const unsigned long long size = one.used ? one.text_size : 0ULL;
    // the JSON stored read out of its cell into the reader's own cell for this call
    char *const stored =
        one.used ? g_platform_guard->temporary_buf_alloc((size != 0ULL) ? size : 1ULL, g_servers_owner) : NULL;
    if ((stored != NULL) && (size != 0ULL))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = one.cell, .offset = (embed_word)one.text_at, .dst = stored, .bytes = (embed_word)size});
    }
    unsigned int nodes_more = 1u;
    unsigned long long text_more = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES}) + 1ULL;
    EMBED_CALL(json_tree_node_nodes.json_extent, JsonTreeNodeNodesCfg, .json_read = &args->found->json,
               .node = args->items, .nodes_pointer = &nodes_more, .text_u64s = &text_more);
    char quiet[256];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    unsigned int entry = JSON_NONE;
    if (stored != NULL)
    {
        entry = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                           .text = stored, .size = size, .nodes_more = nodes_more, .text_more = text_more,
                           .err_msg = &err_msg, .owner = g_servers_owner);
    }
    else if (!EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = &json,
                         .nodes_max = nodes_more, .text_max = text_more, .owner = g_servers_owner))
    {
        return 0;
    }
    g_platform_guard->buf_release(stored, g_servers_owner);
    entry = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = entry,
                       .type = CFG_JSON_OBJECT)
                ? entry
                : EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = &json, .type = CFG_JSON_OBJECT);
    const unsigned int had = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                        .object = entry, .name = args->id);
    if ((had != JSON_NONE) && EMBED_CALL(json_tree_one.json_same, JsonTreeOneCfg, .json_read = &json,
                                             .one = had, .other_json = &args->found->json, .other = args->items))
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        return 0;
    }
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = &json, .object = entry,
               .name = args->id,
               .value = EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .to = &json,
                                   .from = &args->found->json, .node = args->items));
    EMBED_CALL(json_tree_object_name.json_sort, JsonTreeObjectNameCfg, .json = &json, .object = entry);
    const unsigned long long capacity =
        EMBED_CALL(json_tree_node_out.json_write_capacity, JsonTreeNodeOutCfg, .json_read = &json);
    char *const entry_written = g_platform_guard->temporary_buf_alloc(capacity, g_servers_owner);
    VerbaLinea written = mmgr_line_over(entry_written, capacity);
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &json, .node = entry,
               .out = &written, .indent = 0u, .sorted = 1);
    // The tree holds the findings' extent, their id and an object over what the entry had. Thus it never fills
    if (!json.full && mmgr_line_ok(&written)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        (void)EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = &g_servers_checked,
                         .key = key, .adjacent_value = args->uri_read, .text = written.out, .size_value = written.at);
    }
    g_platform_guard->buf_release(entry_written, g_servers_owner);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return 1;
}

// One call of findings_append as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersFindingsCtx *args;
    int result;
} CliStoresJobFindingsAppend;

// the job of findings_append, run by the thread that holds the claim of the stores
static void findings_append_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobFindingsAppend *const call = (CliStoresJobFindingsAppend *)context;
    call->result = findings_append_run(call->args);
}

EMBED_INLINE int findings_append(const ServersFindingsCtx *args)
{
    CliStoresJobFindingsAppend call = {args, 0};
    servers_stores_run(findings_append_job, &call);
    return call.result;
}

void servers_findings_store(const ServersSizeCtx *args)
{
    // the findings read, a tree of this call
    ServersReadState found_record;
    memor.set(&(MemoriaCfg){.dst = &found_record, .val = 0, .bytes = sizeof(found_record)});
    ServersReadState *const found = &found_record;
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx,
               .read_state = found);
    const unsigned int root = EMBED_CALL(servers_read_state_internal.read, ServersReadStateCtx,
                                         .read_state = found, .text = args->found, .size = args->size);
    const Json *const json = &found->json;
    // the files whose findings changed, in a cell of one place for each file the findings name
    const unsigned int files = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                          .node = root, .type = CFG_JSON_ARRAY)
                                   ? json->node[root].count
                                   : 0u;
    unsigned int *const changed_files =
        (files > 0u) ? g_platform_guard->temporary_buf_alloc((unsigned long long)files * sizeof(unsigned int),
                                                             g_servers_owner)
                     : NULL;
    unsigned int changed = 0u;
    char uri[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    for (unsigned int pair = (changed_files != NULL) ? json->node[root].first : JSON_NONE; pair != JSON_NONE;
         pair = json->node[pair].next)
    {
        const unsigned int items = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                              .json_read = json, .array = pair, .index = 1u);
        if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = items,
                        .type = CFG_JSON_ARRAY) ||
            !EMBED_CALL(findings_file_get, ServersFindingsCtx, .found = found, .pair = pair, .uri = uri, .key = key))
        {
            continue;
        }
        const int put = EMBED_CALL(findings_append, ServersFindingsCtx, .found = found, .key_read = key,
                                   .uri_read = uri, .id = args->id, .items = items);
        if (put || args->always)
        {
            changed_files[changed] = pair;
            changed += 1u;
        }
    }
    for (unsigned int at = 0u; at < changed; at += 1u)
    {
        // a pair goes in the list only where its file read above. Thus the file reads again
        if (/* GCOVR_EXCL_BR_WITHOUT_HIT: 1/2 */ EMBED_CALL(findings_file_get, ServersFindingsCtx, .found = found,
                                                            .pair = changed_files[at], .uri = uri, .key = key))
        {
            EMBED_CALL(servers_sink_key_internal.emit_file, ServersSinkKeyCtx, .key = key, .uri = uri,
                       .sink = args->sink);
        }
    }
    g_platform_guard->buf_release(changed_files, g_servers_owner);
    g_platform_guard->buf_release(found->json.node, mmgr_owner_of_buf(platform_pool_series(), found->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&found->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}
