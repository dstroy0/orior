// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_queue.c: the backend's channels to a run. Each party of the window stores what it gathers in its own buffer, and
// puts it in the queue here at once. Each channel's thread appends each record to the run in the order of the queue.
//
// A record waits for capacity in its channel's ring, and never behind the records of another channel. The call appends
// one larger than half a ring, a whole file as a rule, to the run as it enters the queue. The party waits on it. A
// channel's ring stays fixed outside the pool. It takes its place as the channel gets its first record, and stays while
// its thread runs. Thus a channel that never got a record contains nothing.
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "qry.h"

// One channel: its ring, where the next item goes and where the thread takes the next, and the bytes taken, an atomic
// word. Also its thread, and whether the thread runs
typedef struct
{
    unsigned long long *ring;
    unsigned long long head;
    unsigned long long tail;
    embed_atomic_u64 used;
    CliThread thread;
    int started;
} CliChannel;
// the bytes of each channel's ring, and of an item's head in it
#define CLI_QUEUE_BYTES (8u << 20u)

#define CLI_QUEUE_HEAD 32u

// An item's head in a ring: the bytes of the path and the name after it, each with a NUL, and the record's priority.
// Also the blob's bytes after the name, and every byte the item takes, a whole number of words. A 0 there marks the
// ring's end
typedef struct
{
    unsigned int path_length;
    unsigned int name_length;
    unsigned int priority;
    unsigned int unused;
    unsigned long long size;
    unsigned long long total;
} CliQueued;

_Static_assert(sizeof(CliQueued) == CLI_QUEUE_HEAD, "CliQueued must be the bytes an item's head takes");

static CliChannel s_channels[CLI_CHANNELS];
static CliWake s_wake = CLI_WAKE_INIT;
// The jobs that put an item in a channel's ring, one at a time, on a claim and job ring of their own
static CliJobRing s_queue_jobs = CLI_JOB_RING_INIT(s_queue_jobs);

typedef struct
{
    CliChannel *channel;
} QryQueueCtx;
EMBED_INLINE unsigned char *cli_bytes(const QryQueueCtx *args)
{
    return (unsigned char *)(void *)args->channel->ring;
}

// one channel's thread: each item taken in turn, appended to its run outside any job, and its capacity given back
static void cli_channel_run(void *context)
{
    CliChannel *const channel = (CliChannel *)context;
    for (;;)
    {
        unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
        while (EMBED_ATOMIC_LOAD(&channel->used) == 0ULL)
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_wake, .seen = wake_seen);
            wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
        }
        const unsigned char *const at = EMBED_CALL(cli_bytes, QryQueueCtx, .channel = channel) + channel->tail;
        const CliQueued *const item = (const CliQueued *)(const void *)at;
        if (((CLI_QUEUE_BYTES - channel->tail) < CLI_QUEUE_HEAD) || (item->total == 0ULL))
        {
            // the ring's end, past which no item is: the next is at its start
            (void)EMBED_ATOMIC_ADD_64(&channel->used, 0ULL - (CLI_QUEUE_BYTES - channel->tail));
            channel->tail = 0ULL;
            continue;
        }
        const char *const path = (const char *)(at + CLI_QUEUE_HEAD);
        const char *const name = path + item->path_length + 1u;
        const unsigned char *const bytes = (const unsigned char *)(name + item->name_length + 1u);
        // No caller waits for the channel's thread, and the append works in cells of the pool. Thus each append holds
        // a pass of the pool, and the thread holds none while it sleeps. Where the pool refuses a pass, the process
        // ends. The thread then appends nothing, but it still gives the item's bytes back. The ring is static. Thus a
        // putter that waits for its room does not wait on the end of the process
        PlatformPoolPass pass;
        if (platform_pool_pass_entered(&pass))
        {
            char why[CLI_ERR_MSG_MAX_LEN];
            VerbaLinea err_msg = {why, sizeof(why), 0ULL};
            (void)EMBED_CALL(cli_qry_path.append, CliQryPathCfg, .path = path, .name = name, .bytes = bytes,
                             .size = item->size, .priority = item->priority, .err_msg = &err_msg);
            platform_pool_pass_left(&pass);
        }
        channel->tail += item->total;
        (void)EMBED_ATOMIC_ADD_64(&channel->used, 0ULL - item->total);
        channel->tail = (channel->tail == CLI_QUEUE_BYTES) ? 0ULL : channel->tail;
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
    }
}

// One item to put in a channel's ring: the channel, the item's record, and the bytes of its path and its name. Then
// every byte that it takes, and whether the job put it
typedef struct
{
    CliChannel *channel;
    const CliQryPathNameCfg *record;
    unsigned long long path_length;
    unsigned long long name_length;
    unsigned long long need;
    int put;
} CliQueuePut;

// the item put in its channel's ring where the ring has the capacity, the channel's thread started first, as a job of
// the queue's ring. Only the jobs move the head, and only the channel's thread lowers the bytes taken
static void queue_put_job(void *context)
{
    // Explicit cast reads the context as the item to put
    CliQueuePut *const put = (CliQueuePut *)context;
    CliChannel *const channel = put->channel;
    const unsigned long long need = put->need;
    // each channel's ring stays fixed, outside the pool, where it punches no hole in the persistent tier
    static unsigned long long s_rings[CLI_CHANNELS][CLI_QUEUE_BYTES / sizeof(unsigned long long)];
    channel->ring = s_rings[channel - s_channels];
    if (!channel->started)
    {
        channel->thread.run = cli_channel_run;
        channel->thread.context = channel;
        channel->thread.priority = PLATFORM_PRIORITY_RUN;
        channel->started = EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &channel->thread);
    }
    const unsigned long long end_capacity = CLI_QUEUE_BYTES - channel->head;
    const unsigned long long wrap = (end_capacity < need) ? end_capacity : 0ULL;
    if ((CLI_QUEUE_BYTES - EMBED_ATOMIC_LOAD(&channel->used)) < (need + wrap))
    {
        return;
    }
    if (end_capacity < need)
    {
        if (end_capacity >= CLI_QUEUE_HEAD)
        {
            CliQueued *const marker =
                (CliQueued *)(void *)(EMBED_CALL(cli_bytes, QryQueueCtx, .channel = channel) + channel->head);
            marker->total = 0ULL;
        }
        (void)EMBED_ATOMIC_ADD_64(&channel->used, end_capacity);
        channel->head = 0ULL;
    }
    unsigned char *const at = EMBED_CALL(cli_bytes, QryQueueCtx, .channel = channel) + channel->head;
    // the path and the name are below a ring, and a priority one of three, which an unsigned int stores
    const CliQueued item = {(unsigned int)put->path_length,
                            (unsigned int)put->name_length,
                            put->record->priority,
                            0u,
                            put->record->size,
                            need};
    memor.cpy(&(MemoriaCfg){.dst = at, .src = &item, .bytes = sizeof(item)});
    memor.cpy(&(MemoriaCfg){.dst = at + CLI_QUEUE_HEAD, .src = put->record->path, .bytes = put->path_length + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = at + CLI_QUEUE_HEAD + put->path_length + 1ULL,
                            .src = put->record->name,
                            .bytes = put->name_length + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = at + CLI_QUEUE_HEAD + put->path_length + 1ULL + put->name_length + 1ULL,
                            .src = put->record->bytes,
                            .bytes = put->record->size});
    channel->head += need;
    channel->head = (channel->head == CLI_QUEUE_BYTES) ? 0ULL : channel->head;
    // the add releases the item's bytes to the channel's thread, which loads the bytes taken before it reads them
    (void)EMBED_ATOMIC_ADD_64(&channel->used, need);
    put->put = 1;
}

void cli_qry_queue(const CliQryPathNameCfg *args)
{
    const void *bytes = args->bytes;
    unsigned int priority = args->priority;
    const unsigned int named = (args->channel_named < CLI_CHANNELS) ? args->channel_named : CLI_CHANNEL_PRIMARY;
    CliChannel *const channel = &s_channels[(priority < QRY_ORDINARY) ? CLI_CHANNEL_SIGNAL : named];
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES});
    const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES});
    const unsigned long long need =
        (CLI_QUEUE_HEAD + path_length + 1ULL + name_length + 1ULL + args->size + 7ULL) & ~7ULL;
    if (need > (CLI_QUEUE_BYTES / 2u))
    {
        // the call appends a record too large for the ring, a whole file as a rule, as it enters the queue
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)EMBED_CALL(cli_qry_path.append, CliQryPathCfg, .path = args->path, .name = args->name, .bytes = bytes,
                         .size = args->size, .priority = priority, .err_msg = &err_msg);
        return;
    }
    // the item put in the ring by a job, where the ring has its capacity. Else the call waits for the channel's thread
    // to take an item, outside the job, and looks again. The call reads the wake before the look, so that no take goes
    // unseen
    CliQueuePut put = {channel, args, path_length, name_length, need, 0};
    for (;;)
    {
        const unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
        cli_job_ring_run(&s_queue_jobs, queue_put_job, &put);
        if (put.put)
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_wake, .seen = wake_seen);
    }
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
}
