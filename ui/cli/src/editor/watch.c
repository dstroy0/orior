// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// watch.c: the changes that the system reports, or that a reading of the tree finds, gathered in batches. Each batch
// goes to whoever takes it, less the changes that the watching's patterns hide
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/text.h"
#include "../text/patterns.h"
#include "files_internal.h"
#include "watch_internal.h"

// A change: its path's place in the list's texts, and its type
typedef struct
{
    unsigned long long at;
    unsigned int type;
} CliChange;
// A list of changes: `count` of them in a cell of `change_bytes`, and their paths, `used` bytes in a cell of `bytes`;
// each cell at their max
typedef struct
{
    CliChange *change;
    unsigned int count;
    unsigned long long change_bytes;
    char *text;
    unsigned long long used;
    unsigned long long bytes;
} CliChanges;
// One bundle while the batcher gathers it. It holds its changes, and the folders and files it reports. Those are lists
// of cells counted to the files, made at the bundle's own size, and they go back once the take ends. The batcher owns
// the cell while it runs
typedef struct
{
    CliChanges changes;
    int lost;
    int git;
    CliPatterns patterns;
    Files folders;
    Files written;
} CliBatch;
// How long a bundle waits for another change before it goes, and the longest it gathers changes for, in milliseconds.
// Then the max changes in the queue and in one bundle. Last, the bytes of the paths a list of changes takes
#define CLI_WATCH_QUIET 150ULL
#define CLI_WATCH_BATCH_MAX 1000ULL
#define CLI_WATCH_QUEUE 4096u
#define CLI_WATCH_GATHERED 16384u
#define CLI_WATCH_TEXT_CAPACITY (256ULL << 10u)

// The watch. It holds the changes in its queue, and whether more came than the queue holds. Then whether the watch
// stops, whether it reads the tree itself, and how many of its threads ended. Last, the tree, who takes the bundles,
// and the threads
typedef struct
{
    CliChanges waiting;
    int overflowed;
    embed_atomic_u32 stop;
    embed_atomic_u32 running;
    embed_atomic_u32 polling;
    embed_atomic_u32 ended;
    char root[PATH_MAX_LEN];
    CliWatchTake take;
    void *context;
    Thread batcher;
    Thread poller;
    Wake wake;
} CliWatching;

static CliWatching s_watching = {.wake = WAKE_INIT};

// The jobs of the watch, on a claim and job ring of their own. Only a job reads and writes the queue
static JobRing s_watch_jobs = JOB_RING_INIT(s_watch_jobs);

// `run` with `context` run as one job of the watch
static void cli_watch_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_watch_jobs, run, context);
}

typedef struct
{
    CliChanges *changes;
    const char *path;
    unsigned int type;
    unsigned int max;
    const CliChanges *changes_read;
    unsigned int index;
    CliBatch *batch;
    CliWatchTake take;
    void *context;
} WatchCtx;
// The lists of changes lie outside the pool, where they punch no hole in the persistent tier. They are the changes in
// the queue with their paths, and the batcher's bundle with its changes and their paths
static CliChange s_waiting_change[CLI_WATCH_QUEUE];
static char s_waiting_text[CLI_WATCH_TEXT_CAPACITY];
static CliBatch s_batch;
static CliChange s_batch_change[CLI_WATCH_GATHERED];
static char s_batch_text[CLI_WATCH_TEXT_CAPACITY];

// the change of `type` at `path` put after the list's: 1, or 0 where it contains `max` or its cells cannot hold it
EMBED_INLINE int cli_change_append(const WatchCtx *args)
{
    if (args->changes->count >= args->max)
    {
        return 0;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1ULL;
    if ((args->changes->change == EMBED_NULL) || ((args->changes->used + length) > args->changes->bytes))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){
        .dst = args->changes->text + args->changes->used, .src = args->path, .bytes = (embed_word)length});
    args->changes->change[args->changes->count] = (CliChange){args->changes->used, args->type};
    args->changes->used += length;
    args->changes->count += 1u;
    return 1;
}

// the path of change `index` of a list
EMBED_INLINE const char *cli_change_path(const WatchCtx *args)
{
    return args->changes_read->text + args->changes_read->change[args->index].at;
}

// a list emptied, its cells located for the next round
EMBED_INLINE void cli_changes_clear(const WatchCtx *args)
{
    args->changes->count = 0u;
    args->changes->used = 0ULL;
}

int cli_watch_stopping(void)
{
    return (int)EMBED_ATOMIC_LOAD(&s_watching.stop);
}

int cli_watch_rested(unsigned long long milliseconds)
{
    // the stop moves the wake of the watch, which ends the rest at once
    const unsigned long long until = clock_milliseconds() + milliseconds;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_watching.wake);
        const unsigned long long now = clock_milliseconds();
        if (cli_watch_stopping() || (now >= until))
        {
            return cli_watch_stopping();
        }
        (void)EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &s_watching.wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
}

// the change `context` put in the queue where the watch does not stop, as a job of the watch
static void watch_change_job(void *context)
{
    // Explicit cast reads the context as the change that the queue takes
    const EachPathTypeCfg *const args = (const EachPathTypeCfg *)context;
    if (!EMBED_CALL(cli_change_append, WatchCtx, .changes = &s_watching.waiting, .path = args->path, .type = args->type,
                    .max = CLI_WATCH_QUEUE))
    {
        s_watching.overflowed = 1;
    }
}

void cli_watch_change(const EachPathTypeCfg *args)
{
    if (!EMBED_ATOMIC_LOAD(&s_watching.stop))
    {
        // Explicit cast carries the change as the context of the job, which reads it and writes nothing to it
        cli_watch_run(watch_change_job, (void *)(embed_word)args);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_watching.wake);
    }
}

// whether the queue holds a change or overflowed, read as a job of the watch into `context`
static void watch_queued_job(void *context)
{
    // Explicit cast reads the context as the answer
    int *const queued = (int *)context;
    *queued = (s_watching.waiting.count != 0u) || s_watching.overflowed;
}

// whether the queue holds a change or overflowed
static int watch_queued(void)
{
    int queued = 0;
    cli_watch_run(watch_queued_job, &queued);
    return queued;
}

// the queue emptied, as a job of the watch
static void watch_emptied_job(void *context)
{
    (void)context;
    EMBED_CALL(cli_changes_clear, WatchCtx, .changes = &s_watching.waiting);
    s_watching.overflowed = 0;
}

// the changes in the queue taken into the bundle and their cells given back, as a job of the watch
EMBED_INLINE void cli_waiting_alloc_run(const WatchCtx *args)
{
    for (unsigned int at = 0u; at < s_watching.waiting.count; at += 1u)
    {
        if (!EMBED_CALL(cli_change_append, WatchCtx, .changes = &args->batch->changes,
                        .path = EMBED_CALL(cli_change_path, WatchCtx, .changes_read = &s_watching.waiting, .index = at),
                        .type = s_watching.waiting.change[at].type, .max = CLI_WATCH_GATHERED))
        {
            args->batch->lost = 1;
        }
    }
    EMBED_CALL(cli_changes_clear, WatchCtx, .changes = &s_watching.waiting);
    args->batch->lost = args->batch->lost || s_watching.overflowed;
    s_watching.overflowed = 0;
}

// One call of cli_waiting_alloc as a job of the watch: its arguments, and its result as the job ends
typedef struct
{
    const WatchCtx *args;
} CliWatchJobWaitingAlloc;

// the job of cli_waiting_alloc, run by the thread that holds the claim of the watch
static void cli_waiting_alloc_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliWatchJobWaitingAlloc *const call = (const CliWatchJobWaitingAlloc *)context;
    cli_waiting_alloc_run(call->args);
}

EMBED_INLINE void cli_waiting_alloc(const WatchCtx *args)
{
    CliWatchJobWaitingAlloc call = {args};
    cli_watch_run(cli_waiting_alloc_job, &call);
}

// The batch's folders and files put into movable cells of the files module, and its work lists cleared. Then the
// batch goes to `take` with `context`, and the cells go back before the call returns. A list the cells cannot meet
// goes empty, and the batch goes as lost
EMBED_INLINE void watch_batch_take(const WatchCtx *args)
{
    CliBatch *const batch = args->batch;
    Picked folders = {EMBED_NULL, 0u, 0ULL};
    Picked files = {EMBED_NULL, 0u, 0ULL};
    const int put = EMBED_CALL(cli_files_picked_internal.picked_put, CliFilesPickedCtx, .picked = &folders,
                               .files_read = &batch->folders) &&
                    EMBED_CALL(cli_files_picked_internal.picked_put, CliFilesPickedCtx, .picked = &files,
                               .files_read = &batch->written);
    EMBED_CALL(cli_files_bytes_internal.clear, CliFilesBytesCtx, .files = &batch->folders);
    EMBED_CALL(cli_files_bytes_internal.clear, CliFilesBytesCtx, .files = &batch->written);
    if (!put)
    {
        EMBED_CALL(cli_files_picked_internal.picked_let, CliFilesPickedCtx, .picked = &folders);
        EMBED_CALL(cli_files_picked_internal.picked_let, CliFilesPickedCtx, .picked = &files);
    }
    EMBED_CALL(args->take, CliWatchBatchCfg, .context = args->context, .folders = &folders, .files = &files,
               .git = batch->git, .lost = batch->lost || !put);
    EMBED_CALL(cli_files_picked_internal.picked_let, CliFilesPickedCtx, .picked = &folders);
    EMBED_CALL(cli_files_picked_internal.picked_let, CliFilesPickedCtx, .picked = &files);
}

// the bundle's changes gathered, less those the watching's patterns hide: 1 where any stay
static int cli_gather(const WatchCtx *args)
{
    const char *const root = s_watching.root;
    EMBED_CALL(cli_patterns_part.get, CliPatternsPartCfg, .part = CLI_PART_WATCHING,
               .patterns_out = &args->batch->patterns);
    // each change puts at max its own path in one of the lists, and the bundle's paths and their bytes are their size
    const unsigned int count = args->batch->changes.count;
    const unsigned long long bytes = args->batch->changes.used;
    const int made = EMBED_CALL(cli_files_bytes_internal.work_init, CliFilesBytesCtx, .files = &args->batch->folders,
                                .count = count, .bytes = bytes) &&
                     EMBED_CALL(cli_files_bytes_internal.work_init, CliFilesBytesCtx, .files = &args->batch->written,
                                .count = count, .bytes = bytes);
    args->batch->lost = args->batch->lost || !made;
    int git = args->batch->lost;
    int relist = args->batch->lost;
    // the paths that came and went, which the round mirrors to their closest parents as it ends
    const char **const moved =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * EMBED_SIZEOF(const char *), g_watch_owner);
    unsigned int moves = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const path =
            EMBED_CALL(cli_change_path, WatchCtx, .changes_read = &args->batch->changes, .index = at);
        const unsigned int type = args->batch->changes.change[at].type;
        if (type == CHANGE_LOST)
        {
            args->batch->lost = 1;
            git = 1;
            continue;
        }
        if ((cellul.eq(&(CatenaFinitaCfg){.src = path, .other = ".git", .cap = POOL_BYTES})) ||
            (cellul.starts(&(CatenaFinitaCfg){.src = path, .other = ".git/", .cap = POOL_BYTES})))
        {
            git = git || (cellul.eq(&(CatenaFinitaCfg){.src = path, .other = ".git/index", .cap = POOL_BYTES})) ||
                  (cellul.eq(&(CatenaFinitaCfg){.src = path, .other = ".git/HEAD", .cap = POOL_BYTES})) ||
                  (cellul.starts(&(CatenaFinitaCfg){.src = path, .other = ".git/refs/", .cap = POOL_BYTES}));
            relist = relist || (cellul.eq(&(CatenaFinitaCfg){.src = path, .other = ".git/index", .cap = POOL_BYTES})) ||
                     (cellul.eq(&(CatenaFinitaCfg){.src = path, .other = ".git/info/exclude", .cap = POOL_BYTES}));
            continue;
        }
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES});
        relist = relist || ((length >= 10ULL) &&
                            EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = path + length - 10ULL,
                                       .other_pointer = ".gitignore", .size = 10ULL) &&
                            ((length == 10ULL) || (path[length - 11ULL] == '/')));
        char full[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = path, .joined = full);
        const int dir = EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = full);
        const int tracked =
            (path[0] != '\0') && EMBED_CALL(files_root_path.track, FilesRootPathCfg, .root = root, .path = path);
        if (tracked && (moved != EMBED_NULL) && ((type == CHANGE_ADDED) || (type == CHANGE_REMOVED)))
        {
            moved[moves] = path;
            moves += 1u;
        }
        const char *const slash =
            EMBED_CALL(text_byte.last, TextByteCfg, .text = path, .length_value = length, .byte = '/');
        // the slash lies in the path, at or past its start; the folder's path ends before it, the tree's top where
        // the path holds none
        const unsigned long long folder_length = (slash != EMBED_NULL) ? (unsigned long long)(slash - path) : 0ULL;
        const int hidden = EMBED_CALL(cli_patterns_path.hides, CliPatternsPathCfg, .patterns = &args->batch->patterns,
                                      .path = path, .dir = dir);
        if ((path[0] != '\0') && hidden && ((type == CHANGE_ADDED) || (type == CHANGE_REMOVED)))
        {
            // An entry the patterns hide still comes into its folder's listing and goes from it. The batch reports
            // the folder as changed, and reports no more of the entry
            EMBED_CALL(cli_files_path_length_internal.put, CliFilesPathLengthCtx, .files = &args->batch->folders,
                       .path = path, .length = folder_length);
            continue;
        }
        if ((path[0] == '\0') || hidden)
        {
            continue;
        }
        git = git || tracked;
        if ((type == CHANGE_ADDED) || (type == CHANGE_REMOVED))
        {
            EMBED_CALL(cli_files_path_length_internal.put, CliFilesPathLengthCtx, .files = &args->batch->folders,
                       .path = path, .length = folder_length);
            if ((type == CHANGE_ADDED) && !dir)
            {
                EMBED_CALL(cli_files_path_length_internal.put, CliFilesPathLengthCtx, .files = &args->batch->written,
                           .path = path, .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}));
            }
        }
        else if (dir)
        {
            EMBED_CALL(cli_files_path_length_internal.put, CliFilesPathLengthCtx, .files = &args->batch->folders,
                       .path = path, .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}));
        }
        else
        {
            EMBED_CALL(cli_files_path_length_internal.put, CliFilesPathLengthCtx, .files = &args->batch->written,
                       .path = path, .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}));
        }
    }
    // A change joins or leaves the one branch it names. The tree gets a new listing only where the rules of the
    // listing changed, or the watch lost changes
    if (relist)
    {
        EMBED_CALL(symbols_context.tree_relist, SymbolsContextCfg, .root = root, .emit = EMBED_NULL,
                   .context = EMBED_NULL);
    }
    else
    {
        EMBED_CALL(symbols_root.tree_mirror, SymbolsRootCfg, .root = root, .paths = moved, .count = moves);
    }
    g_platform_guard->buf_release((void *)moved, g_watch_owner);
    args->batch->lost = args->batch->lost ||
                        !EMBED_CALL(cli_files_bytes_internal.sort, CliFilesBytesCtx, .files = &args->batch->folders) ||
                        !EMBED_CALL(cli_files_bytes_internal.sort, CliFilesBytesCtx, .files = &args->batch->written);
    args->batch->git = git;
    return (args->batch->folders.count != 0u) || (args->batch->written.count != 0u) || git || args->batch->lost;
}

// the changes gathered into bundles and each passed over, until the watch stops
static void cli_batch(void *context)
{
    (void)context;
    // the bundle is the batcher's own for as long as it runs, past any one call
    CliBatch *const batch = &s_batch;
    memor.set(&(MemoriaCfg){.dst = batch, .val = 0, .bytes = EMBED_SIZEOF(*batch)});
    batch->changes =
        (CliChanges){s_batch_change, 0u, EMBED_SIZEOF(s_batch_change), s_batch_text, 0ULL, EMBED_SIZEOF(s_batch_text)};
    int going = 1;
    while (going)
    {
        unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_watching.wake);
        while (!watch_queued() && !EMBED_ATOMIC_LOAD(&s_watching.stop))
        {
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_watching.wake, .seen = wake_seen);
            wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_watching.wake);
        }
        if (EMBED_ATOMIC_LOAD(&s_watching.stop))
        {
            going = 0;
            continue;
        }
        // No caller waits for the batcher, and a bundle works in cells of the pool. Thus each bundle holds a pass of
        // the pool, and the batcher holds none while it sleeps. Where the pool refuses the pass, the process ends. The
        // batcher then counts its end alone, which is static. Thus a stop of the watch ends
        PlatformPoolPass pass;
        if (!platform_pool_pass_entered(&pass))
        {
            (void)EMBED_ATOMIC_ADD_32(&s_watching.ended, 1u);
            EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_watching.wake);
            return;
        }
        batch->lost = 0;
        EMBED_CALL(cli_waiting_alloc, WatchCtx, .batch = batch);
        // more changes taken while they come within CLI_WATCH_QUIET of one another, for at max CLI_WATCH_BATCH_MAX
        const unsigned long long began = clock_milliseconds();
        int gathering = 1;
        while (gathering)
        {
            const unsigned long long spent = clock_milliseconds() - began;
            if ((spent >= CLI_WATCH_BATCH_MAX) || EMBED_ATOMIC_LOAD(&s_watching.stop))
            {
                gathering = 0;
                continue;
            }
            const unsigned long long left = CLI_WATCH_BATCH_MAX - spent;
            const unsigned long long quiet = (left < CLI_WATCH_QUIET) ? left : CLI_WATCH_QUIET;
            const unsigned long long until = clock_milliseconds() + quiet;
            // the call reads the wake before the test. Thus a change that comes between the two ends the wait at once
            for (;;)
            {
                const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_watching.wake);
                const unsigned long long now = clock_milliseconds();
                if (watch_queued() || EMBED_ATOMIC_LOAD(&s_watching.stop) || (now >= until))
                {
                    break;
                }
                (void)EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &s_watching.wake, .seen = seen,
                                 .milliseconds_u64 = until - now);
            }
            if (!watch_queued())
            {
                gathering = 0;
                continue;
            }
            EMBED_CALL(cli_waiting_alloc, WatchCtx, .batch = batch);
        }
        const int any = EMBED_CALL(cli_gather, WatchCtx, .batch = batch);
        const int stopping = cli_watch_stopping();
        if (!stopping && any)
        {
            EMBED_CALL(watch_batch_take, WatchCtx, .batch = batch, .take = s_watching.take,
                       .context = s_watching.context);
        }
        EMBED_CALL(cli_files_bytes_internal.clear, CliFilesBytesCtx, .files = &batch->folders);
        EMBED_CALL(cli_files_bytes_internal.clear, CliFilesBytesCtx, .files = &batch->written);
        EMBED_CALL(cli_changes_clear, WatchCtx, .changes = &batch->changes);
        platform_pool_pass_left(&pass);
        if (stopping)
        {
            going = 0;
            continue;
        }
    }
    cli_watch_run(watch_emptied_job, EMBED_NULL);
    (void)EMBED_ATOMIC_ADD_32(&s_watching.ended, 1u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_watching.wake);
    EMBED_CALL(cli_changes_clear, WatchCtx, .changes = &batch->changes);
}

void cli_watch_stop(void)
{
    if (!EMBED_ATOMIC_LOAD(&s_watching.running))
    {
        return;
    }
    EMBED_ATOMIC_STORE(&s_watching.stop, 1u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_watching.wake);
    watch_system_stop();
    const unsigned int threads = EMBED_ATOMIC_LOAD(&s_watching.polling) ? 2u : 1u;
    unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_watching.wake);
    while (EMBED_ATOMIC_LOAD(&s_watching.ended) < threads)
    {
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_watching.wake, .seen = wake_seen);
        wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_watching.wake);
    }
    EMBED_ATOMIC_STORE(&s_watching.running, 0u);
}

// Whether the system's watch goes into the folder `path` of the tree `root`. It goes into a folder that a walk goes
// into and that git does not ignore. The top comes first, and the call then lists the tree
static int cli_watch_folder(const PathRootCtx *args)
{
    if (args->path[0] == '\0')
    {
        EMBED_CALL(symbols_context.tree_list, SymbolsContextCfg, .root = args->root);
        return 1;
    }
    const int git = tree_git();
    if (EMBED_CALL(files_git.path_skip, FilesGitCfg, .path = args->path, .git = git))
    {
        return 0;
    }
    if (!git || EMBED_CALL(symbols_path_name.tree_has_folder, SymbolsPathNameCfg, .path = args->path))
    {
        return 1;
    }
    // a folder that the tree does not contain: an empty one, one made after the list, or one that git ignores
    char inside[PATH_MAX_LEN];
    VerbaLinea line = {inside, EMBED_SIZEOF(inside), 0ULL};
    mmgr_line_put(&line, args->path);
    mmgr_line_put(&line, "/.");
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(files_root_path.track, FilesRootPathCfg, .root = args->root, .path = inside);
}

void cli_watch_start(const CliWatchCfg *args)
{
    CliWatchTake take = args->take;
    void *context = args->context;
    cli_watch_stop();
    memor.cpy(&(MemoriaCfg){.dst = s_watching.root,
                            .src = args->root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES}) + 1u});
    s_watching.take = take;
    s_watching.context = context;
    s_watching.waiting = (CliChanges){s_waiting_change, 0u,   EMBED_SIZEOF(s_waiting_change),
                                      s_waiting_text,   0ULL, EMBED_SIZEOF(s_waiting_text)};
    cli_watch_run(watch_emptied_job, EMBED_NULL);
    EMBED_ATOMIC_STORE(&s_watching.stop, 0u);
    EMBED_ATOMIC_STORE(&s_watching.ended, 0u);
    EMBED_ATOMIC_STORE(&s_watching.polling, 0u);
    EMBED_ATOMIC_STORE(&s_watching.running, 1u);
    if (!EMBED_CALL(root_context_internal.watch_system_start, RootContextCtx, .root = args->root,
                    .emit = cli_watch_change, .folder_watched = cli_watch_folder, .context = EMBED_NULL))
    {
        s_watching.poller = (Thread){cli_watch_poll, s_watching.root};
        const int polling = EMBED_CALL(cli_watch_internal.first_read_state, CliWatchCtx, .root = args->root) &&
                            EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_watching.poller);
        EMBED_ATOMIC_STORE(&s_watching.polling, (embed_u32)polling);
    }
    s_watching.batcher = (Thread){cli_batch, EMBED_NULL};
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_watching.batcher))
    {
        (void)EMBED_ATOMIC_ADD_32(&s_watching.ended, 1u);
    }
}

void cli_watch_poll_end(void)
{
    (void)EMBED_ATOMIC_ADD_32(&s_watching.ended, 1u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_watching.wake);
}

int cli_watch_gathered_get(const CliWatchPathsCtx *args)
{
    memor.cpy(&(MemoriaCfg){.dst = s_watching.root,
                            .src = args->root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES}) + 1u});
    // the bundle, its changes and their paths are the call's own
    CliBatch *const batch = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(CliBatch), g_watch_owner);
    CliChange *const change = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)CLI_WATCH_GATHERED * EMBED_SIZEOF(CliChange), g_watch_owner);
    char *const text = g_platform_guard->temporary_buf_alloc(CLI_WATCH_TEXT_CAPACITY, g_watch_owner);
    if ((batch == EMBED_NULL) || (change == EMBED_NULL) || (text == EMBED_NULL))
    {
        g_platform_guard->buf_release(text, g_watch_owner);
        g_platform_guard->buf_release(change, g_watch_owner);
        g_platform_guard->buf_release(batch, g_watch_owner);
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = batch, .val = 0, .bytes = EMBED_SIZEOF(*batch)});
    batch->changes = (CliChanges){change, 0u,   (unsigned long long)CLI_WATCH_GATHERED * EMBED_SIZEOF(CliChange),
                                  text,   0ULL, CLI_WATCH_TEXT_CAPACITY};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        batch->lost =
            batch->lost || !EMBED_CALL(cli_change_append, WatchCtx, .changes = &batch->changes, .path = args->paths[at],
                                       .type = args->types[at], .max = CLI_WATCH_GATHERED);
    }
    const int any = EMBED_CALL(cli_gather, WatchCtx, .batch = batch);
    if (any)
    {
        EMBED_CALL(watch_batch_take, WatchCtx, .batch = batch, .take = args->take, .context = args->context);
    }
    EMBED_CALL(cli_files_bytes_internal.clear, CliFilesBytesCtx, .files = &batch->folders);
    EMBED_CALL(cli_files_bytes_internal.clear, CliFilesBytesCtx, .files = &batch->written);
    g_platform_guard->buf_release(text, g_watch_owner);
    g_platform_guard->buf_release(change, g_watch_owner);
    g_platform_guard->buf_release(batch, g_watch_owner);
    return any;
}
