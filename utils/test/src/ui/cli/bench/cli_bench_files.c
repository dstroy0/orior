// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_bench_files.c: the bench's passes over the tree's files as files: the corpus read by several threads at once,
// through the cells or through the system's allocator alone; the view of the tree's files picked as a search picks it;
// and the tree searched as the window's search does it
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/code/symbols.h"
#include "../../../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../../../ui/cli/src/editor/files.h"
#include "../../../../../../ui/cli/src/editor/files_internal.h"
#include "bench.h"
#include "embed_types.h"

// The corpus read by several threads at once: the corpus, the next file to read, how many threads still run, their
// wake, and whether the reads go through the system's allocator alone
typedef struct
{
    const BenchCorpus *corpus;
    unsigned int next;
    unsigned int running;
    int plain;
    Wake wake;
} BenchReaders;

static BenchReaders s_readers = {NULL, 0u, 0u, 0, WAKE_INIT};

// each file read in turn: through the cells, or through the system's allocator alone where the readers are plain
static void readers_run(void *context)
{
    (void)context;
    const BenchCorpus *const corpus = s_readers.corpus;
    for (;;)
    {
        const unsigned int index = s_readers.next;
        s_readers.next += (index < corpus->count) ? 1u : 0u;
        if (index >= corpus->count)
        {
            break;
        }
        unsigned long long size = 0ULL;
        if (s_readers.plain)
        {
            // capacity for the whole file from the system's allocator, outside the cells
            unsigned char *capacity = EMBED_CALL(path_size_internal.file_size, PathSizeCtx,
                                                 .path = corpus->paths[index], .size_pointer = &size)
                                          ? platform_cell_taken((size_t)size + 1u, platform_place_g_program_owner,
                                                                PLATFORM_TIER_TEMPORARY)
                                          : NULL;
            if (capacity != NULL)
            {
                (void)EMBED_CALL(path_from_internal.file_read_at, PathFromCtx, .path = corpus->paths[index],
                                 .from = 0ULL, .bytes_bytes = capacity, .count_u64 = size, .got = &size);
            }
            platform_cell_released(capacity, platform_place_g_program_owner);
            continue;
        }
        const unsigned char *const bytes =
            EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = corpus->paths[index],
                       .size_pointer = &size, .owner = g_checks_owner);
        g_platform_guard->buf_release((void *)(embed_word)bytes, (g_checks_owner));
    }
    s_readers.running -= 1u;
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_readers.wake);
}

BenchMeasure bench_files_read_by(const BenchCorpus *corpus, unsigned int threads, int plain)
{
    BenchMeasure measure = {0ULL, ~0ULL};
    static Thread s_thread[16];
    threads = (threads > 16u) ? 16u : threads;
    s_readers.corpus = corpus;
    s_readers.plain = plain;
    for (unsigned int round = 0u; round < corpus->repeat; round += 1u)
    {
        s_readers.next = 0u;
        s_readers.running = threads;
        const unsigned long long began = clock_microseconds();
        for (unsigned int at = 0u; at < threads; at += 1u)
        {
            s_thread[at] = (Thread){readers_run, NULL, PLATFORM_PRIORITY_WORK};
            if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_thread[at]))
            {
                readers_run(NULL);
            }
        }
        while (s_readers.running > 0u)
        {
            EMBED_CALL(wake_internal.wake_wait, WakeCtx, .wake = &s_readers.wake);
        }
        const unsigned long long consumed = clock_microseconds() - began;
        measure.bytes = corpus->whole;
        measure.min = (consumed < measure.min) ? consumed : measure.min;
    }
    return measure;
}

static int picked_include(const EachPathCfg *args)
{
    (void)args;
    return 1;
}

BenchMeasure bench_picked(const BenchCorpus *corpus)
{
    BenchMeasure measure = {0ULL, ~0ULL};
    char under[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = corpus->root, .relative = "ui/cli/src", .joined = under);
    for (unsigned int round = 0u; round < corpus->repeat; round += 1u)
    {
        // the view is read once, as the window caches it between searches; the first repeat pays for it
        if (round == 0u)
        {
            tree_forgotten();
        }
        Picked picked = {NULL, 0u, 0ULL};
        const unsigned long long began = clock_microseconds();
        (void)EMBED_CALL(cli_files_picked_internal.pick, CliFilesPickedCtx, .picked = &picked, .root = under,
                         .filter = picked_include, .context = NULL);
        const unsigned long long consumed = clock_microseconds() - began;
        EMBED_CALL(cli_files_picked_internal.picked_let, CliFilesPickedCtx, .picked = &picked);
        measure.bytes = corpus->whole;
        measure.min = (consumed < measure.min) ? consumed : measure.min;
    }
    return measure;
}

BenchMeasure bench_search(const BenchCorpus *corpus, const char *needle)
{
    BenchMeasure measure = {0ULL, ~0ULL};
    char under[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = corpus->root, .relative = "ui/cli/src", .joined = under);
    const unsigned long long out_capacity = 1ULL << 20u;
    char *const out_cell = g_platform_guard->temporary_buf_alloc(out_capacity, g_checks_owner);
    VerbaLinea out = mmgr_line_over(out_cell, out_capacity);
    for (unsigned int round = 0u; round < corpus->repeat; round += 1u)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const CliPatterns none = {0};
        out.at = 0ULL;
        if (round == 0u)
        {
            tree_forgotten();
        }
        const unsigned long long began = clock_microseconds();
        (void)EMBED_CALL(cli_files_root_out_err_msg.search, FilesRootOutErrMsgCfg, .root = under, .query = needle,
                         .how = (CliSearching){0, 0, 0, 0}, .set = &none, .out = &out, .err_msg = &err_msg);
        const unsigned long long consumed = clock_microseconds() - began;
        measure.bytes = corpus->whole;
        measure.min = (consumed < measure.min) ? consumed : measure.min;
    }
    g_platform_guard->buf_release(out.out, g_checks_owner);
    return measure;
}
