// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_chacha20.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/codecs/chacha20/chacha20.c
//
// Its cases come from the first suite test_ssh.
//
// test_ssh.c: the ssh of the remote link. X25519 gives the vectors of RFC 7748, and two ends of an exchange share one
// secret. ChaCha20 gives the block and the text of RFC 8439, and Poly1305 gives its tag and the tag of a long message.
//
// On the far host that ORIOR_REMOTE_TEST_HOST names, the client signs in and reads what its command writes. The link
// runs over it to the far imp, and it goes on over a new connection with each body once. The client starts new
// exchanges of keys, and the link goes on through each. In the remote mode a program runs on the far host, and its
// output, its input and its code cross the link. In a container that ORIOR_REMOTE_TEST_DOCKER names, and in a WSL
// distribution that ORIOR_REMOTE_TEST_WSL names, the program of the way carries the link. A program's output and code
// cross it
#include "includes/codecs/chacha20/chacha20.h"
#include "includes/codecs/ed25519/x25519.h"
#include "includes/develop/servers/servers.h"
#include "ui/cli/src/comms/link.h"
#include "ui/cli/src/remote/remote_mode.h"
#include "ui/cli/src/remote/remote_programs.h"
#include "ui/cli/src/remote/remote_ssh.h"
#include "ui/cli/src/remote/remote_symbols.h"
#include "ui/cli/src/remote/remote_tree.h"
#include "ui/cli/src/remote/remote_views.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the hex digits of `hex` read as bytes into `bytes`, two digits to a byte: their count
static unsigned long long hex_read(const char *hex, unsigned char *bytes)
{
    const unsigned long long length = CLI_UNITY_LENGTH(hex);
    for (unsigned long long at = 0ULL; (at + 1ULL) < length; at += 2ULL)
    {
        unsigned int value = 0u;
        for (unsigned int digit = 0u; digit < 2u; digit += 1u)
        {
            const char one = hex[at + digit];
            const unsigned int nibble =
                ((one >= '0') && (one <= '9')) ? (unsigned int)(one - '0') : (unsigned int)(one - 'a' + 10);
            value = (value << 4u) | nibble;
        }
        bytes[at / 2ULL] = (unsigned char)value;
    }
    return length / 2ULL;
}

// `size` bytes at `bytes` are the bytes that the hex digits `hex` name
static void hex_matched(const char *hex, const unsigned char *bytes, unsigned long long size)
{
    static unsigned char s_expected[1024];
    TEST_ASSERT_EQUAL_UINT64(size, hex_read(hex, s_expected));
    TEST_ASSERT_EQUAL_MEMORY(s_expected, bytes, size);
}

void test_chacha20_gives_the_block_and_the_text_of_rfc_8439(void)
{
    unsigned char key[CHACHA20_KEY_BYTES];
    for (unsigned int at = 0u; at < CHACHA20_KEY_BYTES; at += 1u)
    {
        key[at] = (unsigned char)at;
    }
    unsigned char nonce[CHACHA20_NONCE_BYTES];
    (void)hex_read("000000090000004a00000000", nonce);
    unsigned char block[CHACHA20_BLOCK_BYTES];
    chacha20_block(key, 1u, nonce, block);
    hex_matched("10f1e7e4d13b5915500fdd1fa32071c4c7d1f4c733c068030422aa9ac3d46c4ed2826446079faa0914c2d705d98b02a2b5129c"
                "d1de164eb9cbd083e8a2503c4e",
                block, CHACHA20_BLOCK_BYTES);
    static const char s_text[] = "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the "
                                 "future, sunscreen would be it.";
    unsigned char out[EMBED_SIZEOF(s_text)];
    (void)hex_read("000000000000004a00000000", nonce);
    chacha20_xored(key, 1u, nonce, (const unsigned char *)s_text, out, EMBED_SIZEOF(s_text) - 1u);
    hex_matched("6e2e359a2568f98041ba0728dd0d6981e97e7aec1d4360c20a27afccfd9fae0bf91b65c5524733ab8f593dabcd62b3571639d6"
                "24e65152ab8f530c359f0861d807ca0dbf500d6a6156a38e088a22b65e52bc514d16ccf806818ce91ab77937365af90bbf74a3"
                "5be6b40b8eedf2785e42874d",
                out, EMBED_SIZEOF(s_text) - 1u);
    // the same key stream XORed again gives the text back
    chacha20_xored(key, 1u, nonce, out, out, EMBED_SIZEOF(s_text) - 1u);
    TEST_ASSERT_EQUAL_MEMORY(s_text, out, EMBED_SIZEOF(s_text) - 1u);
}

void test_poly1305_gives_the_tag_of_rfc_8439_and_of_a_long_message(void)
{
    unsigned char key[CHACHA20_KEY_BYTES];
    (void)hex_read("85d6be7857556d337f4452fe42d506a80103808afb0db2fd4abff6af4149f51b", key);
    unsigned char tag[POLY1305_TAG_BYTES];
    static const char s_message[] = "Cryptographic Forum Research Group";
    poly1305(key, (const unsigned char *)s_message, EMBED_SIZEOF(s_message) - 1u, tag);
    hex_matched("a8061dc1305136c6c22b8baf0c0127a9", tag, POLY1305_TAG_BYTES);
    // 1000 bytes, the bytes 0 to 250 repeated, which cross many blocks and end on a part of one
    static unsigned char s_long[1000];
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_long); at += 1u)
    {
        s_long[at] = (unsigned char)(at % 251u);
    }
    poly1305(key, s_long, EMBED_SIZEOF(s_long), tag);
    hex_matched("9a13d5a6fb403f8a900089e8362f6172", tag, POLY1305_TAG_BYTES);
}
