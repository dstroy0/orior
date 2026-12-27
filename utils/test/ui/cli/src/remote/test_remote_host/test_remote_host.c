// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_remote_host.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/remote/remote_host.c
//
// Its cases come from the first suite test_remote.
//
// test_remote.c: the remote link and its codecs. BLAKE3 gives the digests of the published vectors, in one call and in
// pieces. The zstd encoder packs nothing, a few bytes, lines that repeat and bytes with no pattern. Its decoder and the
// reference zstd each read every frame back whole.
//
// A link joins over a transport in memory, and its bodies come in order. A link whose transport ends goes on over a new
// one, and each body comes once. A payload comes whole, and its second send is its name. A far end with no session of
// the token begins a new one. A link with no transport past its grace loses its session.
//
// The host takes each connection to the session that its hello names, and it echoes each body once over a new
// connection. Each tree and each build of imp starts its own host. The far tree crosses the link whole, and the near
// end lists each folder from it. The remote mode refuses each start of a program
//
// The source compiles here too. Thus a case reaches the hold of a host's tree
#include "includes/codecs/blake3/blake3.h"
#include "includes/codecs/zstd/zstd.h"
#include "ui/cli/src/remote/remote.h"
#include "ui/cli/src/remote/remote_tree.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#include "includes/base/system_calls/query_internal.h"
#include "includes/develop/toolchains/toolchains.h"
#include "includes/platform/platform.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/remote/remote_internal.h"
#include "ui/cli/src/remote/remote_programs.h"
#include "ui/cli/src/remote/remote_symbols.h"
#include "ui/cli/src/remote/remote_views.h"
#include "ui/cli/src/scripts/scripts.h"

// ---- stand-ins ----
//
// Where s_stand is 1, stand-ins take the streams, the listener, the joins and the workers. They also take the clock,
// the pause, orior's folder and own program, the link's calls and the host's own step. Last, they take the calls that
// a session's bodies go to, and the pool's next temporary cell. Where s_stand is 0, each calls the tree's own, and the
// first suite's cases run as they did

// whether the stand-ins answer
static int s_stand;

// A stream in memory: the bytes that it gives a read, and whether a read fails once it gave them. Whether a write
// fails, and how many bytes a write takes at most, 0 for all. The bytes written, and how many times it closed
#define FAKE_STREAMS 64u
typedef struct
{
    unsigned char in[256];
    unsigned long long in_size;
    unsigned long long in_at;
    int read_failed;
    int write_failed;
    unsigned long long write_room;
    unsigned char out[256];
    unsigned long long out_size;
    unsigned int closed;
} FakeStream;
static FakeStream s_streams[FAKE_STREAMS];
// the streams of the serve: its input, its output, and its join to the host. The listener, and the next stream that
// the listener accepts
#define FAKE_INPUT 1u
#define FAKE_OUTPUT 2u
#define FAKE_HOST 3u
#define FAKE_LISTENER 4u
static unsigned long long s_next_stream;
// how many connections the listener has, whether it refuses to listen, and how many joins fail before one holds
static unsigned int s_accepts;
static int s_listen_refused;
static unsigned int s_joins_failed;
// the milliseconds of the last wait, and whether it waits to write on a stream
static unsigned long long s_waited_ms;
static int s_wait_writes;
// whether the host's thread refuses to start
static int s_worker_refused;
// the clock, and how far it moves at each read
static unsigned long long s_now;
static unsigned long long s_tick;
// orior's folder, EMBED_NULL where it has none, a folder of the run as it, and whether it finds its own program
static const char *s_home;
static char s_run_home[PATH_MAX_LEN];
static int s_programless;
// whether a link refuses to begin, whether it attaches, and whether the link loses its session. The link's begins,
// detaches, sends and ends, and the host's steps, with the step after which the first session ends
static int s_begun_refused;
static int s_unattached;
static int s_lost;
static unsigned int s_begins;
static unsigned int s_detaches;
static unsigned int s_sends;
static unsigned int s_ends;
static unsigned int s_steps;
static unsigned int s_steps_used;
// whether a step of a link does work
static int s_step_works;
// whether the host's path fails, the calls that a session's bodies went to, and whether the pool refuses its next
// temporary cell
static int s_path_refused;
static char s_dispatched[256];
static int s_temporary_refused;

// the stream `stream` given the bytes `text` to read
static void stream_given(unsigned long long stream, const void *bytes, unsigned long long size)
{
    FakeStream *const one = &s_streams[stream];
    memor.cpy(&(MemoriaCfg){.dst = one->in, .src = bytes, .bytes = size});
    one->in_size = size;
    one->in_at = 0ULL;
}

static long long read_given(unsigned long long stream, void *bytes, unsigned long long capacity)
{
    if (!s_stand)
    {
        return platform_stream_read(stream, bytes, capacity);
    }
    FakeStream *const one = &s_streams[stream % FAKE_STREAMS];
    const unsigned long long left = one->in_size - one->in_at;
    if ((left == 0ULL) && one->read_failed)
    {
        return -1LL;
    }
    const unsigned long long size = (left < capacity) ? left : capacity;
    memor.cpy(&(MemoriaCfg){.dst = bytes, .src = &one->in[one->in_at], .bytes = size});
    one->in_at += size;
    return (long long)size;
}

static long long written_given(unsigned long long stream, const void *bytes, unsigned long long size)
{
    if (!s_stand)
    {
        return platform_stream_written(stream, bytes, size);
    }
    FakeStream *const one = &s_streams[stream % FAKE_STREAMS];
    if (one->write_failed)
    {
        return -1LL;
    }
    unsigned long long taken = ((one->write_room != 0ULL) && (size > one->write_room)) ? one->write_room : size;
    taken = (taken < (EMBED_SIZEOF(one->out) - one->out_size)) ? taken : (EMBED_SIZEOF(one->out) - one->out_size);
    memor.cpy(&(MemoriaCfg){.dst = &one->out[one->out_size], .src = bytes, .bytes = taken});
    one->out_size += taken;
    return (long long)taken;
}

static void closed_given(unsigned long long stream)
{
    if (!s_stand)
    {
        platform_stream_closed(stream);
        return;
    }
    s_streams[stream % FAKE_STREAMS].closed += 1u;
}

static int accepted_given(unsigned long long listener, unsigned long long *stream)
{
    if (!s_stand)
    {
        return platform_local_accepted(listener, stream);
    }
    if (s_accepts == 0u)
    {
        return 0;
    }
    s_accepts -= 1u;
    *stream = s_next_stream;
    s_next_stream += 1ULL;
    return 1;
}

static int waited_given(PlatformWait *waits, unsigned int count, unsigned long long milliseconds)
{
    if (!s_stand)
    {
        return platform_streams_waited(waits, count, milliseconds);
    }
    s_waited_ms = milliseconds;
    s_wait_writes = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_wait_writes = s_wait_writes || waits[at].write;
    }
    return 1;
}

static int listened_given(const char *path, unsigned long long *listener)
{
    if (!s_stand)
    {
        return platform_local_listened(path, listener);
    }
    *listener = FAKE_LISTENER;
    return !s_listen_refused;
}

static int joined_given(const char *path, unsigned long long *stream)
{
    if (!s_stand)
    {
        return platform_local_joined(path, stream);
    }
    if (s_joins_failed > 0u)
    {
        s_joins_failed -= 1u;
        return 0;
    }
    *stream = FAKE_HOST;
    return 1;
}

static unsigned long long standard_given(int output)
{
    if (!s_stand)
    {
        return platform_standard_stream(output);
    }
    return output ? FAKE_OUTPUT : FAKE_INPUT;
}

// the host's thread, started by the CLI's thread call, or refused where the case says
static int thread_start_given(const ThreadCtx *args)
{
    if (s_stand && s_worker_refused)
    {
        return 0;
    }
    return thread_internal.thread_start(args);
}

static const ThreadNs s_test_threads = {
    .thread_start = thread_start_given, .job_start = thread_job_start, .job_waited = thread_job_waited};

static unsigned long long clock_given(void)
{
    if (!s_stand)
    {
        return clock_milliseconds();
    }
    s_now += s_tick;
    return s_now;
}

static void pause_given(const QueryMillisecondsCtx *args)
{
    if (!s_stand)
    {
        query_pause(args);
        return;
    }
    s_now += args->milliseconds;
}

static const QueryMillisecondsNs s_test_pause = {.pause = pause_given};

static int home_given(const FolderCtx *args)
{
    if (!s_stand)
    {
        return machine_home_folder(args);
    }
    if (s_home == EMBED_NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->folder_out, .src = s_home, .cap = PATH_MAX_LEN});
    return 1;
}

static const FolderNs s_test_folder = {.temp_folder = platform_temp_folder,
                                       .home_folder = home_given,
                                       .home_plugins = machine_home_plugins,
                                       .home_languages = machine_home_languages};

static int program_own_given(const PathCapacityCtx *args)
{
    return (s_stand && s_programless) ? 0 : platform_program_own(args);
}

static const PathCapacityNs s_test_program = {
    .program_own = program_own_given, .folder_current = platform_folder_current, .file_pick = platform_file_pick};

static int begun_given(const CliRemoteCfg *args)
{
    if (!s_stand)
    {
        return cli_remote_begun(args);
    }
    s_begins += 1u;
    return !s_begun_refused;
}

static void attached_given(const CliRemoteCfg *args)
{
    if (!s_stand)
    {
        cli_remote_attached(args);
        return;
    }
    args->link->attached = !s_unattached;
}

static void detached_given(const CliRemoteCfg *args)
{
    if (!s_stand)
    {
        cli_remote_detached(args);
        return;
    }
    s_detaches += 1u;
}

static unsigned int sent_given(const CliRemoteCfg *args)
{
    if (!s_stand)
    {
        return cli_remote_sent(args);
    }
    s_sends += 1u;
    return CLI_REMOTE_QUEUED;
}

static int step_given(const CliRemoteCfg *args)
{
    return s_stand ? s_step_works : cli_remote_step(args);
}

static unsigned int state_given(const CliRemoteCfg *args)
{
    if (!s_stand)
    {
        return cli_remote_state(args);
    }
    return s_lost ? CLI_REMOTE_LOST : CLI_REMOTE_UP;
}

static void ended_given(const CliRemoteCfg *args)
{
    if (!s_stand)
    {
        cli_remote_ended(args);
        return;
    }
    s_ends += 1u;
}

static const CliRemoteNs s_test_remote = {.begun = begun_given,
                                          .attached = attached_given,
                                          .detached = detached_given,
                                          .sent = sent_given,
                                          .step = step_given,
                                          .state = state_given,
                                          .room = cli_remote_room,
                                          .ended = ended_given};

// the first session ended, defined after the source that holds the sessions
static void first_session_ended(void);

// the host's own step: counted, and after s_steps_used steps the first session ends
static int host_step_given(const CliRemoteCfg *args)
{
    (void)args;
    s_steps += 1u;
    if (s_steps >= s_steps_used)
    {
        first_session_ended();
    }
    return 0;
}

static int host_path_given(const CliRemoteCfg *args)
{
    if (s_stand && s_path_refused)
    {
        mmgr_line_put(args->err_msg, "no path");
        return 0;
    }
    return cli_remote_host_path(args);
}

static const CliRemoteHostNs s_test_host = {.begun = cli_remote_host_begun,
                                            .step = host_step_given,
                                            .run = cli_remote_host,
                                            .serve = cli_remote_serve,
                                            .path = host_path_given};

// the call that a session's body went to, put after those before
static void dispatched(const char *name)
{
    VerbaLinea line = {s_dispatched, EMBED_SIZEOF(s_dispatched), CLI_UNITY_LENGTH(s_dispatched)};
    mmgr_line_put(&line, (line.at != 0ULL) ? " " : "");
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
}

static void far_taken_given(CliRemoteFarPrograms *far, CliRemoteLink *link, const unsigned char *bytes,
                            unsigned long long size)
{
    if (!s_stand)
    {
        cli_remote_far_taken(far, link, bytes, size);
        return;
    }
    dispatched("programs");
}

static void tree_taken_given(CliRemoteLink *link, const char *root, const unsigned char *bytes, unsigned long long size)
{
    if (!s_stand)
    {
        cli_remote_tree_far_taken(link, root, bytes, size);
        return;
    }
    dispatched("tree");
}

static void views_taken_given(CliRemoteLink *link, const char *root, const unsigned char *bytes,
                              unsigned long long size)
{
    if (!s_stand)
    {
        cli_remote_views_far_taken(link, root, bytes, size);
        return;
    }
    dispatched("views");
}

static void symbols_taken_given(CliRemoteLink *link, const unsigned char *bytes, unsigned long long size)
{
    if (!s_stand)
    {
        cli_remote_symbols_far_taken(link, bytes, size);
        return;
    }
    dispatched("symbols");
}

static void far_ended_given(CliRemoteFarPrograms *far)
{
    if (!s_stand)
    {
        cli_remote_far_ended(far);
        return;
    }
    dispatched("ended");
}

// The test's guard: the pool's, which refuses its next temporary cell where the case asks
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    if (s_temporary_refused)
    {
        s_temporary_refused = 0;
        return EMBED_NULL;
    }
    return g_platform_guard->temporary_buf_alloc(size, owner);
}

// the source compiled here, with the test's streams, clock, folder, link, host, bodies and guard
#define platform_stream_read read_given
#define platform_stream_written written_given
#define platform_stream_closed closed_given
#define platform_local_accepted accepted_given
#define platform_streams_waited waited_given
#define platform_local_listened listened_given
#define platform_local_joined joined_given
#define platform_standard_stream standard_given
#define thread_internal s_test_threads
#define clock_milliseconds clock_given
#define query_milliseconds_internal s_test_pause
#define folder_internal s_test_folder
#define path_capacity_internal s_test_program
#define cli_remote s_test_remote
#define cli_remote_host_table s_test_host
#define cli_remote_far_taken far_taken_given
#define cli_remote_tree_far_taken tree_taken_given
#define cli_remote_views_far_taken views_taken_given
#define cli_remote_symbols_far_taken symbols_taken_given
#define cli_remote_far_ended far_ended_given
#define g_platform_guard s_test_guard
#include "ui/cli/src/remote/remote_host.c"
#undef platform_stream_read
#undef platform_stream_written
#undef platform_stream_closed
#undef platform_local_accepted
#undef platform_streams_waited
#undef platform_local_listened
#undef platform_local_joined
#undef platform_standard_stream
#undef thread_internal
#undef clock_milliseconds
#undef query_milliseconds_internal
#undef folder_internal
#undef path_capacity_internal
#undef cli_remote
#undef cli_remote_host_table
#undef cli_remote_far_taken
#undef cli_remote_tree_far_taken
#undef cli_remote_views_far_taken
#undef cli_remote_symbols_far_taken
#undef cli_remote_far_ended
#undef g_platform_guard

// the first session ended, as its far end would leave it
static void first_session_ended(void)
{
    s_host.sessions[0].used = 0;
}

void setUp(void)
{
    cli_unity_begun();
    s_stand = 0;
    memor.set(&(MemoriaCfg){.dst = s_streams, .val = 0, .bytes = EMBED_SIZEOF(s_streams)});
    s_next_stream = 10ULL;
    s_accepts = 0u;
    s_listen_refused = 0;
    s_joins_failed = 0u;
    s_waited_ms = 0ULL;
    s_wait_writes = 0;
    s_worker_refused = 0;
    s_now = 1000000ULL;
    s_tick = 1ULL;
    cli_unity_folder("remote_home", s_run_home);
    s_home = s_run_home;
    s_programless = 0;
    s_begun_refused = 0;
    s_unattached = 0;
    s_lost = 0;
    s_begins = 0u;
    s_detaches = 0u;
    s_sends = 0u;
    s_ends = 0u;
    s_steps = 0u;
    s_steps_used = 1u;
    s_step_works = 0;
    s_path_refused = 0;
    s_dispatched[0] = '\0';
    s_temporary_refused = 0;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
}

void tearDown(void)
{
}

void test_each_tree_has_a_host_of_its_own_at_a_socket_that_the_blake3_of_its_path_names(void)
{
    char none[PATH_MAX_LEN];
    char one[PATH_MAX_LEN];
    char again[PATH_MAX_LEN];
    char other[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = none, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = one, .tree = "/srv/one", .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = again, .tree = "/srv/one",
                                .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = other, .tree = "/srv/other",
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING(one, again);
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = PATH_MAX_LEN}));
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = one, .other = none, .cap = PATH_MAX_LEN}));
    // Each name of a socket is 32 hex digits and ".sock", in the folder "remote" of orior's own folder
    const char *const named = cellul.chr_last(&(CatenaFinitaCfg){.src = one, .cap = PATH_MAX_LEN, .byte = '/'});
    TEST_ASSERT_NOT_NULL(named);
    // the last '/' lies inside the path
    const embed_word folder = (embed_word)(named - one) + 1u;
    CLI_TEST_ASSERT_CONTAINS("/remote/", one);
    TEST_ASSERT_EQUAL_UINT64(folder + 32u + EMBED_SIZEOF(".sock") - 1u,
                             cellul.len(&(CatenaFinitaCfg){.src = one, .cap = PATH_MAX_LEN}));
    TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = none, .other = one, .bytes = folder}));
    CLI_TEST_ASSERT_CONTAINS(".sock", one + folder + 32u);
}

void test_a_host_holds_a_tree_that_fits_holds_none_for_an_empty_one_and_refuses_one_past_its_room(void)
{
#if defined(_WIN32)
    // platform_local_listened of Windows listens on no socket, and so no host begins there
    TEST_IGNORE_MESSAGE("a host on Windows has no local socket to listen on");
#endif
    char path[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = path, .tree = "/srv/held",
                                .err_msg = &err_msg));
    TEST_ASSERT_TRUE(host_held(path, "/srv/held", &err_msg));
    TEST_ASSERT_EQUAL_STRING("/srv/held", cli_remote_host_tree());
    cli_remote_host_ended();
    TEST_ASSERT_TRUE(host_held(path, "", &err_msg));
    TEST_ASSERT_NULL(cli_remote_host_tree());
    cli_remote_host_ended();
    // a tree past the room of a path, which a copy would cut to another folder
    static char s_long[PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'f', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[0] = '/';
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(host_held(path, s_long, &err_msg));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-host.folder-host-too-long"), why);
    TEST_ASSERT_NULL(cli_remote_host_tree());
}

// ---- a session's bodies, the host's path, its sessions and connections, its run and the serve ----

static char s_host_why[1024];

// a VerbaLinea on s_host_why, emptied
static VerbaLinea host_why(void)
{
    s_host_why[0] = '\0';
    return (VerbaLinea){s_host_why, EMBED_SIZEOF(s_host_why), 0ULL};
}

void test_a_sessions_body_goes_to_the_call_of_its_channel(void)
{
    s_stand = 1;
    RemoteHostSession *const session = &s_host.sessions[0];
    static const unsigned int s_channels[7] = {CLI_REMOTE_ECHO,
                                               CLI_REMOTE_PROGRAMS,
                                               CLI_REMOTE_TREE,
                                               CLI_REMOTE_VIEWS,
                                               CLI_REMOTE_SYMBOLS,
                                               CLI_REMOTE_FRESH,
                                               99u};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        host_recv(session, s_channels[at], (const unsigned char *)"x", 1u);
    }
    TEST_ASSERT_EQUAL_UINT(1u, s_sends);
    TEST_ASSERT_EQUAL_STRING("programs tree views symbols ended", s_dispatched);
}

// the host's path for no tree: whether the call gives one
static int host_pathed(char *path)
{
    VerbaLinea why = host_why();
    const int pathed = cli_remote_host_path(&(CliRemoteCfg){.path_out = path, .err_msg = &why});
    (void)mmgr_line_finish(&why);
    return pathed;
}

void test_a_hosts_path_needs_oriors_folder_a_path_that_fits_and_a_folder_it_can_make(void)
{
    s_stand = 1;
    char path[PATH_MAX_LEN];
    // with no folder of orior's, no path
    s_home = EMBED_NULL;
    TEST_ASSERT_FALSE(host_pathed(path));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-host.cannot-find-orior-folder"), s_host_why);
    // a folder whose socket's path passes a path's room
    static char s_long_home[PATH_MAX_LEN - 20u];
    memor.set(&(MemoriaCfg){.dst = s_long_home, .val = 'h', .bytes = EMBED_SIZEOF(s_long_home) - 1u});
    s_long_home[0] = '/';
    s_home = s_long_home;
    TEST_ASSERT_FALSE(host_pathed(path));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-host.socket-path-host-too"), s_host_why);
#if !defined(_WIN32)
    // a folder that the call cannot make
    s_home = "/proc/orior-no-such-folder";
    TEST_ASSERT_FALSE(host_pathed(path));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-host.cannot-make-folder-socket"), s_host_why);
#endif
    // with no program of its own found, the path hashes the tree alone
    char hashed[PATH_MAX_LEN];
    s_home = s_run_home;
    TEST_ASSERT_TRUE(host_pathed(hashed));
    s_programless = 1;
    TEST_ASSERT_TRUE(host_pathed(path));
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = path, .other = hashed, .cap = PATH_MAX_LEN}));
}

void test_a_host_that_cannot_listen_does_not_begin_or_hold_its_tree(void)
{
    s_stand = 1;
    s_listen_refused = 1;
    VerbaLinea why = host_why();
    TEST_ASSERT_FALSE(cli_remote_host_begun(&(CliRemoteCfg){.path = "/no/socket", .err_msg = &why}));
    (void)mmgr_line_finish(&why);
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_host_why[0]);
    why = host_why();
    TEST_ASSERT_FALSE(host_held("/no/socket", "/srv/held", &why));
    TEST_ASSERT_NULL(cli_remote_host_tree());
}

// a hello of the token whose bytes are all `token` into `hello`: its length, its kind, the token and a number
static void hello_made(unsigned char *hello, unsigned char token)
{
    memor.set(&(MemoriaCfg){.dst = hello, .val = 0, .bytes = REMOTE_HELLO_BYTES});
    hello[0] = (unsigned char)(REMOTE_HELLO_BYTES - 4ULL);
    hello[4] = REMOTE_HELLO;
    memor.set(&(MemoriaCfg){.dst = &hello[REMOTE_HEAD], .val = token, .bytes = CLI_REMOTE_TOKEN});
}

// the host begun on the stand-ins' listener
static void host_listening(void)
{
    s_stand = 1;
    VerbaLinea why = host_why();
    TEST_ASSERT_TRUE(cli_remote_host_begun(&(CliRemoteCfg){.path = "/socket", .err_msg = &why}));
}

// the host stepped once at the clock's time
static int host_stepped(void)
{
    return cli_remote_host_step(&(CliRemoteCfg){.now_ms = s_now, .wait_ms = 1000ULL});
}

// a connection that the listener accepts next with the `size` bytes of `bytes` to read: its stream
static unsigned long long connection(const void *bytes, unsigned long long size)
{
    stream_given(s_next_stream, bytes, size);
    s_accepts = 1u;
    return s_next_stream;
}

void test_a_connection_with_its_hello_goes_to_its_session_and_takes_the_place_of_the_last(void)
{
    host_listening();
    unsigned char hello[REMOTE_HELLO_BYTES];
    hello_made(hello, 7u);
    const unsigned long long first = connection(hello, EMBED_SIZEOF(hello));
    TEST_ASSERT_TRUE(host_stepped());
    TEST_ASSERT_EQUAL_UINT(1u, cli_remote_host_sessions());
    TEST_ASSERT_TRUE(s_host.sessions[0].streamed);
    TEST_ASSERT_EQUAL_UINT64(first, s_host.sessions[0].stream);
    // the session's link reads the hello first, in pieces, then its stream
    unsigned char read[REMOTE_HELLO_BYTES];
    TEST_ASSERT_EQUAL_INT64(10LL, host_read(&s_host.sessions[0], read, 10u));
    TEST_ASSERT_EQUAL_INT64((long long)(REMOTE_HELLO_BYTES - 10u),
                            host_read(&s_host.sessions[0], read, EMBED_SIZEOF(read)));
    TEST_ASSERT_EQUAL_INT64(0LL, host_read(&s_host.sessions[0], read, EMBED_SIZEOF(read)));
    TEST_ASSERT_EQUAL_INT64(2LL, host_write(&s_host.sessions[0], (const unsigned char *)"ok", 2u));
    // a second connection with the same token takes the first's place, and the first closes
    memor.set(&(MemoriaCfg){.dst = s_host.sessions[0].link.token, .val = 7, .bytes = CLI_REMOTE_TOKEN});
    const unsigned long long second = connection(hello, EMBED_SIZEOF(hello));
    TEST_ASSERT_TRUE(host_stepped());
    TEST_ASSERT_EQUAL_UINT(1u, cli_remote_host_sessions());
    TEST_ASSERT_EQUAL_UINT(1u, s_detaches);
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[first].closed);
    TEST_ASSERT_EQUAL_UINT64(second, s_host.sessions[0].stream);
    // a link's step that does work is the host's work
    s_step_works = 1;
    TEST_ASSERT_TRUE(host_stepped());
    s_step_works = 0;
    // a session's link with bytes to send waits to write, and a program that runs keeps the wait short
    s_host.sessions[0].link.control_size = 1ULL;
    s_host.sessions[0].programs.programs[0].used = 1;
    (void)host_stepped();
    TEST_ASSERT_TRUE(s_wait_writes);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_waited_ms);
    s_host.sessions[0].link.control_size = 0ULL;
    s_host.sessions[0].programs.programs[0].used = 0;
    // a link that lets its transport go closes its stream, and a lost session ends
    s_host.sessions[0].link.attached = 0;
    (void)host_stepped();
    TEST_ASSERT_FALSE(s_host.sessions[0].streamed);
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[second].closed);
    s_lost = 1;
    (void)host_stepped();
    TEST_ASSERT_EQUAL_UINT(0u, cli_remote_host_sessions());
    TEST_ASSERT_EQUAL_UINT(1u, s_ends);
    cli_remote_host_ended();
}

void test_a_connection_with_no_hello_a_bad_one_or_no_session_for_it_closes(void)
{
    host_listening();
    // bytes that are no hello
    unsigned char hello[REMOTE_HELLO_BYTES];
    hello_made(hello, 3u);
    hello[4] = 9u;
    unsigned long long stream = connection(hello, EMBED_SIZEOF(hello));
    (void)host_stepped();
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[stream].closed);
    hello[4] = REMOTE_HELLO;
    hello[0] = 1u;
    stream = connection(hello, EMBED_SIZEOF(hello));
    (void)host_stepped();
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[stream].closed);
    hello[0] = (unsigned char)(REMOTE_HELLO_BYTES - 4ULL);
    // a stream that fails as it reads
    stream = connection(hello, 0u);
    s_streams[stream].read_failed = 1;
    (void)host_stepped();
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[stream].closed);
    // a part of a hello waits, and the rest past the hello's time closes it
    stream = connection(hello, 10u);
    TEST_ASSERT_TRUE(host_stepped());
    TEST_ASSERT_EQUAL_UINT(0u, s_streams[stream].closed);
    TEST_ASSERT_FALSE(host_stepped());
    s_now += CLI_REMOTE_HELLO_MS + 1ULL;
    (void)host_stepped();
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[stream].closed);
    // a link that cannot begin, and a host with every session in use by another token, have no session for it
    s_begun_refused = 1;
    stream = connection(hello, EMBED_SIZEOF(hello));
    (void)host_stepped();
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[stream].closed);
    s_begun_refused = 0;
    for (unsigned int at = 0u; at < CLI_REMOTE_SESSIONS; at += 1u)
    {
        s_host.sessions[at].used = 1;
        memor.set(&(MemoriaCfg){.dst = s_host.sessions[at].link.token, .val = 1, .bytes = CLI_REMOTE_TOKEN});
    }
    stream = connection(hello, EMBED_SIZEOF(hello));
    (void)host_stepped();
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[stream].closed);
    // with every place of a connection in use, the next waits in the listener
    for (unsigned int at = 0u; at < CLI_REMOTE_SESSIONS; at += 1u)
    {
        s_host.waiting[at].used = 1;
        s_host.waiting[at].since_ms = s_now;
        s_host.waiting[at].stream = 63ULL;
    }
    s_accepts = 1u;
    (void)host_stepped();
    TEST_ASSERT_EQUAL_UINT(1u, s_accepts);
    // the end closes the connections that wait, the streams of the sessions and the listener
    s_host.sessions[0].streamed = 1;
    s_host.sessions[0].stream = 62ULL;
    cli_remote_host_ended();
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_SESSIONS, s_streams[63].closed);
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[62].closed);
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[FAKE_LISTENER].closed);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_SESSIONS, s_ends);
}

void test_a_host_runs_until_it_holds_no_session_for_its_idle_time(void)
{
    host_listening();
    // a session holds the host; once it ends, the host runs on to its idle time and ends
    s_host.sessions[0].used = 1;
    s_steps_used = 3u;
    s_tick = CLI_REMOTE_HOST_IDLE_MS / 4ULL;
    host_run(EMBED_NULL);
    TEST_ASSERT_TRUE(s_steps > 3u);
    TEST_ASSERT_EQUAL_UINT(0u, cli_remote_host_sessions());
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[FAKE_LISTENER].closed);
}

// the host run for the tree `tree`: whether it ran
static int host_ran(const char *tree)
{
    VerbaLinea why = host_why();
    const int ran = cli_remote_host(&(CliRemoteCfg){.tree = tree, .err_msg = &why});
    (void)mmgr_line_finish(&why);
    return ran;
}

void test_a_host_runs_where_it_has_a_path_and_holds_its_tree(void)
{
    s_stand = 1;
    s_tick = CLI_REMOTE_HOST_IDLE_MS;
    s_path_refused = 1;
    TEST_ASSERT_FALSE(host_ran("/srv/run"));
    s_path_refused = 0;
    s_listen_refused = 1;
    TEST_ASSERT_FALSE(host_ran("/srv/run"));
    s_listen_refused = 0;
    TEST_ASSERT_TRUE(host_ran("/srv/run"));
    TEST_ASSERT_NULL(cli_remote_host_tree());
}

// the serve run for no tree: whether it served
static int served(void)
{
    VerbaLinea why = host_why();
    const int done = cli_remote_serve(&(CliRemoteCfg){.err_msg = &why});
    (void)mmgr_line_finish(&why);
    return done;
}

void test_a_serve_with_no_host_to_join_begins_one_or_says_why_it_could_not(void)
{
    s_stand = 1;
    // a cell the pool refuses, and no path, serve nothing
    s_temporary_refused = 1;
    TEST_ASSERT_FALSE(served());
    s_path_refused = 1;
    TEST_ASSERT_FALSE(served());
    s_path_refused = 0;
    // a host whose thread does not start ends again
    s_joins_failed = 1000u;
    s_worker_refused = 1;
    TEST_ASSERT_FALSE(served());
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-host.thread-host-remote-mode"), s_host_why);
    // a host whose thread starts but never listens, and a host that cannot listen, which says why
    s_worker_refused = 0;
    s_tick = 1000ULL;
    TEST_ASSERT_FALSE(served());
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-host.host-remote-mode-did"), s_host_why);
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_host_thread_live));
    cli_remote_host_ended();
    s_listen_refused = 1;
    TEST_ASSERT_FALSE(served());
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_host_why, .cap = EMBED_SIZEOF(s_host_why), .other = ": ", .other_cap = POOL_BYTES}));
}

void test_a_serve_passes_its_input_to_the_host_and_the_hosts_bytes_to_its_output(void)
{
    s_stand = 1;
    // The host listens after two tries. The bytes cross a byte at a time each way. The input's outlast the host's.
    // Thus the output takes every one before the input ends
    s_joins_failed = 2u;
    stream_given(FAKE_INPUT, "upward", 6u);
    s_streams[FAKE_INPUT].read_failed = 1;
    stream_given(FAKE_HOST, "down", 4u);
    s_streams[FAKE_HOST].write_room = 1ULL;
    s_streams[FAKE_OUTPUT].write_room = 1ULL;
    TEST_ASSERT_TRUE(served());
    TEST_ASSERT_EQUAL_UINT64(6ULL, s_streams[FAKE_HOST].out_size);
    TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = s_streams[FAKE_HOST].out, .other = "upward", .bytes = 6u}));
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_streams[FAKE_OUTPUT].out_size);
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[FAKE_HOST].closed);
    cli_remote_host_ended();
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[FAKE_LISTENER].closed);
    // the end closes the listener once. A host with no listener ends with no stream to close
    cli_remote_host_ended();
    TEST_ASSERT_EQUAL_UINT(1u, s_streams[FAKE_LISTENER].closed);
}

void test_a_serve_ends_where_a_stream_fails_either_way(void)
{
    s_stand = 1;
    // a host that refuses the input's bytes
    stream_given(FAKE_INPUT, "up", 2u);
    s_streams[FAKE_HOST].write_failed = 1;
    TEST_ASSERT_TRUE(served());
    // a host whose read fails
    memor.set(&(MemoriaCfg){.dst = s_streams, .val = 0, .bytes = EMBED_SIZEOF(s_streams)});
    s_streams[FAKE_HOST].read_failed = 1;
    TEST_ASSERT_TRUE(served());
    // an output that refuses the host's bytes
    memor.set(&(MemoriaCfg){.dst = s_streams, .val = 0, .bytes = EMBED_SIZEOF(s_streams)});
    stream_given(FAKE_HOST, "down", 4u);
    s_streams[FAKE_OUTPUT].write_failed = 1;
    TEST_ASSERT_TRUE(served());
}
