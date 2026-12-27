// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sessions.c: the sessions that one window holds, each a far end started over a link. Also the far end itself, which
// sends what it reads to the window on its host
#include "sessions.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/install/install.h"
#include "../../../../includes/program/machine/reach.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../machine/overseer.h"
#include "embed_atomic.h"
#include "link.h"

// the bytes a frame's length takes
#define SESSIONS_HEAD 4ULL
// the bytes an answer's body takes at most: its id, the mark and the text, bounded by what the door's answer carries
#define SESSIONS_ANSWER (ERR_MSG_MAX_LEN + 64ULL)

// One session: the address that it joined with, the far end started over its link, and the answer read from it so far.
// That is `got` bytes of the head and body, whole once `answered` is 1. A session on this machine has no far end. Its
// `local` is its place among the sessions on this machine, plus one, and 0 for a session with a far end
typedef struct
{
    char address[PATH_MAX_LEN];
    unsigned int local;
    PlatformProgram child;
    unsigned long long got;
    int answered;
    unsigned char answer[SESSIONS_HEAD + SESSIONS_ANSWER];
} CliSession;

// The sessions: a cell of `count` records, and the request in flight. That is its id and the moment that the sender
// stops its wait for the answers. Also the answer that waits to go out, `pending` while one does, `done` 1 where every
// host ran it
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned int count;
    int pending;
    int sending;
    int done;
    unsigned long long id;
    unsigned long long until;
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line;
    // the file server that serves this window's tree, git daemon on a port of the loopback, 0 while none is up, and
    // the tree it serves
    PlatformProgram server;
    unsigned int port;
    char served[PATH_MAX_LEN];
} SessionsCtx;

typedef struct
{
    unsigned int at;
    CliSession *session;
    const CliSession *session_read;
    unsigned long long pipe_handle;
    unsigned char *bytes;
    const unsigned char *bytes_read;
    unsigned long long size;
    const char *root;
    const char *address;
    const char *const *words;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    int done;
    unsigned long long *size_out;
} SessionsOpCtx;

static SessionsCtx s_sessions;

// The jobs of the sessions, on a claim and job ring of their own. Only a job reads and writes them
static JobRing s_sessions_jobs = JOB_RING_INIT(s_sessions_jobs);

// the most sessions on this machine at once
#define SESSIONS_LOCAL_MAX 8u

// A session on this machine. The window answers each of its requests in its own process, on a bounded job, as
// `imp sessions relay` answers one. That is the job, the tree that the requests run on, empty for none, and whether
// the place is in use. Then the request of the job in a movable cell, with its bytes, and whether a job started that
// no wait took yet. Last, the answer as a frame, its bytes, and 1 once the job wrote it. Only the sessions' jobs touch
// a place, but for the job, which reads the request and writes the answer before it raises `answered`
typedef struct
{
    Thread thread;
    char root[PATH_MAX_LEN];
    int used;
    const CarcerMovableEntry *request;
    unsigned long long size;
    int started;
    unsigned char answer[SESSIONS_HEAD + SESSIONS_ANSWER];
    unsigned long long answer_size;
    embed_atomic_u32 answered;
} SessionsLocal;
static SessionsLocal s_local[SESSIONS_LOCAL_MAX];

EMBED_INLINE void relay_text_put(const SessionsOpCtx *args);
EMBED_INLINE int relay_tree_ready(const SessionsOpCtx *args);
static void sessions_local_job(void *context);

// the record at `at` read into `session`, and `session_read` written at `at`
EMBED_INLINE void session_read(const SessionsOpCtx *args)
{
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_sessions.cell,
                            .offset = (embed_word)args->at * EMBED_SIZEOF(CliSession),
                            .dst = args->session,
                            .bytes = EMBED_SIZEOF(CliSession)});
}

EMBED_INLINE void session_write(const SessionsOpCtx *args)
{
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_sessions.cell,
                            .offset = (embed_word)args->at * EMBED_SIZEOF(CliSession),
                            .src = args->session_read,
                            .bytes = EMBED_SIZEOF(CliSession)});
}

// `size` written as a frame's head, little-endian, and read back from one
EMBED_INLINE void sessions_head_write(const SessionsOpCtx *args)
{
    for (unsigned int at = 0u; at < (unsigned int)SESSIONS_HEAD; at += 1u)
    {
        // each byte of the length in turn, the low one first
        args->bytes[at] = (unsigned char)((args->size >> (8u * at)) & 0xffULL);
    }
}

EMBED_INLINE unsigned long long sessions_head_read(const SessionsOpCtx *args)
{
    unsigned long long size = 0ULL;
    for (unsigned int at = 0u; at < (unsigned int)SESSIONS_HEAD; at += 1u)
    {
        size |= (unsigned long long)args->bytes_read[at] << (8u * at);
    }
    return size;
}

// `size` bytes written to `pipe_handle` as one frame: 1, or 0 where the far end stopped reading
EMBED_INLINE int sessions_frame_write(const SessionsOpCtx *args)
{
    unsigned char head[SESSIONS_HEAD];
    EMBED_CALL(sessions_head_write, SessionsOpCtx, .bytes = head, .size = args->size);
    return EMBED_CALL(pipe_handle_internal.spawn_write, PipeHandleCtx, .pipe_handle = args->pipe_handle, .bytes = head,
                      .size = SESSIONS_HEAD) &&
           EMBED_CALL(pipe_handle_internal.spawn_write, PipeHandleCtx, .pipe_handle = args->pipe_handle,
                      .bytes = args->bytes_read, .size = args->size);
}

// the `size` bytes read whole from `pipe_handle` into `bytes`, with a wait as they come: 1, or 0 where the pipe ended
// first
EMBED_INLINE int sessions_read_whole(const SessionsOpCtx *args)
{
    unsigned long long got = 0ULL;
    while (got < args->size)
    {
        const unsigned long long piece = EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                                                    .pipe_handle = args->pipe_handle,
                                                    .piece = (char *)args->bytes + got, .capacity = args->size - got);
        if (piece == 0ULL)
        {
            return 0;
        }
        got += piece;
    }
    return 1;
}

// The job of the session on this machine at `place` waited for where one started, its request let go and its place
// made free
EMBED_INLINE void session_local_end(unsigned int place)
{
    SessionsLocal *const local = &s_local[place];
    if (local->started)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &local->thread);
        local->started = 0;
    }
    if (local->request != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(local->request, g_comms_owner);
        local->request = EMBED_NULL;
    }
    local->used = 0;
}

// The request of `size` bytes at `bytes_read` begun on a job of the session on this machine at `at`. 1, or 0 where its
// last job runs still, the cells cannot meet the request, or no thread is free
EMBED_INLINE int session_local_sent(const SessionsOpCtx *args)
{
    SessionsLocal *const local = &s_local[args->at];
    if (local->started && (EMBED_ATOMIC_LOAD(&local->answered) == 0u))
    {
        return 0;
    }
    if (local->started)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &local->thread);
        local->started = 0;
    }
    if (local->request != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(local->request, g_comms_owner);
    }
    local->request = g_platform_guard->movable_buf_alloc(args->size, g_comms_owner);
    if (local->request == EMBED_NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = local->request, .offset = 0ULL, .src = args->bytes_read, .bytes = args->size});
    local->size = args->size;
    local->answer_size = 0ULL;
    EMBED_ATOMIC_STORE(&local->answered, 0u);
    local->thread = (Thread){sessions_local_job, local, PLATFORM_PRIORITY_WORK, {0}, 0u};
    // the job never runs on the caller's thread. Its command can reach the window that holds the sessions, and that
    // window waits for the answer
    local->started = EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &local->thread);
    return local->started;
}

// the session at `at` ended: its far end killed and waited on, its pipes let go. For a session on this machine, its
// job waited for
EMBED_INLINE void session_end(const SessionsOpCtx *args)
{
    CliSession session;
    EMBED_CALL(session_read, SessionsOpCtx, .at = args->at, .session = &session);
    if (session.local != 0u)
    {
        session_local_end(session.local - 1u);
        return;
    }
    EMBED_CALL(cols_internal.spawn_kill, ColsCtx, .spawned_read = &session.child);
    (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &session.child);
    EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &session.child);
}

// the record of the session on `address`, or the count where there is none
EMBED_INLINE unsigned int session_find(const CliSessionsCfg *args)
{
    CliSession session;
    for (unsigned int at = 0u; at < s_sessions.count; at += 1u)
    {
        EMBED_CALL(session_read, SessionsOpCtx, .at = at, .session = &session);
        if (cellul.eq(&(CatenaFinitaCfg){.src = session.address, .other = args->address, .cap = POOL_BYTES}))
        {
            return at;
        }
    }
    return s_sessions.count;
}

// the answer that waits, begun: its text started over, `done` as given
EMBED_INLINE void sessions_answer_begin(const SessionsOpCtx *args)
{
    s_sessions.line = (VerbaLinea){s_sessions.text, EMBED_SIZEOF(s_sessions.text), 0ULL};
    s_sessions.pending = 1;
    s_sessions.sending = 0;
    s_sessions.done = args->done;
}

static void cli_sessions_refused_run(const CliSessionsCfg *args)
{
    EMBED_CALL(sessions_answer_begin, SessionsOpCtx, .done = 0);
    mmgr_line_put_n(&s_sessions.line, args->err_msg->out, args->err_msg->at);
}

// One cli_sessions_refused as a job: what the caller asks
typedef struct
{
    const CliSessionsCfg *args;
} CliSessionsRefusedJob;

static void cli_sessions_refused_job(void *context)
{
    const CliSessionsRefusedJob *const job = context;
    cli_sessions_refused_run(job->args);
}

void cli_sessions_refused(const CliSessionsCfg *args)
{
    CliSessionsRefusedJob job = {args};
    job_ring_run(&s_sessions_jobs, cli_sessions_refused_job, &job);
}

static int cli_sessions_join_words_run(const CliSessionsCfg *args)
{
    if (s_sessions.pending)
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.answer-still-gathered"));
        return 0;
    }
    if (args->address == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.type-address-host"));
        return 0;
    }
    if (EMBED_CALL(session_find, CliSessionsCfg, .address = args->address) < s_sessions.count)
    {
        command_line_message_put(&(MessageCfg){.id = "sessions.session-open",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"address"},
                                               .values = (const char *const[]){args->address},
                                               .count = 1u});
        return 0;
    }
    CliSession session;
    memor.set(&(MemoriaCfg){.dst = &session, .val = 0, .bytes = EMBED_SIZEOF(session)});
    VerbaLinea address = {session.address, EMBED_SIZEOF(session.address), 0ULL};
    mmgr_line_put(&address, args->address);
    if (mmgr_line_finish(&address) == 0ULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.address-does-not-fit"));
        return 0;
    }
    EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = session.address, .role = CLI_OVERSEER_REMOTE,
               .event = CLI_OVERSEER_CONNECTING);
    // a session on this machine has no far end to start. Its place among the sessions on this machine is the
    // caller's, taken already
    session.local = args->local;
    // the words end at an EMBED_NULL, as a spawn reads them; the count is the settings', and there are none
    if ((session.local == 0u) &&
        !EMBED_CALL(words_err_msg_internal.spawn_piped_as, WordsErrMsgCtx, .priority = PLATFORM_PRIORITY_WORK,
                    .spawned = &session.child, .words = args->words, .count = 0u, .folder = EMBED_NULL,
                    .settings = EMBED_NULL, .detached = 0, .err_msg = args->err_msg))
    {
        EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = session.address, .event = CLI_OVERSEER_LINK_LOST);
        return 0;
    }
    // the link counts as connected at the first whole answer through it
    if (session.local == 0u)
    {
        EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = session.address, .event = CLI_OVERSEER_SPAWNED,
                   .pid = session.child.id);
    }
    const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(
        (unsigned long long)(s_sessions.count + 1u) * EMBED_SIZEOF(CliSession), g_comms_owner);
    if ((grown == EMBED_NULL) && (session.local != 0u))
    {
        session_local_end(session.local - 1u);
    }
    if ((grown == EMBED_NULL) && (session.local == 0u))
    {
        EMBED_CALL(cols_internal.spawn_kill, ColsCtx, .spawned_read = &session.child);
        (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &session.child);
        EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &session.child);
    }
    if (grown == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.not-enough-memory-another"));
        EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = session.address, .event = CLI_OVERSEER_STOPPED);
        return 0;
    }
    if (s_sessions.cell != EMBED_NULL)
    {
        CliSession retained;
        for (unsigned int at = 0u; at < s_sessions.count; at += 1u)
        {
            EMBED_CALL(session_read, SessionsOpCtx, .at = at, .session = &retained);
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = grown,
                                    .offset = (embed_word)at * EMBED_SIZEOF(CliSession),
                                    .src = &retained,
                                    .bytes = EMBED_SIZEOF(CliSession)});
        }
        (void)g_platform_guard->movable_buf_release(s_sessions.cell, g_comms_owner);
    }
    s_sessions.cell = grown;
    EMBED_CALL(session_write, SessionsOpCtx, .at = s_sessions.count, .session_read = &session);
    s_sessions.count += 1u;
    EMBED_CALL(sessions_answer_begin, SessionsOpCtx, .done = 1);
    mmgr_line_put(&s_sessions.line, "joined ");
    mmgr_line_put(&s_sessions.line, args->address);
    return 1;
}

// One cli_sessions_join_words as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliSessionsCfg *args;
    int out;
} CliSessionsJoinWordsJob;

static void cli_sessions_join_words_job(void *context)
{
    CliSessionsJoinWordsJob *const job = context;
    job->out = cli_sessions_join_words_run(job->args);
}

int cli_sessions_join_words(const CliSessionsCfg *args)
{
    CliSessionsJoinWordsJob job = {args, 0};
    job_ring_run(&s_sessions_jobs, cli_sessions_join_words_job, &job);
    return job.out;
}

// What one call of cli_sessions_join works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    Words words;
} CliSessionsJoinCell;

// cli_sessions_join, working in `cell`
static int cli_sessions_join_with(const CliSessionsCfg *args, CliSessionsJoinCell *cell)
{
    if (args->address == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.type-address-host"));
        return 0;
    }
    CliLinkAddress address;
    if (!EMBED_CALL(cli_link_text.address_parse, CliLinkTextCfg, .text = args->address, .address_out = &address,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    int git = 0;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->request[at], .other = "--git", .cap = POOL_BYTES}))
        {
            git = 1;
        }
        else
        {
            command_line_message_put(&(MessageCfg){.id = "sessions.session-does-not-accept",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"request"},
                                                   .values = (const char *const[]){args->request[at]},
                                                   .count = 1u});
            return 0;
        }
    }
    // An address read whole has a folder of one byte at least, as each of its fields has (link_address.c). The check
    // of a folder holds against an address that comes by another way
    if (git && (address.folder[0] == '\0')) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        // GCOVR_EXCL_START
        mmgr_line_put(args->err_msg, command_line_message("sessions.address-no-folder-project"));
        return 0;
        // GCOVR_EXCL_STOP
    }
    if (git && (args->root == EMBED_NULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.no-project-open-here"));
        return 0;
    }
    // the far end's line on the host. It gets the tree that the far window is open on, where the address names one. It
    // also gets the served tree's address, where the tree goes with the session
    char line[PATH_MAX_LEN * 3u + 32u];
    VerbaLinea relay = {line, EMBED_SIZEOF(line), 0ULL};
    mmgr_line_put(&relay, "imp sessions relay");
    // an address read whole has a folder, as above
    if (address.folder[0] != '\0') // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        mmgr_line_ch(&relay, ' ');
        EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = address.folder,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = address.folder, .cap = POOL_BYTES}), .out = &relay);
    }
    char forward[64];
    const char *forward_read = EMBED_NULL;
    if (git)
    {
        char url[PATH_MAX_LEN + 64u];
        VerbaLinea url_line = {url, EMBED_SIZEOF(url), 0ULL};
        if (!EMBED_CALL(cli_sessions.served, CliSessionsCfg, .root = args->root, .address = args->address,
                        .out = &url_line, .err_msg = args->err_msg))
        {
            return 0;
        }
        (void)mmgr_line_finish(&url_line);
        mmgr_line_put(&relay, " --git ");
        mmgr_line_put(&relay, url);
        // over ssh, the code leads the server's port to the same port on the far host
        VerbaLinea forward_line = {forward, EMBED_SIZEOF(forward), 0ULL};
        mmgr_line_decimal(&forward_line, s_sessions.port, 1u);
        mmgr_line_put(&forward_line, ":127.0.0.1:");
        mmgr_line_decimal(&forward_line, s_sessions.port, 1u);
        (void)mmgr_line_finish(&forward_line);
        forward_read = (address.way == CLI_LINK_SSH) ? forward : EMBED_NULL;
    }
    if (mmgr_line_finish(&relay) == 0ULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.address-does-not-fit-2"));
        return 0;
    }
    if (address.way == CLI_LINK_LOCAL)
    {
        // On this machine the session has no far end. This process answers each request on a job, as
        // `imp sessions relay` answers one. The requests run on the address's folder. That is the served tree's clone
        // where the tree goes with the session, and else the tree that the folder is in
        unsigned int place = 0u;
        while ((place < SESSIONS_LOCAL_MAX) && s_local[place].used)
        {
            place += 1u;
        }
        if (place == SESSIONS_LOCAL_MAX)
        {
            mmgr_line_put(args->err_msg, command_line_message("sessions.machine-no-room-another"));
            return 0;
        }
        SessionsLocal *const local = &s_local[place];
        memor.set(&(MemoriaCfg){.dst = local, .val = 0, .bytes = EMBED_SIZEOF(*local)});
        local->used = 1;
        const char *const served =
            git ? cellul.find(
                      &(CatenaFinitaCfg){.src = line, .cap = EMBED_SIZEOF(line), .other = " --git ", .other_cap = 7u})
                : EMBED_NULL;
        int ready = 1;
        if (served != EMBED_NULL)
        {
            // The read of the address gives a folder that is never empty and is shorter than a path's room. Thus
            // the root of the same room holds it whole
            (void)cellul.copy(
                &(CatenaFinitaCfg){.dst = local->root, .src = address.folder, .cap = EMBED_SIZEOF(local->root)});
            ready = EMBED_CALL(relay_tree_ready, SessionsOpCtx, .root = local->root, .address = served + 7,
                               .err_msg = args->err_msg);
        }
        // an address read whole has a folder, as above
        else if (address.folder[0] != '\0') // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            ready = EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = address.folder,
                               .root = local->root, .err_msg = args->err_msg);
        }
        const int joined = ready && EMBED_CALL(cli_sessions.join_words, CliSessionsCfg, .address = args->address,
                                               .local = place + 1u, .err_msg = args->err_msg);
        if (!joined)
        {
            session_local_end(place);
        }
        return joined;
    }
    else
    {
        EMBED_CALL(cli_link_address_table.runs, CliLinkAddressCfg, .address = &address, .line = line, .terminal = 0,
                   .words = &cell->words, .forward = forward_read);
    }
    // A link has a few words. The far end's line bounds their bytes far below the room of a word list
    // (WORDS_MAX words, WORDS_TEXT bytes). The check holds against a link of more words
    if (cell->words.full) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        // GCOVR_EXCL_START
        mmgr_line_put(args->err_msg, command_line_message("sessions.link-s-words-do"));
        return 0;
        // GCOVR_EXCL_STOP
    }
    return EMBED_CALL(cli_sessions.join_words, CliSessionsCfg, .address = args->address, .words = cell->words.word_text,
                      .err_msg = args->err_msg);
}

static int cli_sessions_join_run(const CliSessionsCfg *args)
{
    CliSessionsJoinCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_comms_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts at zero
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_sessions_join_with(args, cell);
    g_platform_guard->buf_release(cell, g_comms_owner);
    return done;
}

// One cli_sessions_join as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliSessionsCfg *args;
    int out;
} CliSessionsJoinJob;

static void cli_sessions_join_job(void *context)
{
    CliSessionsJoinJob *const job = context;
    job->out = cli_sessions_join_run(job->args);
}

int cli_sessions_join(const CliSessionsCfg *args)
{
    CliSessionsJoinJob job = {args, 0};
    job_ring_run(&s_sessions_jobs, cli_sessions_join_job, &job);
    return job.out;
}

static int cli_sessions_leave_run(const CliSessionsCfg *args)
{
    if (s_sessions.pending)
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.answer-still-gathered"));
        return 0;
    }
    if (args->address == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.type-address-host"));
        return 0;
    }
    const unsigned int found = EMBED_CALL(session_find, CliSessionsCfg, .address = args->address);
    if (found == s_sessions.count)
    {
        command_line_message_put(&(MessageCfg){.id = "sessions.no-session-open",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"address"},
                                               .values = (const char *const[]){args->address},
                                               .count = 1u});
        return 0;
    }
    EMBED_CALL(session_end, SessionsOpCtx, .at = found);
    EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = args->address, .event = CLI_OVERSEER_STOPPED);
    // the records after it move down one place
    CliSession moved;
    for (unsigned int at = found + 1u; at < s_sessions.count; at += 1u)
    {
        EMBED_CALL(session_read, SessionsOpCtx, .at = at, .session = &moved);
        EMBED_CALL(session_write, SessionsOpCtx, .at = at - 1u, .session_read = &moved);
    }
    s_sessions.count -= 1u;
    if (s_sessions.count == 0u)
    {
        (void)g_platform_guard->movable_buf_release(s_sessions.cell, g_comms_owner);
        s_sessions.cell = EMBED_NULL;
    }
    EMBED_CALL(sessions_answer_begin, SessionsOpCtx, .done = 1);
    mmgr_line_put(&s_sessions.line, "left ");
    mmgr_line_put(&s_sessions.line, args->address);
    return 1;
}

// One cli_sessions_leave as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliSessionsCfg *args;
    int out;
} CliSessionsLeaveJob;

static void cli_sessions_leave_job(void *context)
{
    CliSessionsLeaveJob *const job = context;
    job->out = cli_sessions_leave_run(job->args);
}

int cli_sessions_leave(const CliSessionsCfg *args)
{
    CliSessionsLeaveJob job = {args, 0};
    job_ring_run(&s_sessions_jobs, cli_sessions_leave_job, &job);
    return job.out;
}

static void cli_sessions_list_run(const CliSessionsCfg *args)
{
    VerbaLinea *const out = (args->out != EMBED_NULL) ? args->out : &s_sessions.line;
    if (args->out == EMBED_NULL)
    {
        EMBED_CALL(sessions_answer_begin, SessionsOpCtx, .done = 1);
    }
    if (s_sessions.count == 0u)
    {
        mmgr_line_put(out, command_line_message("sessions.no-sessions"));
        return;
    }
    CliSession session;
    for (unsigned int at = 0u; at < s_sessions.count; at += 1u)
    {
        EMBED_CALL(session_read, SessionsOpCtx, .at = at, .session = &session);
        if (at != 0u)
        {
            mmgr_line_ch(out, '\n');
        }
        mmgr_line_put(out, session.address);
        long long code = 0LL;
        // a session on this machine has no far end to end
        if ((session.local == 0u) &&
            (EMBED_CALL(spawned_internal.spawn_poll, SpawnedCtx, .spawned = &session.child, .code = &code) != 0))
        {
            mmgr_line_put(out, " ended");
        }
    }
}

// One cli_sessions_list as a job: what the caller asks
typedef struct
{
    const CliSessionsCfg *args;
} CliSessionsListJob;

static void cli_sessions_list_job(void *context)
{
    const CliSessionsListJob *const job = context;
    cli_sessions_list_run(job->args);
}

void cli_sessions_list(const CliSessionsCfg *args)
{
    CliSessionsListJob job = {args};
    job_ring_run(&s_sessions_jobs, cli_sessions_list_job, &job);
}

// What one call of cli_sessions_send works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char body[CLI_SESSIONS_FRAME];
} CliSessionsSendCell;

// cli_sessions_send, working in `cell`
static int cli_sessions_send_with(const CliSessionsCfg *args, CliSessionsSendCell *cell)
{
    if (s_sessions.pending)
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.answer-still-gathered"));
        return 0;
    }
    if (s_sessions.count == 0u)
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.no-session-open-2"));
        return 0;
    }
    if ((args->menu == EMBED_NULL) || (args->command == EMBED_NULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.menu-command-needed"));
        return 0;
    }
    VerbaLinea body = {cell->body, EMBED_SIZEOF(cell->body), 0ULL};
    s_sessions.id += 1ULL;
    mmgr_line_decimal(&body, s_sessions.id, 1u);
    mmgr_line_ch(&body, '\0');
    mmgr_line_put(&body, args->menu);
    mmgr_line_ch(&body, '\0');
    mmgr_line_put(&body, args->command);
    mmgr_line_ch(&body, '\0');
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&body, args->request[at]);
        mmgr_line_ch(&body, '\0');
    }
    if (!mmgr_line_ok(&body))
    {
        mmgr_line_put(args->err_msg, command_line_message("sessions.command-does-not-fit"));
        return 0;
    }
    EMBED_CALL(sessions_answer_begin, SessionsOpCtx, .done = 1);
    s_sessions.sending = 1;
    s_sessions.until = clock_milliseconds() + CLI_SESSIONS_WAIT_MS;
    CliSession session;
    for (unsigned int at = 0u; at < s_sessions.count; at += 1u)
    {
        EMBED_CALL(session_read, SessionsOpCtx, .at = at, .session = &session);
        session.got = 0ULL;
        // a far end that stopped reading ended. Its line in the answer says so, with no wait for it. A session on this
        // machine takes the request on a job
        session.answered = (session.local != 0u)
                               ? !EMBED_CALL(session_local_sent, SessionsOpCtx, .at = session.local - 1u,
                                             .bytes_read = (const unsigned char *)cell->body, .size = body.at)
                               : !EMBED_CALL(sessions_frame_write, SessionsOpCtx, .pipe_handle = session.child.in,
                                             .bytes_read = (const unsigned char *)cell->body, .size = body.at);
        EMBED_CALL(session_write, SessionsOpCtx, .at = at, .session_read = &session);
    }
    return 1;
}

static int cli_sessions_send_run(const CliSessionsCfg *args)
{
    CliSessionsSendCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_comms_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts at zero
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_sessions_send_with(args, cell);
    g_platform_guard->buf_release(cell, g_comms_owner);
    return done;
}

// One cli_sessions_send as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliSessionsCfg *args;
    int out;
} CliSessionsSendJob;

static void cli_sessions_send_job(void *context)
{
    CliSessionsSendJob *const job = context;
    job->out = cli_sessions_send_run(job->args);
}

int cli_sessions_send(const CliSessionsCfg *args)
{
    CliSessionsSendJob job = {args, 0};
    job_ring_run(&s_sessions_jobs, cli_sessions_send_job, &job);
    return job.out;
}

static int cli_sessions_pending_run(void)
{
    return s_sessions.pending;
}

// One cli_sessions_pending as a job: what the job gives back
typedef struct
{
    int out;
} CliSessionsPendingJob;

static void cli_sessions_pending_job(void *context)
{
    CliSessionsPendingJob *const job = context;
    job->out = cli_sessions_pending_run();
}

int cli_sessions_pending(void)
{
    CliSessionsPendingJob job = {0};
    job_ring_run(&s_sessions_jobs, cli_sessions_pending_job, &job);
    return job.out;
}

// what waits on the session's output, read into its answer, and whether the answer is whole. The call gives 1 where it
// is, or where the far end ended and its output is empty
EMBED_INLINE int session_gathered(const SessionsOpCtx *args)
{
    CliSession *const session = args->session;
    // a session on this machine: the answer of its job, whole once the job raised its flag
    if (session->local != 0u)
    {
        const SessionsLocal *const local = &s_local[session->local - 1u];
        if (EMBED_ATOMIC_LOAD(&local->answered) == 0u)
        {
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = session->answer, .src = local->answer, .bytes = local->answer_size});
        session->got = local->answer_size;
        return 1;
    }
    // The look at the far end comes before the reads. The bytes of a far end that ended are then all in its output, and
    // the reads below take the last of them
    long long code = 0LL;
    const int ended =
        EMBED_CALL(spawned_internal.spawn_poll, SpawnedCtx, .spawned = &session->child, .code = &code) != 0;
    for (;;)
    {
        const unsigned long long waiting =
            EMBED_CALL(capacity_pipe_handle_internal.spawn_waiting, CapacityPipeHandleCtx,
                       .pipe_handle = session->child.out, .capacity = 0ULL, .piece = EMBED_NULL);
        const unsigned long long room = EMBED_SIZEOF(session->answer) - session->got;
        if ((waiting == 0ULL) || (room == 0ULL))
        {
            break;
        }
        const unsigned long long piece = EMBED_CALL(
            capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx, .pipe_handle = session->child.out,
            .piece = (char *)session->answer + session->got, .capacity = (waiting < room) ? waiting : room);
        if (piece == 0ULL)
        {
            break;
        }
        session->got += piece;
    }
    if (session->got >= SESSIONS_HEAD)
    {
        const unsigned long long size = EMBED_CALL(sessions_head_read, SessionsOpCtx, .bytes_read = session->answer);
        if ((size > SESSIONS_ANSWER) || (session->got >= SESSIONS_HEAD + size))
        {
            return 1;
        }
    }
    return ended;
}

// a session's line of the answer: its address, then what its host answered, or that it gave none
EMBED_INLINE void session_reported(const SessionsOpCtx *args)
{
    const CliSession *const session = args->session_read;
    VerbaLinea *const out = &s_sessions.line;
    if (out->at != 0ULL)
    {
        mmgr_line_ch(out, '\n');
    }
    const char *const no_answer[1] = {session->address};
    const unsigned long long size = (session->got >= SESSIONS_HEAD)
                                        ? EMBED_CALL(sessions_head_read, SessionsOpCtx, .bytes_read = session->answer)
                                        : 0ULL;
    const int whole = (size != 0ULL) && (size <= SESSIONS_ANSWER) && (session->got >= SESSIONS_HEAD + size);
    if (!whole)
    {
        command_line_message_put(&(MessageCfg){.id = "sessions.no-answer",
                                               .out = out,
                                               .names = (const char *const[]){"address"},
                                               .values = no_answer,
                                               .count = 1u});
        s_sessions.done = 0;
        // no answer is an error on the link. The overseer's tick finds a far end that ended
        EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = session->address, .event = CLI_OVERSEER_LINK_ERROR);
        return;
    }
    // the body: the id, a 0, the mark and the text
    const char *const body = (const char *)session->answer + SESSIONS_HEAD;
    const unsigned long long id = cellul.len(&(CatenaFinitaCfg){.src = body, .cap = size});
    if (id + 1ULL >= size)
    {
        command_line_message_put(&(MessageCfg){.id = "sessions.no-answer",
                                               .out = out,
                                               .names = (const char *const[]){"address"},
                                               .values = no_answer,
                                               .count = 1u});
        s_sessions.done = 0;
        return;
    }
    const int ran = body[id + 1ULL] == REACH_DONE;
    s_sessions.done = s_sessions.done && ran;
    // a whole answer is a connected link, and a refusal through it is an error on it
    EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = session->address,
               .event = ran ? CLI_OVERSEER_READY : CLI_OVERSEER_LINK_ERROR);
    command_line_message_put(&(MessageCfg){.id = ran ? "sessions.answered" : "sessions.refused",
                                           .out = out,
                                           .names = (const char *const[]){"address", "answer"},
                                           .values = (const char *const[]){session->address, body + id + 2ULL},
                                           .sizes = (const unsigned long long[]){MESSAGE_WHOLE, size - id - 2ULL},
                                           .count = 2u});
}

static int cli_sessions_step_run(const CliSessionsCfg *args)
{
    if (!s_sessions.pending)
    {
        return 0;
    }
    if (s_sessions.sending)
    {
        int whole = 1;
        CliSession session;
        for (unsigned int at = 0u; at < s_sessions.count; at += 1u)
        {
            EMBED_CALL(session_read, SessionsOpCtx, .at = at, .session = &session);
            if (!session.answered)
            {
                session.answered = EMBED_CALL(session_gathered, SessionsOpCtx, .session = &session);
                EMBED_CALL(session_write, SessionsOpCtx, .at = at, .session_read = &session);
            }
            whole = whole && session.answered;
        }
        if (!whole && (clock_milliseconds() < s_sessions.until))
        {
            return 0;
        }
        for (unsigned int at = 0u; at < s_sessions.count; at += 1u)
        {
            EMBED_CALL(session_read, SessionsOpCtx, .at = at, .session = &session);
            EMBED_CALL(session_reported, SessionsOpCtx, .session_read = &session);
        }
    }
    (void)mmgr_line_finish(&s_sessions.line);
    mmgr_line_put(args->out, s_sessions.text);
    *args->done = s_sessions.done;
    s_sessions.pending = 0;
    s_sessions.sending = 0;
    return 1;
}

// One cli_sessions_step as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliSessionsCfg *args;
    int out;
} CliSessionsStepJob;

static void cli_sessions_step_job(void *context)
{
    CliSessionsStepJob *const job = context;
    job->out = cli_sessions_step_run(job->args);
}

int cli_sessions_step(const CliSessionsCfg *args)
{
    CliSessionsStepJob job = {args, 0};
    job_ring_run(&s_sessions_jobs, cli_sessions_step_job, &job);
    return job.out;
}

static void cli_sessions_close_run(void)
{
    for (unsigned int at = 0u; at < s_sessions.count; at += 1u)
    {
        CliSession ended;
        EMBED_CALL(session_read, SessionsOpCtx, .at = at, .session = &ended);
        EMBED_CALL(session_end, SessionsOpCtx, .at = at);
        EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = ended.address, .event = CLI_OVERSEER_STOPPED);
    }
    if (s_sessions.cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_sessions.cell, g_comms_owner);
    }
    s_sessions.cell = EMBED_NULL;
    s_sessions.count = 0u;
    s_sessions.pending = 0;
    s_sessions.sending = 0;
    if (s_sessions.port != 0u)
    {
        // `git daemon` runs git-daemon as a child of its own: the server's whole group ends, and no daemon outlives it
        EMBED_CALL(cols_internal.spawn_group_kill, ColsCtx, .spawned_read = &s_sessions.server);
        (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &s_sessions.server);
        EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &s_sessions.server);
        s_sessions.port = 0u;
        s_sessions.served[0] = '\0';
    }
}

// cli_sessions_close as a job, with no context
static void cli_sessions_close_job(void *context)
{
    (void)context;
    cli_sessions_close_run();
}

void cli_sessions_close(void)
{
    job_ring_run(&s_sessions_jobs, cli_sessions_close_job, EMBED_NULL);
}

// the words `words`, ended by an EMBED_NULL, run in the folder `root`, EMBED_NULL for the working folder. The call
// gives 1 where they exited with 0, with their output trimmed into `out` where the caller gives `out`. Else it gives 0
// with their errors, or their output where the errors are empty, into `err_msg`
EMBED_INLINE int sessions_run(const SessionsOpCtx *args)
{
    RunResult *const run_result = run_result_alloc();
    // A result that the pool refuses is a result of its own, whose run says that it did not start (ran.c), and never
    // EMBED_NULL. The check holds against an allocation that gives EMBED_NULL
    if (run_result == EMBED_NULL) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        // GCOVR_EXCL_START
        mmgr_line_put(args->err_msg, command_line_message("sessions.not-enough-memory-output"));
        return 0;
        // GCOVR_EXCL_STOP
    }
    const int ran = EMBED_CALL(words_internal.run, WordsCtx, .words = args->words, .folder = args->root,
                               .settings = EMBED_NULL, .count = 0u, .run_result = run_result, .err_msg = args->err_msg);
    const int well = ran && (run_result->code == 0LL);
    if (well && (args->out != EMBED_NULL))
    {
        EMBED_CALL(relay_text_put, SessionsOpCtx, .out = args->out,
                   .bytes_read = (const unsigned char *)run_result->out, .size = run_result->out_size);
    }
    if (ran && !well)
    {
        const int errors = run_result->err_size != 0ULL;
        EMBED_CALL(relay_text_put, SessionsOpCtx, .out = args->err_msg,
                   .bytes_read = (const unsigned char *)(errors ? run_result->err : run_result->out),
                   .size = errors ? run_result->err_size : run_result->out_size);
    }
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return well;
}

// the name of the tree at `root`, the part after its last separator, and the folder it stands in into `out`
EMBED_INLINE const char *sessions_tree_name(const SessionsOpCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES});
    // a path ends in no separator; the name follows the last `/` or `\`
    const unsigned long long cut =
        length - cellul.span_not_last(&(CatenaFinitaCfg){.src = args->root, .cap = length, .other = "/\\"});
    mmgr_line_put_n(args->out, args->root, (cut > 1ULL) ? cut - 1ULL : cut);
    return args->root + cut;
}

// The digits at the start of each line of the protocol of git, which give the size of the line with these digits in it
#define SESSIONS_GIT_DIGITS 4u

// 1 where the program at the other end of `sock` serves the tree `name` as git daemon does. The port is free before the
// server starts, and another program can take it first. Thus a connection alone does not show the server.
//
// The call sends the request of a clone. The server answers with the list of the refs: a size, then the hash of a
// commit. A tree with no commit gives the size 0. An error of git, or the answer of another program, does not start
// with these digits
static int sessions_tree_answered(const Socket *sock, const char *name)
{
    char request[PATH_MAX_LEN + 64u];
    VerbaLinea line = {request, EMBED_SIZEOF(request), 0ULL};
    mmgr_line_put(&line, "0000git-upload-pack /");
    mmgr_line_put(&line, name);
    mmgr_line_put_n(&line, "\0host=127.0.0.1", EMBED_SIZEOF("\0host=127.0.0.1"));
    const unsigned long long size = mmgr_line_finish(&line);
    if (size == 0ULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < SESSIONS_GIT_DIGITS; at += 1u)
    {
        request[at] = "0123456789abcdef"[(size >> (4u * (SESSIONS_GIT_DIGITS - 1u - at))) & 15ULL];
    }
    EMBED_CALL(sock_internal.socket_wait, SockCtx, .sock = sock, .milliseconds = 1000u);
    char answer[2u * SESSIONS_GIT_DIGITS];
    if (!EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = sock, .bytes = request, .size = size) ||
        !EMBED_CALL(size_bytes_internal.socket_read, SizeBytesCtx, .sock = sock, .bytes_out = answer,
                    .size = SESSIONS_GIT_DIGITS))
    {
        return 0;
    }
    if (memor.cmp(&(MemoriaCfg){.src = answer, .other = "0000", .bytes = SESSIONS_GIT_DIGITS}) == 0)
    {
        return 1;
    }
    unsigned long long end = 0ULL;
    const int whole = EMBED_CALL(size_bytes_internal.socket_read, SizeBytesCtx, .sock = sock,
                                 .bytes_out = answer + SESSIONS_GIT_DIGITS, .size = SESSIONS_GIT_DIGITS);
    if (whole)
    {
        (void)EMBED_CALL(text_at_size.hex, TextAtSizeCfg, .text = answer, .at = 0ULL, .size = EMBED_SIZEOF(answer),
                         .end = &end);
    }
    return end == EMBED_SIZEOF(answer);
}

static int cli_sessions_served_run(const CliSessionsCfg *args)
{
    const int up = (s_sessions.port != 0u) &&
                   cellul.eq(&(CatenaFinitaCfg){.src = s_sessions.served, .other = args->root, .cap = POOL_BYTES});
    long long code = 0LL;
    if (up && (EMBED_CALL(spawned_internal.spawn_poll, SpawnedCtx, .spawned = &s_sessions.server, .code = &code) != 0))
    {
        EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &s_sessions.server);
        s_sessions.port = 0u;
    }
    if (s_sessions.port != 0u && !up)
    {
        command_line_message_put(&(MessageCfg){.id = "sessions.window-serves-already",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"served"},
                                               .values = (const char *const[]){s_sessions.served},
                                               .count = 1u});
        return 0;
    }
    char base[PATH_MAX_LEN];
    VerbaLinea base_line = {base, EMBED_SIZEOF(base), 0ULL};
    const char *const name = EMBED_CALL(sessions_tree_name, SessionsOpCtx, .root = args->root, .out = &base_line);
    (void)mmgr_line_finish(&base_line);
    if (s_sessions.port == 0u)
    {
        unsigned int port = 0u;
        if (!EMBED_CALL(err_msg_port_internal.port_free, ErrMsgPortCtx, .port_pointer = &port,
                        .err_msg = args->err_msg))
        {
            return 0;
        }
        char port_word[32];
        VerbaLinea port_line = {port_word, EMBED_SIZEOF(port_word), 0ULL};
        mmgr_line_put(&port_line, "--port=");
        mmgr_line_decimal(&port_line, port, 1u);
        (void)mmgr_line_finish(&port_line);
        char base_word[PATH_MAX_LEN + 16u];
        VerbaLinea base_word_line = {base_word, EMBED_SIZEOF(base_word), 0ULL};
        mmgr_line_put(&base_word_line, "--base-path=");
        mmgr_line_put(&base_word_line, base);
        (void)mmgr_line_finish(&base_word_line);
        const char *const words[8] = {"git",     "daemon",  "--export-all", "--reuseaddr", "--listen=127.0.0.1",
                                      port_word, base_word, EMBED_NULL};
        memor.set(&(MemoriaCfg){.dst = &s_sessions.server, .val = 0, .bytes = EMBED_SIZEOF(s_sessions.server)});
        if (!EMBED_CALL(words_err_msg_internal.spawn, WordsErrMsgCtx, .spawned = &s_sessions.server, .words = words,
                        .folder = EMBED_NULL, .settings = EMBED_NULL, .count = 0u, .detached = 1,
                        .err_msg = args->err_msg))
        {
            return 0;
        }
        // the server serves the tree within a few seconds, else it ended, and what it reported says why
        const unsigned long long until = clock_milliseconds() + 5000ULL;
        for (;;)
        {
            Socket probe;
            char why[ERR_MSG_MAX_LEN];
            VerbaLinea probe_err_msg = {why, EMBED_SIZEOF(why), 0ULL};
            if (EMBED_CALL(err_msg_internal.socket_connected_within, ErrMsgCtx, .sock_out = &probe, .host = "127.0.0.1",
                           .port = port, .milliseconds = 200u, .err_msg = &probe_err_msg))
            {
                const int answered = sessions_tree_answered(&probe, name);
                EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = &probe);
                if (answered)
                {
                    break;
                }
            }
            if ((EMBED_CALL(spawned_internal.spawn_poll, SpawnedCtx, .spawned = &s_sessions.server, .code = &code) !=
                 0) ||
                (clock_milliseconds() > until))
            {
                char errors[ERR_MSG_MAX_LEN];
                const unsigned long long got =
                    EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                               .pipe_handle = s_sessions.server.err, .piece = errors, .capacity = EMBED_SIZEOF(errors));
                EMBED_CALL(cols_internal.spawn_group_kill, ColsCtx, .spawned_read = &s_sessions.server);
                (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &s_sessions.server);
                EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &s_sessions.server);
                mmgr_line_put(args->err_msg, command_line_message("sessions.git-daemon-serves-nothing"));
                EMBED_CALL(relay_text_put, SessionsOpCtx, .out = args->err_msg,
                           .bytes_read = (const unsigned char *)errors, .size = got);
                return 0;
            }
            // the pause is the system's wait on the git daemon, and its end ends the pause at once
            (void)platform_program_ended_within(&s_sessions.server, 50000ULL);
        }
        s_sessions.port = port;
        VerbaLinea served = {s_sessions.served, EMBED_SIZEOF(s_sessions.served), 0ULL};
        mmgr_line_put(&served, args->root);
        (void)mmgr_line_finish(&served);
    }
    // the host by which the far end reaches this machine. Over ssh and in a WSL distribution it is the led port's
    // loopback. In a container it is the host's name that the container knows
    CliLinkAddress address;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
    const int docker = (args->address != EMBED_NULL) &&
                       EMBED_CALL(cli_link_text.address_parse, CliLinkTextCfg, .text = args->address,
                                  .address_out = &address, .err_msg = &unread) &&
                       (address.way == CLI_LINK_DOCKER);
    mmgr_line_put(args->out, docker ? "git://host.docker.internal:" : "git://127.0.0.1:");
    mmgr_line_decimal(args->out, s_sessions.port, 1u);
    mmgr_line_ch(args->out, '/');
    mmgr_line_put(args->out, name);
    return 1;
}

// One cli_sessions_served as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliSessionsCfg *args;
    int out;
} CliSessionsServedJob;

static void cli_sessions_served_job(void *context)
{
    CliSessionsServedJob *const job = context;
    job->out = cli_sessions_served_run(job->args);
}

int cli_sessions_served(const CliSessionsCfg *args)
{
    CliSessionsServedJob job = {args, 0};
    job_ring_run(&s_sessions_jobs, cli_sessions_served_job, &job);
    return job.out;
}

int cli_sessions_pull(const CliSessionsCfg *args)
{
    const char *const ref = (args->count > 0u) ? args->request[0] : "HEAD";
    const char *const fetch[5] = {"git", "fetch", "session", ref, EMBED_NULL};
    const char *const checkout[5] = {"git", "checkout", "--detach", "FETCH_HEAD", EMBED_NULL};
    const char *const head[4] = {"git", "rev-parse", "HEAD", EMBED_NULL};
    return EMBED_CALL(sessions_run, SessionsOpCtx, .root = args->root, .words = fetch, .err_msg = args->err_msg) &&
           EMBED_CALL(sessions_run, SessionsOpCtx, .root = args->root, .words = checkout, .err_msg = args->err_msg) &&
           EMBED_CALL(sessions_run, SessionsOpCtx, .root = args->root, .words = head, .out = args->out,
                      .err_msg = args->err_msg);
}

// the far end's tree made ready for the served tree at `address`: 1, or 0 with what git reported. The code clones it
// into `root` where no repository is there. Else it names the server as its remote `session`
EMBED_INLINE int relay_tree_ready(const SessionsOpCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
    const char *const inside[6] = {"git", "-C", args->root, "rev-parse", "--git-dir", EMBED_NULL};
    if (!EMBED_CALL(sessions_run, SessionsOpCtx, .root = EMBED_NULL, .words = inside, .err_msg = &unread))
    {
        const char *const clone[7] = {"git", "clone", "-o", "session", args->address, args->root, EMBED_NULL};
        return EMBED_CALL(sessions_run, SessionsOpCtx, .root = EMBED_NULL, .words = clone, .err_msg = args->err_msg);
    }
    const char *const remove[5] = {"git", "remote", "remove", "session", EMBED_NULL};
    const char *const add[6] = {"git", "remote", "add", "session", args->address, EMBED_NULL};
    unread.at = 0ULL;
    (void)EMBED_CALL(sessions_run, SessionsOpCtx, .root = args->root, .words = remove, .err_msg = &unread);
    return EMBED_CALL(sessions_run, SessionsOpCtx, .root = args->root, .words = add, .err_msg = args->err_msg);
}

// `size` bytes of `bytes_read` put on the reply `out`, trimmed of the white at both ends, and cut to what fits
EMBED_INLINE void relay_text_put(const SessionsOpCtx *args)
{
    const char *const text = (const char *)args->bytes_read;
    unsigned long long from = 0ULL;
    unsigned long long to = args->size;
    while ((from < to) &&
           (cellul.chr(&(CatenaFinitaCfg){.src = " \t\n\r", .cap = POOL_BYTES, .byte = text[from]}) != EMBED_NULL))
    {
        from += 1ULL;
    }
    while ((to > from) &&
           (cellul.chr(&(CatenaFinitaCfg){.src = " \t\n\r", .cap = POOL_BYTES, .byte = text[to - 1ULL]}) != EMBED_NULL))
    {
        to -= 1ULL;
    }
    VerbaLinea *const out = args->out;
    const unsigned long long fits = (out->capacity > out->at + 1ULL) ? out->capacity - out->at - 1ULL : 0ULL;
    mmgr_line_put_n(out, text + from, ((to - from) < fits) ? (to - from) : fits);
}

// What one call of relay_answered works in, a cell of the temporary tier that the call takes and gives back. That is
// the reply, and the output and the errors of the run, each cut to what a reply carries. Then the words of the run and
// what they came to. The words are a root word and its folder, the fields, and the EMBED_NULL a run ends at
typedef struct
{
    char reply[SESSIONS_ANSWER];
    char out[SESSIONS_ANSWER];
    char errors[SESSIONS_ANSWER];
    const char *word[WORDS_MAX + REACH_HEAD_FIELDS + 3u];
    Outcome outcome;
} CliRelayAnsweredCell;

// relay_answered, working in `cell`
EMBED_INLINE void relay_answered_with(const SessionsOpCtx *args, CliRelayAnsweredCell *cell)
{
    const char *const body = (const char *)args->bytes_read;
    unsigned int fields = 0u;
    unsigned long long at = 0ULL;
    const char *id = "0";
    unsigned int words = 0u;
    if (args->root != EMBED_NULL)
    {
        cell->word[words] = "--root";
        cell->word[words + 1u] = args->root;
        words += 2u;
    }
    while ((fields < WORDS_MAX + REACH_HEAD_FIELDS) && (at < args->size))
    {
        if (fields == 0u)
        {
            id = body + at;
        }
        else
        {
            cell->word[words] = body + at;
            words += 1u;
        }
        fields += 1u;
        at += cellul.len(&(CatenaFinitaCfg){.src = body + at, .cap = args->size - at}) + 1ULL;
    }
    cell->word[words] = EMBED_NULL;
    const int framed = (fields >= REACH_HEAD_FIELDS) && (at <= args->size) && (body[args->size - 1ULL] == '\0');
    VerbaLinea out = {cell->out, EMBED_SIZEOF(cell->out), 0ULL};
    VerbaLinea errors = {cell->errors, EMBED_SIZEOF(cell->errors), 0ULL};
    int done = 0;
    if (!framed)
    {
        mmgr_line_put(&errors, command_line_message("sessions.request-s-fields-not"));
    }
    else
    {
        // the run's writes to the terminal go into the two lines, and the run reads no input. The input of this far end
        // carries the requests, and stays its own
        EMBED_CALL(query_errors_internal.terminal_sink, QueryErrorsCtx, .sink = &out, .errors_sink = &errors);
        EMBED_CALL(command_line_input.run, CommandLineInputCfg, .supplied = cell->word, .count = words,
                   .outcome = &cell->outcome);
        EMBED_CALL(query_errors_internal.terminal_sink, QueryErrorsCtx, .sink = EMBED_NULL);
        if (cell->outcome.window)
        {
            mmgr_line_put(&errors, command_line_message("sessions.command-acts-window-no"));
        }
        done = !cell->outcome.window && (cell->outcome.code == 0);
    }
    VerbaLinea reply = {cell->reply, EMBED_SIZEOF(cell->reply), 0ULL};
    mmgr_line_put(&reply, id);
    mmgr_line_ch(&reply, '\0');
    mmgr_line_ch(&reply, done ? REACH_DONE : REACH_REFUSED);
    // what it printed: its output where it ran well, else its errors, or its output where the errors are empty. A line
    // that filled holds its capacity of bytes
    const int refused = !done && (errors.at != 0u);
    EMBED_CALL(relay_text_put, SessionsOpCtx, .out = &reply,
               .bytes_read = (const unsigned char *)(refused ? cell->errors : cell->out),
               .size = refused ? errors.at : out.at);
    const unsigned long long size = mmgr_line_ok(&reply) ? reply.at : 0ULL;
    if (args->bytes == EMBED_NULL)
    {
        (void)EMBED_CALL(sessions_frame_write, SessionsOpCtx, .pipe_handle = args->pipe_handle,
                         .bytes_read = (const unsigned char *)cell->reply, .size = size);
        return;
    }
    // the frame into the caller's bytes, its head and then the reply, which a reply's room bounds
    EMBED_CALL(sessions_head_write, SessionsOpCtx, .bytes = args->bytes, .size = size);
    memor.cpy(&(MemoriaCfg){.dst = args->bytes + SESSIONS_HEAD, .src = cell->reply, .bytes = size});
    *args->size_out = SESSIONS_HEAD + size;
}

// One request answered: its fields cut at their 0s, and the command run in this process, as impero runs
// `imp [--root tree] <menu> <command> [words]` from its command line. Where a window is open on the host, the run
// sends the command through the interface. Where none is, impero runs it here as the terminal can. The answer's mark
// is the run's code. Its text is what the run printed, cut to what a frame of the answer carries.
//
// The code writes the answer as a frame to `pipe_handle`. Where `bytes` is not EMBED_NULL, the frame goes there in
// place of the pipe, with its bytes into `size_out`. The room of `bytes` is SESSIONS_HEAD and SESSIONS_ANSWER
EMBED_INLINE void relay_answered(const SessionsOpCtx *args)
{
    CliRelayAnsweredCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_comms_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts at zero
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    relay_answered_with(args, cell);
    g_platform_guard->buf_release(cell, g_comms_owner);
}

// The job of a session on this machine. It reads its request into a cell of this call, and answers it as
// `imp sessions relay` answers one. The answer's frame goes in the session's place. The flag goes up last, once the
// answer is whole. A request that the cells cannot meet gets no answer
static void sessions_local_job(void *context)
{
    SessionsLocal *const local = context;
    unsigned char *const body = g_platform_guard->temporary_buf_alloc(local->size, g_comms_owner);
    if (body != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = local->request, .offset = 0ULL, .dst = body, .bytes = local->size});
        // a session on this machine joins only once the code finds its folder's tree, and so its root is never empty
        EMBED_CALL(relay_answered, SessionsOpCtx, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                   .root = (local->root[0] != '\0') ? local->root : EMBED_NULL, .bytes_read = body, .size = local->size,
                   .bytes = local->answer, .size_out = &local->answer_size);
        g_platform_guard->buf_release(body, g_comms_owner);
    }
    EMBED_ATOMIC_STORE(&local->answered, 1u);
}

// What one call of cli_sessions_relay works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned char body[CLI_SESSIONS_FRAME];
} CliSessionsRelayCell;

// cli_sessions_relay, working in `cell`
static int cli_sessions_relay_with(const CliSessionsCfg *args, CliSessionsRelayCell *cell)
{
    const unsigned long long in = standard_input();
    const unsigned long long out = standard_output();
    if ((args->address != EMBED_NULL) && (args->root != EMBED_NULL) &&
        !EMBED_CALL(relay_tree_ready, SessionsOpCtx, .root = args->root, .address = args->address,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    for (;;)
    {
        unsigned char head[SESSIONS_HEAD];
        if (!EMBED_CALL(sessions_read_whole, SessionsOpCtx, .pipe_handle = in, .bytes = head, .size = SESSIONS_HEAD))
        {
            return 1;
        }
        const unsigned long long size = EMBED_CALL(sessions_head_read, SessionsOpCtx, .bytes_read = head);
        if ((size == 0ULL) || (size > EMBED_SIZEOF(cell->body)))
        {
            // a frame no request fits is the end of what this far end reads
            return 1;
        }
        if (!EMBED_CALL(sessions_read_whole, SessionsOpCtx, .pipe_handle = in, .bytes = cell->body, .size = size))
        {
            return 1;
        }
        EMBED_CALL(relay_answered, SessionsOpCtx, .root = args->root, .pipe_handle = out, .bytes_read = cell->body,
                   .size = size);
    }
}

int cli_sessions_relay(const CliSessionsCfg *args)
{
    CliSessionsRelayCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_comms_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts at zero
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_sessions_relay_with(args, cell);
    g_platform_guard->buf_release(cell, g_comms_owner);
    return done;
}
