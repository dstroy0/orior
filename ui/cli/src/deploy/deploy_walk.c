// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deploy_walk.c: a walk of the folder that a deployment sends. It finds each file that it sends, with its mode and the
// hash of its bytes. Also each file and folder that its patterns leave out, with the pattern that leaves it out. The
// call sorts each list by path
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/text/digest.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "deploy_internal.h"

// A folder still to read, stored above the ones before it
typedef struct CliDeployFolderStruct
{
    struct CliDeployFolderStruct *below;
    const char *path;
} CliDeployFolder;

// A file sent, stored before the ones found already
typedef struct CliDeploySentNodeStruct
{
    struct CliDeploySentNodeStruct *before;
    CliDeploySent sent;
} CliDeploySentNode;

// One folder of the walk read: its path under the folder sent, and the run that walks it
typedef struct
{
    const char *folder;
    CliDeployRun *run;
} CliDeployWalking;

typedef struct
{
    CliDeployPool *pool;
    const char *folder;
    const char *name;
    const char *after;
    const char *from;
    CliDeployRun *run;
    struct CliDeployWork *work;
} DeployWalkCtx;
// a path under the folder sent, `name` in the folder `folder`, stored in `pool`
EMBED_INLINE const char *walk_path(const DeployWalkCtx *args)
{
    CliDeployPool *pool = args->pool;
    char path[PATH_MAX_LEN + 2u];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_put(&line, (args->folder[0] != '\0') ? "/" : "");
    mmgr_line_put(&line, args->name);
    mmgr_line_put(&line, args->after);
    args->run->walk_overflowed = args->run->walk_overflowed || !mmgr_line_ok(&line);
    return EMBED_CALL(cli_deploy_pool_internal.text_store, CliDeployPoolCtx, .work = args->work, .run = args->run,
                      .pool = pool, .text = path, .size = line.at);
}

// one entry of a folder read: a folder to read in turn or left out, a file sent or left out
static void walk_entry(const EachNameIsFolderCfg *args)
{
    const char *name = args->name;
    // Explicit cast reads the context as the folder that the walk reads and its run
    const CliDeployWalking *const walking = (const CliDeployWalking *)args->context;
    CliDeployRun *const run = walking->run;
    const char *const folder = walking->folder;
    const char *const path = EMBED_CALL(walk_path, DeployWalkCtx, .run = run, .pool = &run->walk_pool, .folder = folder,
                                        .name = name, .after = "");
    char probe[PATH_MAX_LEN + 4u];
    VerbaLinea probe_line = {probe, EMBED_SIZEOF(probe), 0ULL};
    mmgr_line_put(&probe_line, path);
    mmgr_line_put(&probe_line, "/x");
    mmgr_line_finish(&probe_line);
    const char *const rule =
        args->is_folder
            ? EMBED_CALL(cli_deploy_patterns_internal.left_out_by, CliDeployPatternsCtx, .run = run,
                         .patterns = run->walk_folder_patterns, .count = run->walk_folder_pattern_count, .path = probe)
            : EMBED_CALL(cli_deploy_patterns_internal.left_out_by, CliDeployPatternsCtx, .run = run,
                         .patterns = run->pattern, .count = run->patterns, .path = path);
    if (rule != EMBED_NULL)
    {
        CliDeployPairNode *const out = EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .run = run,
                                                  .pool = &run->walk_pool, .size = EMBED_SIZEOF(*out));
        if (out != EMBED_NULL)
        {
            out->pair = (CliDeployPair){EMBED_CALL(walk_path, DeployWalkCtx, .run = run, .pool = &run->pool,
                                                   .folder = folder, .name = name, .after = args->is_folder ? "/" : ""),
                                        rule};
            out->before = run->walk_outs;
            run->walk_outs = out;
            run->outs += 1u;
        }
        return;
    }
    if (args->is_folder)
    {
        CliDeployFolder *const below = EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .run = run,
                                                  .pool = &run->walk_pool, .size = EMBED_SIZEOF(*below));
        if (below != EMBED_NULL)
        {
            below->path = path;
            below->below = run->walk_folders;
            run->walk_folders = below;
        }
        return;
    }
    CliDeploySentNode *const sent = EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .run = run,
                                               .pool = &run->walk_pool, .size = EMBED_SIZEOF(*sent));
    if (sent != EMBED_NULL)
    {
        char in_tree[(2u * PATH_MAX_LEN) + 2u];
        char full[(2u * PATH_MAX_LEN) + 2u];
        VerbaLinea tree_line = {in_tree, EMBED_SIZEOF(in_tree), 0ULL};
        VerbaLinea full_line = {full, EMBED_SIZEOF(full), 0ULL};
        mmgr_line_put(&tree_line, run->walk_from);
        mmgr_line_put(&tree_line, (run->walk_from[0] != '\0') ? "/" : "");
        mmgr_line_put(&tree_line, path);
        mmgr_line_finish(&tree_line);
        mmgr_line_put(&full_line, run->walk_top);
        mmgr_line_ch(&full_line, '/');
        mmgr_line_put(&full_line, path);
        mmgr_line_finish(&full_line);
        sent->sent.path =
            EMBED_CALL(cli_deploy_pool_internal.text_store, CliDeployPoolCtx, .run = run, .pool = &run->pool,
                       .text = path, .size = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}));
        sent->sent.mode = EMBED_CALL(cli_deploy_in_tree_internal.mode, CliDeployInTreeCtx, .run = run,
                                     .in_tree = in_tree, .full = full);
        sent->sent.hash[0] = '\0';
        sent->before = run->walk_sents;
        run->walk_sents = sent;
        run->sents += 1u;
    }
}

void cli_deploy_full(const CliDeployOutIndexCtx *args)
{
    char top[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->run->root, .relative = args->run->deployment.from,
               .joined = top);
    mmgr_line_put(args->out, top);
    mmgr_line_ch(args->out, '/');
    mmgr_line_put(args->out, args->run->sent[args->index].path);
}

// the path of the folder sent in the tree, its `.` and empty parts taken out, into args->run->walk_from
EMBED_INLINE void walk_from(const DeployWalkCtx *args)
{
    VerbaLinea line = {args->run->walk_from, EMBED_SIZEOF(args->run->walk_from), 0ULL};
    for (const char *part = args->from; *part != '\0';)
    {
        embed_word length = 0u;
        length = (embed_word)EMBED_CALL(
            text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = part, .at = length,
            .size = length + cellul.len(&(CatenaFinitaCfg){.src = part + length, .cap = POOL_BYTES}), .set = "/\\");
        if ((length > 0u) && !((length == 1u) && (part[0] == '.')))
        {
            mmgr_line_put(&line, (line.at > 0u) ? "/" : "");
            mmgr_line_put_n(&line, part, length);
        }
        part += length;
        part += (*part != '\0') ? 1 : 0;
    }
    mmgr_line_finish(&line);
}

// two files sent in the order of their paths
static int walk_sent_order(const void *one, const void *other)
{
    return EMBED_CALL(cli_deploy_left_internal.order, CliDeployLeftCtx, .left = ((const CliDeploySent *)one)->path,
                      .right = ((const CliDeploySent *)other)->path);
}

// two files left out in the order of their paths, then of their patterns
static int walk_out_order(const void *one, const void *other)
{
    const CliDeployPair *const left = (const CliDeployPair *)one;
    const CliDeployPair *const right = (const CliDeployPair *)other;
    const int paths =
        EMBED_CALL(cli_deploy_left_internal.order, CliDeployLeftCtx, .left = left->path, .right = right->path);
    // A walk finds each path once. The entries of a folder have names of their own, and only a folder left out ends
    // with a slash. Thus no two files left out share a path
    return (paths != 0) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
               ? paths
               : EMBED_CALL(cli_deploy_left_internal.order, CliDeployLeftCtx, // GCOVR_EXCL_LINE
                            .left = left->text, .right = right->text);
}

int cli_deploy_gather(const CliDeployTextCtx *args)
{
    CliDeployRun *const run = args->run;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = run->root, .relative = run->deployment.from,
               .joined = args->run->walk_top);
    if (!EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->run->walk_top))
    {
        command_line_message_put(
            &(MessageCfg){.id = "deploy-walk.names-which-not-folder",
                          .out = args->err_msg,
                          .names = (const char *const[]){"name", "from"},
                          .values = (const char *const[]){run->deployment.name, run->deployment.from},
                          .count = 2u});
        return 0;
    }
    EMBED_CALL(walk_from, DeployWalkCtx, .work = args->work, .run = args->run, .from = run->deployment.from);
    args->run->walk_pool.used = 0ULL;
    args->run->walk_pool.refused = 0;
    args->run->walk_folder_patterns =
        EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                   .pool = &args->run->walk_pool,
                   .size = (unsigned long long)run->patterns * EMBED_SIZEOF(args->run->walk_folder_patterns[0]));
    args->run->walk_folder_pattern_count = 0u;
    for (unsigned int at = 0u; (args->run->walk_folder_patterns != EMBED_NULL) && (at < run->patterns); at += 1u)
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = run->pattern[at], .cap = POOL_BYTES});
        if ((length > 0u) && (run->pattern[at][length - 1u] == '/'))
        {
            args->run->walk_folder_patterns[args->run->walk_folder_pattern_count] = run->pattern[at];
            args->run->walk_folder_pattern_count += 1u;
        }
    }
    EMBED_CALL(cli_deploy_pool_internal.modes_read, CliDeployPoolCtx, .work = args->work, .run = args->run,
               .pool = &args->run->walk_pool);
    run->sent = EMBED_NULL;
    run->sents = 0u;
    run->out = EMBED_NULL;
    run->outs = 0u;
    args->run->walk_sents = EMBED_NULL;
    args->run->walk_outs = EMBED_NULL;
    args->run->walk_overflowed = 0;
    args->run->walk_folders =
        EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                   .pool = &args->run->walk_pool, .size = EMBED_SIZEOF(*args->run->walk_folders));
    if (args->run->walk_folders != EMBED_NULL)
    {
        args->run->walk_folders->path = "";
        args->run->walk_folders->below = EMBED_NULL;
    }
    while (args->run->walk_folders != EMBED_NULL)
    {
        const char *const folder = args->run->walk_folders->path;
        args->run->walk_folders = args->run->walk_folders->below;
        char full[(2u * PATH_MAX_LEN) + 2u];
        VerbaLinea line = {full, EMBED_SIZEOF(full), 0ULL};
        mmgr_line_put(&line, args->run->walk_top);
        mmgr_line_put(&line, (folder[0] != '\0') ? "/" : "");
        mmgr_line_put(&line, folder);
        CliDeployWalking walking = {folder, run};
        // A path of the walk holds PATH_MAX_LEN + 1 characters at max, since the last byte of its line holds its
        // end. The folder sent holds PATH_MAX_LEN - 1. With the slash between, the full path always fits its line
        if (mmgr_line_finish(&line) != 0ULL) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = full,
                             .each = walk_entry, .context_bytess = &walking);
        }
    }
    run->sent = EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                           .pool = &run->pool, .size = (unsigned long long)run->sents * EMBED_SIZEOF(run->sent[0]));
    run->out = EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                          .pool = &run->pool, .size = (unsigned long long)run->outs * EMBED_SIZEOF(run->out[0]));
    for (unsigned int at = run->sents; (args->run->walk_sents != EMBED_NULL) && (run->sent != EMBED_NULL);
         args->run->walk_sents = args->run->walk_sents->before)
    {
        at -= 1u;
        run->sent[at] = args->run->walk_sents->sent;
    }
    for (unsigned int at = run->outs; (args->run->walk_outs != EMBED_NULL) && (run->out != EMBED_NULL);
         args->run->walk_outs = args->run->walk_outs->before)
    {
        at -= 1u;
        run->out[at] = args->run->walk_outs->pair;
    }
    const int overflowed = args->run->walk_overflowed || args->run->walk_pool.refused || run->pool.refused;
    args->run->walk_pool.used = 0ULL;
    args->run->walk_pool.refused = 0;
    args->run->walk_folder_patterns = EMBED_NULL;
    args->run->walk_sents = EMBED_NULL;
    args->run->walk_outs = EMBED_NULL;
    if (overflowed)
    {
        run->sents = 0u;
        run->outs = 0u;
        command_line_message_put(&(MessageCfg){.id = "deploy-walk.sends-more-files-than",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){run->deployment.name},
                                               .count = 1u});
        return 0;
    }
    EMBED_CALL(sort_records, SortRecordsCfg, .base = run->sent, .count = run->sents, .size = EMBED_SIZEOF(run->sent[0]),
               .order = walk_sent_order);
    EMBED_CALL(sort_records, SortRecordsCfg, .base = run->out, .count = run->outs, .size = EMBED_SIZEOF(run->out[0]),
               .order = walk_out_order);
    for (unsigned int at = 0u; at < run->sents; at += 1u)
    {
        char full[(2u * PATH_MAX_LEN) + 2u];
        VerbaLinea line = {full, EMBED_SIZEOF(full), 0ULL};
        EMBED_CALL(cli_deploy_out_index_internal.full, CliDeployOutIndexCtx, .work = args->work, .run = args->run,
                   .index = at, .out = &line);
        unsigned long long size = 0ULL;
        // A path of the walk holds PATH_MAX_LEN + 1 characters at max, since the last byte of its line holds its
        // end. The folder sent holds PATH_MAX_LEN - 1. With the slash between, the full path always fits its line
        const unsigned char *const bytes = (mmgr_line_finish(&line) != 0ULL) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                                               ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                                            .size_pointer = &size, .owner = g_deploy_owner)
                                               : EMBED_NULL;
        if (bytes != EMBED_NULL)
        {
            VerbaLinea hash = {run->sent[at].hash, EMBED_SIZEOF(run->sent[at].hash), 0ULL};
            EMBED_CALL(digest_bytes.sha256_text, DigestBytesCfg, .bytes = bytes, .size = size, .text = &hash);
            mmgr_line_finish(&hash);
            g_platform_guard->buf_release((void *)(embed_word)bytes, g_deploy_owner);
        }
    }
    return 1;
}
