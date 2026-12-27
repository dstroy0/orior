// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_host.c: the far end of the remote mode. The host holds the sessions and takes each connection to the session
// that its hello names. The serve passes the standard streams of what ssh runs through to the host (remote.h)
#include "../../../../includes/codecs/blake3/blake3.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/messages/messages.h"
#include "../scripts/scripts.h"
#include "remote_internal.h"
#include "remote_programs.h"
#include "remote_symbols.h"
#include "remote_tree.h"
#include "remote_views.h"

// the bytes of a hello frame: its head, a token and a number
#define REMOTE_HELLO_BYTES (REMOTE_HEAD + CLI_REMOTE_TOKEN + 8ULL)
// the bytes that the serve passes in one read
#define REMOTE_SERVE_PIECE (64u << 10u)
// the milliseconds that the serve waits for the host to listen
#define REMOTE_SERVE_START_MS 5000ULL

// One session of the host: whether it is in use, its link, and its stream where a connection holds it. Then come the
// bytes of the hello that named it, which the link reads before the stream
typedef struct
{
    int used;
    CliRemoteLink link;
    unsigned long long stream;
    int streamed;
    unsigned char hello[REMOTE_HELLO_BYTES];
    unsigned long long hello_taken;
    CliRemoteFarPrograms programs;
} RemoteHostSession;

// One connection before its hello: whether it is in use, its stream, the bytes of the hello so far, and when it came
typedef struct
{
    int used;
    unsigned long long stream;
    unsigned char hello[REMOTE_HELLO_BYTES];
    unsigned long long got;
    unsigned long long since_ms;
} RemoteHostWaiting;

// The host: the tree that it keeps open, empty for none, its listener, its sessions and its connections that wait for
// their hellos. One host runs in a process
static struct
{
    char tree[PATH_MAX_LEN];
    int listening;
    unsigned long long listener;
    RemoteHostSession sessions[CLI_REMOTE_SESSIONS];
    RemoteHostWaiting waiting[CLI_REMOTE_SESSIONS];
} s_host;

// The thread of the host where a serve began it, whether that thread lives, and the wake that its end moves. They stay
// out of s_host, which the host's end clears before the thread ends
static Thread s_host_thread;
static embed_atomic_u32 s_host_thread_live;
static Wake s_host_thread_wake = WAKE_INIT;

// the bytes of a session's stream read, the bytes of its hello first
static long long host_read(void *context, unsigned char *bytes, unsigned long long capacity)
{
    RemoteHostSession *const session = context;
    if (session->hello_taken < REMOTE_HELLO_BYTES)
    {
        const unsigned long long left = REMOTE_HELLO_BYTES - session->hello_taken;
        const unsigned long long size = (left < capacity) ? left : capacity;
        memor.cpy(&(MemoriaCfg){.dst = bytes, .src = &session->hello[session->hello_taken], .bytes = size});
        session->hello_taken += size;
        // a count of at most the bytes of a hello
        return (long long)size;
    }
    return platform_stream_read(session->stream, bytes, capacity);
}

static long long host_write(void *context, const unsigned char *bytes, unsigned long long size)
{
    const RemoteHostSession *const session = context;
    return platform_stream_written(session->stream, bytes, size);
}

// A body of a session that came. The echo sends it back, and the programs run it. The tree, the views and the symbols
// answer it. A new session ends the programs of the session before it
static void host_recv(void *context, unsigned int channel, const unsigned char *bytes, unsigned long long size)
{
    RemoteHostSession *const session = context;
    if (channel == CLI_REMOTE_ECHO)
    {
        char why[128];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        (void)EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = &session->link, .channel = CLI_REMOTE_ECHO,
                         .bytes = bytes, .size = size, .err_msg = &err_msg);
    }
    else if (channel == CLI_REMOTE_PROGRAMS)
    {
        cli_remote_far_taken(&session->programs, &session->link, bytes, size);
    }
    else if (channel == CLI_REMOTE_TREE)
    {
        cli_remote_tree_far_taken(&session->link, cli_remote_host_tree(), bytes, size);
    }
    else if (channel == CLI_REMOTE_VIEWS)
    {
        cli_remote_views_far_taken(&session->link, cli_remote_host_tree(), bytes, size);
    }
    else if (channel == CLI_REMOTE_SYMBOLS)
    {
        cli_remote_symbols_far_taken(&session->link, bytes, size);
    }
    else if (channel == CLI_REMOTE_FRESH)
    {
        cli_remote_far_ended(&session->programs);
    }
}

int cli_remote_host_path(const CliRemoteCfg *args)
{
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        mmgr_line_put(args->err_msg, command_line_message("remote-host.cannot-find-orior-folder"));
        return 0;
    }
    VerbaLinea path = {args->path_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&path, home);
    mmgr_line_put(&path, "/remote");
    const unsigned long long folder = path.at;
    // The name of the socket is the first 16 bytes of a BLAKE3, in hex. It hashes the tree's path with its 0, then the
    // size of this program's file and the second of its last change. A program built again starts its own host, and
    // the host of the program before it ends once it holds no session
    char program[PATH_MAX_LEN];
    unsigned long long stamp[2] = {0ULL, 0ULL};
    if (EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                   .capacity_bytes = EMBED_SIZEOF(program)))
    {
        (void)platform_file_size(program, &stamp[0]);
        (void)EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = program,
                         .seconds = &stamp[1]);
    }
    Blake3 hash;
    blake3_begun(&hash);
    if (args->tree != EMBED_NULL)
    {
        blake3_taken(&hash, args->tree, cellul.len(&(CatenaFinitaCfg){.src = args->tree, .cap = PATH_MAX_LEN}) + 1ULL);
    }
    blake3_taken(&hash, stamp, EMBED_SIZEOF(stamp));
    unsigned char name[BLAKE3_BYTES];
    blake3_digest(&hash, name);
    mmgr_line_ch(&path, '/');
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        mmgr_line_hex(&path, name[at], 2u);
    }
    mmgr_line_put(&path, ".sock");
    if (mmgr_line_finish(&path) == 0ULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("remote-host.socket-path-host-too"));
        return 0;
    }
    // the folder that only the reader can open, made where it is not there
    args->path_out[folder] = '\0';
    const int made = platform_folders_made(args->path_out, 0700u);
    args->path_out[folder] = '/';
    if (!made)
    {
        mmgr_line_put(args->err_msg, command_line_message("remote-host.cannot-make-folder-socket"));
    }
    return made;
}

int cli_remote_host_begun(const CliRemoteCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = &s_host, .val = 0, .bytes = EMBED_SIZEOF(s_host)});
    if (!platform_local_listened(args->path, &s_host.listener))
    {
        command_line_message_put(&(MessageCfg){.id = "remote-host.host-cannot-listen",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    s_host.listening = 1;
    return 1;
}

// the session whose token the hello `hello` names, or a new one where none holds it: its place, or the count where no
// place is free
static unsigned int host_session_found(const unsigned char *hello)
{
    unsigned int free_place = CLI_REMOTE_SESSIONS;
    for (unsigned int at = 0u; at < CLI_REMOTE_SESSIONS; at += 1u)
    {
        const RemoteHostSession *const session = &s_host.sessions[at];
        if (!session->used)
        {
            free_place = (free_place == CLI_REMOTE_SESSIONS) ? at : free_place;
            continue;
        }
        if (memor.cmp(&(MemoriaCfg){
                .src = session->link.token, .other = &hello[REMOTE_HEAD], .bytes = CLI_REMOTE_TOKEN}) == 0)
        {
            return at;
        }
    }
    if (free_place == CLI_REMOTE_SESSIONS)
    {
        return CLI_REMOTE_SESSIONS;
    }
    RemoteHostSession *const session = &s_host.sessions[free_place];
    char name[NAME_MAX_LEN];
    VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "remote-host.session-name",
                                           .out = &named,
                                           .number_names = (const char *const[]){"number"},
                                           .numbers = (const unsigned long long[]){free_place},
                                           .number_count = 1u});
    (void)mmgr_line_finish(&named);
    char why[128];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &session->link, .name = name, .far = 1, .recv = host_recv,
                    .context = session, .err_msg = &err_msg))
    {
        return CLI_REMOTE_SESSIONS;
    }
    session->used = 1;
    return free_place;
}

// The connection that waits at `at` read on toward its hello. A whole hello takes it to its session, in place of the
// session's last connection. A connection with no hello in its time, or with bytes that are no hello, closes
static int host_waiting_read(unsigned int at, unsigned long long now_ms)
{
    RemoteHostWaiting *const waiting = &s_host.waiting[at];
    const long long got =
        platform_stream_read(waiting->stream, &waiting->hello[waiting->got], REMOTE_HELLO_BYTES - waiting->got);
    // a count of at most the bytes of a hello
    waiting->got += (got > 0LL) ? (unsigned long long)got : 0ULL;
    const int whole = (waiting->got == REMOTE_HELLO_BYTES);
    const int hello = whole && (remote_number_read(waiting->hello, 4u) == (REMOTE_HELLO_BYTES - 4ULL)) &&
                      (waiting->hello[4] == REMOTE_HELLO);
    const unsigned int place = hello ? host_session_found(waiting->hello) : CLI_REMOTE_SESSIONS;
    if ((got < 0LL) || (whole && (place == CLI_REMOTE_SESSIONS)) ||
        ((now_ms - waiting->since_ms) > CLI_REMOTE_HELLO_MS))
    {
        platform_stream_closed(waiting->stream);
        waiting->used = 0;
        return 1;
    }
    if (!whole)
    {
        return got > 0LL;
    }
    RemoteHostSession *const session = &s_host.sessions[place];
    if (session->streamed)
    {
        EMBED_CALL(cli_remote.detached, CliRemoteCfg, .link = &session->link, .now_ms = now_ms);
        platform_stream_closed(session->stream);
    }
    memor.cpy(&(MemoriaCfg){.dst = session->hello, .src = waiting->hello, .bytes = REMOTE_HELLO_BYTES});
    session->hello_taken = 0ULL;
    session->stream = waiting->stream;
    session->streamed = 1;
    waiting->used = 0;
    const CliRemoteTransport transport = {host_write, host_read, session};
    EMBED_CALL(cli_remote.attached, CliRemoteCfg, .link = &session->link, .transport = &transport, .now_ms = now_ms);
    return 1;
}

// The streams of the host's wait into `waits`: the listener, each connection that waits, and each session's stream.
// A session's stream waits for room to write where its link has bytes to send. The answer is their count
static unsigned int host_waits(PlatformWait *waits)
{
    unsigned int count = 0u;
    waits[count] = (PlatformWait){s_host.listener, 0, 0};
    count += 1u;
    for (unsigned int at = 0u; at < CLI_REMOTE_SESSIONS; at += 1u)
    {
        if (s_host.waiting[at].used)
        {
            waits[count] = (PlatformWait){s_host.waiting[at].stream, 0, 0};
            count += 1u;
        }
        const RemoteHostSession *const session = &s_host.sessions[at];
        if (session->used && session->streamed)
        {
            const CliRemoteLink *const link = &session->link;
            const int sending = (link->control_size != 0ULL) || (link->sent < link->head);
            waits[count] = (PlatformWait){session->stream, sending, 0};
            count += 1u;
        }
    }
    return count;
}

int cli_remote_host_step(const CliRemoteCfg *args)
{
    const unsigned long long now_ms = args->now_ms;
    PlatformWait waits[1u + (2u * CLI_REMOTE_SESSIONS)];
    // a far program's output is no stream of the wait, and so the wait is short while one runs
    int running = 0;
    for (unsigned int at = 0u; (at < CLI_REMOTE_SESSIONS) && !running; at += 1u)
    {
        for (unsigned int one = 0u; (one < CLI_REMOTE_PROGRAMS_MAX) && s_host.sessions[at].used && !running; one += 1u)
        {
            running =
                s_host.sessions[at].programs.programs[one].used && !s_host.sessions[at].programs.programs[one].ended;
        }
    }
    (void)platform_streams_waited(waits, host_waits(waits), running ? 2ULL : args->wait_ms);
    int worked = 0;
    unsigned long long stream = 0ULL;
    // the first free place takes the next connection. With no free place, the connection waits in the listener
    unsigned int free_at = 0u;
    while ((free_at < CLI_REMOTE_SESSIONS) && s_host.waiting[free_at].used)
    {
        free_at += 1u;
    }
    if ((free_at < CLI_REMOTE_SESSIONS) && platform_local_accepted(s_host.listener, &stream))
    {
        s_host.waiting[free_at] = (RemoteHostWaiting){1, stream, {0}, 0ULL, now_ms};
        worked = 1;
    }
    for (unsigned int at = 0u; at < CLI_REMOTE_SESSIONS; at += 1u)
    {
        if (s_host.waiting[at].used)
        {
            worked = host_waiting_read(at, now_ms) || worked;
        }
        RemoteHostSession *const session = &s_host.sessions[at];
        if (!session->used)
        {
            continue;
        }
        worked = EMBED_CALL(cli_remote.step, CliRemoteCfg, .link = &session->link, .now_ms = now_ms) || worked;
        worked = cli_remote_far_step(&session->programs, &session->link) || worked;
        if (session->streamed && !session->link.attached)
        {
            platform_stream_closed(session->stream);
            session->streamed = 0;
        }
        if (EMBED_CALL(cli_remote.state, CliRemoteCfg, .link = &session->link) == CLI_REMOTE_LOST)
        {
            cli_remote_far_ended(&session->programs);
            cli_remote_views_far_ended(&session->link);
            EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &session->link);
            session->used = 0;
        }
    }
    // the reports of the far servers go out on the links of their sessions
    cli_remote_views_far_step();
    return worked;
}

unsigned int cli_remote_host_sessions(void)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < CLI_REMOTE_SESSIONS; at += 1u)
    {
        count += s_host.sessions[at].used ? 1u : 0u;
    }
    return count;
}

void cli_remote_host_ended(void)
{
    for (unsigned int at = 0u; at < CLI_REMOTE_SESSIONS; at += 1u)
    {
        if (s_host.waiting[at].used)
        {
            platform_stream_closed(s_host.waiting[at].stream);
        }
        RemoteHostSession *const session = &s_host.sessions[at];
        if (session->streamed)
        {
            platform_stream_closed(session->stream);
        }
        if (session->used)
        {
            cli_remote_far_ended(&session->programs);
            cli_remote_views_far_ended(&session->link);
            EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &session->link);
        }
    }
    if (s_host.listening)
    {
        platform_stream_closed(s_host.listener);
    }
    memor.set(&(MemoriaCfg){.dst = &s_host, .val = 0, .bytes = EMBED_SIZEOF(s_host)});
}

const char *cli_remote_host_tree(void)
{
    return (s_host.tree[0] != '\0') ? s_host.tree : EMBED_NULL;
}

// The host of `tree`, or of no tree where it is EMBED_NULL, begun on its socket at `path`. It holds its tree open as a
// window does: its toolchains, its plugins and its scripts are the tree's own. 1, or 0 with why given
static int host_held(const char *path, const char *tree, VerbaLinea *err_msg)
{
    if (!EMBED_CALL(cli_remote_host_table.begun, CliRemoteCfg, .path = path, .err_msg = err_msg))
    {
        return 0;
    }
    // The copy cuts a text past its room and counts what it kept. Thus the length, read up to the room, says whether
    // the tree fits. A tree cut short would be another folder
    if ((tree != EMBED_NULL) &&
        (cellul.len(&(CatenaFinitaCfg){.src = tree, .cap = EMBED_SIZEOF(s_host.tree)}) == EMBED_SIZEOF(s_host.tree)))
    {
        mmgr_line_put(err_msg, command_line_message("remote-host.folder-host-too-long"));
        cli_remote_host_ended();
        return 0;
    }
    // an empty tree names no folder, and so the host holds none, as it does for no tree
    if ((tree != EMBED_NULL) && (tree[0] != '\0'))
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_host.tree, .src = tree, .cap = EMBED_SIZEOF(s_host.tree)});
        EMBED_CALL(toolchains_root.set_tree, ToolchainsRootCfg, .root = s_host.tree);
        EMBED_CALL(plugins_root.set_tree, PluginsRootCfg, .root = s_host.tree);
        EMBED_CALL(cli_scripts_tree.set_tree, CliScriptsTreeCfg, .root = s_host.tree);
    }
    return 1;
}

// The host stepped until it holds no session for CLI_REMOTE_HOST_IDLE_MS, and then ended. The context is unread
static void host_run(void *context)
{
    (void)context;
    unsigned long long idle_from = clock_milliseconds();
    for (;;)
    {
        const unsigned long long now_ms = clock_milliseconds();
        (void)EMBED_CALL(cli_remote_host_table.step, CliRemoteCfg, .now_ms = now_ms, .wait_ms = 1000ULL);
        idle_from = (cli_remote_host_sessions() != 0u) ? now_ms : idle_from;
        if ((now_ms - idle_from) > CLI_REMOTE_HOST_IDLE_MS)
        {
            break;
        }
    }
    cli_remote_host_ended();
}

int cli_remote_host(const CliRemoteCfg *args)
{
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = path, .tree = args->tree,
                    .err_msg = args->err_msg) ||
        !host_held(path, args->tree, args->err_msg))
    {
        return 0;
    }
    host_run(EMBED_NULL);
    return 1;
}

// the host run on the thread that a serve began, then the mark that the thread ended, and the wake of its wait
static void host_thread_run(void *context)
{
    host_run(context);
    EMBED_ATOMIC_STORE(&s_host_thread_live, 0u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_host_thread_wake);
}

// the wait until the host's thread ended, where a serve began one. The call reads the wake before the test. An end
// between the two thus ends the wait
static void host_thread_waited(void)
{
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_host_thread_wake);
        if (EMBED_ATOMIC_LOAD(&s_host_thread_live) == 0u)
        {
            return;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_host_thread_wake, .seen = seen);
    }
}

// the host's thread begun, with its mark set first. The return is 1, or 0 where it could not start
static int host_thread_started(void)
{
    s_host_thread = (Thread){host_thread_run, EMBED_NULL, PLATFORM_PRIORITY_WORK, {0}, 0u};
    EMBED_ATOMIC_STORE(&s_host_thread_live, 1u);
    if (EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_host_thread))
    {
        return 1;
    }
    EMBED_ATOMIC_STORE(&s_host_thread_live, 0u);
    return 0;
}

// What one call of cli_remote_serve works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned char up[REMOTE_SERVE_PIECE];
    unsigned char down[REMOTE_SERVE_PIECE];
} CliRemoteServeCell;

// cli_remote_serve, working in `cell`
static int cli_remote_serve_with(const CliRemoteCfg *args, CliRemoteServeCell *cell)
{
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = path, .tree = args->tree,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    unsigned long long host = 0ULL;
    int joined = platform_local_joined(path, &host);
    // Where no host listens, this process is the host, on a thread of its own. The host outlives the passes of this
    // serve until it holds no session for CLI_REMOTE_HOST_IDLE_MS. Thus a session outlives a link that drops. A serve
    // that cannot listen joins the host that another serve began in the same moment
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea held_err = {why, EMBED_SIZEOF(why), 0ULL};
    // a serve waits at its end only for the thread that it began itself
    const int held = !joined && host_held(path, args->tree, &held_err);
    const int began = held && host_thread_started();
    if (held && !began)
    {
        cli_remote_host_ended();
        mmgr_line_put(args->err_msg, command_line_message("remote-host.thread-host-remote-mode"));
        return 0;
    }
    const unsigned long long until = clock_milliseconds() + REMOTE_SERVE_START_MS;
    while (!joined && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 50u);
        joined = platform_local_joined(path, &host);
    }
    if (!joined)
    {
        mmgr_line_put(args->err_msg, command_line_message("remote-host.host-remote-mode-did"));
        (void)mmgr_line_finish(&held_err);
        if (held_err.at != 0ULL)
        {
            mmgr_line_put(args->err_msg, ": ");
            mmgr_line_put(args->err_msg, why);
        }
        if (began)
        {
            host_thread_waited();
        }
        return 0;
    }
    // the bytes on the way each way: from the input to the host, and from the host to the output
    unsigned long long up_at = 0ULL;
    unsigned long long up_size = 0ULL;
    unsigned long long down_at = 0ULL;
    unsigned long long down_size = 0ULL;
    const unsigned long long input = platform_standard_stream(0);
    const unsigned long long output = platform_standard_stream(1);
    int ended = 0;
    while (!ended)
    {
        PlatformWait waits[2] = {{(up_size == up_at) ? input : host, up_size != up_at, 0},
                                 {(down_size == down_at) ? host : output, down_size != down_at, 0}};
        (void)platform_streams_waited(waits, 2u, 1000ULL);
        if (up_size == up_at)
        {
            const long long got = platform_stream_read(input, cell->up, EMBED_SIZEOF(cell->up));
            ended = (got < 0LL);
            // a count of at most the bytes of the piece
            up_size = (got > 0LL) ? (unsigned long long)got : 0ULL;
            up_at = 0ULL;
        }
        if (!ended && (up_at < up_size))
        {
            const long long put = platform_stream_written(host, &cell->up[up_at], up_size - up_at);
            ended = (put < 0LL);
            up_at += (put > 0LL) ? (unsigned long long)put : 0ULL;
        }
        if (!ended && (down_size == down_at))
        {
            const long long got = platform_stream_read(host, cell->down, EMBED_SIZEOF(cell->down));
            ended = (got < 0LL);
            down_size = (got > 0LL) ? (unsigned long long)got : 0ULL;
            down_at = 0ULL;
        }
        if (!ended && (down_at < down_size))
        {
            const long long put = platform_stream_written(output, &cell->down[down_at], down_size - down_at);
            ended = (put < 0LL);
            down_at += (put > 0LL) ? (unsigned long long)put : 0ULL;
        }
    }
    platform_stream_closed(host);
    // the host of this process, where this serve began it, ends once it holds no session
    if (began)
    {
        host_thread_waited();
    }
    return 1;
}

int cli_remote_serve(const CliRemoteCfg *args)
{
    CliRemoteServeCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_remote_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts at zero
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_remote_serve_with(args, cell);
    g_platform_guard->buf_release(cell, g_remote_owner);
    return done;
}
