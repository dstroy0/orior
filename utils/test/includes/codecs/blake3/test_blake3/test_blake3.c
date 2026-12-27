// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_blake3.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/codecs/blake3/blake3.c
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

// the input of each published vector: the bytes 0 to 250, repeated, as long as the longest vector
static unsigned char s_vector_input[102400];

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
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_vector_input); at += 1u)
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
