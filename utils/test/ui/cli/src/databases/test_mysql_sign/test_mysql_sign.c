// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_mysql_sign.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/mysql_sign.c
//
// The server is the case's: a script of the packets that it sends, and a record of the packets that it gets. The
// answers to a scramble are the tree's own. The address's reach, the socket, its wait and the seal by the server's RSA
// key are the case's too
#include "includes/base/pool/pool.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/program/machine/net.h"
#include "includes/text/json_tree/json_tree.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/databases/mysql_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// The packets that the server sends, in turn, each its bytes and its size. A read past the last fails
#define SCRIPT_MAX 8u
static unsigned char s_script[SCRIPT_MAX][512];
static unsigned long long s_script_size[SCRIPT_MAX];
static unsigned int s_script_count;
static unsigned int s_script_at;

static int packet_given(const CliMysqlFailureCtx *args)
{
    if (s_script_at == s_script_count)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->failure->message, .src = "no packet", .cap = CLI_DB_FIELD});
        return 0;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = args->mysql->packet, .src = s_script[s_script_at], .bytes = s_script_size[s_script_at]});
    args->mysql->size = s_script_size[s_script_at];
    s_script_at += 1u;
    return 1;
}

// The packets that the server got: their count, the first byte of each, and the last whole. A send refuses where the
// case says, after the count of sends that it lets through
static unsigned int s_sent;
static unsigned char s_sent_first[SCRIPT_MAX];
static unsigned char s_last[1024];
static unsigned long long s_last_size;
static unsigned int s_sends_left;

static int send_given(const CliMysqlFailureCtx *args)
{
    if (s_sends_left == 0u)
    {
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = args->failure->message, .src = "send refused", .cap = CLI_DB_FIELD});
        return 0;
    }
    s_sends_left -= (s_sends_left != ~0u) ? 1u : 0u;
    s_sent_first[s_sent % SCRIPT_MAX] = (args->size > 0u) ? args->payload[0] : 0u;
    s_sent += 1u;
    s_last_size = (args->size < EMBED_SIZEOF(s_last)) ? args->size : EMBED_SIZEOF(s_last);
    memor.cpy(&(MemoriaCfg){.dst = s_last, .src = args->payload, .bytes = (embed_word)s_last_size});
    return 1;
}

static void failure_get_given(const CliMysqlFailureCtx *args)
{
    cli_mysql_failure_get(args);
}

// the seal by the server's RSA key: 256 bytes, or a refusal where the case says
static int s_seals;

static int rsa_seal_given(const CliMysqlSizeCtx *args)
{
    if (!s_seals)
    {
        mmgr_line_put(args->err_msg, "no RSA key");
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = args->out, .val = 0x5a, .bytes = 256u});
    *args->out_size = 256ULL;
    return 1;
}

// the address's reach, the socket's connect within its wait, its wait and its close
static int s_reaches;
static int s_connects;
static unsigned int s_closed;

static int reach_given(const NetAddressCfg *args)
{
    if (!s_reaches)
    {
        mmgr_line_put(args->err_msg, "no route");
    }
    return s_reaches;
}

static int connected_within_given(const ErrMsgCtx *args)
{
    if (!s_connects)
    {
        mmgr_line_put(args->err_msg, "refused");
    }
    return s_connects;
}

static void socket_close_given(const ErrMsgCtx *args)
{
    (void)args;
    s_closed += 1u;
}

static void socket_wait_given(const SockCtx *args)
{
    (void)args;
}

static const CliMysqlFailureNsTable s_test_wire = {
    .packet = packet_given, .send = send_given, .failure_get = failure_get_given};
static const CliMysqlSizeNs s_test_seal = {.rsa_seal = rsa_seal_given};
static const NetAddressNs s_test_reach = {.reach = reach_given};
static const ErrMsgNs s_test_socket = {.socket_close = socket_close_given,
                                       .socket_connected_within = connected_within_given};
static const SockNs s_test_wait = {.socket_wait = socket_wait_given};

// the source compiled here, with the case's server, seal, reach and socket
#define cli_mysql_failure_internal s_test_wire
#define cli_mysql_size_internal s_test_seal
#define net_address s_test_reach
#define err_msg_internal s_test_socket
#define sock_internal s_test_wait
#include "ui/cli/src/databases/mysql_sign.c"
#undef cli_mysql_failure_internal
#undef cli_mysql_size_internal
#undef net_address
#undef err_msg_internal
#undef sock_internal

// ---- the fixture ----

static CliMysql s_mysql;
static CliDbFailure s_failure;

void setUp(void)
{
    cli_unity_begun();
    s_script_count = 0u;
    s_script_at = 0u;
    s_sent = 0u;
    s_last_size = 0ULL;
    s_sends_left = ~0u;
    s_seals = 1;
    s_reaches = 1;
    s_connects = 1;
    s_closed = 0u;
    memor.set(&(MemoriaCfg){.dst = &s_failure, .val = 0, .bytes = EMBED_SIZEOF(s_failure)});
    memor.set(&(MemoriaCfg){.dst = &s_mysql, .val = 0, .bytes = EMBED_SIZEOF(s_mysql)});
}

void tearDown(void)
{
}

// `size` bytes of `bytes` put after the server's script
static void sends(const unsigned char *bytes, unsigned long long size)
{
    memor.cpy(&(MemoriaCfg){.dst = s_script[s_script_count], .src = bytes, .bytes = (embed_word)size});
    s_script_size[s_script_count] = size;
    s_script_count += 1u;
}

// The server's hello put after the script. It is protocol 10, its version, a thread id and the scramble's first 8
// bytes, then a filler. Then the capabilities' low half, a charset and a status, and the high half. Then the scramble's
// length, 10 reserved bytes, the `rest_size` bytes of `rest` and the plugin's name, with its end where `ended`
static void greets(unsigned int capabilities, unsigned char length, const char *rest, unsigned long long rest_size,
                   const char *plugin, int ended)
{
    unsigned char hello[256];
    unsigned long long at = 0ULL;
    static const unsigned char s_head[] = {10u, '8', '.', '0', '.', '3', '6', 0u,  7u,  0u, 0u,
                                           0u,  'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 0u};
    memor.cpy(&(MemoriaCfg){.dst = hello, .src = s_head, .bytes = EMBED_SIZEOF(s_head)});
    at += EMBED_SIZEOF(s_head);
    hello[at++] = (unsigned char)(capabilities & 0xffu);
    hello[at++] = (unsigned char)((capabilities >> 8u) & 0xffu);
    hello[at++] = 45u;
    hello[at++] = 2u;
    hello[at++] = 0u;
    hello[at++] = (unsigned char)((capabilities >> 16u) & 0xffu);
    hello[at++] = (unsigned char)((capabilities >> 24u) & 0xffu);
    hello[at++] = length;
    memor.set(&(MemoriaCfg){.dst = hello + at, .val = 0, .bytes = 10u});
    at += 10ULL;
    memor.cpy(&(MemoriaCfg){.dst = hello + at, .src = rest, .bytes = (embed_word)rest_size});
    at += rest_size;
    const unsigned long long plugin_size = CLI_UNITY_LENGTH(plugin);
    memor.cpy(&(MemoriaCfg){.dst = hello + at, .src = plugin, .bytes = (embed_word)plugin_size});
    at += plugin_size;
    if (ended)
    {
        hello[at++] = 0u;
    }
    sends(hello, at);
}

// the hello of a server that asks for caching_sha2_password, with 20 bytes of scramble
static void greets_caching(void)
{
    greets(CLI_MYSQL_PLUGIN_AUTH, 21u, "ijklmnopqrst\0", 13ULL, "caching_sha2_password", 1);
}

// the server's packet of `size` bytes, written as a C string
#define SENDS(text_) sends((const unsigned char *)(text_), EMBED_SIZEOF(text_) - 1u)

// the sign-in of `user` with `password` to `database`: what it returns
static int signed_in(const char *user, const char *password, const char *database)
{
    return cli_mysql_signed_in(&(CliMysqlFailurePasswordCtx){.mysql = &s_mysql,
                                                             .failure = &s_failure,
                                                             .password = password,
                                                             .host = "db",
                                                             .port = 3306u,
                                                             .user = user,
                                                             .database = database});
}

// whether the last packet that the server got holds `part`
static int last_holds(const char *part)
{
    const unsigned long long size = CLI_UNITY_LENGTH(part);
    for (unsigned long long at = 0ULL; (at + size) <= s_last_size; at += 1ULL)
    {
        if (memor.cmp(&(MemoriaCfg){.src = s_last + at, .other = part, .bytes = size}) == 0)
        {
            return 1;
        }
    }
    return 0;
}

// ---- the hello ----

void test_a_greeting_with_no_plugin_signs_in_with_the_native_password_and_names_the_database(void)
{
    greets(0u, 21u, "ijklmnopqrst\0", 13ULL, "", 0);
    SENDS("\x00");
    TEST_ASSERT_TRUE(signed_in("me", "secret", "shop"));
    TEST_ASSERT_EQUAL_STRING("8.0.36", s_mysql.version);
    TEST_ASSERT_EQUAL_UINT(7u, s_mysql.cancel.id);
    TEST_ASSERT_EQUAL_UINT(1u, s_sent);
    TEST_ASSERT_TRUE(last_holds("me"));
    TEST_ASSERT_TRUE(last_holds("shop"));
    TEST_ASSERT_TRUE(last_holds("mysql_native_password"));
}

void test_a_greeting_reads_its_scramble_of_each_length_and_its_plugin_with_its_end_or_none(void)
{
    // a length past 21, one whose rest passes 56 bytes, a rest past the hello, and a rest with no end of its own
    static const struct
    {
        unsigned char length;
        unsigned long long rest_size;
        const char *plugin;
        int ended;
    } s_kinds[5] = {{30u, 22ULL, "caching_sha2_password", 1},
                    {70u, 13ULL, "caching_sha2_password", 0},
                    {21u, 13ULL, "", 0},
                    {21u, 13ULL, "mysql_native_password", 0},
                    {0u, 13ULL, "caching_sha2_password", 1}};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        setUp();
        greets(CLI_MYSQL_PLUGIN_AUTH, s_kinds[at].length, "ijklmnopqrstuvwxyz0123", s_kinds[at].rest_size,
               s_kinds[at].plugin, s_kinds[at].ended);
        SENDS("\x00");
        TEST_ASSERT_TRUE_MESSAGE(signed_in("me", "secret", ""), s_failure.message);
    }
    // a length whose rest passes 56 bytes, with the hello long enough to hold it
    setUp();
    static char s_rest[64];
    memor.set(&(MemoriaCfg){.dst = s_rest, .val = 'r', .bytes = 62u});
    greets(CLI_MYSQL_PLUGIN_AUTH, 70u, s_rest, 62ULL, "caching_sha2_password", 1);
    SENDS("\x00");
    TEST_ASSERT_TRUE_MESSAGE(signed_in("me", "secret", ""), s_failure.message);
    // a hello that ends at its scramble's length, with no rest and no plugin
    setUp();
    greets(CLI_MYSQL_PLUGIN_AUTH, 21u, "", 0ULL, "", 0);
    SENDS("\x00");
    TEST_ASSERT_TRUE_MESSAGE(signed_in("me", "secret", ""), s_failure.message);
}

void test_a_greeting_that_is_an_error_no_protocol_10_or_cut_short_signs_nothing_in(void)
{
    SENDS("\xff\x15\x04#28000Access denied");
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    CLI_TEST_ASSERT_CONTAINS("Access denied", s_failure.message);
    setUp();
    SENDS("\x09old");
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    CLI_TEST_ASSERT_CONTAINS("db", s_failure.message);
    setUp();
    sends((const unsigned char *)"", 0ULL);
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    setUp();
    SENDS("\x0a"
          "8.0.36\0short");
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    TEST_ASSERT_EQUAL_STRING(command_line_message("mysql-sign.server-s-greeting-cut"), s_failure.message);
    setUp();
    SENDS("\x0a"
          "8.0.36");
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    // no hello at all
    setUp();
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
}

// ---- the answer and the server's replies ----

void test_an_answer_past_its_room_or_one_that_does_not_send_signs_nothing_in(void)
{
    static char s_user[NAME_MAX_LEN * 4u];
    memor.set(&(MemoriaCfg){.dst = s_user, .val = 'u', .bytes = EMBED_SIZEOF(s_user) - 1u});
    greets_caching();
    TEST_ASSERT_FALSE(signed_in(s_user, "secret", ""));
    TEST_ASSERT_EQUAL_STRING(command_line_message("mysql-sign.user-s-database-s"), s_failure.message);
    setUp();
    greets_caching();
    s_sends_left = 0u;
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    setUp();
    greets_caching();
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    TEST_ASSERT_EQUAL_STRING("no packet", s_failure.message);
}

void test_a_fast_sign_in_goes_on_to_its_ok_and_an_error_or_a_reply_of_no_kind_ends_it(void)
{
    greets_caching();
    SENDS("\x01\x03");
    SENDS("\x00");
    TEST_ASSERT_TRUE(signed_in("me", "secret", ""));
    setUp();
    greets_caching();
    SENDS("\xff\x15\x04#28000Access denied");
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    CLI_TEST_ASSERT_CONTAINS("Access denied", s_failure.message);
    setUp();
    greets_caching();
    SENDS("\x07");
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    TEST_ASSERT_EQUAL_STRING(command_line_message("mysql-sign.server-answered-sign-what"), s_failure.message);
    setUp();
    greets_caching();
    sends((const unsigned char *)"", 0ULL);
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
}

void test_a_full_sign_in_asks_for_the_servers_key_and_sends_the_password_sealed_by_it(void)
{
    greets_caching();
    SENDS("\x01\x04");
    SENDS("\x01-----BEGIN PUBLIC KEY-----\n...\n-----END PUBLIC KEY-----\n");
    SENDS("\x00");
    TEST_ASSERT_TRUE(signed_in("me", "secret", ""));
    TEST_ASSERT_EQUAL_UINT(3u, s_sent);
    TEST_ASSERT_EQUAL_HEX8(0x02u, s_sent_first[1]);
    TEST_ASSERT_EQUAL_UINT64(256ULL, s_last_size);
    TEST_ASSERT_TRUE(s_mysql.sealed);
    // a key that does not seal, a request of the key that does not send, and a key of one byte
    setUp();
    greets_caching();
    SENDS("\x01\x04");
    SENDS("\x01key");
    s_seals = 0;
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    CLI_TEST_ASSERT_CONTAINS("no RSA key", s_failure.message);
    setUp();
    greets_caching();
    SENDS("\x01\x04");
    s_sends_left = 1u;
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    setUp();
    greets_caching();
    SENDS("\x01");
    SENDS("\x00");
    TEST_ASSERT_TRUE(signed_in("me", "secret", ""));
    // a switch that gives no scramble leaves the password unmixed as it goes sealed
    setUp();
    greets_caching();
    SENDS("\xfe"
          "caching_sha2_password");
    SENDS("\x01\x04");
    SENDS("\x01key");
    SENDS("\x00");
    TEST_ASSERT_TRUE(signed_in("me", "secret", ""));
}

void test_a_switch_to_another_plugin_answers_as_that_plugin_requires(void)
{
    static const char *const s_plugins[3] = {"mysql_native_password", "caching_sha2_password", "mysql_clear_password"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        setUp();
        greets_caching();
        unsigned char change[128];
        VerbaLinea line = {(char *)change, EMBED_SIZEOF(change), 0ULL};
        mmgr_line_ch(&line, (char)0xfe);
        mmgr_line_put(&line, s_plugins[at]);
        mmgr_line_ch(&line, '\0');
        mmgr_line_put(&line, "ABCDEFGHIJKLMNOPQRST");
        mmgr_line_ch(&line, '\0');
        sends(change, line.at);
        SENDS("\x00");
        TEST_ASSERT_TRUE_MESSAGE(signed_in("me", "secret", ""), s_plugins[at]);
    }
    // the clear password goes as it is, with its end
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_last_size);
    TEST_ASSERT_TRUE(last_holds("secret"));
}

void test_a_switch_with_no_data_a_scramble_past_64_bytes_or_a_plugin_unknown_reads_what_it_can(void)
{
    // a switch with the plugin alone and no end, then one whose scramble runs past 64 bytes with no end
    greets_caching();
    SENDS("\xfe"
          "mysql_native_password");
    SENDS("\x00");
    TEST_ASSERT_TRUE(signed_in("me", "secret", ""));
    setUp();
    greets_caching();
    unsigned char change[128];
    change[0] = 0xfeu;
    memor.cpy(&(MemoriaCfg){.dst = change + 1, .src = "mysql_native_password", .bytes = 22u});
    memor.set(&(MemoriaCfg){.dst = change + 23, .val = 'x', .bytes = 80u});
    sends(change, 103ULL);
    SENDS("\x00");
    TEST_ASSERT_TRUE(signed_in("me", "secret", ""));
    setUp();
    greets_caching();
    SENDS("\xfe"
          "sha256_password\0"
          "ABCD");
    TEST_ASSERT_FALSE(signed_in("me", "secret", ""));
    CLI_TEST_ASSERT_CONTAINS("sha256_password", s_failure.message);
}

// ---- a connection ----

// a connection made: the link, or EMBED_NULL with the failure in s_failure
static CliMysql *connected(void)
{
    return cli_mysql_connect(&(CliMysqlHostCfg){.host = "db",
                                                .port = 3306u,
                                                .user = "me",
                                                .password = "secret",
                                                .database = "shop",
                                                .wait = 0x1ffffffffULL,
                                                .failure = &s_failure});
}

void test_a_connection_signs_in_and_closes_and_one_that_fails_gives_its_place_back(void)
{
    greets_caching();
    SENDS("\x00");
    CliMysql *const link = connected();
    TEST_ASSERT_NOT_NULL_MESSAGE(link, s_failure.message);
    TEST_ASSERT_EQUAL_STRING("db", link->cancel.host);
    cli_mysql_close(&(CliMysqlFailureSqlCfg){.mysql_out = link});
    TEST_ASSERT_EQUAL_UINT(1u, s_closed);
    TEST_ASSERT_EQUAL_HEX8(0x01u, s_sent_first[1]);
    // no route, no socket, and a sign-in that fails
    s_reaches = 0;
    TEST_ASSERT_NULL(connected());
    TEST_ASSERT_EQUAL_STRING("no route", s_failure.message);
    s_reaches = 1;
    s_connects = 0;
    TEST_ASSERT_NULL(connected());
    TEST_ASSERT_EQUAL_STRING("refused", s_failure.message);
    s_connects = 1;
    TEST_ASSERT_NULL(connected());
    TEST_ASSERT_EQUAL_UINT(2u, s_closed);
    // a short wait
    setUp();
    greets_caching();
    SENDS("\x00");
    CliMysql *const quick = cli_mysql_connect(&(CliMysqlHostCfg){.host = "db",
                                                                 .port = 3306u,
                                                                 .user = "me",
                                                                 .password = "",
                                                                 .database = "",
                                                                 .wait = 100ULL,
                                                                 .failure = &s_failure});
    TEST_ASSERT_NOT_NULL_MESSAGE(quick, s_failure.message);
    cli_mysql_close(&(CliMysqlFailureSqlCfg){.mysql_out = quick});
}

void test_a_connection_past_the_links_open_at_once_finds_no_place(void)
{
    CliMysql *links[CLI_MYSQL_LINKS];
    for (unsigned int at = 0u; at < CLI_MYSQL_LINKS; at += 1u)
    {
        s_script_count = 0u;
        s_script_at = 0u;
        greets_caching();
        SENDS("\x00");
        links[at] = connected();
        TEST_ASSERT_NOT_NULL_MESSAGE(links[at], s_failure.message);
    }
    TEST_ASSERT_NULL(connected());
    TEST_ASSERT_EQUAL_STRING(command_line_message("mysql-sign.impero-many-mysql-connections"), s_failure.message);
    for (unsigned int at = 0u; at < CLI_MYSQL_LINKS; at += 1u)
    {
        cli_mysql_close(&(CliMysqlFailureSqlCfg){.mysql_out = links[at]});
    }
}
