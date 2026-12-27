// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sweep.c: the host swept, in a run of its own. That is a list walk of the sizes that the run's writer and the editor's
// file window take. The call times each entry on the run's one clock. The nanoseconds that it took a MiB go a word each
// in the run's blob `sweep`, with an entry's QUERY_SWEEP_ROUNDS words together. Each round starts one entry further
// along than the round before.
//
// Then each entry's median over every recorded sweep. Once QUERY_SWEEP_MIN sweeps report, the call writes
// platform_host.h for the writer and files_host.js for the window, from the fastest
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../file_defs/qry/writer/qry_writer_internal.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "retention_internal.h"

// An entry of the sweep: what it times, its size, and what it does at that size, the bytes done or 0
typedef struct
{
    const char *what;
    unsigned long long size;
    unsigned long long (*act)(const QuerySizeCfg *args);
} QuerySweepEntry;
// the sweeps' run folder, and the files written from them. Also the rounds that the call times an entry, and the least
// sweeps that it writes the files from. Then how far past the fastest a smaller slice still counts, in parts a
// thousand. Last, the bytes that the call times over
#define QUERY_SWEEPS "build/qry_sweep/qry"
#define QUERY_SWEEP_HOST_HEADER "includes/platform/platform_host.h"
#define QUERY_SWEEP_ROUNDS 3u
#define QUERY_SWEEP_MIN 3u
#define QUERY_SWEEP_SLICE_ADJACENT 50ULL
#define QUERY_SWEEP_WRITE_BYTES (256ULL << 20u)
#define QUERY_SWEEP_READ_BYTES (64ULL << 20u)

// the scratch every entry works in: a file's path, and the bytes written and read
static char s_scratch[QUERY_PATH_MAX_LEN];
static unsigned char *s_bytes;
static volatile unsigned long long s_read_sum;

// a run's region made whole for a request of `size` bytes, as the writer makes it, and every page of it touched
static unsigned long long sweep_region(const QuerySizeCfg *args)
{
    unsigned long long members = 0ULL;
    unsigned long long positions = 0ULL;
    unsigned long long run_bytes = 0ULL;
    const unsigned long long whole = qry_shared_positioned(args->size, &members, &positions, &run_bytes);
    QryShared *const shared = qry_writer_shared_made(s_scratch, whole);
    if (shared == EMBED_NULL)
    {
        return 0ULL;
    }
    unsigned char *const bytes = (unsigned char *)shared;
    for (unsigned long long page = 4096ULL; page < whole; page += 4096ULL)
    {
        bytes[page] = 1u;
    }
    qry_writer_shared_released(shared);
    return whole;
}

// the writer's write call: a file written whole `size` bytes a call, flushed to the disk and taken away
static unsigned long long sweep_write(const QuerySizeCfg *args)
{
    const long long file = platform_file_made(s_scratch);
    int whole = (file >= 0LL);
    for (unsigned long long at = 0ULL; whole && (at < QUERY_SWEEP_WRITE_BYTES); at += args->size)
    {
        whole = platform_file_put(file, s_bytes + (at % QUERY_SWEEP_READ_BYTES), args->size);
    }
    whole = (file >= 0LL) && platform_file_closed(file) && whole;
    (void)platform_file_removed(s_scratch);
    return whole ? QUERY_SWEEP_WRITE_BYTES : 0ULL;
}

// the window's slice: a file mapped, `size` bytes of it read and let go, as the editor reads a slice, over the file
static unsigned long long sweep_slice(const QuerySizeCfg *args)
{
    unsigned long long size = args->size;
    if (!EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_scratch,
                    .bytes = s_bytes, .size = QUERY_SWEEP_READ_BYTES))
    {
        return 0ULL;
    }
    unsigned long long sum = 0ULL;
    for (unsigned long long at = 0ULL; at < QUERY_SWEEP_READ_BYTES; at += size)
    {
        unsigned long long mapped = 0ULL;
        const unsigned char *const bytes = platform_file_mapped(s_scratch, &mapped);
        for (unsigned long long byte = at; (bytes != EMBED_NULL) && (byte < (at + size)) && (byte < mapped);
             byte += 1ULL)
        {
            sum += bytes[byte];
        }
        if (bytes != EMBED_NULL)
        {
            platform_file_unmapped(bytes, mapped);
        }
    }
    s_read_sum = sum;
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_scratch);
    return QUERY_SWEEP_READ_BYTES;
}

static const QuerySweepEntry s_entries[] = {
    {"region", 16ULL << 20u, sweep_region},  {"region", 64ULL << 20u, sweep_region},
    {"region", 256ULL << 20u, sweep_region}, {"region", 1ULL << 30u, sweep_region},
    {"write", 64ULL << 10u, sweep_write},    {"write", 256ULL << 10u, sweep_write},
    {"write", 1ULL << 20u, sweep_write},     {"write", 4ULL << 20u, sweep_write},
    {"write", 16ULL << 20u, sweep_write},    {"write", 64ULL << 20u, sweep_write},
    {"slice", 64ULL << 10u, sweep_slice},    {"slice", 128ULL << 10u, sweep_slice},
    {"slice", 256ULL << 10u, sweep_slice},   {"slice", 384ULL << 10u, sweep_slice},
    {"slice", 512ULL << 10u, sweep_slice},   {"slice", 1ULL << 20u, sweep_slice},
    {"slice", 2ULL << 20u, sweep_slice}};

#define QUERY_SWEEP_ENTRIES ((unsigned int)(EMBED_SIZEOF(s_entries) / EMBED_SIZEOF(s_entries[0])))

typedef struct
{
    const QuerySweepEntry *entry;
    const QueryContext *context_read;
    const char *relative;
    char *path;
    unsigned long long *timed;
    unsigned int count;
    const char *what;
    unsigned long long adjacent;
    const unsigned long long *median;
    QueryContext *context;
    const VerbaLinea *text;
    const QueryWriter *own;
} SweepCtx;
// the entry timed on the run's clock: the nanoseconds it took a MiB, 0 where it did nothing
EMBED_INLINE unsigned long long sweep_time(const SweepCtx *args)
{
    const unsigned long long began = qry_member_clock();
    const unsigned long long bytes = EMBED_CALL(args->entry->act, QuerySizeCfg, .size = args->entry->size);
    return (bytes != 0ULL) ? (((qry_member_clock() - began) << 20u) / bytes) : 0ULL;
}

// `relative` under the tree's top joined into `path`, sized for QUERY_PATH_MAX_LEN
EMBED_INLINE void sweep_path(const SweepCtx *args)
{
    VerbaLinea line = {args->path, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->context_read->root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->relative);
    (void)mmgr_line_finish(&line);
}

// the median of the `count` timings at `timed`, sorted in place, 0 where there are none
EMBED_INLINE unsigned long long sweep_median(const SweepCtx *args)
{
    for (unsigned int at = 1u; at < args->count; at += 1u)
    {
        const unsigned long long pivot = args->timed[at];
        unsigned int place = at;
        while ((place > 0u) && (args->timed[place - 1u] > pivot))
        {
            args->timed[place] = args->timed[place - 1u];
            place -= 1u;
        }
        args->timed[place] = pivot;
    }
    return (args->count != 0u) ? args->timed[args->count / 2u] : 0ULL;
}

// the size of `what` whose median is least, or the smallest within `adjacent` parts a thousand of that least
EMBED_INLINE unsigned long long sweep_alloc(const SweepCtx *args)
{
    unsigned long long min = ~0ULL;
    unsigned long long reserved = 0ULL;
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        for (unsigned int entry = 0u; entry < QUERY_SWEEP_ENTRIES; entry += 1u)
        {
            const int ours =
                (args->median[entry] != 0ULL) &&
                cellul.eq(&(CatenaFinitaCfg){.src = s_entries[entry].what, .other = args->what, .cap = 16u});
            min = (ours && (pass == 0u) && (args->median[entry] < min)) ? args->median[entry] : min;
            reserved = (ours && (pass == 1u) && ((reserved == 0ULL) || (s_entries[entry].size < reserved)) &&
                        ((args->median[entry] * 1000ULL) <= (min * (1000ULL + args->adjacent))))
                           ? s_entries[entry].size
                           : reserved;
        }
    }
    return reserved;
}

// the file at the tree's `relative` written with `text` where it contains anything else, and reported
EMBED_INLINE void sweep_on_write(const SweepCtx *args)
{
    QueryContext *context = args->context;
    const VerbaLinea *text = args->text;
    char path[QUERY_PATH_MAX_LEN];
    EMBED_CALL(sweep_path, SweepCtx, .context_read = context, .relative = args->relative, .path = path);
    static unsigned char s_was[4096];
    const unsigned long long was = qry_member_file_read(path, s_was, EMBED_SIZEOF(s_was));
    const int same =
        (was == text->at) && (memor.cmp(&(MemoriaCfg){.src = s_was, .other = text->out, .bytes = was}) == 0);
    const int written = same || EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                           .path = path, .bytes = text->out, .size = text->at);
    char print_buf[QUERY_PATH_MAX_LEN + 64u];
    VerbaLinea line = {print_buf, EMBED_SIZEOF(print_buf), 0ULL};
    mmgr_line_put(&line, "  ");
    mmgr_line_put(&line, args->relative);
    const char *const outcome = written ? " written" : " could not be written";
    mmgr_line_put(&line, same ? " stays as it was" : outcome);
    (void)mmgr_line_finish(&line);
    EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context, .text = print_buf);
}

// every sweep recorded walked, each entry's timings gathered, and platform_host.h and files_host.js written from their
// medians: 0, or 1 where fewer than QUERY_SWEEP_MIN sweeps report
EMBED_INLINE int sweep_pick(const SweepCtx *args)
{
    QueryContext *context = args->context;
    const QueryWriter *own = args->own;
    char folder[QUERY_PATH_MAX_LEN];
    EMBED_CALL(sweep_path, SweepCtx, .context_read = context, .relative = QUERY_SWEEPS, .path = folder);
    QueryRuns runs;
    (void)EMBED_CALL(query_folder_runs_internal.runs_alloc, QueryFolderRunsCtx, .folder = folder, .runs = &runs);
    const unsigned int capacity = runs.count * QUERY_SWEEP_ROUNDS;
    unsigned long long *const rates =
        (capacity != 0u) ? g_platform_guard->temporary_buf_alloc(
                               (unsigned long long)QUERY_SWEEP_ENTRIES * capacity * 8ULL, g_query_owner)
                         : EMBED_NULL;
    unsigned int sweeps = 0u;
    for (unsigned int at = 0u; (rates != EMBED_NULL) && (at < runs.count); at += 1u)
    {
        QueryWriter writer;
        EMBED_CALL(query_retention_own_internal.writer_get, QueryRetentionOwnCtx, .own = own, .qry = runs.path[at],
                   .writer = &writer);
        const unsigned char *blob = EMBED_NULL;
        unsigned long long size = 0ULL;
        if (EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = &writer, .name = "sweep",
                       .bytes_u8s = &blob, .size_pointer = &size) &&
            (size == (QUERY_SWEEP_ENTRIES * QUERY_SWEEP_ROUNDS * 8ULL)))
        {
            for (unsigned int entry = 0u; entry < QUERY_SWEEP_ENTRIES; entry += 1u)
            {
                memor.cpy(&(MemoriaCfg){.dst = rates + (entry * capacity) + (sweeps * QUERY_SWEEP_ROUNDS),
                                        .src = blob + (entry * QUERY_SWEEP_ROUNDS * 8u),
                                        .bytes = QUERY_SWEEP_ROUNDS * 8u});
            }
            sweeps += 1u;
        }
    }
    g_platform_guard->buf_release(runs.number, g_query_owner);
    g_platform_guard->buf_release(runs.path, g_query_owner);
    runs = (QueryRuns){EMBED_NULL, EMBED_NULL, 0u};
    unsigned long long median[QUERY_SWEEP_ENTRIES] = {0ULL};
    for (unsigned int entry = 0u; (sweeps >= QUERY_SWEEP_MIN) && (entry < QUERY_SWEEP_ENTRIES); entry += 1u)
    {
        // a time of 0 is an entry that did nothing, left out of its median
        unsigned int count = 0u;
        unsigned long long *const timed = rates + (entry * capacity);
        for (unsigned int at = 0u; at < (sweeps * QUERY_SWEEP_ROUNDS); at += 1u)
        {
            timed[count] = timed[at];
            count += (timed[at] != 0ULL) ? 1u : 0u;
        }
        median[entry] = EMBED_CALL(sweep_median, SweepCtx, .timed = timed, .count = count);
    }
    g_platform_guard->buf_release(rates, g_query_owner);
    const unsigned long long region =
        EMBED_CALL(sweep_alloc, SweepCtx, .what = "region", .adjacent = 0ULL, .median = median);
    const unsigned long long write =
        EMBED_CALL(sweep_alloc, SweepCtx, .what = "write", .adjacent = 0ULL, .median = median);
    const unsigned long long slice =
        EMBED_CALL(sweep_alloc, SweepCtx, .what = "slice", .adjacent = QUERY_SWEEP_SLICE_ADJACENT, .median = median);
    if ((region == 0ULL) || (write == 0ULL) || (slice == 0ULL))
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context,
                   .text = "  fewer sweeps report than the host's sizes are written from");
        return 1;
    }
    char text[1024];
    VerbaLinea header = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&header,
                  "// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR "
                  "LicenseRef-Commercial OR LicenseRef-Educational\n// platform_host.h: this host's sizes for the "
                  "platform's file writes, the fastest "
                  "of each size's median over the host's\n// sweeps, written by the sweep of the protocol and "
                  "read by platform.h\n#ifndef PLATFORM_HOST_H\n#define PLATFORM_HOST_H\n\n#define "
                  "PLATFORM_FILE_PIECE_BYTES ");
    mmgr_line_decimal(&header, write, 0u);
    mmgr_line_put(&header, "ull\n\n#endif\n");
    EMBED_CALL(sweep_on_write, SweepCtx, .context = context, .relative = QUERY_SWEEP_HOST_HEADER, .text = &header);
    return 0;
}

int query_sweep_run(const QueryLoopCfg *args)
{
    QueryContext *context = args->context;
    VerbaLinea *err_msg = args->err_msg;
    if (args->count != 0u)
    {
        mmgr_line_put(err_msg, command_line_message("sweep.sweep-takes-no-words"));
        return -1;
    }
    EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "QRY", .value = "");
    static QueryRun s_run;
    if (!EMBED_CALL(query_loops_context_run.context_start, QueryLoopsContextRunCfg, .context = context,
                    .run_out = &s_run, .folder = QUERY_SWEEPS, .err_msg = err_msg))
    {
        return -1;
    }
    EMBED_CALL(sweep_path, SweepCtx, .context_read = context, .relative = "build/qry_sweep/scratch.bin",
               .path = s_scratch);
    // the call gives the bytes back before it returns: the temporary tier, whose large region holds them
    s_bytes = g_platform_guard->temporary_buf_alloc(QUERY_SWEEP_READ_BYTES, g_query_owner);
    static unsigned long long s_rates[QUERY_SWEEP_ENTRIES][QUERY_SWEEP_ROUNDS];
    const int timed = s_bytes != EMBED_NULL;
    if (timed)
    {
        for (unsigned long long at = 0ULL; at < QUERY_SWEEP_READ_BYTES; at += 1ULL)
        {
            // the low byte of a scattered count
            s_bytes[at] = (unsigned char)((at * 2654435761ULL) >> 13u);
        }
        // the call does the first entry once before it records any time, to warm the pages and the caches
        (void)EMBED_CALL(sweep_time, SweepCtx, .entry = &s_entries[0]);
        for (unsigned int round = 0u; round < QUERY_SWEEP_ROUNDS; round += 1u)
        {
            for (unsigned int step = 0u; step < QUERY_SWEEP_ENTRIES; step += 1u)
            {
                const unsigned int entry = (round + step) % QUERY_SWEEP_ENTRIES;
                s_rates[entry][round] = EMBED_CALL(sweep_time, SweepCtx, .entry = &s_entries[entry]);
            }
        }
        (void)qry_member_append("sweep", s_rates, EMBED_SIZEOF(s_rates), QRY_CRITICAL);
    }
    g_platform_guard->buf_release(s_bytes, g_query_owner);
    s_bytes = EMBED_NULL;
    const QueryWriter own = s_run.writer;
    if (!EMBED_CALL(query_loops_context_run.context_end, QueryLoopsContextRunCfg, .context = context, .run_out = &s_run,
                    .err_msg = err_msg))
    {
        return -1;
    }
    if (!timed)
    {
        mmgr_line_put(err_msg, command_line_message("sweep.sweep-s-bytes-could"));
        return -1;
    }
    return EMBED_CALL(sweep_pick, SweepCtx, .context = context, .own = &own);
}

void query_swept_again(const QueryRetentionContextCtx *args)
{
    QueryContext *context = args->context;
    char text[32];
    unsigned long long hours = 0ULL;
    const int supplied = EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx,
                                    .name = "QRY_SWEEP_HOURS", .value_out = text, .capacity = EMBED_SIZEOF(text));
    hours = supplied
                ? EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = 0ULL,
                             .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}), .end = EMBED_NULL)
                : 0ULL;
    hours = (hours != 0ULL) ? hours : 12ULL;
    char folder[QUERY_PATH_MAX_LEN];
    EMBED_CALL(sweep_path, SweepCtx, .context_read = context, .relative = QUERY_SWEEPS, .path = folder);
    QueryRuns runs;
    (void)EMBED_CALL(query_folder_runs_internal.runs_alloc, QueryFolderRunsCtx, .folder = folder, .runs = &runs);
    int within = 0;
    for (unsigned int at = 0u; !within && (at < runs.count); at += 1u)
    {
        unsigned long long seconds = 0ULL;
        within = EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = runs.path[at],
                            .seconds = &seconds) &&
                 ((seconds + (hours * 3600ULL)) > query_now());
    }
    g_platform_guard->buf_release(runs.number, g_query_owner);
    g_platform_guard->buf_release(runs.path, g_query_owner);
    runs = (QueryRuns){EMBED_NULL, EMBED_NULL, 0u};
    char why[QUERY_LINE_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (within)
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context,
                   .text = "  a sweep of the host is newer than QRY_SWEEP_HOURS: none is run");
    }
    else if ((EMBED_CALL(query_loop.sweep_run, QueryLoopCfg, .context = context, .words = EMBED_NULL, .count = 0u,
                         .err_msg = &err_msg) < 0) &&
             (mmgr_line_finish(&err_msg) != 0ULL))
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context, .text = why);
    }
}
