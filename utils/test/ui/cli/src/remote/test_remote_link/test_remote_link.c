// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_remote_link.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/remote/remote_link.c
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
#include "includes/codecs/blake3/blake3.h"
#include "includes/codecs/zstd/zstd.h"
#include "ui/cli/src/remote/remote.h"
#include "ui/cli/src/remote/remote_tree.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// One way of a transport in memory: its bytes, those put and those taken, and whether it ended. It holds 64 KiB at
// most. A writer then meets a full way and waits, as on a socket
#define TEST_REMOTE_WAY (64u << 10u)

typedef struct
{
    unsigned char bytes[TEST_REMOTE_WAY];
    unsigned long long put;
    unsigned long long taken;
    int ended;
} TestRemoteWay;

// The two ways of a transport in memory. The near end writes to `out` and reads `back`, and the far end the reverse
typedef struct
{
    TestRemoteWay *write_way;
    TestRemoteWay *read_way;
    unsigned long long written;
} TestRemoteEnd;

static TestRemoteWay s_out;

static TestRemoteWay s_back;

static TestRemoteEnd s_near_end;

static TestRemoteEnd s_far_end;

static long long way_write(void *context, const unsigned char *bytes, unsigned long long size)
{
    TestRemoteEnd *const end = context;
    TestRemoteWay *const way = end->write_way;
    if (way->ended)
    {
        return -1LL;
    }
    const unsigned long long room = TEST_REMOTE_WAY - (way->put - way->taken);
    const unsigned long long took = (size < room) ? size : room;
    const unsigned long long offset = way->put % TEST_REMOTE_WAY;
    const unsigned long long first = ((TEST_REMOTE_WAY - offset) < took) ? (TEST_REMOTE_WAY - offset) : took;
    memor.cpy(&(MemoriaCfg){.dst = &way->bytes[offset], .src = bytes, .bytes = first});
    memor.cpy(&(MemoriaCfg){.dst = way->bytes, .src = bytes + first, .bytes = took - first});
    way->put += took;
    end->written += took;
    return (long long)took;
}

static long long way_read(void *context, unsigned char *bytes, unsigned long long capacity)
{
    TestRemoteEnd *const end = context;
    TestRemoteWay *const way = end->read_way;
    if (way->ended && (way->put == way->taken))
    {
        return -1LL;
    }
    const unsigned long long waiting = way->put - way->taken;
    const unsigned long long got = (capacity < waiting) ? capacity : waiting;
    const unsigned long long offset = way->taken % TEST_REMOTE_WAY;
    const unsigned long long first = ((TEST_REMOTE_WAY - offset) < got) ? (TEST_REMOTE_WAY - offset) : got;
    memor.cpy(&(MemoriaCfg){.dst = bytes, .src = &way->bytes[offset], .bytes = first});
    memor.cpy(&(MemoriaCfg){.dst = bytes + first, .src = way->bytes, .bytes = got - first});
    way->taken += got;
    return (long long)got;
}

// a new transport in memory, both ways empty, and the two ends' transports into `near` and `far`
static void ways_made(CliRemoteTransport *near, CliRemoteTransport *far)
{
    memor.set(&(MemoriaCfg){.dst = &s_out, .val = 0, .bytes = EMBED_SIZEOF(s_out)});
    memor.set(&(MemoriaCfg){.dst = &s_back, .val = 0, .bytes = EMBED_SIZEOF(s_back)});
    s_near_end = (TestRemoteEnd){&s_out, &s_back, 0ULL};
    s_far_end = (TestRemoteEnd){&s_back, &s_out, 0ULL};
    *near = (CliRemoteTransport){way_write, way_read, &s_near_end};
    *far = (CliRemoteTransport){way_write, way_read, &s_far_end};
}

// What one end received: the channel of each body, its size and its first 8 bytes as a number, and their count
#define TEST_REMOTE_TAKEN 256u

typedef struct
{
    unsigned int channel[TEST_REMOTE_TAKEN];
    unsigned long long size[TEST_REMOTE_TAKEN];
    unsigned long long first[TEST_REMOTE_TAKEN];
    unsigned char name[TEST_REMOTE_TAKEN][BLAKE3_BYTES];
    unsigned int count;
} TestRemoteTaken;

static TestRemoteTaken s_near_taken;

static TestRemoteTaken s_far_taken;

static CliRemoteLink s_near;

static CliRemoteLink s_far;

static void taken_recorded(void *context, unsigned int channel, const unsigned char *bytes, unsigned long long size)
{
    TestRemoteTaken *const taken = context;
    if (taken->count >= TEST_REMOTE_TAKEN)
    {
        return;
    }
    taken->channel[taken->count] = channel;
    taken->size[taken->count] = size;
    unsigned long long first = 0ULL;
    for (unsigned int at = 0u; (at < 8u) && (at < size); at += 1u)
    {
        first |= (unsigned long long)bytes[at] << (8u * at);
    }
    taken->first[taken->count] = first;
    blake3(bytes, size, taken->name[taken->count]);
    taken->count += 1u;
}

// both ends begun, the near end and the far end, each with no transport
static void links_begun(void)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    memor.set(&(MemoriaCfg){.dst = &s_near_taken, .val = 0, .bytes = EMBED_SIZEOF(s_near_taken)});
    memor.set(&(MemoriaCfg){.dst = &s_far_taken, .val = 0, .bytes = EMBED_SIZEOF(s_far_taken)});
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_near, .name = "remote_test_near", .far = 0,
                                .recv = taken_recorded, .context = &s_near_taken, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_far, .name = "remote_test_far", .far = 1,
                                .recv = taken_recorded, .context = &s_far_taken, .err_msg = &err_msg));
}

// a new transport in memory given to both ends at `now_ms`
static void links_attached(unsigned long long now_ms)
{
    CliRemoteTransport near;
    CliRemoteTransport far;
    ways_made(&near, &far);
    EMBED_CALL(cli_remote.attached, CliRemoteCfg, .link = &s_near, .transport = &near, .now_ms = now_ms);
    EMBED_CALL(cli_remote.attached, CliRemoteCfg, .link = &s_far, .transport = &far, .now_ms = now_ms);
}

// both ends stepped at `now_ms` until neither does work, `steps` steps at most
static void links_stepped(unsigned long long now_ms, unsigned int steps)
{
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        const int near = EMBED_CALL(cli_remote.step, CliRemoteCfg, .link = &s_near, .now_ms = now_ms);
        const int far = EMBED_CALL(cli_remote.step, CliRemoteCfg, .link = &s_far, .now_ms = now_ms);
        if (!near && !far)
        {
            return;
        }
    }
}

// both ends ended
static void links_ended(void)
{
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_near);
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_far);
}

// A body of `size` bytes, 8 at least, whose first 8 bytes hold `value`, sent from the near end on `channel`: the answer
// of the send
static unsigned int number_sized_sent(unsigned long long value, unsigned int channel, unsigned long long size)
{
    static unsigned char s_body[4096];
    memor.set(&(MemoriaCfg){.dst = s_body, .val = 0, .bytes = EMBED_SIZEOF(s_body)});
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        s_body[at] = (unsigned char)((value >> (8u * at)) & 0xFFULL);
    }
    char why[128];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = &s_near, .channel = channel, .bytes = s_body, .size = size,
                      .err_msg = &err_msg);
}

// the body of 8 bytes that holds `value`, sent from the near end on `channel`: the answer of the send
static unsigned int number_sent(unsigned long long value, unsigned int channel)
{
    return number_sized_sent(value, channel, 8ULL);
}

// the bytes that a zstd case packs, the frame that they pack into, and the bytes that the frame reads back as
#define TEST_REMOTE_ZSTD_BYTES (700u << 10u)

static unsigned char s_zstd_input[TEST_REMOTE_ZSTD_BYTES];

// the bytes of s_zstd_input from `from` for `size`, the lines of a C source that repeat with a counter in each
static void zstd_lines_written(unsigned long long from, unsigned long long size)
{
    char line[96];
    unsigned long long at = from;
    for (unsigned int number = 0u; at < (from + size); number += 1u)
    {
        VerbaLinea written = {line, EMBED_SIZEOF(line), 0ULL};
        mmgr_line_put(&written, "    const unsigned int value_");
        mmgr_line_decimal(&written, number % 977u, 1u);
        mmgr_line_put(&written, " = table[at] + offset; // the next value\n");
        const unsigned long long length = written.at;
        for (unsigned long long copy = 0ULL; (copy < length) && (at < (from + size)); copy += 1ULL)
        {
            s_zstd_input[at] = (unsigned char)line[copy];
            at += 1ULL;
        }
    }
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the stream of the near end's connection to the host
static unsigned long long s_host_stream;

static long long stream_write(void *context, const unsigned char *bytes, unsigned long long size)
{
    return platform_stream_written(*(const unsigned long long *)context, bytes, size);
}

static long long stream_read(void *context, unsigned char *bytes, unsigned long long capacity)
{
    return platform_stream_read(*(const unsigned long long *)context, bytes, capacity);
}

// The near end and the host stepped at `now_ms` until the near end took `count` bodies, five seconds at most
static void host_stepped_until(unsigned int count)
{
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    while ((s_near_taken.count < count) && (clock_milliseconds() < until))
    {
        const unsigned long long now_ms = clock_milliseconds();
        (void)EMBED_CALL(cli_remote.step, CliRemoteCfg, .link = &s_near, .now_ms = now_ms);
        (void)EMBED_CALL(cli_remote_host_table.step, CliRemoteCfg, .now_ms = now_ms, .wait_ms = 5ULL);
    }
}

// the near end joined to the host at `path` over a new connection
static void host_joined(const char *path)
{
    TEST_ASSERT_TRUE(platform_local_joined(path, &s_host_stream));
    const CliRemoteTransport transport = {stream_write, stream_read, &s_host_stream};
    EMBED_CALL(cli_remote.attached, CliRemoteCfg, .link = &s_near, .transport = &transport,
               .now_ms = clock_milliseconds());
}

// The tree that the far end of a case answers from. Then what a listing of the near tree passed on: how many children,
// and whether the folder and the file that it looks for came. Each must come as a folder or a file as it is
static const char *s_far_root;

typedef struct
{
    unsigned int count;
    const char *folder;
    const char *file;
    int folder_seen;
    int file_seen;
} TestRemoteSeen;

static void tree_near_recv(void *context, unsigned int channel, const unsigned char *bytes, unsigned long long size)
{
    (void)context;
    if (channel == CLI_REMOTE_TREE)
    {
        cli_remote_tree_taken(bytes, size);
    }
}

static void tree_far_recv(void *context, unsigned int channel, const unsigned char *bytes, unsigned long long size)
{
    (void)context;
    if (channel == CLI_REMOTE_TREE)
    {
        cli_remote_tree_far_taken(&s_far, s_far_root, bytes, size);
    }
}

static void tree_child_seen(void *context, const char *name, const char *path, int folder)
{
    TestRemoteSeen *const seen = context;
    (void)path;
    seen->count += 1u;
    seen->folder_seen =
        seen->folder_seen || (folder && cellul.eq(&(CatenaFinitaCfg){.src = name, .other = seen->folder, .cap = 256u}));
    seen->file_seen =
        seen->file_seen || (!folder && cellul.eq(&(CatenaFinitaCfg){.src = name, .other = seen->file, .cap = 256u}));
}

// the file `relative` of `root` written with a line of text, its folders made first
static void tree_file_written(const char *root, const char *relative)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = relative, .joined = path);
    char folder[PATH_MAX_LEN];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = folder, .src = path, .cap = EMBED_SIZEOF(folder)});
    const char *const slash =
        cellul.chr_last(&(CatenaFinitaCfg){.src = folder, .cap = EMBED_SIZEOF(folder), .byte = '/'});
    TEST_ASSERT_NOT_NULL(slash);
    // the last '/' lies inside the path
    folder[slash - folder] = '\0';
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    static const char s_text[] = "a line\n";
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = s_text, .size = EMBED_SIZEOF(s_text) - 1u));
}

void test_a_link_joins_and_its_bodies_come_in_order_on_their_channels(void)
{
    links_begun();
    links_attached(1000ULL);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, number_sent(7ULL, 3u));
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, number_sent(8ULL, 4u));
    links_stepped(1000ULL, 100u);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_UP, EMBED_CALL(cli_remote.state, CliRemoteCfg, .link = &s_near));
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_UP, EMBED_CALL(cli_remote.state, CliRemoteCfg, .link = &s_far));
    TEST_ASSERT_EQUAL_UINT(2u, s_far_taken.count);
    TEST_ASSERT_EQUAL_UINT(3u, s_far_taken.channel[0]);
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_far_taken.first[0]);
    TEST_ASSERT_EQUAL_UINT(4u, s_far_taken.channel[1]);
    TEST_ASSERT_EQUAL_UINT64(8ULL, s_far_taken.first[1]);
    links_ended();
}

void test_a_link_whose_transport_ends_goes_on_over_a_new_one_with_each_body_once_in_order(void)
{
    links_begun();
    links_attached(1000ULL);
    unsigned long long queued = 0ULL;
    while (queued < 100ULL)
    {
        TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, number_sized_sent(queued, 1u, 4096ULL));
        queued += 1ULL;
    }
    // a few steps, and then the transport ends with frames on the way and frames that no acknowledgment covers
    for (unsigned int step = 0u; step < 3u; step += 1u)
    {
        (void)EMBED_CALL(cli_remote.step, CliRemoteCfg, .link = &s_near, .now_ms = 1000ULL);
        (void)EMBED_CALL(cli_remote.step, CliRemoteCfg, .link = &s_far, .now_ms = 1000ULL);
    }
    s_out.ended = 1;
    s_back.ended = 1;
    links_stepped(2000ULL, 10u);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_HELD, EMBED_CALL(cli_remote.state, CliRemoteCfg, .link = &s_near));
    const unsigned int before = s_far_taken.count;
    TEST_ASSERT_LESS_THAN_UINT(100u, before);
    links_attached(3000ULL);
    links_stepped(3000ULL, 1000u);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_UP, EMBED_CALL(cli_remote.state, CliRemoteCfg, .link = &s_near));
    TEST_ASSERT_EQUAL_UINT(100u, s_far_taken.count);
    for (unsigned int at = 0u; at < 100u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT64(at, s_far_taken.first[at]);
    }
    TEST_ASSERT_EQUAL_UINT(0u, s_near_taken.count);
    links_ended();
}

void test_a_payload_comes_whole_in_pieces_and_a_second_send_goes_as_its_name(void)
{
    links_begun();
    links_attached(1000ULL);
    zstd_lines_written(0ULL, 300000ULL);
    char why[128];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED,
                           EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = &s_near, .channel = 9u,
                                      .bytes = s_zstd_input, .size = 300000ULL, .err_msg = &err_msg));
    links_stepped(1000ULL, 1000u);
    unsigned char name[BLAKE3_BYTES];
    blake3(s_zstd_input, 300000ULL, name);
    TEST_ASSERT_EQUAL_UINT(1u, s_far_taken.count);
    TEST_ASSERT_EQUAL_UINT(9u, s_far_taken.channel[0]);
    TEST_ASSERT_EQUAL_UINT64(300000ULL, s_far_taken.size[0]);
    TEST_ASSERT_EQUAL_MEMORY(name, s_far_taken.name[0], BLAKE3_BYTES);
    // the packed lines are a fraction of the bytes, and the second send of the same bytes is a frame of its name
    TEST_ASSERT_LESS_THAN_UINT64(75000ULL, s_near_end.written);
    const unsigned long long first = s_near_end.written;
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED,
                           EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = &s_near, .channel = 9u,
                                      .bytes = s_zstd_input, .size = 300000ULL, .err_msg = &err_msg));
    links_stepped(1000ULL, 1000u);
    TEST_ASSERT_EQUAL_UINT(2u, s_far_taken.count);
    TEST_ASSERT_EQUAL_MEMORY(name, s_far_taken.name[1], BLAKE3_BYTES);
    TEST_ASSERT_LESS_THAN_UINT64(200ULL, s_near_end.written - first);
    links_ended();
}

void test_a_far_end_with_no_session_of_the_token_begins_a_new_one_and_the_near_end_hears_it(void)
{
    links_begun();
    links_attached(1000ULL);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, number_sent(5ULL, 2u));
    links_stepped(1000ULL, 100u);
    TEST_ASSERT_EQUAL_UINT(1u, s_far_taken.count);
    // the far end begins again with no session, as a far host that restarted
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_far);
    char why[128];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_far, .name = "remote_test_far", .far = 1,
                                .recv = taken_recorded, .context = &s_far_taken, .err_msg = &err_msg));
    EMBED_CALL(cli_remote.detached, CliRemoteCfg, .link = &s_near, .now_ms = 2000ULL);
    links_attached(3000ULL);
    links_stepped(3000ULL, 100u);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_UP, EMBED_CALL(cli_remote.state, CliRemoteCfg, .link = &s_near));
    TEST_ASSERT_EQUAL_UINT(1u, s_near_taken.count);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_FRESH, s_near_taken.channel[0]);
    links_ended();
}

void test_a_link_held_past_its_grace_is_lost_and_refuses_a_send(void)
{
    links_begun();
    links_attached(1000ULL);
    links_stepped(1000ULL, 100u);
    EMBED_CALL(cli_remote.detached, CliRemoteCfg, .link = &s_near, .now_ms = 2000ULL);
    links_stepped(2000ULL + CLI_REMOTE_GRACE_MS + 1ULL, 10u);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_LOST, EMBED_CALL(cli_remote.state, CliRemoteCfg, .link = &s_near));
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_REFUSED, number_sent(1ULL, 1u));
    links_ended();
}

void test_the_host_takes_each_connection_to_the_session_that_its_hello_names_and_echoes_each_body_once(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the host of the remote mode runs on Linux and macOS");
#else
    char root[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_folder("remote_host", root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = "host.sock", .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_remote_host_table.begun, CliRemoteCfg, .path = path, .err_msg = &err_msg),
                             why);
    memor.set(&(MemoriaCfg){.dst = &s_near_taken, .val = 0, .bytes = EMBED_SIZEOF(s_near_taken)});
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_near, .name = "remote_test_near", .far = 0,
                                .recv = taken_recorded, .context = &s_near_taken, .err_msg = &err_msg));
    host_joined(path);
    for (unsigned long long at = 0ULL; at < 50ULL; at += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, number_sized_sent(at, CLI_REMOTE_ECHO, 4096ULL));
    }
    host_stepped_until(50u);
    TEST_ASSERT_EQUAL_UINT(50u, s_near_taken.count);
    // the connection ends, as a far host's ssh ends with the near end's network, and the session waits whole
    platform_stream_closed(s_host_stream);
    EMBED_CALL(cli_remote.detached, CliRemoteCfg, .link = &s_near, .now_ms = clock_milliseconds());
    for (unsigned long long at = 50ULL; at < 100ULL; at += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, number_sized_sent(at, CLI_REMOTE_ECHO, 4096ULL));
    }
    for (unsigned int step = 0u; step < 20u; step += 1u)
    {
        (void)EMBED_CALL(cli_remote_host_table.step, CliRemoteCfg, .now_ms = clock_milliseconds(), .wait_ms = 5ULL);
    }
    host_joined(path);
    host_stepped_until(100u);
    TEST_ASSERT_EQUAL_UINT(100u, s_near_taken.count);
    for (unsigned int at = 0u; at < 100u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT64(at, s_near_taken.first[at]);
        TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_ECHO, s_near_taken.channel[at]);
    }
    TEST_ASSERT_EQUAL_UINT(1u, cli_remote_host_sessions());
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_near);
    platform_stream_closed(s_host_stream);
    cli_remote_host_ended();
#endif
}

void test_a_connection_that_says_no_hello_leaves_the_next_free_place_to_a_second_connection(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the host of the remote mode runs on Linux and macOS");
#else
    char root[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_folder("remote_host_silent", root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = "host.sock", .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_remote_host_table.begun, CliRemoteCfg, .path = path, .err_msg = &err_msg),
                             why);
    // a connection that says nothing waits in the first place for its hello, for CLI_REMOTE_HELLO_MS
    unsigned long long silent = 0ULL;
    TEST_ASSERT_TRUE(platform_local_joined(path, &silent));
    for (unsigned int step = 0u; step < 20u; step += 1u)
    {
        (void)EMBED_CALL(cli_remote_host_table.step, CliRemoteCfg, .now_ms = clock_milliseconds(), .wait_ms = 5ULL);
    }
    // the near end comes second and takes the next free place, far inside the silent one's ten seconds
    memor.set(&(MemoriaCfg){.dst = &s_near_taken, .val = 0, .bytes = EMBED_SIZEOF(s_near_taken)});
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_near, .name = "remote_test_near", .far = 0,
                                .recv = taken_recorded, .context = &s_near_taken, .err_msg = &err_msg));
    host_joined(path);
    for (unsigned long long at = 0ULL; at < 5ULL; at += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, number_sized_sent(at, CLI_REMOTE_ECHO, 64ULL));
    }
    host_stepped_until(5u);
    TEST_ASSERT_EQUAL_UINT(5u, s_near_taken.count);
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_near);
    platform_stream_closed(s_host_stream);
    platform_stream_closed(silent);
    cli_remote_host_ended();
#endif
}

void test_the_far_tree_crosses_the_link_and_the_near_end_lists_each_folder_from_it(void)
{
    char root[PATH_MAX_LEN];
    cli_unity_folder("remote_tree", root);
    tree_file_written(root, "top.txt");
    tree_file_written(root, "inner/one.txt");
    tree_file_written(root, "inner/deep/two.txt");
    // Enough files that the tree's body passes CLI_REMOTE_SMALL, and so it crosses as a payload in pieces
    for (unsigned int file = 0u; file < 1400u; file += 1u)
    {
        char relative[96];
        VerbaLinea named = {relative, EMBED_SIZEOF(relative), 0ULL};
        mmgr_line_put(&named, "many/a_file_with_a_name_long_enough_to_fill_the_body_");
        mmgr_line_decimal(&named, file, 4u);
        mmgr_line_put(&named, ".txt");
        (void)mmgr_line_finish(&named);
        tree_file_written(root, relative);
    }
    s_far_root = root;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_near, .name = "remote_test_near", .far = 0,
                                .recv = tree_near_recv, .context = EMBED_NULL, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_far, .name = "remote_test_far", .far = 1,
                                .recv = tree_far_recv, .context = EMBED_NULL, .err_msg = &err_msg));
    links_attached(1000ULL);
    TEST_ASSERT_TRUE(cli_remote_tree_asked(&s_near));
    links_stepped(1000ULL, 200u);
    TestRemoteSeen top = {0u, "inner", "top.txt", 0, 0};
    TEST_ASSERT_TRUE_MESSAGE(cli_remote_tree_children("", tree_child_seen, &top), "the far tree did not come");
    TEST_ASSERT_EQUAL_UINT(3u, top.count);
    TestRemoteSeen many = {0u, "none", "a_file_with_a_name_long_enough_to_fill_the_body_1399.txt", 0, 0};
    TEST_ASSERT_TRUE(cli_remote_tree_children("many", tree_child_seen, &many));
    TEST_ASSERT_EQUAL_UINT(1400u, many.count);
    TEST_ASSERT_TRUE(many.file_seen);
    TEST_ASSERT_TRUE(top.folder_seen);
    TEST_ASSERT_TRUE(top.file_seen);
    TestRemoteSeen inner = {0u, "deep", "one.txt", 0, 0};
    TEST_ASSERT_TRUE(cli_remote_tree_children("inner", tree_child_seen, &inner));
    TEST_ASSERT_EQUAL_UINT(2u, inner.count);
    TEST_ASSERT_TRUE(inner.folder_seen);
    TEST_ASSERT_TRUE(inner.file_seen);
    cli_remote_tree_ended();
    links_ended();
}
