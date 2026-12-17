// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_own.c: the files that impero reads itself: its build files, and JSON by its schema. Its own reading checks
// them. It checks a file as its text is, on a thread of the servers'. A later check of the same file takes the place of
// an earlier one that still goes on. The file gets its findings, changed or the same, as a file that the editor opens
// does.
//
// The reading also checks each such file of the tree as the disk stores it. It passes on a file with no findings only
// where the file had some before, for those to clear.
//
// The call records the names that a build tool gives a file as it checks its text. Thus the reading passes over its
// server's reports of them as undefined. The call makes each job in a cell of its size, and passes it over whole. The
// job writes what it finds through pieces into a cell of the size that it writes to.
#include "../builds/builds.h"
#include "../code/schema.h"
#include "../command_line/callback_cfg.h"
#include "../command_line/pool.h"
#include "servers_internal.h"
#include "sheets.h"

// A check of one file: its tree, its path, its key, and its run. Also where its reports go, and its text's size, with
// the text after it
typedef struct
{
    char root[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char key[CLI_PATH_MAX_LEN];
    unsigned long long run;
    CliServersSink sink;
    unsigned long long size;
} CliServersOwnJob;

// A check of the tree: its tree, where its reports go, and how many paths follow it, each with a 0 at its end
typedef struct
{
    char root[CLI_PATH_MAX_LEN];
    CliServersSink sink;
    unsigned int count;
} CliServersOwnTreeJob;

// the end of the name of a skeleton, and its bytes
static const char s_skeleton_end[] = ".skeleton";
#define OWN_SKELETON_END_BYTES 9u

// whether the file at `path` is a skeleton, by the end of its name in any case
static int own_skeleton(const char *path)
{
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN});
    return (length > OWN_SKELETON_END_BYTES) &&
           cellul.starts(&(CatenaFinitaCfg){.src = path + length - OWN_SKELETON_END_BYTES,
                                            .cap = OWN_SKELETON_END_BYTES,
                                            .other = s_skeleton_end,
                                            .ci = 1});
}

int cli_servers_own_reads(const CliServersPathSizeRootSinkCtx *args)
{
    const char *path = args->path;
    return (EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = path) != 0u) ||
           EMBED_CALL(cli_schema.reads, CliSchemaCfg, .path = path) || own_skeleton(path);
}

typedef struct
{
    const char *root;
    const char *path;
    const char *text;
    unsigned long long size;
    unsigned long long run;
    VerbaLinea *out;
    const char *key;
    int *written;
    PlatformText *items;
    VerbaLinea *found;
} ServersOwnCtx;
// The diagnostics orior's own reading of the file at `path` finds, written as an array. A skeleton bakes once, and its
// sheet goes to the store of the sheets with the count `run` of its check
EMBED_INLINE void own_check(const ServersOwnCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    VerbaLinea *out = args->out;
    if (own_skeleton(path))
    {
        EMBED_CALL(cli_servers_sheets.baked, CliServersSheetsCfg, .root = root, .path = path, .text = text,
                   .size = size, .run = args->run, .out = out);
        return;
    }
    if (EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = path) != 0u)
    {
        EMBED_CALL(cli_builds_path.build_check, CliBuildsPathCfg, .root = root, .path = path, .text = text,
                   .size = size, .out = out);
        return;
    }
    EMBED_CALL(cli_schema.check, CliSchemaCfg, .root = root, .path = path, .text = text, .size = size, .out = out);
}

// a name a build tool gives a file put on its own line
static void own_name_append(const CliEachNameSizeCfg *args)
{
    VerbaLinea *const names = args->context;
    mmgr_line_put_n(names, args->name, args->size);
    mmgr_line_ch(names, '\n');
}

// one file checked as its text is, its findings stored and passed on where its run is still the last
static void own_job(const CliServersJobCfg *args)
{
    unsigned long long size = args->size;
    const CliServersOwnJob *const own = args->job;
    const char *const text = (const char *)args->job + sizeof(*own);
    if (size < sizeof(*own) + own->size)
    {
        return;
    }
    PlatformText found;
    platform_text_begun(&found, CLI_SERVERS_ANSWER, platform_place_g_cli_servers_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&found.line, "[[");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &found.line,
               .text_bytes = (const unsigned char *)own->path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = own->path, .cap = CLI_POOL_BYTES}));
    mmgr_line_ch(&found.line, ',');
    EMBED_CALL(own_check, ServersOwnCtx, .root = own->root, .path = own->path, .text = text, .size = own->size,
               .run = own->run, .out = &found.line);
    mmgr_line_put(&found.line, "]]");
    if (mmgr_line_ok(&found.line) && EMBED_CALL(cli_servers_key_internal.run_last, CliServersKeyCtx, .key = own->key,
                                                .id = CLI_SERVERS_OWN, .run_u64 = own->run))
    {
        EMBED_CALL(cli_servers_size_internal.findings_store, CliServersSizeCtx, .id = CLI_SERVERS_OWN,
                   .found = found.cell, .size = platform_text_size(&found), .always = 1, .sink = &own->sink);
    }
    platform_text_ended(&found);
}

void cli_servers_check_own(const CliServersPathSizeRootSinkCtx *args)
{
    unsigned long long size = args->size;
    const CliServersSink *sink = args->sink;
    if (!cli_servers_path_size_root_sink_internal.own_reads(args) || (size > CLI_SERVERS_LARGEST))
    {
        return;
    }
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    // each name a part of the file's text, and a break after it
    const unsigned long long capacity = (size * 2ULL) + 1ULL;
    char *const supplied = g_platform_guard->temporary_buf_alloc(capacity, g_cli_servers_owner);
    VerbaLinea names = mmgr_line_over(supplied, capacity);
    EMBED_CALL(cli_builds_path_text.build_input_names, CliBuildsPathTextCfg, .path = args->path, .text = args->text,
               .size = size, .each = own_name_append, .context = &names);
    const int integer = mmgr_line_ok(&names);
    (void)EMBED_CALL(cli_servers_store_put, CliKeyedKeyAdjacentCfg, .keyed_out = &g_cli_servers_input, .key = key,
                     .adjacent_value = "", .text = integer ? names.out : "", .size_value = integer ? names.at : 0ULL);
    g_platform_guard->buf_release(supplied, g_cli_servers_owner);
    // the job made in a cell of this call's own, then copied into the cell the servers' thread takes it from
    char *const job = g_platform_guard->temporary_buf_alloc(sizeof(CliServersOwnJob) + size, g_cli_servers_owner);
    if (job == NULL)
    {
        return;
    }
    CliServersOwnJob *const own = (CliServersOwnJob *)(void *)job;
    memor.set(&(MemoriaCfg){.dst = own, .val = 0, .bytes = sizeof(*own)});
    VerbaLinea line = {own->root, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    (void)mmgr_line_finish(&line);
    line = (VerbaLinea){own->path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->path);
    (void)mmgr_line_finish(&line);
    memor.cpy(&(MemoriaCfg){.dst = own->key, .src = key, .bytes = sizeof(key)});
    own->run = EMBED_CALL(cli_servers_key_internal.run_count, CliServersKeyCtx, .key = key, .id = CLI_SERVERS_OWN);
    own->sink = *sink;
    own->size = size;
    // a size under CLI_SERVERS_LARGEST fits a embed_word
    memor.cpy(&(MemoriaCfg){.dst = job + sizeof(*own), .src = args->text, .bytes = (embed_word)size});
    (void)EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = own_job, .job = job,
                     .size = sizeof(*own) + size);
    g_platform_guard->buf_release(job, g_cli_servers_owner);
}

// whether the file of `key` had findings of orior's own before
EMBED_INLINE int own_had_run(const ServersOwnCtx *args)
{
    const char *key = args->key;
    const unsigned int place =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &g_cli_servers_checked, .key = key);
    if (place == CLI_KEYED_NONE)
    {
        return 0;
    }
    CliKeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_servers_checked.page[place / CLI_KEYED_PAGE],
                            .offset = (embed_word)(place % CLI_KEYED_PAGE) * sizeof(one),
                            .dst = &one,
                            .bytes = sizeof(one)});
    const unsigned long long size = one.text_size;
    // the JSON stored read out of its cell into the reader's own cell for this call
    char *const stored = g_platform_guard->temporary_buf_alloc((size != 0ULL) ? size : 1ULL, g_cli_servers_owner);
    if (stored == NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = one.cell, .offset = (embed_word)one.text_at, .dst = stored, .bytes = (embed_word)size});
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    int had = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = stored, .size_value = size,
                         .name = CLI_SERVERS_OWN, .start = &at, .length_pointer = &length);
    if (had)
    {
        const unsigned long long lead =
            EMBED_CALL(cli_text_size_from_u_64s.lead, CliTextSizeFromU64sCfg, .text = stored + at, .size = length);
        had = (lead < length) && (stored[at + lead] == '[');
        if (had)
        {
            const unsigned long long inner =
                lead + 1ULL +
                EMBED_CALL(cli_text_size_from_u_64s.lead, CliTextSizeFromU64sCfg, .text = stored + at + lead + 1ULL,
                           .size = length - lead - 1ULL);
            had = (inner < length) && (stored[at + inner] != ']');
        }
    }
    g_platform_guard->buf_release(stored, g_cli_servers_owner);
    return had;
}

// One call of own_had as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersOwnCtx *args;
    int result;
} CliStoresJobOwnHad;

// the job of own_had, run by the thread that holds the claim of the stores
static void own_had_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobOwnHad *const call = (CliStoresJobOwnHad *)context;
    call->result = own_had_run(call->args);
}

EMBED_INLINE int own_had(const ServersOwnCtx *args)
{
    CliStoresJobOwnHad call = {args, 0};
    cli_servers_stores_run(own_had_job, &call);
    return call.result;
}

// the findings of the file at `path` of the tree `root`, read where it lies on the disk. The call writes them on
// `items`, the one line that every file of the tree's job uses. It puts them after those that `found` contains, and
// `*written` tells whether any are there. None where the call could not read it whole, or where it has none and had
// none before
EMBED_INLINE void own_tree_file(const ServersOwnCtx *args)
{
    const char *path = args->path;
    int *written = args->written;
    unsigned long long size = 0ULL;
    const unsigned char *const mapped = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                   .size_pointer = &size, .owner = g_cli_servers_owner);
    if ((mapped == NULL) ||
        !EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = (const char *)mapped, .size = size))
    {
        g_platform_guard->buf_release((void *)(embed_word)mapped, g_cli_servers_owner);
        return;
    }
    platform_text_reset(args->items);
    EMBED_CALL(own_check, ServersOwnCtx, .root = args->root, .path = path, .text = (const char *)mapped, .size = size,
               .out = &args->items->line);
    g_platform_guard->buf_release((void *)(embed_word)mapped, g_cli_servers_owner);
    const int integer = mmgr_line_ok(&args->items->line);
    const int empty = integer && (platform_text_size(args->items) == 2ULL) &&
                      (memor.cmp(&(MemoriaCfg){.src = args->items->cell, .other = "[]", .bytes = 2u}) == 0);
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = path, .key_out = key);
    const int had = EMBED_CALL(own_had, ServersOwnCtx, .key = key);
    if (integer && (!empty || had))
    {
        mmgr_line_put(args->found, *written ? ",[" : "[");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->found,
                   .text_bytes = (const unsigned char *)path,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}));
        mmgr_line_ch(args->found, ',');
        (void)mmgr_line_put_n(args->found, args->items->cell, platform_text_size(args->items));
        mmgr_line_ch(args->found, ']');
        *written = 1;
    }
}

// each file of the tree impero reads itself checked as the disk stores it, its findings stored and passed on
static void own_tree_job(const CliServersJobCfg *args)
{
    unsigned long long size = args->size;
    const CliServersOwnTreeJob *const tree = args->job;
    PlatformText found;
    platform_text_begun(&found, CLI_SERVERS_FINDINGS, platform_place_g_cli_servers_owner, PLATFORM_TIER_TEMPORARY);
    PlatformText items;
    platform_text_begun(&items, CLI_SERVERS_ANSWER, platform_place_g_cli_servers_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_ch(&found.line, '[');
    int written = 0;
    unsigned long long at = sizeof(*tree);
    for (unsigned int file = 0u; (file < tree->count) && (at < size); file += 1u)
    {
        const char *const path = (const char *)args->job + at;
        at += cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}) + 1u;
        EMBED_CALL(own_tree_file, ServersOwnCtx, .root = tree->root, .path = path, .written = &written, .items = &items,
                   .found = &found.line);
    }
    platform_text_ended(&items);
    mmgr_line_ch(&found.line, ']');
    if (mmgr_line_ok(&found.line))
    {
        EMBED_CALL(cli_servers_size_internal.findings_store, CliServersSizeCtx, .id = CLI_SERVERS_OWN,
                   .found = found.cell, .size = platform_text_size(&found), .always = 0, .sink = &tree->sink);
    }
    platform_text_ended(&found);
}

void cli_servers_check_tree_own(const CliServersFilesCtx *args)
{
    unsigned int count = args->count;
    const CliServersSink *sink = args->sink;
    // the paths counted, then the job made in a cell of their size
    unsigned long long used = sizeof(CliServersOwnTreeJob);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char path[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = args->files[at], .joined = path);
        used += EMBED_CALL(cli_servers_path_size_root_sink_internal.own_reads, CliServersPathSizeRootSinkCtx,
                           .path = args->files[at])
                    ? (cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}) + 1u)
                    : 0u;
    }
    if (used == sizeof(CliServersOwnTreeJob))
    {
        return;
    }
    // the job made in a cell of this call's own, then copied into the cell the servers' thread takes it from
    char *const job = g_platform_guard->temporary_buf_alloc(used, g_cli_servers_owner);
    if (job == NULL)
    {
        return;
    }
    CliServersOwnTreeJob *const tree = (CliServersOwnTreeJob *)(void *)job;
    memor.set(&(MemoriaCfg){.dst = tree, .val = 0, .bytes = sizeof(*tree)});
    VerbaLinea line = {tree->root, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    (void)mmgr_line_finish(&line);
    tree->sink = *sink;
    unsigned long long at_byte = sizeof(*tree);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (!EMBED_CALL(cli_servers_path_size_root_sink_internal.own_reads, CliServersPathSizeRootSinkCtx,
                        .path = args->files[at]))
        {
            continue;
        }
        char path[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = args->files[at], .joined = path);
        const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}) + 1u;
        memor.cpy(&(MemoriaCfg){.dst = job + at_byte, .src = path, .bytes = size});
        at_byte += size;
        tree->count += 1u;
    }
    (void)EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = own_tree_job, .job = job, .size = used);
    g_platform_guard->buf_release(job, g_cli_servers_owner);
}
