// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_zstd_encode.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/codecs/zstd/zstd_encode.c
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

// the bytes that a zstd case packs, the frame that they pack into, and the bytes that the frame reads back as
#define TEST_REMOTE_ZSTD_BYTES (700u << 10u)

static unsigned char s_zstd_input[TEST_REMOTE_ZSTD_BYTES];

static unsigned char s_zstd_frame[TEST_REMOTE_ZSTD_BYTES + (64u << 10u)];

static unsigned char s_zstd_output[TEST_REMOTE_ZSTD_BYTES];

// The first `size` bytes of s_zstd_input packed and read back: the size of the frame. The bytes that come back are
// the bytes that went in
static unsigned long long zstd_round_trip(unsigned long long size)
{
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(EMBED_SIZEOF(s_zstd_frame), zstd_encode_bound(size));
    const long long packed = zstd_encode(&(EngineBytesRequest){
        .in = s_zstd_input, .in_bytes = size, .out = s_zstd_frame, .out_capacity = EMBED_SIZEOF(s_zstd_frame)});
    TEST_ASSERT_GREATER_THAN_INT64(0LL, packed);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(zstd_encode_bound(size), (unsigned long long)packed);
    const long long read = zstd_decode(&(EngineBytesRequest){.in = s_zstd_frame,
                                                             .in_bytes = (unsigned long long)packed,
                                                             .out = s_zstd_output,
                                                             .out_capacity = EMBED_SIZEOF(s_zstd_output)});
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
