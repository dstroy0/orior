// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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
#include "ui/cli/src/comms/link.h"
#include "ui/cli/src/remote/remote_mode.h"
#include "ui/cli/src/remote/remote_programs.h"
#include "ui/cli/src/remote/remote_ssh.h"
#include "ui/cli/src/remote/remote_symbols.h"
#include "ui/cli/src/remote/remote_tree.h"
#include "ui/cli/src/remote/remote_views.h"
#include "ui/cli/src/servers/servers.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the client of the case on a far host
static CliRemoteSsh s_ssh;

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
            const unsigned int nibble = ((one >= '0') && (one <= '9')) ? (unsigned int)(one - '0')
                                                                     : (unsigned int)(one - 'a' + 10);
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
    unsigned char out[sizeof(s_text)];
    (void)hex_read("000000000000004a00000000", nonce);
    chacha20_xored(key, 1u, nonce, (const unsigned char *)s_text, out, sizeof(s_text) - 1u);
    hex_matched("6e2e359a2568f98041ba0728dd0d6981e97e7aec1d4360c20a27afccfd9fae0bf91b65c5524733ab8f593dabcd62b3571639d6"
                "24e65152ab8f530c359f0861d807ca0dbf500d6a6156a38e088a22b65e52bc514d16ccf806818ce91ab77937365af90bbf74a3"
                "5be6b40b8eedf2785e42874d",
                out, sizeof(s_text) - 1u);
    // the same key stream XORed again gives the text back
    chacha20_xored(key, 1u, nonce, out, out, sizeof(s_text) - 1u);
    TEST_ASSERT_EQUAL_MEMORY(s_text, out, sizeof(s_text) - 1u);
}

void test_poly1305_gives_the_tag_of_rfc_8439_and_of_a_long_message(void)
{
    unsigned char key[CHACHA20_KEY_BYTES];
    (void)hex_read("85d6be7857556d337f4452fe42d506a80103808afb0db2fd4abff6af4149f51b", key);
    unsigned char tag[POLY1305_TAG_BYTES];
    static const char s_message[] = "Cryptographic Forum Research Group";
    poly1305(key, (const unsigned char *)s_message, sizeof(s_message) - 1u, tag);
    hex_matched("a8061dc1305136c6c22b8baf0c0127a9", tag, POLY1305_TAG_BYTES);
    // 1000 bytes, the bytes 0 to 250 repeated, which cross many blocks and end on a part of one
    static unsigned char s_long[1000];
    for (unsigned int at = 0u; at < sizeof(s_long); at += 1u)
    {
        s_long[at] = (unsigned char)(at % 251u);
    }
    poly1305(key, s_long, sizeof(s_long), tag);
    hex_matched("9a13d5a6fb403f8a900089e8362f6172", tag, POLY1305_TAG_BYTES);
}

// The far host of the live cases, `user@host`, from ORIOR_REMOTE_TEST_HOST: its user into `user` and its host into
// `host`, each sized for 256. 1, or 0 where the variable names none
static int far_host_named(char *user, char *host)
{
    char named[512];
    if (platform_environment("ORIOR_REMOTE_TEST_HOST", named, sizeof(named)) == 0ULL)
    {
        return 0;
    }
    const char *const at = cellul.chr(&(CatenaFinitaCfg){.src = named, .cap = sizeof(named), .byte = '@'});
    TEST_ASSERT_NOT_NULL_MESSAGE(at, "ORIOR_REMOTE_TEST_HOST names user@host");
    // the user lies before the @, within the name
    const unsigned long long user_size = (unsigned long long)(at - named);
    memor.cpy(&(MemoriaCfg){.dst = user, .src = named, .bytes = user_size});
    user[user_size] = '\0';
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = host, .src = at + 1, .cap = 256u});
    return 1;
}

// The client on the far host begun with `command`, and stepped until the channel's data holds `wanted`, twenty seconds
// at most. The data that came, and why where the client failed, go into the failure
static void far_command_ran(const char *command, const char *wanted)
{
    char user[256];
    char host[256];
    if (!far_host_named(user, host))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_HOST names no far host");
    }
    char key_path[CLI_PATH_MAX_LEN];
    char known_path[CLI_PATH_MAX_LEN];
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_ssh.paths, CliRemoteSshCfg, .key_path_out = key_path,
                                .known_hosts_path_out = known_path));
    const int begun = EMBED_CALL(cli_remote_ssh.begun, CliRemoteSshCfg, .ssh = &s_ssh, .host = host, .port = 22u,
                                 .user = user, .command = command, .key_path = key_path,
                                 .known_hosts_path = known_path, .now_ms = cli_clock_milliseconds(),
                                 .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(begun, why);
    CliRemoteTransport transport;
    EMBED_CALL(cli_remote_ssh.transport, CliRemoteSshCfg, .ssh = &s_ssh, .transport_out = &transport);
    static char s_data[4096];
    unsigned long long data_size = 0ULL;
    const unsigned long long until = cli_clock_milliseconds() + 20000ULL;
    int found = 0;
    long long read = 0LL;
    while (!found && (read >= 0LL) && (s_ssh.state != CLI_SSH_FAILED) && (cli_clock_milliseconds() < until))
    {
        if (!EMBED_CALL(cli_remote_ssh.step, CliRemoteSshCfg, .ssh = &s_ssh, .now_ms = cli_clock_milliseconds()))
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 5u);
        }
        read = transport.read(transport.context, (unsigned char *)&s_data[data_size],
                              sizeof(s_data) - 1u - data_size);
        data_size += (read > 0LL) ? (unsigned long long)read : 0ULL;
        s_data[data_size] = '\0';
        found = cellul.find(&(CatenaFinitaCfg){.src = s_data, .cap = sizeof(s_data), .other = wanted,
                                               .other_cap = CLI_POOL_BYTES}) != NULL;
    }
    static char s_failure[2048];
    VerbaLinea failure = {s_failure, sizeof(s_failure), 0ULL};
    mmgr_line_put(&failure, "state ");
    mmgr_line_decimal(&failure, s_ssh.state, 1u);
    mmgr_line_put(&failure, ": ");
    mmgr_line_put(&failure, s_ssh.why);
    mmgr_line_put(&failure, "; data: ");
    mmgr_line_put(&failure, s_data);
    mmgr_line_put(&failure, "; errors: ");
    mmgr_line_put(&failure, s_ssh.errors);
    (void)mmgr_line_finish(&failure);
    EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &s_ssh);
    TEST_ASSERT_TRUE_MESSAGE(found, s_failure);
}

void test_the_client_signs_in_on_the_far_host_and_reads_what_its_command_writes(void)
{
    far_command_ran("echo orior_ssh_channel_open", "orior_ssh_channel_open");
}

// The near end of the link of the live case, and the first 8 bytes of each body that its echo sent back, in order
static CliRemoteLink s_link;
static unsigned long long s_echoed[64];
static unsigned int s_echo_count;

static void echo_taken(void *context, unsigned int channel, const unsigned char *bytes, unsigned long long size)
{
    (void)context;
    if ((channel != CLI_REMOTE_ECHO) || (size < 8ULL) || (s_echo_count >= 64u))
    {
        return;
    }
    unsigned long long value = 0ULL;
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        value |= (unsigned long long)bytes[at] << (8u * at);
    }
    s_echoed[s_echo_count] = value;
    s_echo_count += 1u;
}

// A new client on the far host that runs its serve, its channel given to the link once it is open
static void link_over_ssh(const char *user, const char *host, const char *command, unsigned long long rekey_bytes)
{
    char key_path[CLI_PATH_MAX_LEN];
    char known_path[CLI_PATH_MAX_LEN];
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_ssh.paths, CliRemoteSshCfg, .key_path_out = key_path,
                                .known_hosts_path_out = known_path));
    const int begun = EMBED_CALL(cli_remote_ssh.begun, CliRemoteSshCfg, .ssh = &s_ssh, .host = host, .port = 22u,
                                 .user = user, .command = command, .rekey_bytes = rekey_bytes, .key_path = key_path,
                                 .known_hosts_path = known_path, .now_ms = cli_clock_milliseconds(),
                                 .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(begun, why);
    CliRemoteTransport transport;
    EMBED_CALL(cli_remote_ssh.transport, CliRemoteSshCfg, .ssh = &s_ssh, .transport_out = &transport);
    EMBED_CALL(cli_remote.attached, CliRemoteCfg, .link = &s_link, .transport = &transport,
               .now_ms = cli_clock_milliseconds());
}

// the client and the link stepped until the echo gave back `count` bodies, thirty seconds at most
static void link_stepped_until(unsigned int count)
{
    const unsigned long long until = cli_clock_milliseconds() + 30000ULL;
    while ((s_echo_count < count) && (s_ssh.state != CLI_SSH_FAILED) && (cli_clock_milliseconds() < until))
    {
        const unsigned long long now_ms = cli_clock_milliseconds();
        const int ssh = EMBED_CALL(cli_remote_ssh.step, CliRemoteSshCfg, .ssh = &s_ssh, .now_ms = now_ms);
        const int link = EMBED_CALL(cli_remote.step, CliRemoteCfg, .link = &s_link, .now_ms = now_ms);
        if (!ssh && !link)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 2u);
        }
    }
    TEST_ASSERT_EQUAL_UINT_MESSAGE(count, s_echo_count, (s_ssh.why[0] != '\0') ? s_ssh.why : s_ssh.errors);
}

// a body of 4 KiB whose first 8 bytes hold `value`, sent on the echo
static void echo_sent(unsigned long long value)
{
    static unsigned char s_body[4096];
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        s_body[at] = (unsigned char)((value >> (8u * at)) & 0xFFULL);
    }
    char why[128];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = &s_link,
                                                         .channel = CLI_REMOTE_ECHO, .bytes = s_body,
                                                         .size = sizeof(s_body), .err_msg = &err_msg));
}

void test_the_link_runs_over_the_client_to_the_far_host_and_goes_on_over_a_new_connection(void)
{
    char user[256];
    char host[256];
    char imp[CLI_PATH_MAX_LEN];
    if (!far_host_named(user, host) || (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, sizeof(imp)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_HOST and ORIOR_REMOTE_TEST_IMP name no far host and its imp");
    }
    char command[CLI_PATH_MAX_LEN + 32u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve");
    (void)mmgr_line_finish(&line);
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    s_echo_count = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_link, .name = "remote_test_far_host",
                                .far = 0, .recv = echo_taken, .context = NULL, .err_msg = &err_msg));
    link_over_ssh(user, host, command, 0ULL);
    for (unsigned long long at = 0ULL; at < 20ULL; at += 1ULL)
    {
        echo_sent(at);
    }
    link_stepped_until(20u);
    // the connection ends, as the near end's network drops, and the far host keeps the session
    EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &s_ssh);
    EMBED_CALL(cli_remote.detached, CliRemoteCfg, .link = &s_link, .now_ms = cli_clock_milliseconds());
    for (unsigned long long at = 20ULL; at < 40ULL; at += 1ULL)
    {
        echo_sent(at);
    }
    link_over_ssh(user, host, command, 0ULL);
    link_stepped_until(40u);
    for (unsigned int at = 0u; at < 40u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT64(at, s_echoed[at]);
    }
    EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &s_ssh);
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_link);
}

void test_the_client_starts_new_exchanges_of_keys_and_the_link_goes_on_through_each(void)
{
    char user[256];
    char host[256];
    char imp[CLI_PATH_MAX_LEN];
    if (!far_host_named(user, host) || (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, sizeof(imp)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_HOST and ORIOR_REMOTE_TEST_IMP name no far host and its imp");
    }
    char command[CLI_PATH_MAX_LEN + 32u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve");
    (void)mmgr_line_finish(&line);
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    s_echo_count = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_link, .name = "remote_test_rekeys",
                                .far = 0, .recv = echo_taken, .context = NULL, .err_msg = &err_msg));
    // new keys after each 32 KiB, and so the 160 KiB of the bodies and their echoes cross many exchanges
    link_over_ssh(user, host, command, 32768ULL);
    for (unsigned long long at = 0ULL; at < 40ULL; at += 1ULL)
    {
        echo_sent(at);
    }
    link_stepped_until(40u);
    for (unsigned int at = 0u; at < 40u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT64(at, s_echoed[at]);
    }
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(4u, s_ssh.exchanges);
    EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &s_ssh);
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_link);
}

// the output of `spawned` read to its end into `out`, sized for `capacity`, ended by a 0: its count
static unsigned long long output_read(PlatformProgram *spawned, char *out, unsigned long long capacity)
{
    unsigned long long size = 0ULL;
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                       .pipe_handle = spawned->out, .piece = &out[size], .capacity = capacity - 1u - size);
        if (got == 0ULL)
        {
            break;
        }
        size += got;
    }
    out[size] = '\0';
    return size;
}

void test_in_the_remote_mode_a_program_runs_on_the_far_host_and_its_output_input_and_code_cross_the_link(void)
{
    char user[256];
    char host[256];
    char imp[CLI_PATH_MAX_LEN];
    if (!far_host_named(user, host) || (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, sizeof(imp)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_HOST and ORIOR_REMOTE_TEST_IMP name no far host and its imp");
    }
    char command[CLI_PATH_MAX_LEN + 32u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, imp);
    // the serve of a tree, which joins the host of that tree
    mmgr_line_put(&line, " sessions remote-serve remote_test_tree");
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int begun = EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = host, .user = user,
                                 .command = command, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(begun, why);
    // a program whose output and code come back over the link
    static char s_out[4096];
    const char *const shell[4] = {"sh", "-c", "uname -s; echo far_ran; exit 3", NULL};
    PlatformProgram spawned;
    err_msg.at = 0ULL;
    const PlatformStart shell_start = {.words = shell, .err_msg = &err_msg};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &shell_start,
                                .program = &spawned, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(cli_remote_program_is(&spawned));
    (void)output_read(&spawned, s_out, sizeof(s_out));
    TEST_ASSERT_EQUAL_INT64(3LL, EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = &spawned));
    EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = &spawned);
    CLI_TEST_ASSERT_CONTAINS("Linux\nfar_ran\n", s_out);
    // a program whose input goes out over the link and whose output comes back
    const char *const cat[2] = {"cat", NULL};
    const PlatformStart cat_start = {.words = cat, .input_piped = 1, .err_msg = &err_msg};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &cat_start,
                                .program = &spawned, .err_msg = &err_msg));
    static const char s_input[] = "the input crosses the link and comes back\n";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pipe_handle_internal.spawn_write, CliPipeHandleCtx, .pipe_handle = spawned.in,
                                .bytes = s_input, .size = sizeof(s_input) - 1u));
    EMBED_CALL(cli_remote_program_input_closed, CliRemoteProgramsCfg, .program = &spawned);
    (void)output_read(&spawned, s_out, sizeof(s_out));
    TEST_ASSERT_EQUAL_INT64(0LL, EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = &spawned));
    EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = &spawned);
    TEST_ASSERT_EQUAL_STRING(s_input, s_out);
    // a terminal of the far host, whose size the program reads there
    const char *const sized[4] = {"sh", "-c", "stty size; echo terminal_ran", NULL};
    const PlatformStart sized_start = {.words = sized, .err_msg = &err_msg};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &sized_start,
                                .terminal = 1, .cols = 80u, .rows = 24u, .program = &spawned, .err_msg = &err_msg));
    (void)output_read(&spawned, s_out, sizeof(s_out));
    TEST_ASSERT_EQUAL_INT64(0LL, EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = &spawned));
    EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = &spawned);
    CLI_TEST_ASSERT_CONTAINS("24 80", s_out);
    CLI_TEST_ASSERT_CONTAINS("terminal_ran", s_out);
    cli_remote_mode_ended();
}

// The remote mode begun over `way` to the container or the distribution `name`, its far end the imp at `imp` on the
// folder `folder`. A program there writes its system and a line, and ends with 5. Its output and its code must come
// back over the link that the way's program carries
static void way_program_crossed(unsigned int way, const char *name, const char *imp, const char *folder)
{
    char command[(2u * CLI_PATH_MAX_LEN) + 64u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, "mkdir -p ");
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, " && ");
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve ");
    mmgr_line_put(&line, folder);
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int begun = EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = name, .user = "", .command = command,
                                 .way = way, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(begun, why);
    static char s_out[4096];
    const char *const shell[4] = {"sh", "-c", "uname -s; echo container_ran; exit 5", NULL};
    PlatformProgram spawned;
    err_msg.at = 0ULL;
    const PlatformStart shell_start = {.words = shell, .err_msg = &err_msg};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &shell_start,
                                .program = &spawned, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(cli_remote_program_is(&spawned));
    (void)output_read(&spawned, s_out, sizeof(s_out));
    TEST_ASSERT_EQUAL_INT64(5LL, EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = &spawned));
    EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = &spawned);
    CLI_TEST_ASSERT_CONTAINS("Linux\ncontainer_ran\n", s_out);
    cli_remote_mode_ended();
}

void test_in_the_remote_mode_over_docker_a_program_runs_in_the_container_and_its_output_and_code_cross_the_link(void)
{
    char container[256];
    char imp[CLI_PATH_MAX_LEN];
    if ((platform_environment("ORIOR_REMOTE_TEST_DOCKER", container, sizeof(container)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_DOCKER_IMP", imp, sizeof(imp)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_DOCKER and ORIOR_REMOTE_TEST_DOCKER_IMP name no container and its imp");
    }
    way_program_crossed(CLI_LINK_DOCKER, container, imp, "/tmp/remote_docker_tree");
}

void test_in_the_remote_mode_over_wsl_a_program_runs_in_the_distribution_and_its_output_and_code_cross_the_link(void)
{
    char distribution[256];
    char imp[CLI_PATH_MAX_LEN];
    if ((platform_environment("ORIOR_REMOTE_TEST_WSL", distribution, sizeof(distribution)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_WSL_IMP", imp, sizeof(imp)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_WSL and ORIOR_REMOTE_TEST_WSL_IMP name no distribution and its imp");
    }
    way_program_crossed(CLI_LINK_WSL, distribution, imp, "/tmp/remote_wsl_tree");
}

// What a listing of the far tree passed on: how many children, and whether the folder and the file that it looks for
// came. Each must come as a folder or a file as it is
typedef struct
{
    unsigned int count;
    const char *folder;
    const char *file;
    int folder_seen;
    int file_seen;
} TreeSeen;

static void tree_child_seen(void *context, const char *name, const char *path, int folder)
{
    TreeSeen *const seen = context;
    (void)path;
    seen->count += 1u;
    seen->folder_seen = seen->folder_seen ||
                        (folder && cellul.eq(&(CatenaFinitaCfg){.src = name, .other = seen->folder, .cap = 256u}));
    seen->file_seen =
        seen->file_seen || (!folder && cellul.eq(&(CatenaFinitaCfg){.src = name, .other = seen->file, .cap = 256u}));
}

void test_in_the_remote_mode_the_far_tree_comes_whole_and_lists_each_folder(void)
{
    char user[256];
    char host[256];
    char imp[CLI_PATH_MAX_LEN];
    char tree[CLI_PATH_MAX_LEN];
    if (!far_host_named(user, host) || (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, sizeof(imp)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_TREE", tree, sizeof(tree)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_HOST, ORIOR_REMOTE_TEST_IMP and ORIOR_REMOTE_TEST_TREE name no far tree");
    }
    char command[(CLI_PATH_MAX_LEN * 2u) + 32u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve ");
    mmgr_line_put(&line, tree);
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int begun = EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = host, .user = user,
                                 .command = command, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(begun, why);
    // the tree comes once the far host lists it, a few seconds at most for a tree of this size
    TreeSeen top = {0u, "ui", "README.md", 0, 0};
    int listed = 0;
    for (unsigned int wait = 0u; !listed && (wait < 600u); wait += 1u)
    {
        listed = cli_remote_tree_children("", tree_child_seen, &top);
        if (!listed)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 50u);
        }
    }
    TEST_ASSERT_TRUE_MESSAGE(listed, "the far tree did not come");
    TEST_ASSERT_GREATER_THAN_UINT(2u, top.count);
    TEST_ASSERT_TRUE(top.folder_seen);
    TEST_ASSERT_TRUE(top.file_seen);
    TreeSeen ui = {0u, "cli", "README.md", 0, 0};
    TEST_ASSERT_TRUE(cli_remote_tree_children("ui", tree_child_seen, &ui));
    TEST_ASSERT_TRUE(ui.folder_seen);
    TEST_ASSERT_TRUE(ui.file_seen);
    cli_remote_mode_ended();
}

// What a shell line run on the far host wrote, into `out`, sized for `capacity`, with its exit code
static long long far_line_run(const char *line, char *out, unsigned long long capacity)
{
    const char *const shell[4] = {"sh", "-c", line, NULL};
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const PlatformStart start = {.words = shell, .err_msg = &err_msg};
    PlatformProgram spawned;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &start, .program = &spawned,
                                .err_msg = &err_msg));
    (void)output_read(&spawned, out, capacity);
    const long long code = EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = &spawned);
    EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = &spawned);
    return code;
}

// the text of a far file copied into the buffer that `context` names, with a 0 after it
static void far_text_copied(void *context, const char *bytes, unsigned long long size)
{
    char *const out = context;
    const unsigned long long retained = (size < 255ULL) ? size : 255ULL;
    memor.cpy(&(MemoriaCfg){.dst = out, .src = bytes, .bytes = retained});
    out[retained] = '\0';
}

void test_in_the_remote_mode_a_far_file_opens_here_and_each_keystroke_and_the_save_edit_it_there(void)
{
    char user[256];
    char host[256];
    char imp[CLI_PATH_MAX_LEN];
    char tree[CLI_PATH_MAX_LEN];
    if (!far_host_named(user, host) || (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, sizeof(imp)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_TREE", tree, sizeof(tree)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_HOST, ORIOR_REMOTE_TEST_IMP and ORIOR_REMOTE_TEST_TREE name no far tree");
    }
    char command[(CLI_PATH_MAX_LEN * 2u) + 32u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve ");
    mmgr_line_put(&line, tree);
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = host, .user = user,
                                        .command = command, .err_msg = &err_msg),
                             why);
    // a file of the far tree that the case makes, and takes away at its end
    char shell_line[CLI_PATH_MAX_LEN + 96u];
    VerbaLinea made = {shell_line, sizeof(shell_line), 0ULL};
    mmgr_line_put(&made, "printf 'one\\n' > ");
    mmgr_line_put(&made, tree);
    mmgr_line_put(&made, "/remote_views_case.txt");
    (void)mmgr_line_finish(&made);
    static char s_out[4096];
    TEST_ASSERT_EQUAL_INT64(0LL, far_line_run(shell_line, s_out, sizeof(s_out)));
    // the far file's text comes to the near end
    char text[256];
    text[0] = '\0';
    int answer = CLI_REMOTE_VIEW_WAITS;
    for (unsigned int wait = 0u; (answer == CLI_REMOTE_VIEW_WAITS) && (wait < 400u); wait += 1u)
    {
        err_msg.at = 0ULL;
        answer = cli_remote_view_text("remote_views_case.txt", far_text_copied, text, &err_msg);
        if (answer == CLI_REMOTE_VIEW_WAITS)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 25u);
        }
    }
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(CLI_REMOTE_VIEW_CAME, answer, why);
    TEST_ASSERT_EQUAL_STRING("one\n", text);
    // a keystroke goes to the far view, and the save writes the far file
    const CliViewInput typed = {.type = CLI_VIEW_TEXT, .text = "x", .length = 1ULL};
    cli_remote_view_input(CLI_VIEW_KEY_HEAD "remote_views_case.txt", &typed);
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE(cli_remote_view_save(CLI_VIEW_KEY_HEAD "remote_views_case.txt", &err_msg));
    VerbaLinea read = {shell_line, sizeof(shell_line), 0ULL};
    mmgr_line_put(&read, "cat ");
    mmgr_line_put(&read, tree);
    mmgr_line_put(&read, "/remote_views_case.txt");
    (void)mmgr_line_finish(&read);
    int edited = 0;
    for (unsigned int wait = 0u; !edited && (wait < 100u); wait += 1u)
    {
        (void)far_line_run(shell_line, s_out, sizeof(s_out));
        edited = cellul.eq(&(CatenaFinitaCfg){.src = s_out, .other = "xone\n", .cap = sizeof(s_out)});
        if (!edited)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 50u);
        }
    }
    TEST_ASSERT_EQUAL_STRING("xone\n", s_out);
    VerbaLinea gone = {shell_line, sizeof(shell_line), 0ULL};
    mmgr_line_put(&gone, "rm -f ");
    mmgr_line_put(&gone, tree);
    mmgr_line_put(&gone, "/remote_views_case.txt");
    (void)mmgr_line_finish(&gone);
    (void)far_line_run(shell_line, s_out, sizeof(s_out));
    cli_remote_mode_ended();
}

void test_in_the_remote_mode_the_far_server_of_a_far_file_reports_its_errors_to_the_near_problems(void)
{
    char user[256];
    char host[256];
    char imp[CLI_PATH_MAX_LEN];
    char tree[CLI_PATH_MAX_LEN];
    if (!far_host_named(user, host) || (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, sizeof(imp)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_TREE", tree, sizeof(tree)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_HOST, ORIOR_REMOTE_TEST_IMP and ORIOR_REMOTE_TEST_TREE name no far tree");
    }
    cli_servers_problems_begin(NULL);
    char command[(CLI_PATH_MAX_LEN * 2u) + 32u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve ");
    mmgr_line_put(&line, tree);
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = host, .user = user,
                                        .command = command, .err_msg = &err_msg),
                             why);
    // a C file of the far tree with a name that nothing declares, which clangd on the far host reports
    char shell_line[CLI_PATH_MAX_LEN + 128u];
    VerbaLinea made = {shell_line, sizeof(shell_line), 0ULL};
    mmgr_line_put(&made, "printf 'int main(void) { return undeclared_name; }\\n' > ");
    mmgr_line_put(&made, tree);
    mmgr_line_put(&made, "/remote_views_case.c");
    (void)mmgr_line_finish(&made);
    static char s_out[4096];
    TEST_ASSERT_EQUAL_INT64(0LL, far_line_run(shell_line, s_out, sizeof(s_out)));
    char text[256];
    int answer = CLI_REMOTE_VIEW_WAITS;
    for (unsigned int wait = 0u; (answer == CLI_REMOTE_VIEW_WAITS) && (wait < 400u); wait += 1u)
    {
        err_msg.at = 0ULL;
        answer = cli_remote_view_text("remote_views_case.c", far_text_copied, text, &err_msg);
        if (answer == CLI_REMOTE_VIEW_WAITS)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 25u);
        }
    }
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(CLI_REMOTE_VIEW_CAME, answer, why);
    // the far server's report comes to the problems of this end, a server's start and parse within half a minute
    unsigned int errors = 0u;
    for (unsigned int wait = 0u; (errors == 0u) && (wait < 300u); wait += 1u)
    {
        (void)cli_servers_problems_step();
        errors = cli_servers_problems_counts().errors;
        if (errors == 0u)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 100u);
        }
    }
    VerbaLinea gone = {shell_line, sizeof(shell_line), 0ULL};
    mmgr_line_put(&gone, "rm -f ");
    mmgr_line_put(&gone, tree);
    mmgr_line_put(&gone, "/remote_views_case.c");
    (void)mmgr_line_finish(&gone);
    (void)far_line_run(shell_line, s_out, sizeof(s_out));
    cli_remote_mode_ended();
    cli_servers_problems_end();
    TEST_ASSERT_GREATER_THAN_UINT_MESSAGE(0u, errors, "no error of the far server came to the near problems");
}

// What an ask of the far tree's declarations passed on: how many, and whether one lay in the file that it looks for
typedef struct
{
    unsigned int count;
    const char *file;
    int file_seen;
} DeclaredSeen;

static void declaration_seen(const CliEachFoundCfg *args)
{
    DeclaredSeen *const seen = args->context;
    seen->count += 1u;
    seen->file_seen = seen->file_seen || ((args->path != NULL) && cellul.has(&(CatenaFinitaCfg){
                                                                     .src = args->path,
                                                                     .cap = CLI_PATH_MAX_LEN,
                                                                     .other = seen->file}));
}

void test_in_the_remote_mode_the_far_tree_answers_an_ask_of_its_declarations(void)
{
    char user[256];
    char host[256];
    char imp[CLI_PATH_MAX_LEN];
    char tree[CLI_PATH_MAX_LEN];
    if (!far_host_named(user, host) || (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, sizeof(imp)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_TREE", tree, sizeof(tree)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_HOST, ORIOR_REMOTE_TEST_IMP and ORIOR_REMOTE_TEST_TREE name no far tree");
    }
    char command[(CLI_PATH_MAX_LEN * 2u) + 32u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve ");
    mmgr_line_put(&line, tree);
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = host, .user = user,
                                        .command = command, .err_msg = &err_msg),
                             why);
    // the far imp walks its tree as the first ask comes, which takes a while for a tree of this size
    DeclaredSeen seen = {0u, "remote_mode", 0};
    for (unsigned int wait = 0u; (seen.count == 0u) && (wait < 180u); wait += 1u)
    {
        (void)cli_remote_symbols_declarations(&(CliSymbolsQueryMaxCfg){
            .query = "cli_remote_mode_begun", .max = 8u, .each = declaration_seen, .context = &seen});
        if (seen.count == 0u)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 500u);
        }
    }
    cli_remote_mode_ended();
    TEST_ASSERT_GREATER_THAN_UINT_MESSAGE(0u, seen.count, "no declaration came from the far tree");
    TEST_ASSERT_TRUE(seen.file_seen);
}



