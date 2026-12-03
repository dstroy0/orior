// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// deploy_there.c: the hashes of the files a place has, and of those last sent there as the record stored in orior's
// own folder has them
#include "../command_line/callback_cfg.h"
#include "../command_line/pool.h"
#include "../messages/messages.h"
#include "../text/digest.h"
#include "../text/sort.h"
#include "../text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "deploy_internal.h"
#include "memoria_operor/memoria_operor.h"

CliDeployWork *cli_deploy_work_taken(void)
{
    // the work lives for one send: a cell of the temporary tier, every place and count of it 0
    CliDeployWork *const work = g_platform_guard->temporary_buf_alloc(sizeof(*work), g_cli_deploy_owner);
    if (work != NULL)
    {
        memor.set(&(MemoriaCfg){.dst = work, .val = 0, .bytes = sizeof(*work)});
    }
    return work;
}

void cli_deploy_work_released(CliDeployWork *work)
{
    if (work != NULL)
    {
        cli_deploy_there_free(work);
        g_platform_guard->persistent_buf_release((void *)work->releases, g_cli_deploy_owner);
        platform_text_ended(&work->releases_listing);
    }
    g_platform_guard->persistent_buf_release(work, g_cli_deploy_owner);
}

// One folder of a place hashed: its path under the place's folder, and the work of the send
typedef struct
{
    const char *folder;
    CliDeployWork *work;
} CliDeployThereWalking;

void cli_deploy_there_free(CliDeployWork *work)
{
    work->there = NULL;
    work->there_count = 0u;
    work->last = NULL;
    work->last_count = 0u;
    work->pairs = NULL;
    work->pool.used = 0ULL;
    work->pool.refused = 0;
    platform_text_ended(&work->listing);
    g_platform_guard->persistent_buf_release(work->record.node,
                                             mmgr_owner_of_buf(platform_pool_series(), work->record.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&work->record),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

typedef struct
{
    const char *path;
    const char *hash;
    CliDeployRun *run;
    struct CliDeployWork *work;
} DeployThereCtx;
// a file's path and hash stored before the pairs stored already
EMBED_INLINE void there_pair_append(const DeployThereCtx *args)
{
    CliDeployPairNode *const node = EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work,
                                               .run = args->run, .pool = &args->work->pool, .size = sizeof(*node));
    if (node != NULL)
    {
        node->pair = (CliDeployPair){args->path, args->hash};
        node->before = args->work->pairs;
        args->work->pairs = node;
        args->work->there_count += 1u;
    }
}

// two pairs in the order of their paths
static int there_order(const void *one, const void *other)
{
    return EMBED_CALL(cli_deploy_left_internal.order, CliDeployLeftCtx, .left = ((const CliDeployPair *)one)->path,
                      .right = ((const CliDeployPair *)other)->path);
}

// the text beside `path` among `count` sorted pairs, NULL where it is not among them
const char *cli_deploy_find(const CliDeployCountCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = EMBED_CALL(cli_deploy_left_internal.order, CliDeployLeftCtx, .work = args->work,
                                     .run = args->run, .left = args->pairs[middle].path, .right = args->path);
        if (order == 0)
        {
            return args->pairs[middle].text;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return NULL;
}

// the hash the run sends `path` with, NULL where it does not send it
const char *cli_deploy_ours(const CliDeployCountCtx *args)
{
    const CliDeployRun *const run = args->run;
    unsigned int low = 0u;
    unsigned int high = run->sents;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = EMBED_CALL(cli_deploy_left_internal.order, CliDeployLeftCtx, .work = args->work,
                                     .run = args->run, .left = run->sent[middle].path, .right = args->path);
        if (order == 0)
        {
            return run->sent[middle].hash;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return NULL;
}

// the file of the record of the hashes that the run's deployment last sent to the place at `index`, into `path`. It has
// room for CLI_PATH_MAX_LEN. 1, or 0 where the call does not know orior's own folder
int cli_deploy_record_path(const CliDeployIndexPathCtx *args)
{
    const CliDeployRun *const run = args->run;
    char home[CLI_PATH_MAX_LEN];
    char key[(3u * CLI_PATH_MAX_LEN) + 8u];
    VerbaLinea key_line = {key, sizeof(key), 0ULL};
    mmgr_line_put(&key_line, run->root);
    // the root's separators as the system writes them
    EMBED_CALL(cli_text_size_from.swap, CliTextSizeFromCfg, .text_out = key, .size = key_line.at, .from = '/',
               .to = g_cli_system_facts.path_separator);
    mmgr_line_ch(&key_line, '\n');
    mmgr_line_put(&key_line, run->deployment.name);
    mmgr_line_ch(&key_line, '\n');
    EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
               .place = &run->place[args->index], .out = &key_line);
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = home) || !mmgr_line_ok(&key_line))
    {
        return 0;
    }
    char digest[65];
    VerbaLinea digest_line = {digest, sizeof(digest), 0ULL};
    EMBED_CALL(cli_digest_bytes.sha256_text, CliDigestBytesCfg, .bytes = key, .size = key_line.at,
               .text = &digest_line);
    VerbaLinea line = {args->path_out, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, home);
    mmgr_line_put(&line, "/deployed/");
    mmgr_line_put_n(&line, digest, 16u);
    mmgr_line_put(&line, ".json");
    return mmgr_line_finish(&line) != 0ULL;
}

// the record of the hashes last sent to the place at `index`, read into args->work->last, and placed in the place's
// pool at its count. None where it is not there, or reads as no object of texts
void cli_deploy_last_read(const CliDeployErrMsgIndexCtx *args)
{
    args->work->last = NULL;
    args->work->last_count = 0u;
    g_platform_guard->persistent_buf_release(args->work->record.node,
                                             mmgr_owner_of_buf(platform_pool_series(), args->work->record.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&args->work->record),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char path[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea none = {why, sizeof(why), 0ULL};
    const unsigned int top = EMBED_CALL(cli_deploy_index_path_internal.record_path, CliDeployIndexPathCtx,
                                        .work = args->work, .run = args->run, .index = args->index, .path_out = path)
                                 ? EMBED_CALL(cli_json_tree_err_msg.json_file_alloc, CliJsonTreeErrMsgCfg,
                                              .json = &args->work->record, .path = path, .nodes_more = 0u,
                                              .text_more = 0ULL, .err_msg = &none, .owner = g_cli_deploy_owner)
                                 : CLI_JSON_NONE;
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &args->work->record,
                    .node = top, .type = CFG_JSON_OBJECT))
    {
        return;
    }
    unsigned int members = 0u;
    for (unsigned int member = args->work->record.node[top].first; member != CLI_JSON_NONE;
         member = args->work->record.node[member].next)
    {
        if (EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                       .json_read = &args->work->record, .node = member, .length_pointer = NULL) == NULL)
        {
            return;
        }
        members += 1u;
    }
    CliDeployPair *const last =
        (members > 0u)
            ? EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                         .pool = &args->work->pool, .size = (unsigned long long)members * sizeof(last[0]))
            : NULL;
    if (last == NULL)
    {
        return;
    }
    unsigned int at = 0u;
    for (unsigned int member = args->work->record.node[top].first; member != CLI_JSON_NONE;
         member = args->work->record.node[member].next)
    {
        last[at] =
            (CliDeployPair){args->work->record.text + args->work->record.node[member].key,
                            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                       .json_read = &args->work->record, .node = member, .length_pointer = NULL)};
        at += 1u;
    }
    EMBED_CALL(cli_sort, CliSortCfg, .base = last, .count = members, .size = sizeof(last[0]), .order = there_order);
    args->work->last = last;
    args->work->last_count = members;
}

// one entry of a folder of this machine hashed: a folder read in turn, a file's bytes hashed
static void there_walk(const CliEachNameIsFolderCfg *args)
{
    // Explicit cast reads the context as the folder that the walk hashes and its work
    const CliDeployThereWalking *const walking = (const CliDeployThereWalking *)args->context;
    CliDeployWork *const work = walking->work;
    const char *const folder = walking->folder;
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea path_line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&path_line, folder);
    mmgr_line_put(&path_line, (folder[0] != '\0') ? "/" : "");
    mmgr_line_put(&path_line, args->name);
    // the path ends here, and the call writes the whole path from it
    const unsigned long long ended = mmgr_line_finish(&path_line);
    char full[(2u * CLI_PATH_MAX_LEN) + 2u];
    VerbaLinea full_line = {full, sizeof(full), 0ULL};
    mmgr_line_put(&full_line, work->walk_top);
    mmgr_line_ch(&full_line, '/');
    mmgr_line_put(&full_line, (ended != 0ULL) ? path : "");
    if ((ended == 0ULL) || (mmgr_line_finish(&full_line) == 0ULL))
    {
        work->walk_full = 1;
        return;
    }
    if (args->is_folder)
    {
        CliDeployThereWalking under = {EMBED_CALL(cli_deploy_pool_internal.text_store, CliDeployPoolCtx, .work = work,
                                                  .pool = &work->pool, .text = path, .size = path_line.at),
                                       work};
        (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = full, .each = there_walk,
                         .context_bytess = &under);
        return;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = full,
                                                  .size_pointer = &size, .owner = g_cli_deploy_owner);
    if (bytes == NULL)
    {
        return;
    }
    char digest[65];
    VerbaLinea digest_line = {digest, sizeof(digest), 0ULL};
    EMBED_CALL(cli_digest_bytes.sha256_text, CliDigestBytesCfg, .bytes = bytes, .size = size, .text = &digest_line);
    g_platform_guard->persistent_buf_release((void *)(embed_word)bytes, g_cli_deploy_owner);
    EMBED_CALL(there_pair_append, DeployThereCtx, .work = work,
               .path = EMBED_CALL(cli_deploy_pool_internal.text_store, CliDeployPoolCtx, .work = work,
                                  .pool = &work->pool, .text = path, .size = path_line.at),
               .hash = EMBED_CALL(cli_deploy_pool_internal.text_store, CliDeployPoolCtx, .work = work,
                                  .pool = &work->pool, .text = digest, .size = 64u));
}

// the hashes of the files under `folder` of the place at `index`, by their paths under it, into work->there. The
// call places them in the place's pool at their count and sorts them. 1, or 0 with why given
int cli_deploy_hashes(const CliDeployErrMsgIndexCtx *args)
{
    const CliDeployPosition *const place = &args->run->place[args->index];
    cli_deploy_there_free(args->work);
    args->work->walk_full = 0;
    CliDeployThereWalking top = {"", args->work};
    if (place->here)
    {
        args->work->walk_top = args->folder;
        (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
                         .each = there_walk, .context_bytess = &top);
    }
    else
    {
        char line[(2u * CLI_PATH_MAX_LEN) + 128u];
        VerbaLinea command = {line, sizeof(line), 0ULL};
        mmgr_line_put(&command, "cd ");
        EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = args->folder,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = CLI_POOL_BYTES}), .out = &command);
        mmgr_line_put(&command, " 2>/dev/null || exit 0; find . -type f -exec sha256sum {} + 2>/dev/null; true");
        mmgr_line_finish(&command);
        platform_text_begun(&args->work->listing, CLI_DEPLOY_HASHES, platform_place_g_cli_deploy_owner,
                            PLATFORM_TIER_TEMPORARY);
        const int run_result = EMBED_CALL(cli_deploy_size_internal.remote_run, CliDeploySizeCtx, .work = args->work,
                                          .run = args->run, .place = place, .line_text = line, .input = NULL,
                                          .size = 0ULL, .out = &args->work->listing.line, .err_msg = args->err_msg);
        if (!run_result)
        {
            return 0;
        }
        args->work->walk_full = !mmgr_line_ok(&args->work->listing.line);
        const unsigned long long size = args->work->walk_full ? 0ULL : platform_text_size(&args->work->listing);
        static const char s_split[] = "  ";
        // a 0 ends a line from its first write, and a line with none holds nothing to walk
        for (char *at = (size > 0ULL) ? args->work->listing.cell : NULL; (at != NULL) && (*at != '\0');)
        {
            const char *const newline = memor.chr(
                &(MemoriaCfg){.src = at,
                              .bytes = (embed_word)(size - (unsigned long long)(at - args->work->listing.cell)),
                              .val = '\n'});
            char *const end = (newline != NULL) ? (at + (newline - at)) : (args->work->listing.cell + size);
            const int more = (newline != NULL);
            *end = '\0';
            char *const entry = at;
            at = more ? (end + 1) : end;
            const char *const split_read = cellul.find(&(CatenaFinitaCfg){
                .src = entry, .cap = (embed_word)(end - entry) + 1u, .other = s_split, .other_cap = sizeof(s_split)});
            if (split_read == NULL)
            {
                continue;
            }
            char *const split = entry + (split_read - entry);
            *split = '\0';
            const char *path = split + 2;
            while ((path[0] == '.') && (path[1] == '/'))
            {
                path += 2;
            }
            const char *hash = entry;
            hash += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = hash, .at = 0ULL,
                               .size = cellul.len(&(CatenaFinitaCfg){.src = hash, .cap = CLI_POOL_BYTES}), .set = "\\");
            EMBED_CALL(there_pair_append, DeployThereCtx, .work = args->work, .run = args->run, .path = path,
                       .hash = hash);
        }
    }
    CliDeployPair *const there =
        (args->work->there_count > 0u)
            ? EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                         .pool = &args->work->pool,
                         .size = (unsigned long long)args->work->there_count * sizeof(there[0]))
            : NULL;
    if (args->work->walk_full || args->work->pool.refused)
    {
        cli_deploy_there_free(args->work);
        mmgr_line_put(args->err_msg, cli_message("deploy-send.more-files-than-impero"));
        return 0;
    }
    for (unsigned int at = args->work->there_count; (there != NULL) && (args->work->pairs != NULL);
         args->work->pairs = args->work->pairs->before)
    {
        at -= 1u;
        there[at] = args->work->pairs->pair;
    }
    // no pairs is no array to order, and qsort takes no null
    if (there != NULL)
    {
        EMBED_CALL(cli_sort, CliSortCfg, .base = there, .count = args->work->there_count, .size = sizeof(there[0]),
                   .order = there_order);
    }
    args->work->there = there;
    return 1;
}
