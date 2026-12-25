// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_ed25519.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/codecs/ed25519/ed25519.c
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

void test_x25519_gives_the_vector_of_rfc_7748_and_two_ends_share_one_secret(void)
{
    unsigned char scalar[X25519_BYTES];
    unsigned char point[X25519_BYTES];
    unsigned char out[X25519_BYTES];
    (void)hex_read("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4", scalar);
    (void)hex_read("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c", point);
    x25519(out, scalar, point);
    hex_matched("c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552", out, X25519_BYTES);
    unsigned char alice[X25519_BYTES];
    unsigned char bob[X25519_BYTES];
    unsigned char alice_public[X25519_BYTES];
    unsigned char bob_public[X25519_BYTES];
    (void)hex_read("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a", alice);
    (void)hex_read("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb", bob);
    x25519_public_of(alice_public, alice);
    x25519_public_of(bob_public, bob);
    hex_matched("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a", alice_public, X25519_BYTES);
    hex_matched("de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f", bob_public, X25519_BYTES);
    unsigned char alice_shared[X25519_BYTES];
    unsigned char bob_shared[X25519_BYTES];
    x25519(alice_shared, alice, bob_public);
    x25519(bob_shared, bob, alice_public);
    hex_matched("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742", alice_shared, X25519_BYTES);
    TEST_ASSERT_EQUAL_MEMORY(alice_shared, bob_shared, X25519_BYTES);
}
