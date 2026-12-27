// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pg_sign.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/pg_sign.c
//
// Its first cases come from the first suite test_pg: SCRAM gives RFC 7677's proof and signature.
//
// The server of the rest is the case's. It has a script of the messages that it sends, and a record of the passwords
// and the startup that it gets. The random bytes of a nonce are the case's, and so the case computes the server's proof
// with the tree's own SCRAM. The digests, the parameters, the notices and the errors are the tree's own
#include "includes/text/json_tree/json_tree.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/databases/pg.h"
#include "ui/cli/src/databases/pg_internal.h"
#include "ui/cli/src/text/base64.h"
#include "ui/cli/src/text/digest.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// The messages that the server sends, in turn: each its type, its bytes and its size. A read past the last fails
#define SCRIPT_MAX 12u
static unsigned char s_types[SCRIPT_MAX];
static unsigned char s_bodies[SCRIPT_MAX][CLI_PG_SIGN_TEXT];
static unsigned long long s_sizes[SCRIPT_MAX];
static unsigned int s_count;
static unsigned int s_at;

static int message_given(const CliPgTypeCtx *args)
{
    if (s_at == s_count)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->failure->message, .src = "no message", .cap = CLI_DB_FIELD});
        return 0;
    }
    *args->type = s_types[s_at];
    memor.cpy(&(MemoriaCfg){.dst = args->pg->message, .src = s_bodies[s_at], .bytes = s_sizes[s_at]});
    args->pg->size = s_sizes[s_at];
    s_at += 1u;
    return 1;
}

// The last password message that the server got, its parts joined, and its size. Then the startup's size, and whether
// a send or the startup's write refuses
static unsigned char s_password[CLI_PG_SIGN_TEXT * 2u];
static unsigned long long s_password_size;
static unsigned long long s_startup_size;
static int s_sends_refused;
static int s_writes_refused;

static int send_given(const CliPgFailureTypeCtx *args)
{
    if (s_sends_refused)
    {
        return 0;
    }
    s_password_size = 0ULL;
    for (unsigned int part = 0u; part < args->count; part += 1u)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = s_password + s_password_size, .src = args->parts[part], .bytes = args->sizes[part]});
        s_password_size += args->sizes[part];
    }
    return 1;
}

static int socket_write_given(const BytesSizeCtx *args)
{
    s_startup_size = args->size;
    return !s_writes_refused;
}

// the random bytes of a nonce, the same each time, or none where the case says
static int s_random_refused;

static int random_bytes_given(const SizeBytesCtx *args)
{
    memor.set(&(MemoriaCfg){.dst = args->bytes_out, .val = 0x5a, .bytes = args->size});
    return !s_random_refused;
}

static const CliPgTypeNs s_test_message = {.message = message_given};
static const CliPgFailureTypeNs s_test_send = {.send = send_given};
static const BytesSizeNs s_test_write = {.socket_write = socket_write_given};
static const SizeBytesNs s_test_random = {.random_bytes = random_bytes_given};

// the source compiled here, with the case's server and random bytes
#define cli_pg_type_internal s_test_message
#define cli_pg_failure_type_internal s_test_send
#define bytes_size_internal s_test_write
#define size_bytes_internal s_test_random
#include "ui/cli/src/databases/pg_sign.c"
#undef cli_pg_type_internal
#undef cli_pg_failure_type_internal
#undef bytes_size_internal
#undef size_bytes_internal

// ---- the fixture ----

static CliDbFailure s_failure;
static CliPg s_pg;
static char s_client_final[CLI_PG_SIGN_TEXT];
static char s_signature[CLI_PG_SIGN_TEXT];

void setUp(void)
{
    cli_unity_begun();
    s_count = 0u;
    s_at = 0u;
    s_password_size = 0ULL;
    s_startup_size = 0ULL;
    s_sends_refused = 0;
    s_writes_refused = 0;
    s_random_refused = 0;
    memor.set(&(MemoriaCfg){.dst = &s_failure, .val = 0, .bytes = EMBED_SIZEOF(s_failure)});
    memor.set(&(MemoriaCfg){.dst = &s_pg, .val = 0, .bytes = EMBED_SIZEOF(s_pg)});
}

void tearDown(void)
{
}

// SCRAM's final message made from RFC 7677's values
static void scram_final_created(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(
        cli_pg_failure_internal.scram_final, CliPgFailureCtx, .password = "pencil",
        .first_bare = "n=user,r=rOprNGfwEbeRWgbNEkqO", .nonce = "rOprNGfwEbeRWgbNEkqO",
        .server_first = "r=rOprNGfwEbeRWgbNEkqO%hvYDpWUa2RaTCAfuxFIlj)hNlF$k0,s=W22ZaJ0SNY7soEsUEjb6gQ==,i=4096",
        .client_final = s_client_final, .signature = s_signature, .failure = &s_failure));
}

// a message of the type `type` put after the server's script: an Authentication message's code where `code` is not ~0,
// then `size` bytes of `bytes`
static void sends(unsigned char type, unsigned int code, const void *bytes, unsigned long long size)
{
    unsigned long long at = 0ULL;
    if (code != ~0u)
    {
        s_bodies[s_count][0] = (unsigned char)(code >> 24u);
        s_bodies[s_count][1] = (unsigned char)(code >> 16u);
        s_bodies[s_count][2] = (unsigned char)(code >> 8u);
        s_bodies[s_count][3] = (unsigned char)code;
        at = 4ULL;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_bodies[s_count] + at, .src = bytes, .bytes = size});
    s_types[s_count] = type;
    s_sizes[s_count] = at + size;
    s_count += 1u;
}

// a message of a C string's bytes
#define SENDS(type_, code_, text_) sends((type_), (code_), (text_), EMBED_SIZEOF(text_) - 1u)

// the server ready for queries, idle
static void sends_ready(void)
{
    SENDS('Z', ~0u, "I");
}

// the sign-in of `user` with `password`: what it returns
static int signed_in(const char *user, const char *password)
{
    return cli_pg_signed_in(&(CliPgFailurePasswordCtx){.pg = &s_pg,
                                                       .failure = &s_failure,
                                                       .password = password,
                                                       .host = "db",
                                                       .port = 5432u,
                                                       .user = user,
                                                       .database = "shop"});
}

// the nonce that the case's random bytes give
static void nonce_of(char *nonce)
{
    unsigned char random[18];
    memor.set(&(MemoriaCfg){.dst = random, .val = 0x5a, .bytes = EMBED_SIZEOF(random)});
    VerbaLinea line = {nonce, CLI_PG_SIGN_TEXT, 0ULL};
    EMBED_CALL(cli_base64_table.base64, CliBase64Cfg, .out = &line, .bytes = random, .size = EMBED_SIZEOF(random));
    (void)mmgr_line_finish(&line);
}

// the server's first SCRAM message for the case's nonce, with `rest` after its nonce, into `first`
static void server_first_of(char *first, const char *rest)
{
    char nonce[CLI_PG_SIGN_TEXT];
    nonce_of(nonce);
    VerbaLinea line = {first, CLI_PG_SIGN_TEXT, 0ULL};
    mmgr_line_put(&line, "r=");
    mmgr_line_put(&line, nonce);
    mmgr_line_put(&line, rest);
    (void)mmgr_line_finish(&line);
}

// ---- SCRAM by RFC 7677 ----

void test_scrams_final_message_has_rfc_7677s_proof(void)
{
    scram_final_created();
    TEST_ASSERT_EQUAL_STRING(
        "c=biws,r=rOprNGfwEbeRWgbNEkqO%hvYDpWUa2RaTCAfuxFIlj)hNlF$k0,p=dHzbZapWIk4jUhN+Ute9ytag9zjfMHgsqmmiz7AndVQ=",
        s_client_final);
}

void test_scrams_signature_is_rfc_7677s(void)
{
    scram_final_created();
    TEST_ASSERT_EQUAL_STRING("6rriTRBi23WpRR/wtup+mMhUZUn/dB5nLTJRsjl95G4=", s_signature);
}

// the SCRAM final of the server's first message `first`: what it returns, with why in s_failure
static int scram_final_of(const char *first)
{
    return cli_pg_scram_final(&(CliPgFailureCtx){.password = "pencil",
                                                 .first_bare = "n=,r=abc",
                                                 .nonce = "abc",
                                                 .server_first = first,
                                                 .client_final = s_client_final,
                                                 .signature = s_signature,
                                                 .failure = &s_failure});
}

void test_a_server_first_message_with_no_nonce_salt_or_count_signs_nothing(void)
{
    static const struct
    {
        const char *first;
        const char *id;
    } s_kinds[9] = {
        {"s=QQ==,i=1", "pg-sign.server-gave-no-nonce"},
        {"r=xyz,s=QQ==,i=1", "pg-sign.server-s-nonce-not"},
        {"r=abcd,i=1", "pg-sign.server-gave-no-salt"},
        {"r=abcd,s=!!,i=1", "pg-sign.server-gave-no-salt"},
        {"r=abcd,s=QQ==", "pg-sign.server-gave-no-count"},
        {"r=abcd,s=QQ==,i=", "pg-sign.server-gave-no-count"},
        {"r=abcd,s=QQ==,i=12345678901", "pg-sign.server-gave-no-count"},
        {"r=abcd,s=QQ==,i=12a", "pg-sign.server-gave-no-count"},
        {"r=abcd,s=QQ==,i=9999999999", "pg-sign.server-gave-no-count"},
    };
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        TEST_ASSERT_FALSE_MESSAGE(scram_final_of(s_kinds[at].first), s_kinds[at].first);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(command_line_message(s_kinds[at].id), s_failure.message, s_kinds[at].first);
    }
    // a count past what its field holds
    TEST_ASSERT_FALSE(scram_final_of("r=abcd,s=QQ==,i=1111111111111111111111111111111111111111"));
    TEST_ASSERT_TRUE(scram_final_of("r=abcd,s=QQ==,i=1"));
    // a part shorter than a field's name
    TEST_ASSERT_TRUE(scram_final_of("x,r=abcd,s=QQ==,i=1"));
}

// ---- a sign-in ----

void test_a_scram_sign_in_proves_the_server_and_reads_its_key_parameters_notices_and_ready(void)
{
    SENDS('R', 10u, "SCRAM-SHA-256-PLUS\0\0SCRAM-SHA-256\0OAUTHBEARER\0");
    char first[CLI_PG_SIGN_TEXT];
    server_first_of(first, "srv,s=QQ==,i=4096");
    sends('R', 11u, first, CLI_UNITY_LENGTH(first));
    // the server's proof, as the tree's own SCRAM computes it for the same messages
    char nonce[CLI_PG_SIGN_TEXT];
    char bare[CLI_PG_SIGN_TEXT];
    nonce_of(nonce);
    VerbaLinea bare_line = {bare, EMBED_SIZEOF(bare), 0ULL};
    mmgr_line_put(&bare_line, "n=,r=");
    mmgr_line_put(&bare_line, nonce);
    (void)mmgr_line_finish(&bare_line);
    TEST_ASSERT_TRUE(cli_pg_scram_final(&(CliPgFailureCtx){.password = "pw",
                                                           .first_bare = bare,
                                                           .nonce = nonce,
                                                           .server_first = first,
                                                           .client_final = s_client_final,
                                                           .signature = s_signature,
                                                           .failure = &s_failure}));
    char proof[CLI_PG_SIGN_TEXT];
    VerbaLinea proof_line = {proof, EMBED_SIZEOF(proof), 0ULL};
    mmgr_line_put(&proof_line, " v=");
    mmgr_line_put(&proof_line, s_signature);
    mmgr_line_put(&proof_line, "\n");
    (void)mmgr_line_finish(&proof_line);
    sends('R', 12u, proof, CLI_UNITY_LENGTH(proof));
    SENDS('R', 0u, "");
    SENDS('K', ~0u, "\x00\x00\x30\x39secret");
    SENDS('S', ~0u, "server_version\00016.2\0");
    SENDS('N', ~0u, "SNOTICE\0Mhello\0\0");
    sends_ready();
    TEST_ASSERT_TRUE_MESSAGE(signed_in("me", "pw"), s_failure.message);
    TEST_ASSERT_EQUAL_STRING((const char *)s_client_final, (const char *)s_password);
    TEST_ASSERT_TRUE(s_pg.has_cancel);
    TEST_ASSERT_EQUAL_UINT(12345u, s_pg.cancel.pid);
    TEST_ASSERT_EQUAL_UINT(6u, s_pg.cancel.secret_size);
    TEST_ASSERT_EQUAL_STRING("db", s_pg.cancel.host);
    TEST_ASSERT_EQUAL_CHAR('I', s_pg.status);
}

void test_a_clear_password_and_an_md5_password_go_as_the_server_asks(void)
{
    SENDS('R', 3u, "");
    sends_ready();
    TEST_ASSERT_TRUE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_password_size);
    TEST_ASSERT_EQUAL_STRING("pw", (const char *)s_password);
    // md5 with its salt, and with a message too short to hold one
    setUp();
    SENDS('R', 5u, "salt");
    sends_ready();
    TEST_ASSERT_TRUE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_UINT64(36ULL, s_password_size);
    TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = s_password, .other = "md5", .bytes = 3u}));
    setUp();
    SENDS('R', 5u, "");
    SENDS('Z', ~0u, "");
    TEST_ASSERT_TRUE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_CHAR('I', s_pg.status);
}

void test_a_server_that_offers_no_scram_or_a_system_with_no_secret_signs_nothing_in(void)
{
    SENDS('R', 10u, "SCRAM-SHA-1\0SCRAM-SHA-512\0OAUTHBEARER");
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    CLI_TEST_ASSERT_CONTAINS("SCRAM-SHA-1, SCRAM-SHA-512, OAUTHBEARER", s_failure.message);
    setUp();
    SENDS('R', 10u, "SCRAM-SHA-256\0");
    s_random_refused = 1;
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("comms.system-did-not-give"), s_failure.message);
}

void test_a_scram_message_out_of_its_turn_or_a_proof_that_does_not_agree_signs_nothing_in(void)
{
    SENDS('R', 11u, "r=abc");
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("pg-sign.server-went-sign-not"), s_failure.message);
    // a final message where the call began none proves nothing but an empty signature
    setUp();
    SENDS('R', 12u, "v=");
    sends_ready();
    TEST_ASSERT_TRUE(signed_in("me", "pw"));
    setUp();
    SENDS('R', 12u, "");
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("pg-sign.server-did-not-prove"), s_failure.message);
    // a server's first message that gives no nonce, and a proof of another signature
    setUp();
    SENDS('R', 10u, "SCRAM-SHA-256\0");
    SENDS('R', 11u, "s=QQ==,i=1");
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    setUp();
    SENDS('R', 10u, "SCRAM-SHA-256\0");
    char first[CLI_PG_SIGN_TEXT];
    server_first_of(first, ",s=QQ==,i=1");
    sends('R', 11u, first, CLI_UNITY_LENGTH(first));
    SENDS('R', 12u, "v=AAAA");
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    // a final message of the right length that is no v=, and a continue with no message after its code
    setUp();
    SENDS('R', 12u, "x=");
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    setUp();
    SENDS('R', 10u, "SCRAM-SHA-256\0");
    SENDS('R', 11u, "");
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("pg-sign.server-gave-no-nonce"), s_failure.message);
}

void test_a_startup_past_its_room_one_that_does_not_write_and_a_server_that_goes_silent_sign_nothing_in(void)
{
    static char s_user[CLI_PG_SIGN_TEXT * 2u];
    memor.set(&(MemoriaCfg){.dst = s_user, .val = 'u', .bytes = EMBED_SIZEOF(s_user) - 1u});
    TEST_ASSERT_FALSE(signed_in(s_user, "pw"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("mysql-sign.user-s-database-s"), s_failure.message);
    s_writes_refused = 1;
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    TEST_ASSERT_TRUE(s_failure.broken);
    s_writes_refused = 0;
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_STRING("no message", s_failure.message);
    // a password that does not send
    SENDS('R', 3u, "");
    s_sends_refused = 1;
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
}

void test_a_sign_in_that_the_server_asks_of_no_kind_or_refuses_says_why_and_ssl_gets_a_hint(void)
{
    SENDS('R', 7u, "");
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    CLI_TEST_ASSERT_CONTAINS("7", s_failure.message);
    setUp();
    SENDS('E', ~0u, "SFATAL\0C28000\0Mno pg_hba.conf entry, no encryption\0\0");
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("pg-sign.ssl-hint"), s_failure.hint);
    setUp();
    SENDS('E', ~0u, "SFATAL\0C28000\0MSSL off\0\0");
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("pg-sign.ssl-hint"), s_failure.hint);
    setUp();
    SENDS('E', ~0u, "SFATAL\0C28P01\0Mpassword authentication failed\0\0");
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_STRING("", s_failure.hint);
}

void test_a_key_too_short_or_with_a_secret_past_its_room_keeps_what_fits(void)
{
    SENDS('R', 2u, "");
    SENDS('K', ~0u, "\x01");
    sends_ready();
    TEST_ASSERT_FALSE(signed_in("me", "pw"));
    setUp();
    SENDS('R', 0u, "");
    SENDS('K', ~0u, "\x01");
    sends_ready();
    TEST_ASSERT_TRUE(signed_in("me", "pw"));
    TEST_ASSERT_FALSE(s_pg.has_cancel);
    TEST_ASSERT_EQUAL_UINT(0u, s_pg.cancel.pid);
    setUp();
    static unsigned char s_key[4u + 300u];
    memor.set(&(MemoriaCfg){.dst = s_key, .val = 1, .bytes = EMBED_SIZEOF(s_key)});
    sends('K', ~0u, s_key, EMBED_SIZEOF(s_key));
    sends_ready();
    TEST_ASSERT_TRUE(signed_in("me", "pw"));
    TEST_ASSERT_EQUAL_UINT(0u, s_pg.cancel.secret_size);
    // an Authentication message too short to hold its code reads as ok
    setUp();
    sends('R', ~0u, "\x00", 1ULL);
    sends_ready();
    TEST_ASSERT_TRUE(signed_in("me", "pw"));
}
