// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// retention.c: the runs of the tree kept while the host is idle, in a run of their own. The call takes in turn every
// folder of the tree that contains a run. It skips one whose newest run's writer runs, which a loop still uses.
//
// For each run that is still a .qry, the call reads its writer's account: its records, its bytes and its time. It
// reports the folder's median rate beside every run that wrote at under half of it. Where the part is free, it stores
// each run but the newest as its crystal. The folder keeps only its newest QRY_RETAINED runs. The file retention_part.c
// tells whether the part is free, and gives the crystal's program.
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "retention_internal.h"

// The folders found that contain runs: where they are, in order, EMBED_NULL for a walk that counts them. Also their
// count and capacity
typedef struct
{
    char (*found)[QUERY_PATH_MAX_LEN];
    unsigned int founds;
    unsigned int capacity;
} QueryFoldersFound;
int query_account_read(const QueryRetentionBlobCtx *args)
{
    if (args->size != 48ULL)
    {
        return 0;
    }
    unsigned long long word_text[6];
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        word_text[at] = 0ULL;
        for (unsigned int byte = 0u; byte < 8u; byte += 1u)
        {
            word_text[at] |= (unsigned long long)args->blob[(at * 8u) + byte] << (8u * byte);
        }
    }
    args->account->records = word_text[0];
    args->account->bytes = word_text[1];
    args->account->corrupt = word_text[2];
    args->account->unplaced = word_text[3];
    args->account->panics = word_text[4];
    // the writer counts nanoseconds, and a run's are far below where a double loses a millisecond
    args->account->ms = (double)word_text[5] / 1000000.0;
    return 1;
}

double query_account_rate(const QueryRetentionCtx *args)
{
    return (args->account_read->ms > 0.0)
               ? (((double)args->account_read->bytes / 1048576.0) / (args->account_read->ms / 1000.0))
               : 0.0;
}

typedef struct
{
    QueryContext *context;
    const VerbaLinea *line;
    QueryFoldersFound *all;
    const char *folder;
    const QueryWriter *own;
    const char *displayed;
} RetentionCtx;
// `line` printed through the context and passed to the run as the stores' console
EMBED_INLINE void query_retention_print(const RetentionCtx *args)
{
    QueryContext *context = args->context;
    if (mmgr_line_ok(args->line))
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context, .text = args->line->out);
    }
}

// the order of two rates: below 0, 0 or above 0
static int query_rate_order(const void *left, const void *right)
{
    const double one = *(const double *)left;
    const double other = *(const double *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The folder's median rate over the runs' rates, `count` of them, and every run under half of it, as lines
void query_median_print(const QueryRetentionContextFolderCtx *args)
{
    QueryContext *context = args->context;
    if (args->count == 0u)
    {
        return;
    }
    // the rates sorted in one cell of twice their count, the second half the room of the sort (settle.c). The cell ends
    // with this call: the temporary tier
    double *const sorted = g_platform_guard->temporary_buf_alloc(
        2ULL * (unsigned long long)args->count * EMBED_SIZEOF(double), g_query_owner);
    if (sorted == EMBED_NULL)
    {
        return;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = sorted, .src = args->rates, .bytes = (embed_word)args->count * EMBED_SIZEOF(double)});
    (void)memor.sort(&(MemoriaCfg){.dst = sorted,
                                   .bytes = EMBED_SIZEOF(double),
                                   .scratch = sorted + args->count,
                                   .count = args->count,
                                   .order = query_rate_order});
    const double median = sorted[((args->count + 1u) / 2u) - 1u];
    g_platform_guard->buf_release(sorted, g_query_owner);
    char text[QUERY_PATH_MAX_LEN + 128u];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "  ");
    mmgr_line_put(&line, args->folder);
    mmgr_line_put(&line, ": ");
    mmgr_line_decimal(&line, args->count, 0u);
    mmgr_line_put(&line, " runs read, the median ");
    // a rate rounded to the whole MiB a second, far below what an unsigned long long represents
    mmgr_line_decimal(&line, (unsigned long long)(median + 0.5), 0u);
    mmgr_line_put(&line, " MiB/s");
    mmgr_line_finish(&line);
    EMBED_CALL(query_retention_print, RetentionCtx, .context = context, .line = &line);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (args->rates[at] < (median / 2.0))
        {
            line.at = 0ULL;
            mmgr_line_put(&line, "    ");
            mmgr_line_put(&line, args->names[at]);
            mmgr_line_put(&line, " wrote at under half the median");
            mmgr_line_finish(&line);
            EMBED_CALL(query_retention_print, RetentionCtx, .context = context, .line = &line);
        }
    }
}

// One folder walked: the folders found, the folder, and whether it contains a run
typedef struct
{
    QueryFoldersFound *all;
    const char *folder;
    int has_run;
} QueryFoldersLevel;

EMBED_INLINE void query_folder_level(const RetentionCtx *args);

// an entry of a folder that the call walks. A folder under it gets its walk in turn, and the walk prunes .git and every
// `restored`. A run's .qry marks the folder as one that contains runs
static void query_folder_walk(const EachNameIsFolderCfg *args)
{
    QueryFoldersLevel *const level = (QueryFoldersLevel *)args->context;
    if (args->is_folder)
    {
        if ((!cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = ".git", .cap = POOL_BYTES})) &&
            (!cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "restored", .cap = POOL_BYTES})))
        {
            char path[QUERY_PATH_MAX_LEN];
            VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
            mmgr_line_put(&line, level->folder);
            mmgr_line_ch(&line, '/');
            mmgr_line_put(&line, args->name);
            if (mmgr_line_finish(&line) != 0ULL)
            {
                EMBED_CALL(query_folder_level, RetentionCtx, .all = level->all, .folder = path);
            }
        }
        return;
    }
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    // Explicit cast reads the byte as its code point
    level->has_run =
        level->has_run ||
        ((cellul.starts(&(CatenaFinitaCfg){.src = args->name, .other = "query", .cap = POOL_BYTES})) && (length > 9u) &&
         (cellul.eq(&(CatenaFinitaCfg){.src = args->name + length - 4u, .other = ".qry", .cap = POOL_BYTES})) &&
         ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->name[5]}) &&
         (cellul.chr(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES, .byte = '-'}) != EMBED_NULL));
}

// the folder `folder` and every folder under it walked, each that contains a run counted or stored in its sorted place
EMBED_INLINE void query_folder_level(const RetentionCtx *args)
{
    QueryFoldersLevel level = {args->all, args->folder, 0};
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
               .each = query_folder_walk, .context_bytess = &level);
    if (!level.has_run)
    {
        return;
    }
    if (args->all->found == EMBED_NULL)
    {
        args->all->founds += 1u;
        return;
    }
    if (args->all->founds >= args->all->capacity)
    {
        return;
    }
    unsigned int at = args->all->founds;
    while ((at > 0u) && (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = args->all->found[at - 1u],
                                    .other_pointer = args->folder) > 0))
    {
        memor.cpy(
            &(MemoriaCfg){.dst = args->all->found[at], .src = args->all->found[at - 1u], .bytes = QUERY_PATH_MAX_LEN});
        at -= 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->all->found[at],
                            .src = args->folder,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = POOL_BYTES}) + 1u});
    args->all->founds += 1u;
}

unsigned int query_folders_with_runs(const QueryRetentionRootFoundCtx *args)
{
    QueryFoldersFound all = {args->found, 0u, args->capacity};
    EMBED_CALL(query_folder_level, RetentionCtx, .all = &all, .folder = args->root);
    return all.founds;
}

void query_writer_get(const QueryRetentionOwnCtx *args)
{
    QueryWriter *writer = args->writer;
    *writer = *args->own;
    writer->member = 0;
    // the full path that its run started under names a run's shared memory. Thus the call names the run the same way
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = args->qry,
                    .full = writer->qry, .capacity = EMBED_SIZEOF(writer->qry)))
    {
        memor.cpy(&(MemoriaCfg){.dst = writer->qry,
                                .src = args->qry,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->qry, .cap = POOL_BYTES}) + 1u});
    }
}

// Each run of `folder` still a .qry with its writer's account read: a line each, then the folder's median and the runs
// under half of it
EMBED_INLINE void query_writers_read(const RetentionCtx *args)
{
    const QueryWriter *own = args->own;
    const char *folder = args->folder;
    // the runs listed, and the names and rates of those read, each in a cell of the runs' count
    QueryRuns list_entries;
    (void)EMBED_CALL(query_folder_runs_internal.runs_alloc, QueryFolderRunsCtx, .folder = folder,
                     .runs = &list_entries);
    const unsigned int runs = list_entries.count;
    char (*const names)[QUERY_PATH_MAX_LEN] =
        (runs > 0u)
            ? g_platform_guard->temporary_buf_alloc((unsigned long long)runs * QUERY_PATH_MAX_LEN, g_query_owner)
            : EMBED_NULL;
    double *const rates_of =
        (names != EMBED_NULL)
            ? g_platform_guard->temporary_buf_alloc((unsigned long long)runs * EMBED_SIZEOF(double), g_query_owner)
            : EMBED_NULL;
    unsigned int rates = 0u;
    for (unsigned int at = 0u; (rates_of != EMBED_NULL) && (at < runs); at += 1u)
    {
        const char *const path = list_entries.path[at];
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES});
        // A path of the list is the folder, a slash and a run's name, which starts `query`, a digit and a dash. Thus
        // it takes 8 bytes at least, and it holds a slash
        if ((length < 4u) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
            (!cellul.eq(&(CatenaFinitaCfg){.src = path + length - 4u, .other = ".qry", .cap = POOL_BYTES})))
        {
            continue;
        }
        QueryWriter writer;
        EMBED_CALL(query_retention_own_internal.writer_get, QueryRetentionOwnCtx, .own = own, .qry = path,
                   .writer = &writer);
        const unsigned char *blob = EMBED_NULL;
        unsigned long long size = 0ULL;
        QueryAccount account;
        if (!EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = &writer, .name = "writer",
                        .bytes_u8s = &blob, .size_pointer = &size) ||
            !EMBED_CALL(query_retention_blob_internal.account_read, QueryRetentionBlobCtx, .blob = blob, .size = size,
                        .account = &account))
        {
            continue;
        }
        const char *const name =
            EMBED_CALL(text_byte.last, TextByteCfg, .text = path, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                       .length_value = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}), .byte = '/')
                ? (EMBED_CALL(text_byte.last, TextByteCfg, .text = path,
                              .length_value = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}),
                              .byte = '/') +
                   1)
                : path; // GCOVR_EXCL_LINE
        char text[QUERY_PATH_MAX_LEN + 256u];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&line, "    ");
        mmgr_line_put(&line, name);
        mmgr_line_put(&line, ": ");
        mmgr_line_decimal(&line, account.bytes / 1048576ULL, 0u);
        mmgr_line_put(&line, " MiB in ");
        mmgr_line_decimal(&line, account.records, 0u);
        mmgr_line_put(&line, " records, ");
        // a run's milliseconds are far below what an unsigned long long represents
        mmgr_line_decimal(&line, (unsigned long long)account.ms, 0u);
        mmgr_line_put(&line, " ms; ");
        mmgr_line_decimal(&line, account.corrupt, 0u);
        mmgr_line_put(&line, " corrupt, ");
        mmgr_line_decimal(&line, account.unplaced, 0u);
        mmgr_line_put(&line, " without capacity, ");
        mmgr_line_decimal(&line, account.panics, 0u);
        mmgr_line_put(&line, " panics");
        mmgr_line_finish(&line);
        EMBED_CALL(query_retention_print, RetentionCtx, .context = args->context, .line = &line);
        memor.cpy(&(MemoriaCfg){.dst = names[rates],
                                .src = name,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}) + 1u});
        rates_of[rates] =
            EMBED_CALL(query_retention_internal.account_rate, QueryRetentionCtx, .account_read = &account);
        rates += 1u;
    }
    EMBED_CALL(query_retention_context_folder_internal.median_print, QueryRetentionContextFolderCtx,
               .context = args->context, .folder = args->displayed, .names = names, .rates = rates_of, .count = rates);
    g_platform_guard->buf_release(rates_of, g_query_owner);
    g_platform_guard->buf_release(names, g_query_owner);
    g_platform_guard->buf_release(list_entries.number, g_query_owner);
    g_platform_guard->buf_release(list_entries.path, g_query_owner);
    list_entries = (QueryRuns){EMBED_NULL, EMBED_NULL, 0u};
}

// One folder of runs kept. Where its newest run's writer runs, the call leaves it as it is. Else it reads its writers'
// accounts, and stores its runs as crystals where the caller gives `crystal`. Only the newest `max` stay
void query_retention_folder(const QueryRetentionContextOwnCtx *args)
{
    const char *folder = args->folder;
    unsigned int max = args->max;
    char displayed[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_capacity_path_name_internal.by_name, QueryCapacityPathNameCtx, .top = args->context->root,
               .path = folder, .name_out = displayed, .capacity = EMBED_SIZEOF(displayed));
    // the newest run of the folder, the first a walk visits newest first
    QueryRuns list_entries;
    (void)EMBED_CALL(query_folder_runs_internal.runs_alloc, QueryFolderRunsCtx, .folder = folder,
                     .runs = &list_entries);
    char newest_path[QUERY_PATH_MAX_LEN];
    memor.cpy(
        &(MemoriaCfg){.dst = newest_path,
                      .src = (list_entries.count != 0u) ? list_entries.path[0] : "",
                      .bytes = cellul.len(&(CatenaFinitaCfg){
                                   .src = (list_entries.count != 0u) ? list_entries.path[0] : "", .cap = POOL_BYTES}) +
                               1u});
    g_platform_guard->buf_release(list_entries.number, g_query_owner);
    g_platform_guard->buf_release(list_entries.path, g_query_owner);
    list_entries = (QueryRuns){EMBED_NULL, EMBED_NULL, 0u};
    char text[QUERY_PATH_MAX_LEN + 128u];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    if (newest_path[0] != '\0')
    {
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = newest_path, .cap = POOL_BYTES});
        QueryWriter newest;
        EMBED_CALL(query_retention_own_internal.writer_get, QueryRetentionOwnCtx, .own = args->own, .qry = newest_path,
                   .writer = &newest);
        // the newest path is the folder, a slash and a run's name, and it takes 8 bytes at least
        if ((length > 4u) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
            (cellul.eq(&(CatenaFinitaCfg){.src = newest_path + length - 4u, .other = ".qry", .cap = POOL_BYTES})) &&
            EMBED_CALL(query_writer_internal.writer_runs, QueryWriterCtx, .writer = &newest))
        {
            mmgr_line_put(&line, "  ");
            mmgr_line_put(&line, displayed);
            mmgr_line_put(&line, ": left as it is, its newest run's writer runs");
            mmgr_line_finish(&line);
            EMBED_CALL(query_retention_print, RetentionCtx, .context = args->context, .line = &line);
            return;
        }
    }
    EMBED_CALL(query_writers_read, RetentionCtx, .context = args->context, .own = args->own, .folder = folder,
               .displayed = displayed);
    if (args->crystal != EMBED_NULL)
    {
        EMBED_CALL(query_retention_context_own_internal.crystals, QueryRetentionContextOwnCtx, .context = args->context,
                   .own = args->own, .folder = folder, .crystal = args->crystal);
    }
    const unsigned int before = EMBED_CALL(query_folder_max_internal.runs_count, QueryFolderMaxCtx, .folder = folder);
    EMBED_CALL(query_folder_max_internal.runs_prune, QueryFolderMaxCtx, .folder = folder, .max = max);
    const unsigned int runs = EMBED_CALL(query_folder_max_internal.runs_count, QueryFolderMaxCtx, .folder = folder);
    line.at = 0ULL;
    mmgr_line_put(&line, "  ");
    mmgr_line_put(&line, displayed);
    mmgr_line_put(&line, ": ");
    mmgr_line_decimal(&line, runs, 0u);
    mmgr_line_put(&line, " of ");
    mmgr_line_decimal(&line, before, 0u);
    mmgr_line_put(&line, " runs retained");
    mmgr_line_finish(&line);
    EMBED_CALL(query_retention_print, RetentionCtx, .context = args->context, .line = &line);
}

void query_crystals_reject(const QueryRetentionContextFreePartCtx *args)
{
    QueryContext *context = args->context;
    if (!args->free_part && (args->why[0] != '\0'))
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context,
                   .text = "  no run is stored as its crystal this time:");
        char text[QUERY_LINE_MAX_LEN + 4u];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, args->why);
        mmgr_line_finish(&line);
        EMBED_CALL(query_retention_print, RetentionCtx, .context = context, .line = &line);
    }
    else if (args->free_part && !args->built)
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context,
                   .text = "  no run is stored as its crystal this time: the crystal's program is not built");
    }
}

int query_retention_run(const QueryLoopCfg *args)
{
    QueryContext *context = args->context;
    VerbaLinea *err_msg = args->err_msg;
    if (args->count != 0u)
    {
        mmgr_line_put(err_msg, command_line_message("retention.retention-takes-no-words"));
        return -1;
    }
    EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "QRY", .value = "");
    static QueryRun s_own;
    if (!EMBED_CALL(query_loops_context_run.context_start, QueryLoopsContextRunCfg, .context = context,
                    .run_out = &s_own, .folder = "build/qry_retention/qry", .err_msg = err_msg))
    {
        return -1;
    }
    char why[QUERY_LINE_MAX_LEN];
    VerbaLinea error_line = {why, EMBED_SIZEOF(why), 0ULL};
    const int free_part = EMBED_CALL(query_retention_context_err_msg_internal.part_free, QueryRetentionContextErrMsgCtx,
                                     .context = context, .err_msg = &error_line);
    static char s_crystal[QUERY_PATH_MAX_LEN];
    const int built = free_part && EMBED_CALL(query_retention_context_internal.crystal_build, QueryRetentionContextCtx,
                                              .context = context, .binary = s_crystal);
    EMBED_CALL(query_retention_context_free_part_internal.crystals_reject, QueryRetentionContextFreePartCtx,
               .context = context, .free_part = free_part, .why = (mmgr_line_finish(&error_line) != 0ULL) ? why : "",
               .built = built);
    // the call counts the folders that contain runs, then finds them into a cell of their count
    const unsigned int counted =
        EMBED_CALL(query_retention_root_found_internal.folders_with_runs, QueryRetentionRootFoundCtx,
                   .root = context->root, .found = EMBED_NULL, .capacity = 0u);
    char (*const folders_found)[QUERY_PATH_MAX_LEN] =
        (counted > 0u)
            ? g_platform_guard->temporary_buf_alloc((unsigned long long)counted * QUERY_PATH_MAX_LEN, g_query_owner)
            : EMBED_NULL;
    const unsigned int folders =
        (folders_found != EMBED_NULL)
            ? EMBED_CALL(query_retention_root_found_internal.folders_with_runs, QueryRetentionRootFoundCtx,
                         .root = context->root, .found = folders_found, .capacity = counted)
            : 0u;
    for (unsigned int at = 0u; at < folders; at += 1u)
    {
        EMBED_CALL(query_retention_context_own_internal.folder, QueryRetentionContextOwnCtx, .context = context,
                   .folder = folders_found[at], .crystal = built ? s_crystal : EMBED_NULL, .max = query_retain_max(),
                   .own = &s_own.writer);
    }
    g_platform_guard->buf_release(folders_found, g_query_owner);
    if (!EMBED_CALL(query_loops_context_run.context_end, QueryLoopsContextRunCfg, .context = context, .run_out = &s_own,
                    .err_msg = err_msg))
    {
        return -1;
    }
    EMBED_CALL(query_retention_context_internal.swept_again, QueryRetentionContextCtx, .context = context);
    return 0;
}
