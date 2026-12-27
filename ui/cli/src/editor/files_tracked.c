// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// files_tracked.c: whether git tracks a path or would, as the tree's branches are. That is a file that it lists, or a
// file in a folder that holds one that it lists or at the tree's top. Also a file in a folder that the tree does not
// contain and that git does not ignore. The code queries git once a listing for each such folder. In a tree that git
// cannot read, every path is
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/text.h"
#include "../machine/trust.h"
#include "files_internal.h"

// What git reported of one folder outside the tree that the code queried it about. That is where the folder's path
// starts in the cache's text, and whether git ignores it
typedef struct
{
    unsigned long long path_at;
    int ignored;
} TrackedCached;

// What git reported of each folder outside the tree that the code queried it about, for the listing made at `at`. The
// answers go in a movable cell, with how many and the cell's bytes. Their paths go in a movable text cell, with its
// used bytes and its bytes. Both grow to the most that a listing asked
typedef struct
{
    const CarcerMovableEntry *cached;
    unsigned long long count;
    unsigned long long capacity;
    const CarcerMovableEntry *text;
    unsigned long long used;
    unsigned long long text_capacity;
    unsigned long long at;
} TrackedCache;
static TrackedCache s_cache;

typedef struct
{
    const char *outside;
    unsigned long long at;
    int *ignored;
    int ignored_value;
    const CarcerMovableEntry *entry;
    unsigned long long *capacity;
    unsigned long long used;
    unsigned long long needed;
} FilesTrackedCtx;

// a movable cell of at least `needed` bytes that holds the first `used` bytes of `cell`. That is `cell` itself where
// its `capacity` bytes hold them. Else it is a cell of twice the capacity until they fit, with the bytes copied
// through, `cell` given back and `capacity` set to the new bytes. EMBED_NULL where the cells refuse the growth, with
// `cell` and `capacity` kept
static const CarcerMovableEntry *tracked_cell_fit(const FilesTrackedCtx *args)
{
    if (args->needed <= *args->capacity)
    {
        return args->entry;
    }
    unsigned long long grown = (*args->capacity != 0ULL) ? *args->capacity : 1024ULL;
    while (grown < args->needed)
    {
        grown *= 2ULL;
    }
    const CarcerMovableEntry *const moved = g_platform_guard->movable_buf_alloc(grown, g_editor_owner);
    if (moved == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    for (unsigned long long at = 0ULL; at < args->used; at += PATH_MAX_LEN)
    {
        char piece[PATH_MAX_LEN];
        const unsigned long long size = (args->used - at < EMBED_SIZEOF(piece)) ? args->used - at : EMBED_SIZEOF(piece);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->entry, .offset = (embed_word)at, .dst = piece, .bytes = (embed_word)size});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = moved, .offset = (embed_word)at, .src = piece, .bytes = (embed_word)size});
    }
    if (args->entry != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->entry, g_editor_owner);
    }
    *args->capacity = grown;
    return moved;
}
// the cached answer for `outside` of the listing made at `at`. 1 with whether git ignores it, or 0 where the cache
// holds none. The code lets go of the cached answers for an earlier listing
EMBED_INLINE int tracked_cache(const FilesTrackedCtx *args)
{
    int *ignored = args->ignored;
    if (s_cache.at != args->at)
    {
        s_cache.count = 0ULL;
        s_cache.used = 0ULL;
        s_cache.at = args->at;
    }
    int found = 0;
    unsigned long long each = 0ULL;
    while (!found && (each < s_cache.count))
    {
        TrackedCached cached = {0ULL, 0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cache.cached,
                                .offset = (embed_word)(each * EMBED_SIZEOF(cached)),
                                .dst = &cached,
                                .bytes = EMBED_SIZEOF(cached)});
        char path[PATH_MAX_LEN];
        const unsigned long long length = g_platform_guard->movable_buf_measure(
            &(CarcerMovableCfg){.cell = s_cache.text,
                                .offset = (embed_word)cached.path_at,
                                .bytes = (embed_word)(s_cache.used - cached.path_at)});
        const unsigned long long size = (length < EMBED_SIZEOF(path)) ? length : (EMBED_SIZEOF(path) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cache.text, .offset = (embed_word)cached.path_at, .dst = path, .bytes = (embed_word)size});
        path[size] = '\0';
        found = cellul.eq(&(CatenaFinitaCfg){.src = path, .other = args->outside, .cap = POOL_BYTES});
        *ignored = found ? cached.ignored : *ignored;
        each += 1ULL;
    }
    return found;
}

// git's answer for `outside` cached for the listing made at `at`, where it is that listing's still, the cells grown
// where it does not fit
EMBED_INLINE void tracked_append(const FilesTrackedCtx *args)
{
    if (s_cache.at != args->at)
    {
        return;
    }
    const unsigned long long bytes = cellul.len(&(CatenaFinitaCfg){.src = args->outside, .cap = POOL_BYTES}) + 1ULL;
    const CarcerMovableEntry *const cached =
        EMBED_CALL(tracked_cell_fit, FilesTrackedCtx, .entry = s_cache.cached, .capacity = &s_cache.capacity,
                   .used = s_cache.count * EMBED_SIZEOF(TrackedCached),
                   .needed = (s_cache.count + 1ULL) * EMBED_SIZEOF(TrackedCached));
    const CarcerMovableEntry *const text =
        (cached != EMBED_NULL)
            ? EMBED_CALL(tracked_cell_fit, FilesTrackedCtx, .entry = s_cache.text, .capacity = &s_cache.text_capacity,
                         .used = s_cache.used, .needed = s_cache.used + bytes)
            : EMBED_NULL;
    s_cache.cached = (cached != EMBED_NULL) ? cached : s_cache.cached;
    s_cache.text = (text != EMBED_NULL) ? text : s_cache.text;
    if ((cached == EMBED_NULL) || (text == EMBED_NULL))
    {
        return;
    }
    const TrackedCached one = {s_cache.used, args->ignored_value};
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = text, .offset = (embed_word)s_cache.used, .src = args->outside, .bytes = (embed_word)bytes});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cached,
                            .offset = (embed_word)(s_cache.count * EMBED_SIZEOF(one)),
                            .src = &one,
                            .bytes = EMBED_SIZEOF(one)});
    s_cache.count += 1ULL;
    s_cache.used += bytes;
}

int files_track(const FilesRootPathCfg *args)
{
    const char *root = args->root;
    const char *path = args->path;
    EMBED_CALL(symbols_context.tree_list, SymbolsContextCfg, .root = root);
    if (!tree_git())
    {
        return 1;
    }
    const char *const slash =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}), .byte = '/');
    const unsigned long long folder_length = (slash != EMBED_NULL) ? (unsigned long long)(slash - path) : 0ULL;
    char folder[PATH_MAX_LEN];
    VerbaLinea line = {folder, EMBED_SIZEOF(folder), 0ULL};
    mmgr_line_put_n(&line, path, folder_length);
    mmgr_line_finish(&line);
    if (EMBED_CALL(symbols_path_name.tree_has_file, SymbolsPathNameCfg, .path = path) || (folder_length == 0ULL) ||
        EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = folder))
    {
        return 1;
    }
    // the first folder down the path that the tree does not contain. That is an empty folder that git lists nothing of,
    // or a folder made since the last listing. Or one that git ignores, as a build's output is
    char outside[PATH_MAX_LEN];
    unsigned long long end = 0ULL;
    for (unsigned long long at = 0ULL;;)
    {
        end = at;
        end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = path, .at = end,
                         .size = folder_length, .set = "/");
        VerbaLinea part = {outside, EMBED_SIZEOF(outside), 0ULL};
        mmgr_line_put_n(&part, path, end);
        mmgr_line_finish(&part);
        if (!EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = outside) ||
            (end >= folder_length))
        {
            break;
        }
        at = end + 1ULL;
    }
    const unsigned long long read_at = tree_listing_at();
    int ignored = 0;
    if (EMBED_CALL(tracked_cache, FilesTrackedCtx, .outside = outside, .at = read_at, .ignored = &ignored))
    {
        return !ignored;
    }
    char spec[PATH_MAX_LEN];
    VerbaLinea named = {spec, EMBED_SIZEOF(spec), 0ULL};
    mmgr_line_put(&named, outside);
    mmgr_line_ch(&named, '/');
    mmgr_line_finish(&named);
    const char *words[8] = {"git"};
    unsigned int count =
        1u + EMBED_CALL(cli_trust_tree_words.git_words, CliTrustTreeWordsCfg, .tree = root, .words = words + 1);
    words[count] = "check-ignore";
    words[count + 1u] = "-q";
    words[count + 2u] = "--";
    words[count + 3u] = spec;
    words[count + 4u] = EMBED_NULL;
    RunResult *const run_result = run_result_alloc();
    char why[NAME_MAX_LEN];
    VerbaLinea unstarted = {why, EMBED_SIZEOF(why), 0ULL};
    ignored = EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = root, .settings = EMBED_NULL,
                         .count = 0u, .run_result = run_result, .err_msg = &unstarted) &&
              (run_result->code == 0LL);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    EMBED_CALL(tracked_append, FilesTrackedCtx, .outside = outside, .at = read_at, .ignored_value = ignored);
    return !ignored;
}
