// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_digest.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/text/digest.c
//
// Its cases come from the first suite test_digest.
//
// test_digest.c: SHA-1, MD5, SHA-256, HMAC-SHA-256 and PBKDF2 against their standards' test vectors
#include "ui/cli/src/text/digest.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_hex[256];

static unsigned char s_million[1000000u];

// `size` bytes as lowercase hex in s_hex
static const char *hex_of(const unsigned char *bytes, unsigned long long size)
{
    static const char s_digits[] = "0123456789abcdef";
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        s_hex[at * 2ULL] = s_digits[bytes[at] >> 4u];
        s_hex[(at * 2ULL) + 1ULL] = s_digits[bytes[at] & 0x0fu];
    }
    s_hex[size * 2ULL] = '\0';
    return s_hex;
}

static void assert_sha1(const char *required, const char *text)
{
    unsigned char digest[20];
    EMBED_CALL(cli_digest_bytes_size.sha1_bytes, CliDigestBytesSizeCfg, .bytes = text, .size = CLI_UNITY_LENGTH(text),
               .digest = digest);
    TEST_ASSERT_EQUAL_STRING(required, hex_of(digest, EMBED_SIZEOF(digest)));
}

static void assert_md5(const char *required, const char *text)
{
    VerbaLinea line = {s_hex, EMBED_SIZEOF(s_hex), 0ULL};
    EMBED_CALL(cli_digest_bytes.md5_text, CliDigestBytesCfg, .bytes = text, .size = CLI_UNITY_LENGTH(text),
               .text = &line);
    CLI_TEST_ASSERT_TEXT(required, s_hex, line.at);
}

static void assert_hmac(const char *required, const void *key, unsigned long long key_size, const char *message)
{
    VerbaLinea line = {s_hex, EMBED_SIZEOF(s_hex), 0ULL};
    EMBED_CALL(cli_digest_text.hmac_sha256_text, CliDigestTextCfg, .key = key, .key_size = key_size, .message = message,
               .message_size = CLI_UNITY_LENGTH(message), .text = &line);
    CLI_TEST_ASSERT_TEXT(required, s_hex, line.at);
}

static void assert_sha256(const char *required, const void *bytes, unsigned long long size)
{
    VerbaLinea line = {s_hex, EMBED_SIZEOF(s_hex), 0ULL};
    EMBED_CALL(cli_digest_bytes.sha256_text, CliDigestBytesCfg, .bytes = bytes, .size = size, .text = &line);
    CLI_TEST_ASSERT_TEXT(required, s_hex, line.at);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_sha1_of_the_empty_string(void)
{
    assert_sha1("da39a3ee5e6b4b0d3255bfef95601890afd80709", "");
}

void test_sha1_of_abc(void)
{
    assert_sha1("a9993e364706816aba3e25717850c26c9cd0d89d", "abc");
}

void test_sha1_of_two_blocks(void)
{
    assert_sha1("84983e441c3bd26ebaae4aa1f95129e5e54670f1", "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
}

void test_md5_of_the_empty_string(void)
{
    assert_md5("d41d8cd98f00b204e9800998ecf8427e", "");
}

void test_md5_of_abc(void)
{
    assert_md5("900150983cd24fb0d6963f7d28e17f72", "abc");
}

void test_md5_of_message_digest(void)
{
    assert_md5("f96b697d7cb7938d525a2f31aaf161d0", "message digest");
}

void test_md5_of_eighty_digits(void)
{
    assert_md5("57edf4a22be3c955ac49da2e2107b67a",
               "12345678901234567890123456789012345678901234567890123456789012345678901234567890");
}

void test_pbkdf2_with_one_round(void)
{
    unsigned char derived[32];
    EMBED_CALL(cli_digest_password.pbkdf2_sha256, CliDigestPasswordCfg, .password = "passwd", .password_size = 6ULL,
               .salt = "salt", .salt_size = 4ULL, .rounds = 1u, .derived = derived);
    TEST_ASSERT_EQUAL_STRING("55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc",
                             hex_of(derived, EMBED_SIZEOF(derived)));
}

void test_pbkdf2_with_many_rounds(void)
{
    unsigned char derived[32];
    EMBED_CALL(cli_digest_password.pbkdf2_sha256, CliDigestPasswordCfg, .password = "Password", .password_size = 8ULL,
               .salt = "NaCl", .salt_size = 4ULL, .rounds = 80000u, .derived = derived);
    TEST_ASSERT_EQUAL_STRING("4ddcd8f60b98be21830cee5ef22701f9641a4418d04c0414aeff08876b34ab56",
                             hex_of(derived, EMBED_SIZEOF(derived)));
}

void test_rfc4231_case_1(void)
{
    unsigned char key[20];
    memor.set(&(MemoriaCfg){.dst = key, .val = 0x0b, .bytes = EMBED_SIZEOF(key)});
    assert_hmac("b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7", key, EMBED_SIZEOF(key), "Hi There");
}

void test_rfc4231_case_2(void)
{
    assert_hmac("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", "Jefe", 4ULL,
                "what do ya want for nothing?");
}

void test_rfc4231_key_larger_than_a_block(void)
{
    unsigned char key[131];
    memor.set(&(MemoriaCfg){.dst = key, .val = 0xaa, .bytes = EMBED_SIZEOF(key)});
    assert_hmac("60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54", key, EMBED_SIZEOF(key),
                "Test Using Larger Than Block-Size Key - Hash Key First");
}

void test_sha256_of_the_empty_string(void)
{
    assert_sha256("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "", 0ULL);
}

void test_sha256_of_abc(void)
{
    assert_sha256("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "abc", 3ULL);
}

void test_sha256_of_two_blocks(void)
{
    assert_sha256("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
                  "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56ULL);
}

void test_sha256_of_a_million_a(void)
{
    memor.set(&(MemoriaCfg){.dst = s_million, .val = 'a', .bytes = EMBED_SIZEOF(s_million)});
    assert_sha256("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", s_million,
                  EMBED_SIZEOF(s_million));
}

void test_sha256_fed_in_pieces_across_the_blocks_is_the_whole_messages(void)
{
    // pieces of a size no block is a multiple of, each straddling a block's end in turn
    memor.set(&(MemoriaCfg){.dst = s_million, .val = 'a', .bytes = EMBED_SIZEOF(s_million)});
    CliSha256 sha;
    unsigned char digest[32];
    EMBED_CALL(cli_digest.sha256_begin, CliDigestCfg, .sha = &sha);
    for (unsigned long long at = 0ULL; at < EMBED_SIZEOF(s_million); at += 4099ULL)
    {
        const unsigned long long piece =
            ((EMBED_SIZEOF(s_million) - at) < 4099ULL) ? (EMBED_SIZEOF(s_million) - at) : 4099ULL;
        EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = s_million + at, .size = piece);
    }
    EMBED_CALL(cli_digest.sha256_end, CliDigestCfg, .sha = &sha, .digest = digest);
    TEST_ASSERT_EQUAL_STRING("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
                             hex_of(digest, EMBED_SIZEOF(digest)));
}

void test_the_digest_bytes_are_the_hex_digits_bytes(void)
{
    unsigned char digest[32];
    EMBED_CALL(cli_digest_bytes_size.sha256_bytes, CliDigestBytesSizeCfg, .bytes = "abc", .size = 3ULL,
               .digest = digest);
    TEST_ASSERT_EQUAL_STRING("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
                             hex_of(digest, EMBED_SIZEOF(digest)));
    EMBED_CALL(cli_digest_key.hmac_sha256_bytes, CliDigestKeyCfg, .key = "Jefe", .key_size = 4ULL,
               .message = "what do ya want for nothing?", .message_size = 28ULL, .signed_digest = digest);
    TEST_ASSERT_EQUAL_STRING("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843",
                             hex_of(digest, EMBED_SIZEOF(digest)));
}
