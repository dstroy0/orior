// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_check_one.c: one file of the tree's check. The check passes the file to its server as the disk stores it, and
// queries the server for its diagnostics. Where the server refuses a query, the check waits on it for them, and for any
// that it gives after them. Then the check lets the file go where it still opens it. It does not pass on the empty
// diagnostics that the server gives as the file closes.
//
// A server that gets the tree's slices gets the file a window at a time. The check cuts each window's slice as one walk
// of the file reaches it (servers_slice.c). It gathers the diagnostics on the window's own lines. It passes on the
// file's diagnostics, every window's, once it lets the file go.
//
// The check keeps by their URIs the files that a server has open for the check and not for the editor. The check and
// the editor write to a server about a file only while one of them has the file open. The check keeps what it receives
// apart, each file by its key. It keeps the file whose first diagnostics wake its checker, the file whose diagnostics
// it gathers, and the files that it let go. It reads and writes them in jobs of a ring of its own. No write to a
// server and no wait runs in one, because the thread that reads a server runs those jobs too.
#include "../command_line/job_ring.h"
#include "../command_line/pool.h"
#include "servers_internal.h"

// A file that the check gives its server in slices. It holds its checker, path, URI and key, its server and language,
// and where the reports of the check go. Also whether the check gave a window of it, and whether it could not give one.
// Last, its diagnostics on every window's own lines, a line, and whether the check wrote one
typedef struct
{
    unsigned int checker;
    const char *path;
    const char *uri;
    const char *key;
    const CliServersWaiting *one;
    const CliServersSink *sink;
    int supplied;
    int stopped;
    PlatformText all;
    int written;
} CliServersCheckSliced;
// the max files open for the check, and let go by it, at once. Also the max servers that refuse a query for a file's
// diagnostics. Last, the bytes that hold a sliced file's diagnostics. The server's reader writes the gathered line
// while the checker copies it. Thus its cell does not move. The window's own line grows to its data
#define CLI_SERVERS_CHECK_OPEN_MAX (1u << 16u)
#define CLI_SERVERS_REFUSED 64u
#define CLI_SERVERS_GATHERED_CAPACITY (4ULL << 20u)

// A checker's wait: whether it waits, the key of the file it waits on, how often a wake came, and its wake. Also
// whether it gathers that file's diagnostics a window of its slices at a time. Last, the diagnostics that its server
// last gave, moved to the file's own lines, a line
typedef struct
{
    int waiting;
    char key[CLI_PATH_MAX_LEN];
    unsigned int signals;
    CliWake wake;
    int gathering;
    VerbaLinea gathered;
} CliServersWait;

static CliKeyed s_check_open = {"open checks", {NULL}, 0u, CLI_SERVERS_CHECK_OPEN_MAX};

static CliKeyed s_letting = {"checks let go", {NULL}, 0u, CLI_SERVERS_CHECK_OPEN_MAX};
static CliServersWait s_wait[CLI_SERVERS_CHECKING];

static unsigned long long s_refused[CLI_SERVERS_REFUSED];
static unsigned int s_refusing;

// The jobs that read and write what the check receives, one at a time, on a claim and job ring of their own
static CliJobRing s_received_jobs = CLI_JOB_RING_INIT(s_received_jobs);

// `run` with `context` run as one job of the received ring
static void received_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_received_jobs, run, context);
}

// One change to a checker's wait: the checker, the key of its file, and whether it gathers the file's diagnostics.
// Then the line that it gathers them in, a copy of what it gathered and its size, and whether a wake came
typedef struct
{
    unsigned int checker;
    const char *key;
    int gathering;
    VerbaLinea gathered;
    char *copy;
    unsigned long long size;
    int woken;
} ReceivedWait;

// the checker set to wait on its file, its wakes counted from none and its gather begun where it gathers. The file is
// no more one that it lets go. The call runs as a job of the received ring
static void received_waited_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    const ReceivedWait *const change = (const ReceivedWait *)context;
    CliServersWait *const wait = &s_wait[change->checker];
    wait->waiting = 1;
    memor.cpy(&(MemoriaCfg){.dst = wait->key,
                            .src = change->key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = change->key, .cap = CLI_POOL_BYTES}) + 1u});
    wait->signals = 0u;
    wait->gathering = change->gathering;
    wait->gathered.at = change->gathering ? 0u : wait->gathered.at;
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = change->key);
}

// the checker's wait ended, as a job of the received ring. Its gather goes on until its own end
static void received_ended_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    const ReceivedWait *const change = (const ReceivedWait *)context;
    s_wait[change->checker].waiting = 0;
}

// the checker's gather ended, as a job of the received ring
static void received_ungathered_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    const ReceivedWait *const change = (const ReceivedWait *)context;
    s_wait[change->checker].gathering = 0;
}

// the line that the checker gathers its file's diagnostics in set to `gathered`, as a job of the received ring
static void received_line_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    const ReceivedWait *const change = (const ReceivedWait *)context;
    s_wait[change->checker].gathered = change->gathered;
}

// what the checker gathered copied into a cell of the temporary tier, NULL where it gathered none, as a job of the
// received ring. The server's reader may write the line again after the job
static void received_copied_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    ReceivedWait *const change = (ReceivedWait *)context;
    const VerbaLinea *const gathered = &s_wait[change->checker].gathered;
    change->size = mmgr_line_ok(gathered) ? gathered->at : 0ULL;
    change->copy =
        (change->size > 0ULL) ? g_platform_guard->temporary_buf_alloc(change->size, g_cli_servers_owner) : NULL;
    if (change->copy != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = change->copy, .src = gathered->out, .bytes = (embed_word)change->size});
    }
}

// whether a wake came to the checker, its wakes counted off where one did, as a job of the received ring
static void received_woken_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    ReceivedWait *const change = (ReceivedWait *)context;
    change->woken = s_wait[change->checker].signals > 0u;
    s_wait[change->checker].signals = 0u;
}

static int cli_servers_check_open_run(const CliServersUriCtx *args)
{
    return EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &s_check_open, .key = args->uri) !=
           CLI_KEYED_NONE;
}

// One call of cli_servers_check_open as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const CliServersUriCtx *args;
    int result;
} CliReceivedJobServersCheckOpen;

// the job of cli_servers_check_open, run by the thread that holds the claim of the received
static void cli_servers_check_open_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersCheckOpen *const call = (CliReceivedJobServersCheckOpen *)context;
    call->result = cli_servers_check_open_run(call->args);
}

int cli_servers_check_open(const CliServersUriCtx *args)
{
    CliReceivedJobServersCheckOpen call = {args, 0};
    received_run(cli_servers_check_open_job, &call);
    return call.result;
}

static void cli_servers_check_open_set_run(const CliServersUriCtx *args)
{
    if (args->open)
    {
        (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_check_open,
                         .key = args->uri, .adjacent_value = "", .text = "", .size_value = 0ULL);
        return;
    }
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_check_open, .key = args->uri);
}

// One call of cli_servers_check_open_set as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const CliServersUriCtx *args;
} CliReceivedJobServersCheckOpenSet;

// the job of cli_servers_check_open_set, run by the thread that holds the claim of the received
static void cli_servers_check_open_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersCheckOpenSet *const call = (CliReceivedJobServersCheckOpenSet *)context;
    cli_servers_check_open_set_run(call->args);
}

void cli_servers_check_open_set(const CliServersUriCtx *args)
{
    CliReceivedJobServersCheckOpenSet call = {args};
    received_run(cli_servers_check_open_set_job, &call);
}

static void cli_servers_check_open_clear_run(void)
{
    EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &s_check_open);
}

// One call of cli_servers_check_open_clear as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    int ran;
} CliReceivedJobServersCheckOpenClear;

// the job of cli_servers_check_open_clear, run by the thread that holds the claim of the received
static void cli_servers_check_open_clear_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersCheckOpenClear *const call = (CliReceivedJobServersCheckOpenClear *)context;
    call->ran = 1;
    cli_servers_check_open_clear_run();
}

void cli_servers_check_open_clear(void)
{
    CliReceivedJobServersCheckOpenClear call = {0};
    received_run(cli_servers_check_open_clear_job, &call);
}

void cli_servers_reread_open(const CliServersServerCommandCtx *args)
{
    unsigned long long size = 0ULL;
    char *const open = EMBED_CALL(cli_lsp_size.open_uris_alloc, CliLspSizeCfg, .lsp = args->server, .size = &size,
                                  .owner = g_cli_servers_owner);
    for (unsigned long long at = 0ULL; (open != NULL) && (at < size);
         at += cellul.len(&(CatenaFinitaCfg){.src = open + at, .cap = CLI_POOL_BYTES}) + 1u)
    {
        const char *const uri = open + at;
        char path[CLI_PATH_MAX_LEN];
        if (!EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = uri) &&
            EMBED_CALL(cli_lsp_length_uri.path_get, CliLspLengthUriCfg, .uri = uri,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}), .path_out = path))
        {
            char quiet[256];
            VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
            (void)EMBED_CALL(cli_lsp_err_msg_text.read_again, CliLspErrMsgTextCfg, .lsp = args->server, .path = path,
                             .err_msg = &ignored);
        }
    }
    g_platform_guard->persistent_buf_release(open, g_cli_servers_owner);
}

static void cli_servers_let_go_clear_run(const CliServersKeyCheckerCtx *args)
{
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = args->key);
}

// One call of cli_servers_let_go_clear as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const CliServersKeyCheckerCtx *args;
} CliReceivedJobServersLetGoClear;

// the job of cli_servers_let_go_clear, run by the thread that holds the claim of the received
static void cli_servers_let_go_clear_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersLetGoClear *const call = (CliReceivedJobServersLetGoClear *)context;
    cli_servers_let_go_clear_run(call->args);
}

void cli_servers_let_go_clear(const CliServersKeyCheckerCtx *args)
{
    CliReceivedJobServersLetGoClear call = {args};
    received_run(cli_servers_let_go_clear_job, &call);
}

static void cli_servers_wake_run(const CliServersKeyCheckerCtx *args)
{
    for (unsigned int at = 0u; at < CLI_SERVERS_CHECKING; at += 1u)
    {
        if (s_wait[at].waiting &&
            (cellul.eq(&(CatenaFinitaCfg){.src = s_wait[at].key, .other = args->key, .cap = CLI_POOL_BYTES})))
        {
            s_wait[at].signals += 1u;
            EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wait[at].wake);
        }
    }
}

// One call of cli_servers_wake as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const CliServersKeyCheckerCtx *args;
} CliReceivedJobServersWake;

// the job of cli_servers_wake, run by the thread that holds the claim of the received
static void cli_servers_wake_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersWake *const call = (CliReceivedJobServersWake *)context;
    cli_servers_wake_run(call->args);
}

void cli_servers_wake(const CliServersKeyCheckerCtx *args)
{
    CliReceivedJobServersWake call = {args};
    received_run(cli_servers_wake_job, &call);
}

static int cli_servers_gather_run(const CliServersSizeKeyCtx *args)
{
    int gathered = 0;
    for (unsigned int at = 0u; at < CLI_SERVERS_CHECKING; at += 1u)
    {
        if (s_wait[at].gathering &&
            (cellul.eq(&(CatenaFinitaCfg){.src = s_wait[at].key, .other = args->key, .cap = CLI_POOL_BYTES})))
        {
            s_wait[at].gathered.at = 0u;
            // the diagnostics of one slice are below 2^32 bytes
            mmgr_line_put_n(&s_wait[at].gathered, args->all, (embed_word)args->size);
            s_wait[at].signals += 1u;
            EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wait[at].wake);
            gathered = 1;
        }
    }
    return gathered;
}

// One call of cli_servers_gather as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const CliServersSizeKeyCtx *args;
    int result;
} CliReceivedJobServersGather;

// the job of cli_servers_gather, run by the thread that holds the claim of the received
static void cli_servers_gather_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersGather *const call = (CliReceivedJobServersGather *)context;
    call->result = cli_servers_gather_run(call->args);
}

int cli_servers_gather(const CliServersSizeKeyCtx *args)
{
    CliReceivedJobServersGather call = {args, 0};
    received_run(cli_servers_gather_job, &call);
    return call.result;
}

static void cli_servers_gathering_end_run(const CliServersKeyCheckerCtx *args)
{
    for (unsigned int at = 0u; at < CLI_SERVERS_CHECKING; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_wait[at].key, .other = args->key, .cap = CLI_POOL_BYTES}))
        {
            s_wait[at].gathering = 0;
        }
    }
}

// One call of cli_servers_gathering_end as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const CliServersKeyCheckerCtx *args;
} CliReceivedJobServersGatheringEnd;

// the job of cli_servers_gathering_end, run by the thread that holds the claim of the received
static void cli_servers_gathering_end_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersGatheringEnd *const call = (CliReceivedJobServersGatheringEnd *)context;
    cli_servers_gathering_end_run(call->args);
}

void cli_servers_gathering_end(const CliServersKeyCheckerCtx *args)
{
    CliReceivedJobServersGatheringEnd call = {args};
    received_run(cli_servers_gathering_end_job, &call);
}

static int cli_servers_letting_go_run(const CliServersKeyCheckerCtx *args)
{
    const int letting = EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &s_letting,
                                   .key = args->key) != CLI_KEYED_NONE;
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = args->key);
    return letting;
}

// One call of cli_servers_letting_go as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const CliServersKeyCheckerCtx *args;
    int result;
} CliReceivedJobServersLettingGo;

// the job of cli_servers_letting_go, run by the thread that holds the claim of the received
static void cli_servers_letting_go_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersLettingGo *const call = (CliReceivedJobServersLettingGo *)context;
    call->result = cli_servers_letting_go_run(call->args);
}

int cli_servers_letting_go(const CliServersKeyCheckerCtx *args)
{
    CliReceivedJobServersLettingGo call = {args, 0};
    received_run(cli_servers_letting_go_job, &call);
    return call.result;
}

static void cli_servers_wait_on_run(const CliServersKeyCheckerCtx *args)
{
    s_wait[args->checker].waiting = 1;
    s_wait[args->checker].signals = 0u;
    memor.cpy(&(MemoriaCfg){.dst = s_wait[args->checker].key,
                            .src = args->key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = CLI_POOL_BYTES}) + 1u});
}

// One call of cli_servers_wait_on as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const CliServersKeyCheckerCtx *args;
} CliReceivedJobServersWaitOn;

// the job of cli_servers_wait_on, run by the thread that holds the claim of the received
static void cli_servers_wait_on_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersWaitOn *const call = (CliReceivedJobServersWaitOn *)context;
    cli_servers_wait_on_run(call->args);
}

void cli_servers_wait_on(const CliServersKeyCheckerCtx *args)
{
    CliReceivedJobServersWaitOn call = {args};
    received_run(cli_servers_wait_on_job, &call);
}

static int cli_servers_was_wake_run(const CliServersKeyCheckerCtx *args)
{
    const int woken = s_wait[args->checker].signals > 0u;
    s_wait[args->checker].signals = 0u;
    s_wait[args->checker].waiting = 0;
    return woken;
}

// One call of cli_servers_was_wake as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const CliServersKeyCheckerCtx *args;
    int result;
} CliReceivedJobServersWasWake;

// the job of cli_servers_was_wake, run by the thread that holds the claim of the received
static void cli_servers_was_wake_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersWasWake *const call = (CliReceivedJobServersWasWake *)context;
    call->result = cli_servers_was_wake_run(call->args);
}

int cli_servers_was_wake(const CliServersKeyCheckerCtx *args)
{
    CliReceivedJobServersWasWake call = {args, 0};
    received_run(cli_servers_was_wake_job, &call);
    return call.result;
}

static void cli_servers_let_go_get_run(const CliServersKeyCheckerCtx *args)
{
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = args->key,
                     .adjacent_value = "", .text = "", .size_value = 0ULL);
}

// One call of cli_servers_let_go_get as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const CliServersKeyCheckerCtx *args;
} CliReceivedJobServersLetGoGet;

// the job of cli_servers_let_go_get, run by the thread that holds the claim of the received
static void cli_servers_let_go_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersLetGoGet *const call = (CliReceivedJobServersLetGoGet *)context;
    cli_servers_let_go_get_run(call->args);
}

void cli_servers_let_go_get(const CliServersKeyCheckerCtx *args)
{
    CliReceivedJobServersLetGoGet call = {args};
    received_run(cli_servers_let_go_get_job, &call);
}

typedef struct
{
    unsigned int checker;
    unsigned long long milliseconds;
    unsigned long long pid;
    int record;
    const char *path;
    const char *uri;
    const char *key;
    const CliServersWaiting *one;
    const char *text;
    unsigned long long size;
    const CliServersSink *sink;
    CliServersCheckSliced *sliced;
    const char *gathered;
    unsigned int first;
    unsigned int last;
} ServersCheckOneCtx;
// whether the checker `checker` was woken within `milliseconds`, its wakes counted off. Each look at its wakes runs in
// a job of the received ring, and the wait outside it
EMBED_INLINE int check_one_woken_within(const ServersCheckOneCtx *args)
{
    unsigned long long milliseconds = args->milliseconds;
    const unsigned long long until = cli_clock_milliseconds() + milliseconds;
    ReceivedWait look = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    // the call reads the wake before each look. Thus a wake that comes between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen =
            EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wait[args->checker].wake);
        received_run(received_woken_job, &look);
        const unsigned long long now = cli_clock_milliseconds();
        if (look.woken || (now >= until))
        {
            return look.woken;
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &s_wait[args->checker].wake,
                         .seen = seen, .milliseconds_u64 = until - now);
    }
}

// the checker waited on its server to give a file's diagnostics, and for any it gives after them
EMBED_INLINE void check_one_wait(const ServersCheckOneCtx *args)
{
    if (EMBED_CALL(check_one_woken_within, ServersCheckOneCtx, .checker = args->checker,
                   .milliseconds = CLI_SERVERS_PATIENCE))
    {
        while (EMBED_CALL(check_one_woken_within, ServersCheckOneCtx, .checker = args->checker,
                          .milliseconds = CLI_SERVERS_QUIET))
        {
            // a wake inside the quiet starts the quiet again
        }
    }
}

// whether the server of process `pid` refused a query for a file's diagnostics. With `record`, the call adds it to the
// servers that refuse
EMBED_INLINE int check_one_reject_run(const ServersCheckOneCtx *args)
{
    int refused = 0;
    unsigned int at = 0u;
    while (!refused && (at < s_refusing))
    {
        refused = (s_refused[at] == args->pid);
        at += 1u;
    }
    if (args->record && !refused && (s_refusing < CLI_SERVERS_REFUSED))
    {
        s_refused[s_refusing] = args->pid;
        s_refusing += 1u;
    }
    return refused;
}

// One call of check_one_reject as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const ServersCheckOneCtx *args;
    int result;
} CliReceivedJobCheckOneReject;

// the job of check_one_reject, run by the thread that holds the claim of the received
static void check_one_reject_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobCheckOneReject *const call = (CliReceivedJobCheckOneReject *)context;
    call->result = check_one_reject_run(call->args);
}

EMBED_INLINE int check_one_reject(const ServersCheckOneCtx *args)
{
    CliReceivedJobCheckOneReject call = {args, 0};
    received_run(check_one_reject_job, &call);
    return call.result;
}

// the file passed to its server as the disk stores it, `size` bytes of `text`. 1, or 0 where the editor has it open or
// the call could not give it
EMBED_INLINE int check_one_free(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *uri = args->uri;
    const char *key = args->key;
    const char *text = args->text;
    const int open = EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = args->one->server, .path = path);
    if (open && !EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = uri))
    {
        return 0;
    }
    ReceivedWait waited = {args->checker, key, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_waited_job, &waited);
    EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = uri, .open = 1);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    const int sent =
        open ? EMBED_CALL(cli_lsp_err_msg_text.change, CliLspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                          .text = text, .length = args->size, .err_msg = &err_msg)
             : EMBED_CALL(cli_lsp_err_msg_text.open, CliLspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                          .language_id = args->one->id, .text = text, .length = args->size, .err_msg = &err_msg);
    if (!sent)
    {
        EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = uri, .open = 0);
        ReceivedWait ended = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
        received_run(received_ended_job, &ended);
    }
    return sent;
}

// the server queried for the diagnostics of the file at `path`. The call keeps and passes on those that it gives whole.
// For a file that the server gets in slices, the call moves them to the file's own lines and gathers them with the
// window's. Where the server refuses a query, the call waits on it to give them
static void check_one_request(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *uri = args->uri;
    const char *key = args->key;
    const CliServersSink *sink = args->sink;
    const unsigned long long pid = EMBED_CALL(cli_lsp_size_type.pid, CliLspSizeTypeCfg, .lsp_read = args->one->server);
    if (EMBED_CALL(check_one_reject, ServersCheckOneCtx, .pid = pid, .record = 0))
    {
        check_one_wait(args);
        return;
    }
    char params_text[CLI_SERVERS_PARAMS];
    VerbaLinea params = {params_text, sizeof(params_text), 0ULL};
    mmgr_line_put(&params, "{\"textDocument\":{\"uri\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &params, .text = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(&params, "}}");
    CliLspAnswer reply;
    char why[1024];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_servers_err_msg_internal.request, CliServersErrMsgCtx, .server = args->one->server,
                    .method = "textDocument/diagnostic", .params = &params, .wait = CLI_SERVERS_PATIENCE,
                    .answer = &reply, .err_msg = &err_msg))
    {
        unsigned long long at = 0ULL;
        if (!EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg, .text = why, .length_value = err_msg.at,
                        .required = "had no answer", .size = 13ULL, .at_pointer = &at))
        {
            (void)EMBED_CALL(check_one_reject, ServersCheckOneCtx, .pid = pid, .record = 1);
            check_one_wait(args);
        }
        return;
    }
    const char *const answer = reply.text;
    const unsigned long long size = reply.size;
    unsigned long long type_at = 0ULL;
    unsigned long long type_length = 0ULL;
    unsigned long long items_at = 0ULL;
    unsigned long long items_length = 0ULL;
    char type[16];
    if (!EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = answer, .size_value = size, .name = "type",
                    .start = &type_at, .length_pointer = &type_length) ||
        !EMBED_CALL(cli_lsp_capacity.string, CliLspCapacityCfg, .text = answer + type_at, .length = type_length,
                    .out_capacity = type, .capacity = sizeof(type)) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "full", .cap = CLI_POOL_BYTES})))
    {
        g_platform_guard->persistent_buf_release(reply.message, g_cli_servers_owner);
        return;
    }
    const int has_items = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = answer, .size_value = size,
                                     .name = "items", .start = &items_at, .length_pointer = &items_length) &&
                          (answer[items_at + EMBED_CALL(cli_text_size_from_u_64s.lead, CliTextSizeFromU64sCfg,
                                                        .text = answer + items_at, .size = items_length)] == '[');
    const char *const items = has_items ? answer + items_at : "[]";
    const unsigned long long items_size = has_items ? items_length : 2ULL;
    if (EMBED_CALL(cli_servers_path_lsp_internal.slice, CliServersPathLspCtx, .path = path))
    {
        unsigned long long mapped_size = 0ULL;
        char *const mapped = EMBED_CALL(cli_servers_path_size_internal.slice_diagnostics, CliServersPathSizeCtx,
                                        .path = path, .params_text = "{}", .params_size = 2ULL, .all = items,
                                        .size = items_size, .mapped_size = &mapped_size, .owner = g_cli_servers_owner);
        if (mapped != NULL)
        {
            (void)EMBED_CALL(cli_servers_size_key_internal.gather, CliServersSizeKeyCtx, .key = key, .all = mapped,
                             .size = mapped_size);
        }
        g_platform_guard->persistent_buf_release(mapped, g_cli_servers_owner);
        g_platform_guard->persistent_buf_release(reply.message, g_cli_servers_owner);
        return;
    }
    (void)EMBED_CALL(cli_servers_store_put, CliKeyedKeyAdjacentCfg, .keyed_out = &g_cli_servers_published, .key = key,
                     .adjacent_value = uri, .text = items, .size_value = items_size);
    g_platform_guard->persistent_buf_release(reply.message, g_cli_servers_owner);
    EMBED_CALL(cli_servers_sink_key_internal.emit_file, CliServersSinkKeyCtx, .key = key, .uri = uri, .sink = sink);
}

// the diagnostics `gathered`, `size` bytes, those on the lines `first` to `last` put after those the file has
EMBED_INLINE void check_one_window_save(const ServersCheckOneCtx *args)
{
    unsigned long long size = args->size;
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char quiet[256];
    VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
    const unsigned int array = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                          .json = &json, .text = args->gathered, .size = size, .nodes_more = 0u,
                                          .text_more = 0ULL, .err_msg = &ignored, .owner = g_cli_servers_owner);
    for (unsigned int one = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                       .node = array, .type = CFG_JSON_ARRAY)
                                ? json.node[array].first
                                : CLI_JSON_NONE;
         one != CLI_JSON_NONE; one = json.node[one].next)
    {
        const unsigned int range = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = &json, .object = one, .name = "range");
        const CliTextPosition start =
            EMBED_CALL(cli_servers_json_node_otherwise_internal.place, CliServersJsonNodeOtherwiseCtx, .json = &json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = range, .name = "start"));
        if ((start.line < args->first) || (start.line > args->last))
        {
            continue;
        }
        mmgr_line_put(&args->sliced->all.line, args->sliced->written ? "," : "");
        EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = &json, .node = one,
                   .out = &args->sliced->all.line, .indent = 0u, .sorted = 0);
        args->sliced->written = 1;
    }
    g_platform_guard->persistent_buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

// a window of the file that its server gets as its slice `cut`. The call queries the server or waits on it for its
// diagnostics, and saves those on the window's own lines. 1 to cut the next, 0 where the editor took the file or the
// call could not give it
static int check_one_window(const CliServersWindowCfg *args)
{
    const CliServersCut *cut = args->cut;
    unsigned int first = args->first;
    unsigned int last = args->last;
    CliServersCheckSliced *const sliced = (CliServersCheckSliced *)args->context;
    const unsigned int checker = sliced->checker;
    const int open =
        EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = sliced->one->server, .path = sliced->path);
    if (open && !EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = sliced->uri))
    {
        sliced->stopped = 1;
        return 0;
    }
    ReceivedWait waited = {checker, sliced->key, 1, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_waited_job, &waited);
    EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = sliced->uri, .open = 1);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    const int sent =
        EMBED_CALL(cli_servers_err_msg_server_internal.cut_send, CliServersErrMsgServerCtx,
                   .server = sliced->one->server, .id = open ? NULL : sliced->one->id, .cut = cut, .err_msg = &err_msg);
    if (!sent && !open)
    {
        EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = sliced->uri, .open = 0);
    }
    if (!sent)
    {
        sliced->stopped = 1;
        return 0;
    }
    sliced->supplied = 1;
    EMBED_CALL(check_one_request, ServersCheckOneCtx, .checker = checker, .path = sliced->path, .uri = sliced->uri,
               .key = sliced->key, .one = sliced->one, .sink = sliced->sink);
    // the window's diagnostics taken from the wait, as the thread that reads the server may write them again
    ReceivedWait copied = {checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_copied_job, &copied);
    char *const gathered = copied.copy;
    const unsigned long long size = copied.size;
    if (gathered != NULL)
    {
        EMBED_CALL(check_one_window_save, ServersCheckOneCtx, .sliced = sliced, .gathered = gathered, .size = size,
                   .first = first, .last = last);
    }
    g_platform_guard->persistent_buf_release(gathered, g_cli_servers_owner);
    return 1;
}

// one file checked by the checker `checker` a window of its slices at a time, its `size` bytes of `text` as the disk
// stores them. Then the call lets it go where the check still opens it. It keeps and passes on its diagnostics, every
// window's
EMBED_INLINE void check_one_slice(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *uri = args->uri;
    const char *key = args->key;
    const char *text = args->text;
    unsigned long long size = args->size;
    const CliServersSink *sink = args->sink;
    CliServersCheckSliced sliced = {args->checker, path, uri, key, args->one, sink, 0, 0, {NULL}, 0};
    char *const gathered_cell =
        g_platform_guard->temporary_buf_alloc(CLI_SERVERS_GATHERED_CAPACITY, g_cli_servers_owner);
    ReceivedWait lined = {args->checker, NULL, 0, mmgr_line_over(gathered_cell, CLI_SERVERS_GATHERED_CAPACITY),
                          NULL,          0ULL, 0};
    received_run(received_ungathered_job, &lined);
    received_run(received_line_job, &lined);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    platform_text_begun(&sliced.all, CLI_SERVERS_GATHERED_CAPACITY, platform_place_g_cli_servers_owner,
                        PLATFORM_TIER_TEMPORARY);
    const int made = (gathered_cell != NULL) && (sliced.all.cell != NULL);
    mmgr_line_ch(&sliced.all.line, '[');
    // the server stays held while the call slices the file, from its first window until the call lets the file go
    EMBED_CALL(cli_servers_internal.request_begin, CliServersCtx, .server_read = args->one->server);
    const int cut =
        made && EMBED_CALL(cli_servers_path_size_root_err_msg_internal.slices_cut, CliServersPathSizeRootErrMsgCtx,
                           .root = sink->tree, .path = path, .text = text, .size = size, .window = check_one_window,
                           .context = &sliced, .err_msg = &err_msg);
    // the call lets the file go before its gather ends. Thus the call drops the empty diagnostics that its server gives
    // as the file closes
    const int ours = EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = uri);
    const int editors =
        !ours && EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = args->one->server, .path = path);
    EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = uri, .open = 0);
    ReceivedWait ended = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_ended_job, &ended);
    if (ours)
    {
        EMBED_CALL(cli_servers_key_checker_internal.let_go_get, CliServersKeyCheckerCtx, .key = key);
    }
    if (ours)
    {
        (void)EMBED_CALL(cli_lsp_err_msg_text.close, CliLspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                         .err_msg = &err_msg);
        EMBED_CALL(cli_servers_path_lsp_internal.slice_close, CliServersPathLspCtx, .path = path);
    }
    ReceivedWait ungathered = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_ungathered_job, &ungathered);
    EMBED_CALL(cli_servers_internal.request_end, CliServersCtx, .server_read = args->one->server);
    mmgr_line_ch(&sliced.all.line, ']');
    if (cut && !sliced.stopped && !editors && mmgr_line_ok(&sliced.all.line))
    {
        (void)EMBED_CALL(cli_servers_store_put, CliKeyedKeyAdjacentCfg, .keyed_out = &g_cli_servers_published,
                         .key = key, .adjacent_value = uri, .text = sliced.all.cell,
                         .size_value = platform_text_size(&sliced.all));
        EMBED_CALL(cli_servers_sink_key_internal.emit_file, CliServersSinkKeyCtx, .key = key, .uri = uri, .sink = sink);
    }
    platform_text_ended(&sliced.all);
    // the wait's line set to none in a job before its cell goes back, so that no reader writes into the cell after
    ReceivedWait unlined = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_line_job, &unlined);
    g_platform_guard->persistent_buf_release(gathered_cell, g_cli_servers_owner);
}

// one file checked by the checker `checker`, its `size` bytes of `text` as the disk stores them. Where `text` is NULL,
// the call could not read it whole, and the check lets it go
EMBED_INLINE void check_one_run(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    char uri[CLI_PATH_MAX_LEN];
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_uri_internal.uri_get, CliServersPathUriCtx, .path = path, .uri_out = uri);
    EMBED_CALL(cli_lsp_length.key_get, CliLspLengthCfg, .uri = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}), .key = key);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    if ((text == NULL) || (size > CLI_SERVERS_LARGEST) ||
        !EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = text, .size = size))
    {
        if (EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = uri))
        {
            EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = uri, .open = 0);
            (void)EMBED_CALL(cli_lsp_err_msg_text.close, CliLspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                             .err_msg = &err_msg);
        }
        return;
    }
    if (EMBED_CALL(cli_servers_internal.slicing, CliServersCtx, .server_read = args->one->server))
    {
        EMBED_CALL(check_one_slice, ServersCheckOneCtx, .checker = args->checker, .path = path, .uri = uri, .key = key,
                   .text = text, .size = size, .one = args->one, .sink = args->sink);
        return;
    }
    if (!EMBED_CALL(check_one_free, ServersCheckOneCtx, .checker = args->checker, .path = path, .uri = uri, .key = key,
                    .one = args->one, .text = text, .size = size))
    {
        return;
    }
    EMBED_CALL(check_one_request, ServersCheckOneCtx, .checker = args->checker, .path = path, .uri = uri, .key = key,
               .one = args->one, .sink = args->sink);
    const int ours = EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = uri);
    EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = uri, .open = 0);
    ReceivedWait ended = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_ended_job, &ended);
    if (ours)
    {
        EMBED_CALL(cli_servers_key_checker_internal.let_go_get, CliServersKeyCheckerCtx, .key = key);
    }
    if (ours)
    {
        (void)EMBED_CALL(cli_lsp_err_msg_text.close, CliLspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                         .err_msg = &err_msg);
    }
}

void cli_servers_check_one(const CliServersPathSinkCtx *args)
{
    // the call reads the file where it lies, for as long as the check goes on
    unsigned long long size = 0ULL;
    const unsigned char *const mapped = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = args->path,
                                                   .size_pointer = &size, .owner = g_cli_servers_owner);
    EMBED_CALL(check_one_run, ServersCheckOneCtx, .checker = args->checker, .path = args->path,
               .text = (const char *)mapped, .size = size, .one = args->one_servers_waiting_pointer,
               .sink = args->sink);
    g_platform_guard->persistent_buf_release((void *)(embed_word)mapped, g_cli_servers_owner);
}
