// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_check.c: the tree's check. It holds whether it is on, the tree's files, the files that wait, and how many of
// the files it got the check finished. The check puts in the queue each file of a language with a server. It tells a
// server that checks its projects as a whole to check them in place of that. It does not where the tree's own code is
// off, since such a check builds and runs it.
//
// CHECKING threads, started once, take the files that wait in turn. The check reports how far it went as each ends.
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/servers/servers_internal.h"

// the max languages one batch of files is of
#define CLI_SERVERS_BATCH_LANGUAGES 64u

// the check, its plain fields read and written in jobs of the queue ring, and the wake its threads wait on for a
// file
static ServersQueue s_queue;
static JobRing s_queue_jobs = JOB_RING_INIT(s_queue_jobs);
static Wake s_queue_ready = WAKE_INIT;
static Thread s_checker[SERVERS_CHECKING];
static unsigned int s_checker_index[SERVERS_CHECKING];
// `run` with `context` run as one job of the queue ring
static void check_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_queue_jobs, run, context);
}

// A copy of where the check reports, and whether it has somewhere to report
typedef struct
{
    ServersSink sink;
    int has_sink;
} CheckSinkCopy;

// where the check reports copied out, as a job of the queue ring
static void check_sink_job(void *context)
{
    // Explicit cast reads the context as the copy
    CheckSinkCopy *const copy = (CheckSinkCopy *)context;
    copy->sink = s_queue.sink;
    copy->has_sink = s_queue.has_sink;
}

// the mark of the tree's file at `context` cleared, where it is one of the check's files, as a job of the queue ring
static void check_marked_job(void *context)
{
    // Explicit cast reads the context as the place of the file
    const unsigned int file = *(const unsigned int *)context;
    // a file's place comes from the walk of the tree's files, under their count, which never passes their room
    if ((file != SERVERS_NO_FILE) && (file < s_queue.file_at_max)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        static const unsigned char s_idle = 0u;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_queue.files_cell, .offset = SERVERS_QUEUED_AT(&s_queue, file), .src = &s_idle, .bytes = 1u});
    }
}

// the first checker serves the ring of the files a change puts first, the others the tree's files
EMBED_STATIC_ASSERT(SERVERS_CHECKING >= 2u, "the check needs a checker for each of its two rings");

// every file that waits let go. The generation moves on. Thus a checker drops each as it pops it, and gives its
// server's reference back. The call wakes the checkers for that, and runs in a job of the queue ring
static void check_queue_clear(void)
{
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &s_queue.generation,
               .value =
                   EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.generation) + 1ULL);
    EMBED_CALL(servers_queue_files_internal.check_queued_cleared, ServersQueueFilesCtx, .queue = &s_queue);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_queue_ready);
}

typedef struct
{
    const ServersSink *sink;
    unsigned long long done;
    unsigned long long total;
    const char *path;
} ServersCheckCtx;

// the place of `path` among the tree's files, SERVERS_NO_FILE where it is not one. The call runs in a job of the
// queue ring
static unsigned int check_file_find(const ServersCheckCtx *args)
{
    // the path with its 0 against each file's text in the cell, the start of each read from the cell's starts
    const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u;
    for (unsigned int at = 0u; (s_queue.files_cell != EMBED_NULL) && (at < s_queue.file_count); at += 1u)
    {
        unsigned long long start = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_queue.files_cell, .offset = SERVERS_FILE_AT(at), .dst = &start, .bytes = EMBED_SIZEOF(start)});
        if (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = s_queue.files_cell,
                                                                      .offset = SERVERS_FILES_TEXT_AT(&s_queue, start),
                                                                      .src = args->path,
                                                                      .bytes = size}) == 0)
        {
            return at;
        }
    }
    return SERVERS_NO_FILE;
}
// how far the check went, reported where it goes
EMBED_INLINE void check_progress_emit(const ServersCheckCtx *args)
{
    if (args->sink->check_moved != EMBED_NULL)
    {
        EMBED_CALL(args->sink->check_moved, ServerCheckCfg, .context = args->sink->context, .done = args->done,
                   .total = args->total);
    }
}

// a checker thread. It takes a ticket of its ring. The first checker takes the ring of the files that a change puts
// first, and the others take the ring of the tree's files. Once the check has somewhere to report, the checker pops the
// file pushed under the ticket. It checks the file where its generation is the check's, counts it as done, and releases
// its cell
static void check_checker(void *context)
{
    const unsigned int checker = *(const unsigned int *)context;
    char path[PATH_MAX_LEN];
    ServersCheckRing *const ring = (checker == 0u) ? &s_queue.first : &s_queue.waiting;
    // Explicit cast carries the checker's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&s_checker_index[checker];
    for (;;)
    {
        const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&ring->taken, 1u);
        embed_word stamp = 0u;
        for (;;)
        {
            const unsigned int ready = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_queue_ready);
            CheckSinkCopy reporting = {{0}, 0};
            check_run(check_sink_job, &reporting);
            if (ticket_order_pushed(&ring->ring, ticket, &stamp) && reporting.has_sink)
            {
                break;
            }
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_queue_ready, .seen = ready);
        }
        void *popped = EMBED_NULL;
        embed_u64 seen = 0u;
        (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &ring->turnstiles, address, &ring->ring,
                         stamp, &popped, &seen);
        const CarcerMovableEntry *const cell = popped;
        // No caller waits for a checker, and the check of a file works in cells of the pool. Thus each file holds a
        // pass of the pool from its read to the release of its cell. The checker holds none while it waits. Where
        // the pool refuses the pass, the process ends. The checker then releases the ticket's place alone, which is
        // static, and ends
        PlatformPoolPass pass;
        if (!platform_pool_pass_entered(&pass))
        {
            (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &ring->turnstiles,
                             &ring->ring, stamp, &seen);
            return;
        }
        ServersQueued one = {EMBED_NULL, 0ULL, SERVERS_NO_FILE, 0u};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &one, .bytes = EMBED_SIZEOF(one)});
        // a stale file's marks went with its check's cells. Thus the checker clears only a fresh file's mark
        const int stale = one.generation !=
                          EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.generation);
        if (!stale)
        {
            check_run(check_marked_job, &one.file);
            // the path and the name read out of the cell where they lie, the name's length its bytes before its 0
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell, .offset = EMBED_SIZEOF(one), .dst = path, .bytes = one.size + 1u});
            ServersWaiting waiting = {one.server, ""};
            const embed_word name_at = EMBED_SIZEOF(one) + one.size + 1u;
            const embed_word name_size = g_platform_guard->movable_buf_measure(
                &(CarcerMovableCfg){.cell = cell, .offset = name_at, .bytes = NAME_MAX_LEN - 1u});
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell, .offset = name_at, .dst = waiting.id, .bytes = name_size + 1u});
            CheckSinkCopy emit = {{0}, 0};
            check_run(check_sink_job, &emit);
            EMBED_CALL(servers_path_sink_internal.check_one, ServersPathSinkCtx, .checker = checker, .path = path,
                       .one_servers_waiting_pointer = &waiting, .sink = &emit.sink);
        }
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = one.server);
        (void)g_platform_guard->movable_buf_release(cell, g_servers_check_work_state_owner);
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &ring->turnstiles,
                         &ring->ring, stamp, &seen);
        if (stale)
        {
            platform_pool_pass_left(&pass);
            continue;
        }
        const unsigned long long done = EMBED_ATOMIC_ADD_64(&s_queue.done, 1ULL) + 1ULL;
        const unsigned long long total =
            EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.total);
        CheckSinkCopy emit = {{0}, 0};
        check_run(check_sink_job, &emit);
        if (emit.has_sink)
        {
            EMBED_CALL(check_progress_emit, ServersCheckCtx, .sink = &emit.sink, .done = done, .total = total);
        }
        platform_pool_pass_left(&pass);
    }
}

// the threads that check the tree's files started, once. The call runs in a job of the queue ring
static void check_checkers_start(void)
{
    const int started = s_queue.started;
    s_queue.started = 1;
    for (unsigned int at = 0u; !started && (at < SERVERS_CHECKING); at += 1u)
    {
        s_checker_index[at] = at;
        s_checker[at] = (Thread){check_checker, &s_checker_index[at], PLATFORM_PRIORITY_WORK};
        (void)EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_checker[at]);
    }
}

// One check of a tree begun: its record, and whether its cells met it
typedef struct
{
    const ServersRootSinkCountCfg *check;
    int begun;
} CheckTreeBegun;

// the check of a tree begun, its files listed and its threads started, as a job of the queue ring
static void check_tree_begun_job(void *context)
{
    // Explicit cast reads the context as the check begun
    CheckTreeBegun *const begun = (CheckTreeBegun *)context;
    const ServersRootSinkCountCfg *const args = begun->check;
    if (!EMBED_CALL(servers_queue_files_internal.check_work_state_init, ServersQueueFilesCtx, .queue = &s_queue,
                    .files = args->files, .count = args->count))
    {
        return;
    }
    s_queue.on = 1;
    VerbaLinea line = {s_queue.root, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    (void)mmgr_line_finish(&line);
    s_queue.sink = *args->sink;
    s_queue.has_sink = 1;
    s_queue.file_count = 0u;
    s_queue.files_used = 0ULL;
    EMBED_CALL(servers_queue_files_internal.check_files_append, ServersQueueFilesCtx, .queue = &s_queue,
               .files = args->files, .count = args->count);
    check_checkers_start();
    begun->begun = 1;
}

unsigned int servers_check_tree(const ServersRootSinkCountCfg *args)
{
    const ServersSink *sink = args->sink;
    CheckTreeBegun begun = {args, 0};
    check_run(check_tree_begun_job, &begun);
    if (!begun.begun)
    {
        return 0u;
    }
    servers_checkers_named();
    EMBED_CALL(servers_files_internal.check_tree_with_checkers, ServersServersFilesCtx, .root = args->root,
               .sink = sink);
    EMBED_CALL(servers_files_internal.check_tree_own, ServersServersFilesCtx, .root = args->root, .files = args->files,
               .count = args->count, .sink = sink);
    return EMBED_CALL(servers_files_internal.check_files, ServersServersFilesCtx, .root = args->root,
                      .files = args->files, .count = args->count, .sink = sink);
}

// the check stopped and where it reports copied, as a job of the queue ring
static void check_stopped_job(void *context)
{
    // Explicit cast reads the context as the copy
    CheckSinkCopy *const copy = (CheckSinkCopy *)context;
    check_queue_clear();
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &s_queue.total,
               .value = EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.done));
    copy->sink = s_queue.sink;
    copy->has_sink = s_queue.has_sink;
}

void servers_stop_check(void)
{
    CheckSinkCopy emit = {{0}, 0};
    check_run(check_stopped_job, &emit);
    const unsigned long long done =
        EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.done);
    if (emit.has_sink)
    {
        EMBED_CALL(check_progress_emit, ServersCheckCtx, .sink = &emit.sink, .done = done, .total = done);
    }
}

static int cli_servers_check_on_run(void)
{
    const int on = s_queue.on;
    return on;
}

// One call of servers_check_on as a job of the queue: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliQueueJobServersCheckOn;

// the job of servers_check_on, run by the thread that holds the claim of the queue
static void cli_servers_check_on_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQueueJobServersCheckOn *const call = (CliQueueJobServersCheckOn *)context;
    call->result = cli_servers_check_on_run();
}

int servers_check_on(void)
{
    CliQueueJobServersCheckOn call = {0};
    check_run(cli_servers_check_on_job, &call);
    return call.result;
}

static int cli_servers_checking_run(void)
{
    const int checking =
        s_queue.on && (EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.done) <
                       EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.total));
    return checking;
}

// One call of servers_checking as a job of the queue: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliQueueJobServersChecking;

// the job of servers_checking, run by the thread that holds the claim of the queue
static void cli_servers_checking_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQueueJobServersChecking *const call = (CliQueueJobServersChecking *)context;
    call->result = cli_servers_checking_run();
}

int servers_checking(void)
{
    CliQueueJobServersChecking call = {0};
    check_run(cli_servers_checking_job, &call);
    return call.result;
}

static void cli_servers_check_set_run(const ServersSinkCtx *args)
{
    int on = args->on;
    const ServersSink *sink = args->sink;
    unsigned long long done = args->done;
    unsigned long long total = args->total;
    s_queue.on = on;
    s_queue.has_sink = sink != EMBED_NULL;
    if (sink != EMBED_NULL)
    {
        s_queue.sink = *sink;
    }
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &s_queue.done, .value = done);
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &s_queue.total, .value = total);
}

// One call of servers_check_set as a job of the queue: its arguments, and its result as the job ends
typedef struct
{
    const ServersSinkCtx *args;
} CliQueueJobServersCheckSet;

// the job of servers_check_set, run by the thread that holds the claim of the queue
static void cli_servers_check_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliQueueJobServersCheckSet *const call = (const CliQueueJobServersCheckSet *)context;
    cli_servers_check_set_run(call->args);
}

void servers_check_set(const ServersSinkCtx *args)
{
    CliQueueJobServersCheckSet call = {args};
    check_run(cli_servers_check_set_job, &call);
}

static void cli_servers_check_count_run(const ServersOnCtx *args)
{
    int *on = args->on_pointer;
    unsigned int *waiting = args->waiting_u32s;
    unsigned long long *done = args->done_pointer;
    unsigned long long *total = args->total_pointer;
    *on = s_queue.on;
    *waiting = servers_check_waiting(&(ServersQueueCfg){.queue = &s_queue});
    *done = EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.done);
    *total = EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.total);
}

// One call of servers_check_count as a job of the queue: its arguments, and its result as the job ends
typedef struct
{
    const ServersOnCtx *args;
} CliQueueJobServersCheckCount;

// the job of servers_check_count, run by the thread that holds the claim of the queue
static void cli_servers_check_count_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliQueueJobServersCheckCount *const call = (const CliQueueJobServersCheckCount *)context;
    cli_servers_check_count_run(call->args);
}

void servers_check_count(const ServersOnCtx *args)
{
    CliQueueJobServersCheckCount call = {args};
    check_run(cli_servers_check_count_job, &call);
}

static int cli_servers_check_allocs_run(const ServersPathLspCtx *args)
{
    Lsp *lsp = args->lsp;
    int consumed = s_queue.on;
    if (consumed)
    {
        ServersWaiting waiting = {lsp, ""};
        EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = lsp);
        consumed = EMBED_CALL(servers_queue_internal.check_queue_append, ServersQueueCtx, .queue = &s_queue,
                              .path = args->path, .waiting = &waiting,
                              .file = EMBED_CALL(check_file_find, ServersCheckCtx, .path = args->path), .front = 1);
        if (consumed)
        {
            char uri[PATH_MAX_LEN];
            EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = args->path, .uri_out = uri);
            EMBED_CALL(servers_uri_internal.check_open_set, ServersUriCtx, .uri = uri, .open = 1);
            (void)EMBED_ATOMIC_ADD_64(&s_queue.total, 1ULL);
            EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_queue_ready);
        }
        else
        {
            EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = lsp);
        }
    }
    return consumed;
}

// One call of servers_check_allocs as a job of the queue: its arguments, and its result as the job ends
typedef struct
{
    const ServersPathLspCtx *args;
    int result;
} CliQueueJobServersCheckAllocs;

// the job of servers_check_allocs, run by the thread that holds the claim of the queue
static void cli_servers_check_allocs_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQueueJobServersCheckAllocs *const call = (CliQueueJobServersCheckAllocs *)context;
    call->result = cli_servers_check_allocs_run(call->args);
}

int servers_check_allocs(const ServersPathLspCtx *args)
{
    CliQueueJobServersCheckAllocs call = {args, 0};
    check_run(cli_servers_check_allocs_job, &call);
    return call.result;
}

static void cli_servers_check_let_go_run(void)
{
    check_queue_clear();
    s_queue.on = 0;
    s_queue.root[0] = '\0';
    s_queue.has_sink = 0;
    s_queue.file_count = 0u;
    s_queue.files_used = 0ULL;
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &s_queue.total, .value = 0ULL);
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &s_queue.done, .value = 0ULL);
    if (s_queue.files_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_queue.files_cell, g_servers_check_work_state_owner);
    }
    s_queue.files_cell = EMBED_NULL;
    s_queue.files_max = 0ULL;
    s_queue.file_at_max = 0u;
    servers_check_open_clear();
}

// One call of servers_check_let_go as a job of the queue: its arguments, and its result as the job ends
typedef struct
{
    int ran;
} CliQueueJobServersCheckLetGo;

// the job of servers_check_let_go, run by the thread that holds the claim of the queue
static void cli_servers_check_let_go_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQueueJobServersCheckLetGo *const call = (CliQueueJobServersCheckLetGo *)context;
    call->ran = 1;
    cli_servers_check_let_go_run();
}

void servers_check_let_go(void)
{
    CliQueueJobServersCheckLetGo call = {0};
    check_run(cli_servers_check_let_go_job, &call);
}

static char *cli_servers_check_tree_files_run(const ServersRootSizeCtx *args)
{
    unsigned long long *size = args->size_pointer;
    const int on = s_queue.on && (s_queue.files_cell != EMBED_NULL) &&
                   (cellul.eq(&(CatenaFinitaCfg){.src = s_queue.root, .other = args->root, .cap = POOL_BYTES}));
    // the cell's texts hold every path it lists, each ended by a 0, read whole into the caller's cell
    char *const files =
        on ? g_platform_guard->temporary_buf_alloc(s_queue.files_used + 1ULL, g_servers_owner) : EMBED_NULL;
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; (files != EMBED_NULL) && (at < s_queue.file_count); at += 1u)
    {
        unsigned long long start = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_queue.files_cell, .offset = SERVERS_FILE_AT(at), .dst = &start, .bytes = EMBED_SIZEOF(start)});
        const unsigned long long text = SERVERS_FILES_TEXT_AT(&s_queue, start);
        const unsigned long long length =
            g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = s_queue.files_cell, .offset = text}) +
            1ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_queue.files_cell, .offset = text, .dst = files + used, .bytes = (embed_word)length});
        used += length;
    }
    *size = used;
    return files;
}

// One call of servers_check_tree_files as a job of the queue: its arguments, and its result as the job ends
typedef struct
{
    const ServersRootSizeCtx *args;
    char *result;
} CliQueueJobServersCheckTreeFiles;

// the job of servers_check_tree_files, run by the thread that holds the claim of the queue
static void cli_servers_check_tree_files_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQueueJobServersCheckTreeFiles *const call = (CliQueueJobServersCheckTreeFiles *)context;
    call->result = cli_servers_check_tree_files_run(call->args);
}

char *servers_check_tree_files(const ServersRootSizeCtx *args)
{
    CliQueueJobServersCheckTreeFiles call = {args, EMBED_NULL};
    check_run(cli_servers_check_tree_files_job, &call);
    return call.result;
}

static int cli_servers_check_files_change_run(const ServersFilesCountCtx *args)
{
    ServersSink *sink = args->sink_out;
    const int on = s_queue.on && s_queue.has_sink && (s_queue.files_cell != EMBED_NULL) &&
                   (cellul.eq(&(CatenaFinitaCfg){.src = s_queue.root, .other = args->root, .cap = POOL_BYTES}));
    if (on)
    {
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            if (EMBED_CALL(check_file_find, ServersCheckCtx, .path = args->files[at]) == SERVERS_NO_FILE)
            {
                EMBED_CALL(servers_queue_files_internal.check_files_append, ServersQueueFilesCtx, .queue = &s_queue,
                           .files = &args->files[at], .count = 1u);
            }
        }
        // the files still on the disk retained, each read out of the cell and written back at the first free place
        unsigned int remaining = 0u;
        unsigned long long used = 0ULL;
        for (unsigned int at = 0u; at < s_queue.file_count; at += 1u)
        {
            char relative[PATH_MAX_LEN];
            char path[PATH_MAX_LEN];
            unsigned long long start = 0ULL;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_queue.files_cell,
                                                                         .offset = SERVERS_FILE_AT(at),
                                                                         .dst = &start,
                                                                         .bytes = EMBED_SIZEOF(start)});
            const unsigned long long text = SERVERS_FILES_TEXT_AT(&s_queue, start);
            const embed_word size =
                g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = s_queue.files_cell, .offset = text}) +
                1u;
            if (size > EMBED_SIZEOF(relative))
            {
                continue;
            }
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_queue.files_cell, .offset = text, .dst = relative, .bytes = size});
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = relative, .joined = path);
            if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path))
            {
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = s_queue.files_cell,
                                        .offset = SERVERS_FILES_TEXT_AT(&s_queue, used),
                                        .src = relative,
                                        .bytes = size});
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_queue.files_cell,
                                                                              .offset = SERVERS_FILE_AT(remaining),
                                                                              .src = &used,
                                                                              .bytes = EMBED_SIZEOF(used)});
                used += size;
                remaining += 1u;
            }
        }
        s_queue.file_count = remaining;
        s_queue.files_used = used;
        *sink = s_queue.sink;
    }
    return on;
}

// One call of servers_check_files_change as a job of the queue: its arguments, and its result as the job ends
typedef struct
{
    const ServersFilesCountCtx *args;
    int result;
} CliQueueJobServersCheckFilesChange;

// the job of servers_check_files_change, run by the thread that holds the claim of the queue
static void cli_servers_check_files_change_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQueueJobServersCheckFilesChange *const call = (CliQueueJobServersCheckFilesChange *)context;
    call->result = cli_servers_check_files_change_run(call->args);
}

int servers_check_files_change(const ServersFilesCountCtx *args)
{
    CliQueueJobServersCheckFilesChange call = {args, 0};
    check_run(cli_servers_check_files_change_job, &call);
    return call.result;
}

// One push of files to check: the push's record, whether the check is idle after it, and how far it went
typedef struct
{
    const ServersCountCtx *push;
    int idle;
    unsigned long long done;
    unsigned long long total;
} CheckPushed;

// each file put in the queue where it does not wait already, as a job of the queue ring
static void check_pushed_job(void *context)
{
    // Explicit cast reads the context as the push
    CheckPushed *const pushed = (CheckPushed *)context;
    const ServersCountCtx *const args = pushed->push;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        // the call does not put again in the queue a tree's file that waits already
        const unsigned int file = EMBED_CALL(check_file_find, ServersCheckCtx, .path = args->paths[at]);
        unsigned char waiting = 0u;
        if (file != SERVERS_NO_FILE)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = s_queue.files_cell, .offset = SERVERS_QUEUED_AT(&s_queue, file), .dst = &waiting, .bytes = 1u});
        }
        const int queued = waiting != 0u;
        if (!queued && EMBED_CALL(servers_queue_internal.check_queue_append, ServersQueueCtx, .queue = &s_queue,
                                  .path = args->paths[at], .waiting = &args->waiting[at], .file = file, .front = 0))
        {
            (void)EMBED_ATOMIC_ADD_64(&s_queue.total, 1ULL);
            continue;
        }
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = args->waiting[at].server);
    }
    pushed->idle = (servers_check_waiting(&(ServersQueueCfg){.queue = &s_queue}) == 0u) &&
                   (EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.done) >=
                    EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.total));
    pushed->done = EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.done);
    pushed->total = EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_queue.total);
}

unsigned int servers_check_queue(const ServersCountCtx *args)
{
    CheckPushed pushed = {args, 0, 0ULL, 0ULL};
    check_run(check_pushed_job, &pushed);
    if (!pushed.idle)
    {
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_queue_ready);
    }
    if (pushed.idle)
    {
        EMBED_CALL(check_progress_emit, ServersCheckCtx, .sink = args->sink, .done = pushed.done,
                   .total = pushed.total);
    }
    return args->count;
}
