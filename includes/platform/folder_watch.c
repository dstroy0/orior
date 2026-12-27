// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// folder_watch.c: the folders the program keeps as its own files, each one open from the program's start to its end.
// A change under a folder calls its `changed` on the watch's own thread once the changes rest
// FOLDER_WATCH_QUIET_MS. How the changes come is the system's (folder_watch.h)
#include "folder_watch.h"
#include "../base/system_calls/query_calls.h"
#include "../base/system_calls/system_calls.h"

// the max folders the program keeps open
#define FOLDER_WATCHES 4u

static FolderWatch s_watches[FOLDER_WATCHES];

// the ring of the jobs that read and write the stop and the end of each watch
static JobRing s_watches_jobs = JOB_RING_INIT(s_watches_jobs);

// One look at a flag of a watch as a job of the ring: the watch, and the flag as the job ends
typedef struct
{
    FolderWatch *watch;
    int flag;
} FolderWatchJobFlag;

// the job that marks the thread of the watch ended
static void folder_watch_ended_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    FolderWatchJobFlag *const look = (FolderWatchJobFlag *)context;
    look->watch->ended = 1;
}

// the job that reads whether the thread of the watch ended
static void folder_watch_ended_read_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    FolderWatchJobFlag *const look = (FolderWatchJobFlag *)context;
    look->flag = look->watch->ended;
}

// the job that sets the stop of the watch to the flag, and the end of its thread to 0 where the flag is 0
static void folder_watch_stop_set_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    FolderWatchJobFlag *const look = (FolderWatchJobFlag *)context;
    look->watch->stop = look->flag;
    look->watch->ended = look->flag ? look->watch->ended : 0;
}

// the job that reads whether the stop of the watch came
static void folder_watch_stop_read_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    FolderWatchJobFlag *const look = (FolderWatchJobFlag *)context;
    look->flag = look->watch->stop;
}

int folder_watch_stopping(FolderWatch *watch)
{
    FolderWatchJobFlag look = {watch, 0};
    job_ring_run(&s_watches_jobs, folder_watch_stop_read_job, &look);
    return look.flag;
}

// A walk of a folder's tree. It holds the watch, the path of the entry the walk is at with its length, and the depth.
// It also holds the fold of each file's size and time
typedef struct
{
    FolderWatch *watch;
    char path[PATH_MAX_LEN];
    unsigned long long length;
    unsigned int depth;
    unsigned long long stamp;
} FolderWatchWalk;

// the file at the walk's path folded into the walk's stamp, its size and its time with the length of its path
static void folder_watch_file_put(FolderWatchWalk *walk)
{
    unsigned long long size = 0ULL;
    unsigned long long changed = 0ULL;
    (void)EMBED_CALL(path_size_internal.file_stamp, PathSizeCtx, .path = walk->path, .size_pointer = &size,
                     .changed = &changed);
    walk->stamp = (walk->stamp ^ changed ^ (size << 20u) ^ walk->length) * 1099511628211ULL;
}

// one entry of a folder put after the walk's path: a folder put under the watch and walked into, a file folded in
static void folder_watch_entry(const EachNameIsFolderCfg *args)
{
    FolderWatchWalk *const walk = (FolderWatchWalk *)args->context;
    const unsigned long long at = walk->length;
    VerbaLinea line = {walk->path, EMBED_SIZEOF(walk->path), at};
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    const unsigned long long length = mmgr_line_finish(&line);
    if ((length != 0ULL) && args->is_folder && (walk->depth < FOLDER_WATCH_DEPTH))
    {
        folder_watch_folder_put(walk->watch, walk->path);
        walk->length = length;
        walk->depth += 1u;
        (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = walk->path,
                         .each = folder_watch_entry, .context_bytess = walk);
        walk->depth -= 1u;
    }
    else if ((length != 0ULL) && !args->is_folder)
    {
        folder_watch_file_put(walk);
    }
    walk->length = at;
    walk->path[at] = '\0';
}

unsigned long long folder_watch_walked(FolderWatch *watch)
{
    FolderWatchWalk walk = {.watch = watch, .depth = 0u, .stamp = 1469598103934665603ULL};
    VerbaLinea line = {walk.path, EMBED_SIZEOF(walk.path), 0ULL};
    mmgr_line_put(&line, watch->folder);
    walk.length = mmgr_line_finish(&line);
    folder_watch_folder_put(watch, walk.path);
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = walk.path,
                     .each = folder_watch_entry, .context_bytess = &walk);
    return walk.stamp;
}

void folder_watch_ended(FolderWatch *watch)
{
    FolderWatchJobFlag look = {watch, 1};
    job_ring_run(&s_watches_jobs, folder_watch_ended_job, &look);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &watch->wake);
}

int folder_watch_start(const FolderWatchCtx *args)
{
    unsigned int at = 0u;
    while ((at < FOLDER_WATCHES) && s_watches[at].running)
    {
        at += 1u;
    }
    if (at == FOLDER_WATCHES)
    {
        return 0;
    }
    FolderWatch *const watch = &s_watches[at];
    VerbaLinea line = {watch->folder, EMBED_SIZEOF(watch->folder), 0ULL};
    mmgr_line_put(&line, args->folder);
    if ((mmgr_line_finish(&line) == 0ULL) || !folder_watch_opened(watch))
    {
        return 0;
    }
    watch->changed = args->changed;
    FolderWatchJobFlag look = {watch, 0};
    job_ring_run(&s_watches_jobs, folder_watch_stop_set_job, &look);
    watch->thread = (Thread){folder_watch_run, watch, PLATFORM_PRIORITY_WORK};
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &watch->thread))
    {
        // the thread's loop runs here with the stop sent first: it ends at once and closes the system's parts
        look.flag = 1;
        job_ring_run(&s_watches_jobs, folder_watch_stop_set_job, &look);
        folder_watch_stop_sent(watch);
        folder_watch_run(watch);
        folder_watch_closed(watch);
        return 0;
    }
    watch->running = 1;
    return 1;
}

void folder_watch_stop(void)
{
    for (unsigned int at = 0u; at < FOLDER_WATCHES; at += 1u)
    {
        FolderWatch *const watch = &s_watches[at];
        if (!watch->running)
        {
            continue;
        }
        FolderWatchJobFlag look = {watch, 1};
        job_ring_run(&s_watches_jobs, folder_watch_stop_set_job, &look);
        folder_watch_stop_sent(watch);
        // the call reads the wake before the test. Thus an end that comes between the two ends the wait at once
        for (;;)
        {
            const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &watch->wake);
            job_ring_run(&s_watches_jobs, folder_watch_ended_read_job, &look);
            if (look.flag)
            {
                break;
            }
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &watch->wake, .seen = seen);
        }
        folder_watch_closed(watch);
        watch->running = 0;
    }
}
