// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_shared.c: the calls of the platform that are the same on each system. Each rests on the calls of the
// system files (windows/platform_windows.c, posix/platform_posix.c) and their facts, and none calls the system itself.
// It takes no cell of the pool. Thus a program with a pool of its own links it too
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"
#include "platform_internal.h"

// Whether the system starts processes at all. iOS starts none, and every other system that the platform builds for
// does
#if defined(__APPLE__) && defined(__has_include)
#if __has_include(<TargetConditionals.h>)
#include <TargetConditionals.h>
#endif
#endif
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
#define PLATFORM_STARTS_PROGRAMS 0
#else
#define PLATFORM_STARTS_PROGRAMS 1
#endif

// what the workers of one run of items share: the counter of the next item, the mark of a failure, and the work
typedef struct
{
    embed_atomic_u64 next;
    embed_atomic_u32 failed;
    unsigned long long items;
    int (*work)(void *context, unsigned long long item);
    void *context;
} PlatformEach;

// one worker: the next item from the counter, until the items run out or one failed
static void platform_each_run(void *supplied)
{
    // Explicit cast takes the pointer that the run gave as the state that its workers share
    PlatformEach *const each = (PlatformEach *)supplied;
    for (;;)
    {
        const EmbedAtomicU64FetchAddCfg take = {&each->next, 1ULL};
        const unsigned long long item = embed_atomic_u64_fetch_add(&take);
        const EmbedAtomicU32LoadCfg seen = {&each->failed};
        if ((item >= each->items) || (embed_atomic_u32_load(&seen) != 0u))
        {
            return;
        }
        if (each->work(each->context, item) == 0)
        {
            const EmbedAtomicU32StoreCfg mark = {&each->failed, 1u};
            embed_atomic_u32_store(&mark);
        }
    }
}

int platform_each(unsigned long long items, unsigned long long workers,
                  int (*work)(void *context, unsigned long long item), void *context)
{
    PlatformEach each = {EMBED_ATOMIC_INIT(0ULL), EMBED_ATOMIC_INIT(0u), items, work, context};
    const unsigned long long asked = (workers < items) ? workers : items;
    const unsigned long long most = (asked < PLATFORM_EACH_WORKERS) ? asked : PLATFORM_EACH_WORKERS;
    PlatformWorker started[PLATFORM_EACH_WORKERS];
    for (unsigned long long worker = 1ULL; worker < most; worker += 1ULL)
    {
        (void)platform_worker_started(&started[worker], platform_each_run, &each);
    }
    platform_each_run(&each);
    for (unsigned long long worker = 1ULL; worker < most; worker += 1ULL)
    {
        platform_worker_joined(&started[worker]);
    }
    const EmbedAtomicU32LoadCfg seen = {&each.failed};
    return (embed_atomic_u32_load(&seen) == 0u) ? 1 : 0;
}

// 1 once the process takes the remote mode. A process sets it before its first thread, and every thread reads it after
static int s_platform_programs_closed = (PLATFORM_STARTS_PROGRAMS == 0);

void platform_programs_closed(void)
{
    s_platform_programs_closed = 1;
}

int platform_programs_open(void)
{
    return !s_platform_programs_closed;
}

unsigned long long platform_epoch_seconds(void)
{
    return platform_epoch_microseconds() / 1000000ULL;
}

int platform_folder_made(const char *path)
{
    // a folder that platform_folder_made makes is the reader's to change, and every reader's to read and to search
    return platform_folder_made_as(path, 0755u);
}

int platform_folders_made(const char *path, unsigned int mode)
{
    char prefix[PLATFORM_PATH_BYTES];
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = EMBED_SIZEOF(prefix));
    if (length >= EMBED_SIZEOF(prefix))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = prefix, .src = path, .bytes = length + 1u);
    // Each run of bytes up to a separator is one folder along the path, and the end of the path ends the last. An
    // empty run is no folder: it is a separator after a separator, or the start of a shared path. A run that ends in
    // the mark of a drive is the drive's own name, which is no folder to make
    embed_word at = 0u;
    while (at < length)
    {
        const embed_word run = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = prefix + at, .cap = length - at,
                                          .other = platform_separators());
        at += run;
        // an empty run reads no byte before it, since `at` stays where it was
        const int drive = (run != 0u) && (platform_drive_mark() != '\0') && (prefix[at - 1u] == platform_drive_mark());
        if ((run != 0u) && !drive)
        {
            const char retained = prefix[at];
            prefix[at] = '\0';
            (void)platform_folder_made_as(prefix, mode);
            prefix[at] = retained;
        }
        at += 1u;
    }
    return platform_folder_is(path);
}
