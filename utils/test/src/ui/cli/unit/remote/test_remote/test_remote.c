// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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
    memor.set(&(MemoriaCfg){.dst = &s_out, .val = 0, .bytes = sizeof(s_out)});
    memor.set(&(MemoriaCfg){.dst = &s_back, .val = 0, .bytes = sizeof(s_back)});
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
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    memor.set(&(MemoriaCfg){.dst = &s_near_taken, .val = 0, .bytes = sizeof(s_near_taken)});
    memor.set(&(MemoriaCfg){.dst = &s_far_taken, .val = 0, .bytes = sizeof(s_far_taken)});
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
    memor.set(&(MemoriaCfg){.dst = s_body, .val = 0, .bytes = sizeof(s_body)});
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        s_body[at] = (unsigned char)((value >> (8u * at)) & 0xFFULL);
    }
    char why[128];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = &s_near, .channel = channel, .bytes = s_body, .size = size,
                      .err_msg = &err_msg);
}

// the body of 8 bytes that holds `value`, sent from the near end on `channel`: the answer of the send
static unsigned int number_sent(unsigned long long value, unsigned int channel)
{
    return number_sized_sent(value, channel, 8ULL);
}

// the input of each published vector: the bytes 0 to 250, repeated, as long as the longest vector
static unsigned char s_vector_input[102400];

// the bytes that a zstd case packs, the frame that they pack into, and the bytes that the frame reads back as
#define TEST_REMOTE_ZSTD_BYTES (700u << 10u)
static unsigned char s_zstd_input[TEST_REMOTE_ZSTD_BYTES];
static unsigned char s_zstd_frame[TEST_REMOTE_ZSTD_BYTES + (64u << 10u)];
static unsigned char s_zstd_output[TEST_REMOTE_ZSTD_BYTES];

// The first `size` bytes of s_zstd_input packed and read back: the size of the frame. The bytes that come back are
// the bytes that went in
static unsigned long long zstd_round_trip(unsigned long long size)
{
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(sizeof(s_zstd_frame), zstd_encode_bound(size));
    const long long packed = zstd_encode(&(EngineBytesRequest){
        .in = s_zstd_input, .in_bytes = size, .out = s_zstd_frame, .out_capacity = sizeof(s_zstd_frame)});
    TEST_ASSERT_GREATER_THAN_INT64(0LL, packed);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(zstd_encode_bound(size), (unsigned long long)packed);
    const long long read = zstd_decode(&(EngineBytesRequest){.in = s_zstd_frame,
                                                             .in_bytes = (unsigned long long)packed,
                                                             .out = s_zstd_output,
                                                             .out_capacity = sizeof(s_zstd_output)});
    TEST_ASSERT_EQUAL_INT64((long long)size, read);
    if (size > 0ULL)
    {
        TEST_ASSERT_EQUAL_MEMORY(s_zstd_input, s_zstd_output, size);
    }
    return (unsigned long long)packed;
}

// the bytes of s_zstd_input from `from` for `size`, the lines of a C source that repeat with a counter in each
static void zstd_lines_written(unsigned long long from, unsigned long long size)
{
    char line[96];
    unsigned long long at = from;
    for (unsigned int number = 0u; at < (from + size); number += 1u)
    {
        VerbaLinea written = {line, sizeof(line), 0ULL};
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

// `digest` written as 64 lowercase hex digits into `hex`, ended by a 0
static void hex_written(const unsigned char digest[BLAKE3_BYTES], char hex[(2u * BLAKE3_BYTES) + 1u])
{
    static const char s_digits[16] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
    for (unsigned int at = 0u; at < BLAKE3_BYTES; at += 1u)
    {
        hex[2u * at] = s_digits[digest[at] >> 4u];
        hex[(2u * at) + 1u] = s_digits[digest[at] & 0x0Fu];
    }
    hex[2u * BLAKE3_BYTES] = '\0';
}

void test_blake3_gives_the_digest_of_each_published_vector_in_one_call_and_in_pieces(void)
{
    static const unsigned long long s_lengths[18] = {0ULL,    1ULL,    63ULL,   64ULL,   65ULL,    1023ULL,
                                                     1024ULL, 1025ULL, 2048ULL, 2049ULL, 3072ULL,  3073ULL,
                                                     4096ULL, 4097ULL, 5120ULL, 8192ULL, 31744ULL, 102400ULL};
    static const char *const s_digests[18] = {"af1349b9f5f9a1a6a0404dea36dcc9499bcb25c9adc112b7cc9a93cae41f3262",
                                              "2d3adedff11b61f14c886e35afa036736dcd87a74d27b5c1510225d0f592e213",
                                              "e9bc37a594daad83be9470df7f7b3798297c3d834ce80ba85d6e207627b7db7b",
                                              "4eed7141ea4a5cd4b788606bd23f46e212af9cacebacdc7d1f4c6dc7f2511b98",
                                              "de1e5fa0be70df6d2be8fffd0e99ceaa8eb6e8c93a63f2d8d1c30ecb6b263dee",
                                              "10108970eeda3eb932baac1428c7a2163b0e924c9a9e25b35bba72b28f70bd11",
                                              "42214739f095a406f3fc83deb889744ac00df831c10daa55189b5d121c855af7",
                                              "d00278ae47eb27b34faecf67b4fe263f82d5412916c1ffd97c8cb7fb814b8444",
                                              "e776b6028c7cd22a4d0ba182a8bf62205d2ef576467e838ed6f2529b85fba24a",
                                              "5f4d72f40d7a5f82b15ca2b2e44b1de3c2ef86c426c95c1af0b6879522563030",
                                              "b98cb0ff3623be03326b373de6b9095218513e64f1ee2edd2525c7ad1e5cffd2",
                                              "7124b49501012f81cc7f11ca069ec9226cecb8a2c850cfe644e327d22d3e1cd3",
                                              "015094013f57a5277b59d8475c0501042c0b642e531b0a1c8f58d2163229e969",
                                              "9b4052b38f1c5fc8b1f9ff7ac7b27cd242487b3d890d15c96a1c25b8aa0fb995",
                                              "9cadc15fed8b5d854562b26a9536d9707cadeda9b143978f319ab34230535833",
                                              "aae792484c8efe4f19e2ca7d371d8c467ffb10748d8a5a1ae579948f718a2a63",
                                              "62b6960e1a44bcc1eb1a611a8d6235b6b4b78f32e7abc4fb4c6cdcce94895c47",
                                              "bc3e3d41a1146b069abffad3c0d44860cf664390afce4d9661f7902e7943e085"};
    for (unsigned int at = 0u; at < sizeof(s_vector_input); at += 1u)
    {
        // the input's byte, below 251
        s_vector_input[at] = (unsigned char)(at % 251u);
    }
    for (unsigned int vector = 0u; vector < 18u; vector += 1u)
    {
        unsigned char digest[BLAKE3_BYTES];
        char hex[(2u * BLAKE3_BYTES) + 1u];
        blake3(s_vector_input, s_lengths[vector], digest);
        hex_written(digest, hex);
        TEST_ASSERT_EQUAL_STRING(s_digests[vector], hex);
        // the same bytes in pieces of 1, 7, 64 and 1000 bytes in turn, which cross the ends of blocks and of chunks
        static const unsigned long long s_pieces[4] = {1ULL, 7ULL, 64ULL, 1000ULL};
        Blake3 hash;
        blake3_begun(&hash);
        unsigned long long taken = 0ULL;
        for (unsigned int piece = 0u; taken < s_lengths[vector]; piece = (piece + 1u) % 4u)
        {
            const unsigned long long left = s_lengths[vector] - taken;
            const unsigned long long size = (left < s_pieces[piece]) ? left : s_pieces[piece];
            blake3_taken(&hash, s_vector_input + taken, size);
            taken += size;
        }
        blake3_digest(&hash, digest);
        hex_written(digest, hex);
        TEST_ASSERT_EQUAL_STRING(s_digests[vector], hex);
    }
}

void test_zstd_packs_nothing_and_a_few_bytes_into_frames_that_read_back(void)
{
    (void)zstd_round_trip(0ULL);
    s_zstd_input[0] = 'a';
    (void)zstd_round_trip(1ULL);
    zstd_lines_written(0ULL, 300ULL);
    (void)zstd_round_trip(3ULL);
    (void)zstd_round_trip(255ULL);
    (void)zstd_round_trip(256ULL);
    (void)zstd_round_trip(300ULL);
}

void test_zstd_packs_lines_that_repeat_to_a_fraction_of_their_bytes_across_blocks(void)
{
    zstd_lines_written(0ULL, TEST_REMOTE_ZSTD_BYTES);
    const unsigned long long packed = zstd_round_trip(TEST_REMOTE_ZSTD_BYTES);
    TEST_ASSERT_LESS_THAN_UINT64(TEST_REMOTE_ZSTD_BYTES / 4ULL, packed);
    // a size of two bytes in the header, from 256 to 65791, and one that ends a block a byte early
    (void)zstd_round_trip(65791ULL);
    (void)zstd_round_trip(131071ULL);
    (void)zstd_round_trip(131072ULL);
    (void)zstd_round_trip(131073ULL);
}

void test_zstd_stores_bytes_with_no_pattern_raw_within_its_bound(void)
{
    // the bytes of a linear congruential generator, its high byte each time, which no match shortens
    unsigned int state = 12345u;
    for (unsigned int at = 0u; at < TEST_REMOTE_ZSTD_BYTES; at += 1u)
    {
        state = (state * 1103515245u) + 12345u;
        s_zstd_input[at] = (unsigned char)(state >> 24u);
    }
    const unsigned long long packed = zstd_round_trip(TEST_REMOTE_ZSTD_BYTES);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(zstd_encode_bound(TEST_REMOTE_ZSTD_BYTES), packed);
    // lines, then noise, then the same lines again, which match across the noise
    zstd_lines_written(0ULL, 100000ULL);
    zstd_lines_written(400000ULL, 100000ULL);
    (void)zstd_round_trip(500000ULL);
}

// The frame of the first `size` bytes of s_zstd_input read back by the reference zstd, named `name` in the folder
// `root`. The bytes that it writes are the bytes that went in
static void zstd_reference_reads(const char *root, const char *name, unsigned long long size)
{
    const long long packed = zstd_encode(&(EngineBytesRequest){
        .in = s_zstd_input, .in_bytes = size, .out = s_zstd_frame, .out_capacity = sizeof(s_zstd_frame)});
    TEST_ASSERT_GREATER_THAN_INT64(0LL, packed);
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = name, .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = (const char *)s_zstd_frame, .size = (unsigned long long)packed));
    const char *const words[5] = {"zstd", "-d", "-c", path, NULL};
    CliRunResult *const run_result = cli_run_result_alloc();
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int ran = EMBED_CALL(cli_words_internal.run, CliWordsCtx, .words = words, .folder = root, .settings = NULL,
                               .count = 0u, .run_result = run_result, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    const long long code = run_result->code;
    const unsigned long long out_size = run_result->out_size;
    const int same = (out_size == size) &&
                     ((size == 0ULL) ||
                      (memor.cmp(&(MemoriaCfg){.src = run_result->out, .other = s_zstd_input, .bytes = size}) == 0));
    char failure[512];
    VerbaLinea failure_line = {failure, sizeof(failure), 0ULL};
    mmgr_line_put(&failure_line, name);
    mmgr_line_put(&failure_line, ": ");
    mmgr_line_put_n(&failure_line, run_result->err, (run_result->err_size < 300ULL) ? run_result->err_size : 300ULL);
    (void)mmgr_line_finish(&failure_line);
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    TEST_ASSERT_TRUE_MESSAGE(ran, why);
    TEST_ASSERT_EQUAL_INT64_MESSAGE(0LL, code, failure);
    TEST_ASSERT_TRUE_MESSAGE(same, failure);
}

void test_the_reference_zstd_reads_each_frame_back_as_the_bytes_that_went_in(void)
{
    char root[CLI_PATH_MAX_LEN];
    cli_unity_folder("remote_zstd_reference", root);
    zstd_reference_reads(root, "empty.zst", 0ULL);
    zstd_lines_written(0ULL, TEST_REMOTE_ZSTD_BYTES);
    zstd_reference_reads(root, "short.zst", 300ULL);
    zstd_reference_reads(root, "two_bytes.zst", 65791ULL);
    zstd_reference_reads(root, "lines.zst", TEST_REMOTE_ZSTD_BYTES);
    unsigned int state = 12345u;
    for (unsigned int at = 100000u; at < 400000u; at += 1u)
    {
        state = (state * 1103515245u) + 12345u;
        s_zstd_input[at] = (unsigned char)(state >> 24u);
    }
    zstd_reference_reads(root, "mixed.zst", 500000ULL);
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
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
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
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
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
    const unsigned long long until = cli_clock_milliseconds() + 5000ULL;
    while ((s_near_taken.count < count) && (cli_clock_milliseconds() < until))
    {
        const unsigned long long now_ms = cli_clock_milliseconds();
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
               .now_ms = cli_clock_milliseconds());
}

void test_the_host_takes_each_connection_to_the_session_that_its_hello_names_and_echoes_each_body_once(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the host of the remote mode runs on Linux and macOS");
#else
    char root[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_unity_folder("remote_host", root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = "host.sock", .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_remote_host_table.begun, CliRemoteCfg, .path = path, .err_msg = &err_msg),
                             why);
    memor.set(&(MemoriaCfg){.dst = &s_near_taken, .val = 0, .bytes = sizeof(s_near_taken)});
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
    EMBED_CALL(cli_remote.detached, CliRemoteCfg, .link = &s_near, .now_ms = cli_clock_milliseconds());
    for (unsigned long long at = 50ULL; at < 100ULL; at += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, number_sized_sent(at, CLI_REMOTE_ECHO, 4096ULL));
    }
    for (unsigned int step = 0u; step < 20u; step += 1u)
    {
        (void)EMBED_CALL(cli_remote_host_table.step, CliRemoteCfg, .now_ms = cli_clock_milliseconds(), .wait_ms = 5ULL);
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
    char root[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_unity_folder("remote_host_silent", root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = "host.sock", .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_remote_host_table.begun, CliRemoteCfg, .path = path, .err_msg = &err_msg),
                             why);
    // a connection that says nothing waits in the first place for its hello, for CLI_REMOTE_HELLO_MS
    unsigned long long silent = 0ULL;
    TEST_ASSERT_TRUE(platform_local_joined(path, &silent));
    for (unsigned int step = 0u; step < 20u; step += 1u)
    {
        (void)EMBED_CALL(cli_remote_host_table.step, CliRemoteCfg, .now_ms = cli_clock_milliseconds(), .wait_ms = 5ULL);
    }
    // the near end comes second and takes the next free place, far inside the silent one's ten seconds
    memor.set(&(MemoriaCfg){.dst = &s_near_taken, .val = 0, .bytes = sizeof(s_near_taken)});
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

void test_each_tree_has_a_host_of_its_own_at_a_socket_that_the_blake3_of_its_path_names(void)
{
    char none[CLI_PATH_MAX_LEN];
    char one[CLI_PATH_MAX_LEN];
    char again[CLI_PATH_MAX_LEN];
    char other[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = none, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = one, .tree = "/srv/one", .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = again, .tree = "/srv/one",
                                .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = other, .tree = "/srv/other",
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING(one, again);
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = CLI_PATH_MAX_LEN}));
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = one, .other = none, .cap = CLI_PATH_MAX_LEN}));
    // Each name of a socket is 32 hex digits and ".sock", in the folder "remote" of orior's own folder
    const char *const named = cellul.chr_last(&(CatenaFinitaCfg){.src = one, .cap = CLI_PATH_MAX_LEN, .byte = '/'});
    TEST_ASSERT_NOT_NULL(named);
    // the last '/' lies inside the path
    const size_t folder = (size_t)(named - one) + 1u;
    CLI_TEST_ASSERT_CONTAINS("/remote/", one);
    TEST_ASSERT_EQUAL_UINT64(folder + 32u + sizeof(".sock") - 1u,
                             cellul.len(&(CatenaFinitaCfg){.src = one, .cap = CLI_PATH_MAX_LEN}));
    TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = none, .other = one, .bytes = folder}));
    CLI_TEST_ASSERT_CONTAINS(".sock", one + folder + 32u);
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
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = relative, .joined = path);
    char folder[CLI_PATH_MAX_LEN];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = folder, .src = path, .cap = sizeof(folder)});
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = folder, .cap = sizeof(folder), .byte = '/'});
    TEST_ASSERT_NOT_NULL(slash);
    // the last '/' lies inside the path
    folder[slash - folder] = '\0';
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    static const char s_text[] = "a line\n";
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = s_text, .size = sizeof(s_text) - 1u));
}

void test_the_far_tree_crosses_the_link_and_the_near_end_lists_each_folder_from_it(void)
{
    char root[CLI_PATH_MAX_LEN];
    cli_unity_folder("remote_tree", root);
    tree_file_written(root, "top.txt");
    tree_file_written(root, "inner/one.txt");
    tree_file_written(root, "inner/deep/two.txt");
    // Enough files that the tree's body passes CLI_REMOTE_SMALL, and so it crosses as a payload in pieces
    for (unsigned int file = 0u; file < 1400u; file += 1u)
    {
        char relative[96];
        VerbaLinea named = {relative, sizeof(relative), 0ULL};
        mmgr_line_put(&named, "many/a_file_with_a_name_long_enough_to_fill_the_body_");
        mmgr_line_decimal(&named, file, 4u);
        mmgr_line_put(&named, ".txt");
        (void)mmgr_line_finish(&named);
        tree_file_written(root, relative);
    }
    s_far_root = root;
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_near, .name = "remote_test_near", .far = 0,
                                .recv = tree_near_recv, .context = NULL, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_far, .name = "remote_test_far", .far = 1,
                                .recv = tree_far_recv, .context = NULL, .err_msg = &err_msg));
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

// The last case of the suite, as the remote mode holds for the rest of the process
void test_the_remote_mode_refuses_each_start_of_a_program_with_its_reason(void)
{
    TEST_ASSERT_TRUE(platform_programs_open());
    platform_programs_closed();
    TEST_ASSERT_FALSE(platform_programs_open());
    const char *const words[3] = {"zstd", "--version", NULL};
    CliRunResult *const run_result = cli_run_result_alloc();
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int ran = EMBED_CALL(cli_words_internal.run, CliWordsCtx, .words = words, .folder = NULL, .settings = NULL,
                               .count = 0u, .run_result = run_result, .err_msg = &err_msg);
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_FALSE(ran);
    CLI_TEST_ASSERT_CONTAINS(PLATFORM_PROGRAMS_CLOSED, why);
    const char *const arguments[3] = {"zstd", "--version", NULL};
    TEST_ASSERT_EQUAL_INT64(-1LL, (long long)platform_program_run_in(arguments, NULL, NULL, NULL, 0));
}
