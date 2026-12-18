// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// python_paths_search.c: the tree's Python scripts that touch `sys.path`, read. The call counts the folders that they
// name in the tree, the most used first, and keeps the reading for thirty seconds
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "../editor/files_internal.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../text/sort.h"
#include "../../../../includes/text/text.h"
#include "python_paths_internal.h"

// The bytes past which the search reads no file, and how long a tree's read stays fresh, in milliseconds. Then the
// bytes a list's cell starts at
#define CLI_PY_LARGEST (1ULL << 20u)
#define CLI_PY_FRESH_FOR 30000ULL
#define CLI_PY_CELL_FIRST (8ULL * CLI_PATH_MAX_LEN)

// A folder the scripts name, and how many of them name it: one record of the counted cell
typedef struct
{
    char path[CLI_PATH_MAX_LEN];
    unsigned int count;
} CliPyCount;

// A list in a movable cell the process holds: the cell and its bytes, grown as the list outgrows it
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long bytes;
} CliPyCell;

// One search of a tree, a record of that call. It holds how many folders the search counts, in their cell as
// records, and how many one script names, in their cell as paths
typedef struct
{
    CliPyCell counted;
    unsigned int counts;
    CliPyCell seen;
    unsigned int seens;
} CliPySearch;

// The head of the published counts: the tree, the millisecond of its search, and the count of the records after it.
// The records follow the head in the cell, the most used first
typedef struct
{
    char root[CLI_PATH_MAX_LEN];
    unsigned long long at;
    unsigned int counts;
} CliPySearchHead;

// The token of the cell of the published counts, and 0 where there is none. The atomic word holds the integer of
// the token's address. A reader reads the cell inside a pass of these turnstiles, and no call writes a cell after
// its exchange
static embed_atomic_word s_counted;
static EmbedTurnstiles s_counted_turnstiles;

typedef struct
{
    const char *file;
    const unsigned char *bytes;
    unsigned long long size;
    const char *folder;
    const char *root;
    const char *top;
    CliPyCell *store;
    unsigned long long needed;
    unsigned int index;
    const CliPyCount *record;
    CliPySearch *search;
} PythonPathsSearchCtx;

// The list's cell grown to hold `needed` bytes where it holds less. It doubles from its bytes, or takes the need
// where that is more. The records so far go across through a page of the stack, and the old cell goes back. Returns
// 1, or 0 where the cells cannot meet it and the list stays as it is
EMBED_INLINE int cli_py_cell_grown(const PythonPathsSearchCtx *args)
{
    CliPyCell *const store = args->store;
    if (args->needed <= store->bytes)
    {
        return 1;
    }
    const unsigned long long doubled = (store->bytes != 0ULL) ? (store->bytes * 2ULL) : CLI_PY_CELL_FIRST;
    // A list grows by one path or one record at a time, and the first cell holds 8 paths. Thus the doubled bytes always
    // hold the need
    const unsigned long long bytes =
        (doubled < args->needed) ? args->needed : doubled; // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_cli_python_owner);
    if (cell == NULL)
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < store->bytes; at += CLI_PATH_MAX_LEN)
    {
        char page[CLI_PATH_MAX_LEN];
        // a cell's bytes are the first cell's 8 paths doubled, a whole count of pages, and so each piece is a page
        const unsigned long long piece = ((store->bytes - at) < CLI_PATH_MAX_LEN) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                                             ? (store->bytes - at)                // GCOVR_EXCL_LINE
                                             : (unsigned long long)CLI_PATH_MAX_LEN;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = store->cell, .offset = (embed_word)at, .dst = page, .bytes = (embed_word)piece});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = (embed_word)at, .src = page, .bytes = (embed_word)piece});
    }
    if (store->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(store->cell, g_cli_python_owner);
    }
    store->cell = cell;
    store->bytes = bytes;
    return 1;
}

// whether the path `index` paths into the seen cell is `folder`, compared in the cell
EMBED_INLINE int cli_py_seen_is(const PythonPathsSearchCtx *args)
{
    return g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
               .cell = args->search->seen.cell,
               .offset = (embed_word)args->index * CLI_PATH_MAX_LEN,
               .src = args->folder,
               .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = CLI_PATH_MAX_LEN}) + 1ULL}) == 0;
}

// Whether a file of the tree is a script the search reads. It ends in .py and lies in no folder of an environment,
// of what a build writes, or of a cache
EMBED_INLINE int cli_search(const PythonPathsSearchCtx *args)
{
    static const char *const s_not[8] = {"venv",          ".venv",       "env",  "node_modules",
                                         "site-packages", "__pycache__", ".tox", ".nox"};
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = CLI_POOL_BYTES});
    if ((length < 3ULL) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = args->file + length - 3ULL, .other = ".py", .cap = CLI_POOL_BYTES})))
    {
        return 0;
    }
    const char *part = args->file;
    for (const char *at = args->file;; at += 1)
    {
        if ((at[0] != '/') && (at[0] != '\0'))
        {
            continue;
        }
        // the part lies in the path, at or past its start
        const unsigned long long size = (unsigned long long)(at - part);
        for (unsigned int one = 0u; one < 8u; one += 1u)
        {
            if ((cellul.len(&(CatenaFinitaCfg){.src = s_not[one], .cap = CLI_POOL_BYTES}) == size) &&
                (memor.cmp(&(MemoriaCfg){.src = part, .other = s_not[one], .bytes = size}) == 0))
            {
                return 0;
            }
        }
        if (at[0] == '\0')
        {
            return 1;
        }
        part = at + 1;
    }
}

// whether `size` bytes are UTF-8 whole and contain `sys.path`
EMBED_INLINE int cli_touches_path(const PythonPathsSearchCtx *args)
{
    const unsigned char *bytes = args->bytes;
    unsigned long long at = 0ULL;
    while (at < args->size)
    {
        unsigned int character = 0u;
        const unsigned long long step =
            EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg, .text_bytes = bytes,
                       .length = args->size, .at = at, .character = &character);
        if ((step == 1ULL) && (bytes[at] >= 0x80u))
        {
            return 0;
        }
        at += step;
    }
    for (unsigned long long place = 0ULL; (place + 8ULL) <= args->size; place += 1ULL)
    {
        if (memor.cmp(&(MemoriaCfg){.src = bytes + place, .other = "sys.path", .bytes = 8u}) == 0)
        {
            return 1;
        }
    }
    return 0;
}

// a folder a script named counted, once for that script
EMBED_INLINE void cli_on_count(const PythonPathsSearchCtx *args)
{
    for (unsigned int at = 0u; at < args->search->seens; at += 1u)
    {
        if (EMBED_CALL(cli_py_seen_is, PythonPathsSearchCtx, .search = args->search, .index = at,
                       .folder = args->folder))
        {
            return;
        }
    }
    // the folder put after the paths seen, the cell grown where it is full
    if (EMBED_CALL(cli_py_cell_grown, PythonPathsSearchCtx, .search = args->search, .store = &args->search->seen,
                   .needed = ((unsigned long long)args->search->seens + 1ULL) * CLI_PATH_MAX_LEN))
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = args->search->seen.cell,
            .offset = (embed_word)args->search->seens * CLI_PATH_MAX_LEN,
            .src = args->folder,
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = CLI_PATH_MAX_LEN}) + 1ULL});
        args->search->seens += 1u;
    }
}

// the folders one script named, each counted
static void cli_seen_count(CliPySearch *search)
{
    for (unsigned int one = 0u; one < search->seens; one += 1u)
    {
        // the path seen read out of its cell, then found among the records by a compare in theirs
        CliPyCount record = {.path = {0}, .count = 0u};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = search->seen.cell,
                                                                     .offset = (embed_word)one * CLI_PATH_MAX_LEN,
                                                                     .dst = record.path,
                                                                     .bytes = CLI_PATH_MAX_LEN});
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = record.path, .cap = CLI_PATH_MAX_LEN});
        unsigned int at = 0u;
        while ((at < search->counts) &&
               (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = search->counted.cell,
                                                                          .offset = (embed_word)at * sizeof(CliPyCount),
                                                                          .src = record.path,
                                                                          .bytes = length + 1ULL}) != 0))
        {
            at += 1u;
        }
        if ((at == search->counts) &&
            EMBED_CALL(cli_py_cell_grown, PythonPathsSearchCtx, .search = search, .store = &search->counted,
                       .needed = ((unsigned long long)search->counts + 1ULL) * sizeof(CliPyCount)))
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = search->counted.cell,
                                                                          .offset = (embed_word)at * sizeof(CliPyCount),
                                                                          .src = &record,
                                                                          .bytes = sizeof(CliPyCount)});
            search->counts += 1u;
        }
        if (at < search->counts)
        {
            CliPyCount found;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = search->counted.cell,
                                                                         .offset = (embed_word)at * sizeof(found),
                                                                         .dst = &found,
                                                                         .bytes = sizeof(found)});
            found.count += 1u;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = search->counted.cell,
                                                                          .offset = (embed_word)at * sizeof(CliPyCount),
                                                                          .src = &found,
                                                                          .bytes = sizeof(CliPyCount)});
        }
    }
}

// the script at `file` of the tree read, and the folders in the tree other than `top` it names counted
EMBED_INLINE void cli_script_read(const PythonPathsSearchCtx *args)
{
    const char *file = args->file;
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, args->root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, file);
    unsigned long long size = 0ULL;
    if ((mmgr_line_finish(&line) == 0ULL) ||
        !EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx, .path = path, .size_pointer = &size) ||
        (size > CLI_PY_LARGEST))
    {
        return;
    }
    const unsigned char *const bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_cli_python_owner);
    if (bytes == NULL)
    {
        return;
    }
    if (EMBED_CALL(cli_touches_path, PythonPathsSearchCtx, .search = args->search, .bytes = bytes, .size = size))
    {
        // the reading of this one script, a cell of this call
        CliPy *const py = g_platform_guard->temporary_buf_alloc(sizeof(*py), g_cli_python_owner);
        if (py == NULL)
        {
            g_platform_guard->buf_release((void *)(embed_word)bytes, g_cli_python_owner);
            return;
        }
        memor.set(&(MemoriaCfg){.dst = py, .val = 0, .bytes = sizeof(*py)});
        EMBED_CALL(cli_python_paths_size_internal.py_paths_in, CliPythonPathsSizeCtx, .file = path,
                   .text = (const char *)bytes, .size = size, .py = py);
        args->search->seens = 0u;
        for (unsigned int at = 0u; at < py->founds; at += 1u)
        {
            char folder[CLI_PATH_MAX_LEN];
            const int full = EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                        .path = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx,
                                                           .at = py->found[at], .py = py),
                                        .full = folder, .capacity = sizeof(folder));
            if (full && EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = folder) &&
                EMBED_CALL(cli_files_path_folder_internal.paste_under, CliFilesPathFolderCtx, .folder = args->top,
                           .path = folder) &&
                (!cellul.eq(&(CatenaFinitaCfg){.src = folder, .other = args->top, .cap = CLI_POOL_BYTES})))
            {
                EMBED_CALL(cli_on_count, PythonPathsSearchCtx, .search = args->search, .folder = folder);
            }
        }
        cli_py_read_state_free(py);
        g_platform_guard->buf_release(py, g_cli_python_owner);
        cli_seen_count(args->search);
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_cli_python_owner);
}

// each of the tree's files the search reads, its scripts read, with the root and the top the context holds
static void python_files_searched(const CliFilesEachCfg *view)
{
    const PythonPathsSearchCtx *const args = view->context;
    const CliPicked *const files = view->files;
    for (unsigned int index = 0u; index < files->count; index += 1u)
    {
        char file_read[CLI_PATH_MAX_LEN];
        const char *const file =
            EMBED_CALL(cli_files_view_read.at, CliFilesViewCfg, .view = files, .index = index, .path_out = file_read);
        if (EMBED_CALL(cli_search, PythonPathsSearchCtx, .file = file))
        {
            EMBED_CALL(cli_script_read, PythonPathsSearchCtx, .root = args->root, .top = args->top, .file = file,
                       .search = args->search);
        }
    }
}

// the order of two counts: the most used first, then by path
static int cli_py_count_order(const void *one, const void *other)
{
    // Explicit casts read each record as a count of the list
    const CliPyCount *const first = (const CliPyCount *)one;
    const CliPyCount *const second = (const CliPyCount *)other;
    if (first->count != second->count)
    {
        return (first->count > second->count) ? -1 : 1;
    }
    return EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = first->path, .other_pointer = second->path);
}

// the cell of the published counts as the word holds it now, NULL where there is none. The caller is in a pass
static const CarcerMovableEntry *cli_py_counted_cell(void)
{
    // the atomic word holds the integer of the token's address
    return (const CarcerMovableEntry *)(embed_word)EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg,
                                                              .word = &s_counted);
}

// The tree at `root` searched, its counts sorted once into a cell of this call. Then a published cell of them takes
// the place of the one there. The passes before the exchange drain before the old cell goes back. The records,
// for the caller to give back, with their count in `counts_out`. NULL where there are none
static CliPyCount *cli_py_searched(const char *root, unsigned int *counts_out)
{
    char top[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = root, .full = top,
                    .capacity = sizeof(top)))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = top, .src = root, .bytes = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_POOL_BYTES}) + 1u});
    }
    CliPySearch search = {.counted = {NULL, 0ULL}, .counts = 0u, .seen = {NULL, 0ULL}, .seens = 0u};
    PythonPathsSearchCtx searched = {.root = root, .top = top, .search = &search};
    (void)EMBED_CALL(cli_files_root_paths.each, CliFilesRootPathsCfg, .root = root, .each = python_files_searched,
                     .context = &searched);
    // the counts read out of their cell into one of this call, and sorted once
    CliPyCount *const records = (search.counts != 0u)
                                    ? g_platform_guard->temporary_buf_alloc(
                                          (unsigned long long)search.counts * sizeof(CliPyCount), g_cli_python_owner)
                                    : NULL;
    const unsigned int counts = (records != NULL) ? search.counts : 0u;
    if (records != NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = search.counted.cell,
                                                                     .offset = 0ULL,
                                                                     .dst = records,
                                                                     .bytes = (embed_word)counts * sizeof(CliPyCount)});
        EMBED_CALL(cli_sort, CliSortCfg, .base = records, .count = counts, .size = sizeof(records[0]),
                   .order = cli_py_count_order);
    }
    (void)g_platform_guard->movable_buf_release(search.counted.cell, g_cli_python_owner);
    (void)g_platform_guard->movable_buf_release(search.seen.cell, g_cli_python_owner);
    CliPySearchHead head = {.at = cli_clock_milliseconds(), .counts = counts};
    memor.cpy(&(MemoriaCfg){.dst = head.root,
                            .src = root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_POOL_BYTES}) + 1u});
    const unsigned long long record_bytes = (unsigned long long)counts * sizeof(CliPyCount);
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(sizeof(head) + record_bytes, g_cli_python_owner);
    // the cell taken holds the head and the records whole, and so each write into it goes
    const int made =
        (cell != NULL) &&
        g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = cell, .offset = 0ULL, .src = &head, .bytes = sizeof(head)}) && // GCOVR_EXCL_BR_WITHOUT_HIT: 2/4
        ((counts == 0u) || g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                               .cell = cell, .offset = sizeof(head), .src = records, .bytes = record_bytes}));
    if (made)
    {
        // the token goes through the atomic word as the integer of its address
        const CarcerMovableEntry *const before = (const CarcerMovableEntry *)(embed_word)EMBED_CALL(
            embed_atomic_word_exchange, EmbedAtomicWordExchangeCfg, .word = &s_counted,
            .value = (embed_atomic_word_value)(embed_word)cell);
        EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_counted_turnstiles);
        (void)g_platform_guard->movable_buf_release(before, g_cli_python_owner);
    }
    else
    {
        (void)g_platform_guard->movable_buf_release(cell, g_cli_python_owner);
    }
    *counts_out = counts;
    return records;
}

unsigned int cli_python_paths(const CliPythonPathsCfg *args)
{
    const char *root = args->root;
    // the first `max` records of the published counts copied out inside one pass, where they are of this tree and fresh
    CliPySearchHead head = {.counts = 0u};
    CliPyCount *records = NULL;
    unsigned int count = 0u;
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_counted_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&head);
    const CarcerMovableEntry *const cell = cli_py_counted_cell();
    if (cell != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
    }
    const int fresh = (cell != NULL) &&
                      cellul.eq(&(CatenaFinitaCfg){.src = head.root, .other = root, .cap = CLI_POOL_BYTES}) &&
                      ((cli_clock_milliseconds() - head.at) < CLI_PY_FRESH_FOR);
    if (fresh)
    {
        count = (head.counts < args->max) ? head.counts : args->max;
        records = (count != 0u) ? g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(CliPyCount),
                                                                        g_cli_python_owner)
                                : NULL;
        count = (records != NULL) ? count : 0u;
        if (records != NULL)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = cell, .offset = sizeof(head), .dst = records, .bytes = (embed_word)count * sizeof(CliPyCount)});
        }
    }
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_counted_turnstiles, place);
    if (!fresh)
    {
        unsigned int counts = 0u;
        records = cli_py_searched(root, &counts);
        count = (counts < args->max) ? counts : args->max;
    }
    // each path goes to `each` after the pass, so that `each` may call the search again
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(args->each, CliEachPathCfg, .context = args->context, .path = records[at].path);
    }
    g_platform_guard->buf_release(records, g_cli_python_owner);
    return count;
}
