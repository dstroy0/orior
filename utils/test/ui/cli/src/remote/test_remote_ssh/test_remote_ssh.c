// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_remote_ssh.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/remote/remote_ssh.c
//
// A server of the test answers the client in this process. It runs its own hash of the exchange, its own keys and its
// own seal of each packet from the codecs. The hashed names of known_hosts come from ssh-keygen -H
#include "includes/codecs/chacha20/chacha20.h"
#include "includes/codecs/ed25519/ed25519.h"
#include "includes/codecs/ed25519/x25519.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/remote/remote_ssh.h"
#include "ui/cli/src/text/base64.h"
#include "ui/cli/src/text/digest.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the connection: whether it begins, what a test of its join gives, and the host and the port that it reached
static int s_tcp_begins;
static int s_joined;
static char s_tcp_host[64];
static unsigned int s_tcp_port;
// The bytes from the server to the client, and from the client to the server, each with its count and the count read
static unsigned char s_to[1u << 20u];
static unsigned long long s_to_size;
static unsigned long long s_to_taken;
static unsigned char s_from[1u << 20u];
static unsigned long long s_from_size;
static unsigned long long s_from_taken;
// whether a read or a write meets the end of the connection, the most bytes that a write takes, and the closes
static int s_read_ended;
static int s_write_ended;
static unsigned long long s_write_room;
static unsigned int s_closes;

static int tcp_begun_given(const char *host, unsigned int port, unsigned long long *stream)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_tcp_host, .src = host, .cap = EMBED_SIZEOF(s_tcp_host)});
    s_tcp_port = port;
    *stream = 9ULL;
    return s_tcp_begins;
}

static int tcp_joined_given(unsigned long long stream)
{
    (void)stream;
    return s_joined;
}

static long long stream_read_given(unsigned long long stream, void *bytes, unsigned long long capacity)
{
    (void)stream;
    if (s_read_ended)
    {
        return -1LL;
    }
    const unsigned long long waiting = s_to_size - s_to_taken;
    const unsigned long long count = (waiting < capacity) ? waiting : capacity;
    memor.cpy(&(MemoriaCfg){.dst = bytes, .src = &s_to[s_to_taken], .bytes = count});
    s_to_taken += count;
    return (long long)count;
}

static long long stream_written_given(unsigned long long stream, const void *bytes, unsigned long long size)
{
    (void)stream;
    if (s_write_ended)
    {
        return -1LL;
    }
    const unsigned long long count = (size < s_write_room) ? size : s_write_room;
    memor.cpy(&(MemoriaCfg){.dst = &s_from[s_from_size], .src = bytes, .bytes = count});
    s_from_size += count;
    return (long long)count;
}

static void stream_closed_given(unsigned long long stream)
{
    (void)stream;
    s_closes += 1u;
}

// The reader's key at the path "id" and known_hosts at any other path. Whether the system gives their sizes and reads
// them, the bytes that it adds to the size, and whether it reads known_hosts
static char s_key_text[8192];
static char s_known_text[4096];
static int s_sizes_given;
static int s_files_read;
static int s_known_unread;
static unsigned long long s_size_extra;

static const char *file_text(const char *path)
{
    return (path[0] == 'i') ? s_key_text : s_known_text;
}

static int file_size_given(const char *path, unsigned long long *bytes)
{
    *bytes = cellul.len(&(CatenaFinitaCfg){.src = file_text(path), .cap = EMBED_SIZEOF(s_key_text)}) + s_size_extra;
    return s_sizes_given;
}

static int file_read_given(const char *path, void *out, unsigned long long capacity, unsigned long long *bytes)
{
    const char *const text = file_text(path);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = EMBED_SIZEOF(s_key_text)});
    const unsigned long long count = (length < capacity) ? length : capacity;
    memor.cpy(&(MemoriaCfg){.dst = out, .src = text, .bytes = count});
    *bytes = count;
    return s_files_read && !((path[0] != 'i') && s_known_unread);
}

// the values of HOME and USERPROFILE, EMBED_NULL where the system has none
static const char *s_home;
static const char *s_profile;

static unsigned long long environment_given(const char *name, char *out, unsigned long long capacity)
{
    const char *const value = (name[0] == 'H') ? s_home : s_profile;
    const unsigned long long length =
        (value != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = value, .cap = capacity}) : 0ULL;
    out[0] = '\0';
    if ((value == EMBED_NULL) || (length >= capacity))
    {
        return 0ULL;
    }
    memor.cpy(&(MemoriaCfg){.dst = out, .src = value, .bytes = length + 1ULL});
    return length;
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? EMBED_NULL
                                                                : pool_guard()->temporary_buf_alloc(size, owner);
}

// whether each stand-in below reads the tree's own part, for the cases of the first suite test_ssh. A macro's own
// name in its body stays the tree's
static int s_tree_own;

// the source compiled here, with the test's connection, files, environment and guard
#define g_platform_guard s_test_guard
#define platform_tcp_begun (s_tree_own ? platform_tcp_begun : tcp_begun_given)
#define platform_tcp_joined (s_tree_own ? platform_tcp_joined : tcp_joined_given)
#define platform_stream_read (s_tree_own ? platform_stream_read : stream_read_given)
#define platform_stream_written (s_tree_own ? platform_stream_written : stream_written_given)
#define platform_stream_closed (s_tree_own ? platform_stream_closed : stream_closed_given)
#define platform_file_size (s_tree_own ? platform_file_size : file_size_given)
#define platform_file_read (s_tree_own ? platform_file_read : file_read_given)
#define platform_environment (s_tree_own ? platform_environment : environment_given)
#include "includes/develop/servers/servers.h"
#include "ui/cli/src/comms/link.h"
#include "ui/cli/src/remote/remote_mode.h"
#include "ui/cli/src/remote/remote_programs.h"
#include "ui/cli/src/remote/remote_ssh.c"
#include "ui/cli/src/remote/remote_symbols.h"
#include "ui/cli/src/remote/remote_tree.h"
#include "ui/cli/src/remote/remote_views.h"
#undef g_platform_guard
#undef platform_tcp_begun
#undef platform_tcp_joined
#undef platform_stream_read
#undef platform_stream_written
#undef platform_stream_closed
#undef platform_file_size
#undef platform_file_read
#undef platform_environment

// the client of each case, the host that it reaches, and what its calls say of why they failed
static CliRemoteSsh s_ssh;
static const char *s_host;
static unsigned int s_port;
static unsigned long long s_rekey;
static unsigned long long s_now;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

// the seeds and the public keys of the reader and of the far host
static unsigned char s_reader_seed[32];
static unsigned char s_reader_public[32];
static unsigned char s_host_seed[32];
static unsigned char s_host_public[32];

// ---- the server of the test ----

// The server's version, and the kinds of the messages that the client sent it, each a number after a space
#define TEST_SERVER_VERSION "SSH-2.0-test"
static char s_client_kinds[512];

// The algorithms that the server offers: its exchanges of keys, its host keys, and its ciphers of each way
static const char *s_offer_kex;
static const char *s_offer_host_key;
static const char *s_offer_cipher_out;
static const char *s_offer_cipher_in;

// The shape of the server's reply of an exchange: what it holds of the host key, the key of the exchange and the
// signature. Each field as the case gives it
typedef struct
{
    const char *host_type;
    unsigned long long host_key_size;
    int host_key_cut;
    unsigned long long public_size;
    int public_zero;
    const char *signature_type;
    unsigned long long signature_size;
    int signature_cut;
    int blob_cut;
    int signature_flipped;
} ReplyShape;

static const ReplyShape s_reply_whole = {"ssh-ed25519", 32ULL, 0, 32ULL, 0, "ssh-ed25519", 64ULL, 0, 0, 0};
static ReplyShape s_reply;

// What the server does: whether it offers once the client offers, answers an exchange, and sends its NEWKEYS. Then
// the kinds of its answers to the service, the sign-in, the channel and the command, 0 for none
static int s_server_offers;
static int s_server_replies;
static int s_server_newkeys;
static unsigned int s_service_answer;
static unsigned int s_sign_in_answer;
static unsigned int s_channel_answer;
static unsigned int s_command_answer;
// the window and the most bytes of a packet that the server's channel takes
static unsigned long long s_far_window;
static unsigned long long s_far_packet;

// What the server read: the reader, its signature, the command, the channel's data and the windows given back
static char s_user_seen[64];
static int s_signature_good;
static char s_command_seen[512];
static unsigned char s_data_seen[1u << 18u];
static unsigned long long s_data_seen_size;
static unsigned long long s_window_seen;

// The server's state: its keys of each way and the next ones, the session's name, and its seals and counts. Then its
// version line read, its offer, and both offers and the client's version of the exchange
static struct
{
    unsigned char key_in[64];
    unsigned char key_out[64];
    unsigned char next_in[64];
    unsigned char session[32];
    int named;
    int sealed_in;
    int sealed_out;
    unsigned int number_in;
    unsigned int number_out;
    unsigned int exchanges;
    int versioned;
    int offered;
    char client_version[64];
    unsigned char client_offer[1024];
    unsigned long long client_offer_size;
    unsigned char server_offer[1024];
    unsigned long long server_offer_size;
} s_server;

// `value` put as four bytes at `at`, the high byte first
static void four_put(unsigned char *at, unsigned long long value)
{
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        at[byte] = (unsigned char)((value >> (8u * (3u - byte))) & 0xFFULL);
    }
}

// the nonce of the packet numbered `number`
static void server_nonce(unsigned int number, unsigned char nonce[CHACHA20_NONCE_BYTES])
{
    memor.set(&(MemoriaCfg){.dst = nonce, .val = 0, .bytes = CHACHA20_NONCE_BYTES});
    four_put(&nonce[8], number);
}

// `size` bytes of `bytes` put for the client to read
static void raw_sent(const void *bytes, unsigned long long size)
{
    if (s_to_taken == s_to_size)
    {
        s_to_taken = 0ULL;
        s_to_size = 0ULL;
    }
    memor.cpy(&(MemoriaCfg){.dst = &s_to[s_to_size], .src = bytes, .bytes = size});
    s_to_size += size;
}

// The payload sent to the client as one packet: plain before the server's NEWKEYS, and sealed after it
static void server_sent(const unsigned char *payload, unsigned long long size)
{
    static unsigned char packet[40000];
    const unsigned long long counted = s_server.sealed_out ? 0ULL : 4ULL;
    unsigned long long padding = 8ULL - ((counted + 1ULL + size) % 8ULL);
    padding += (padding < 4ULL) ? 8ULL : 0ULL;
    const unsigned long long length = 1ULL + size + padding;
    four_put(packet, length);
    packet[4] = (unsigned char)padding;
    memor.cpy(&(MemoriaCfg){.dst = &packet[5], .src = payload, .bytes = size});
    memor.set(&(MemoriaCfg){.dst = &packet[5ULL + size], .val = 0, .bytes = padding});
    unsigned long long total = 4ULL + length;
    if (s_server.sealed_out)
    {
        unsigned char nonce[CHACHA20_NONCE_BYTES];
        server_nonce(s_server.number_out, nonce);
        chacha20_xored(&s_server.key_out[32], 0u, nonce, packet, packet, 4ULL);
        unsigned char block[CHACHA20_BLOCK_BYTES];
        chacha20_block(s_server.key_out, 0u, nonce, block);
        chacha20_xored(s_server.key_out, 1u, nonce, &packet[4], &packet[4], length);
        poly1305(block, packet, total, &packet[total]);
        total += POLY1305_TAG_BYTES;
    }
    raw_sent(packet, total);
    s_server.number_out += 1u;
}

// the message of `kind` with the `size` bytes of `rest` sent to the client
static void server_message(unsigned int kind, const void *rest, unsigned long long size)
{
    unsigned char payload[4096];
    payload[0] = (unsigned char)kind;
    memor.cpy(&(MemoriaCfg){.dst = &payload[1], .src = rest, .bytes = size});
    server_sent(payload, 1ULL + size);
}

// The next whole packet from the client read, its payload into `payload` and its count into `size`: 1, or 0 where none
// waits whole. A sealed packet's tag must hold
static int server_taken(unsigned char *payload, unsigned long long *size)
{
    static unsigned char body[40000];
    const unsigned long long waiting = s_from_size - s_from_taken;
    if (waiting < 4ULL)
    {
        return 0;
    }
    unsigned char *const packet = &s_from[s_from_taken];
    unsigned char nonce[CHACHA20_NONCE_BYTES];
    server_nonce(s_server.number_in, nonce);
    unsigned char head[4];
    memor.cpy(&(MemoriaCfg){.dst = head, .src = packet, .bytes = 4u});
    if (s_server.sealed_in)
    {
        chacha20_xored(&s_server.key_in[32], 0u, nonce, head, head, 4ULL);
    }
    const unsigned long long length = ((unsigned long long)head[0] << 24u) | ((unsigned long long)head[1] << 16u) |
                                      ((unsigned long long)head[2] << 8u) | (unsigned long long)head[3];
    const unsigned long long total = 4ULL + length + (s_server.sealed_in ? POLY1305_TAG_BYTES : 0ULL);
    if (waiting < total)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = body, .src = &packet[4], .bytes = length});
    if (s_server.sealed_in)
    {
        unsigned char block[CHACHA20_BLOCK_BYTES];
        chacha20_block(s_server.key_in, 0u, nonce, block);
        unsigned char tag[POLY1305_TAG_BYTES];
        poly1305(block, packet, 4ULL + length, tag);
        TEST_ASSERT_EQUAL_MEMORY(tag, &packet[4ULL + length], POLY1305_TAG_BYTES);
        chacha20_xored(s_server.key_in, 1u, nonce, body, body, length);
    }
    *size = length - body[0] - 1ULL;
    memor.cpy(&(MemoriaCfg){.dst = payload, .src = &body[1], .bytes = *size});
    s_from_taken += total;
    s_server.number_in += 1u;
    return 1;
}

// the server's offer of its algorithms sent and kept
static void server_offer_sent(void)
{
    SshWriter writer = {s_server.server_offer, EMBED_SIZEOF(s_server.server_offer), 0ULL, 0};
    ssh_put_byte(&writer, SSH_KEXINIT);
    static const unsigned char cookie[16] = {0};
    ssh_put(&writer, cookie, EMBED_SIZEOF(cookie));
    ssh_put_text(&writer, s_offer_kex);
    ssh_put_text(&writer, s_offer_host_key);
    ssh_put_text(&writer, s_offer_cipher_out);
    ssh_put_text(&writer, s_offer_cipher_in);
    ssh_put_text(&writer, SSH_MAC);
    ssh_put_text(&writer, SSH_MAC);
    ssh_put_text(&writer, "none");
    ssh_put_text(&writer, "none");
    ssh_put_text(&writer, "");
    ssh_put_text(&writer, "");
    ssh_put_byte(&writer, 0u);
    ssh_put_number(&writer, 0ULL);
    s_server.server_offer_size = writer.at;
    server_sent(s_server.server_offer, writer.at);
    s_server.offered = 1;
}

// a string's count and bytes taken by the hash `sha`
static void server_hashed(CliSha256 *sha, const void *bytes, unsigned long long size)
{
    unsigned char count[4];
    four_put(count, size);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = sha, .bytes = count, .size = 4ULL);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = sha, .bytes = bytes, .size = size);
}

// the 32 bytes of `big` as an mpint into `out`: their count
static unsigned long long server_mpint(const unsigned char big[32], unsigned char out[40])
{
    unsigned int first = 0u;
    while ((first < 32u) && (big[first] == 0u))
    {
        first += 1u;
    }
    const unsigned int high = ((first < 32u) && ((big[first] & 0x80u) != 0u)) ? 1u : 0u;
    four_put(out, (32u - first) + high);
    out[4] = 0u;
    memor.cpy(&(MemoriaCfg){.dst = &out[4u + high], .src = &big[first], .bytes = 32u - first});
    return 4ULL + high + (32u - first);
}

// the key of `letter` from the mpint `secret` of `size` bytes and the hash `exchange`, 64 bytes into `key`
static void server_key(const unsigned char *secret, unsigned long long size, const unsigned char exchange[32],
                       char letter, unsigned char key[64])
{
    CliSha256 sha;
    EMBED_CALL(cli_digest.sha256_begin, CliDigestCfg, .sha = &sha);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = secret, .size = size);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = exchange, .size = 32ULL);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = &letter, .size = 1ULL);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = s_server.session, .size = 32ULL);
    EMBED_CALL(cli_digest.sha256_end, CliDigestCfg, .sha = &sha, .digest = key);
    EMBED_CALL(cli_digest.sha256_begin, CliDigestCfg, .sha = &sha);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = secret, .size = size);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = exchange, .size = 32ULL);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = key, .size = 32ULL);
    EMBED_CALL(cli_digest.sha256_end, CliDigestCfg, .sha = &sha, .digest = &key[32]);
}

// The server's reply to the client's key of the exchange `init`, of `size` bytes, in the shape `s_reply`. Then its
// NEWKEYS, where it sends one, and the keys of each way
static void server_reply_sent(const unsigned char *init, unsigned long long size)
{
    SshReader reader = {init, size, 1ULL, 0};
    const unsigned char *client_public = EMBED_NULL;
    unsigned long long client_public_size = 0ULL;
    ssh_get_string(&reader, &client_public, &client_public_size);
    TEST_ASSERT_EQUAL_UINT64(32ULL, client_public_size);
    unsigned char secret[32];
    memor.set(&(MemoriaCfg){.dst = secret, .val = 0x42, .bytes = EMBED_SIZEOF(secret)});
    secret[1] = (unsigned char)s_server.exchanges;
    unsigned char server_public[32];
    x25519_public_of(server_public, secret);
    if (s_reply.public_zero)
    {
        memor.set(&(MemoriaCfg){.dst = server_public, .val = 0, .bytes = EMBED_SIZEOF(server_public)});
    }
    unsigned char shared[32];
    x25519(shared, secret, client_public);
    unsigned char host_blob[128];
    SshWriter host = {host_blob, EMBED_SIZEOF(host_blob), 0ULL, 0};
    ssh_put_text(&host, s_reply.host_type);
    if (!s_reply.host_key_cut)
    {
        ssh_put_string(&host, s_host_public, s_reply.host_key_size);
    }
    unsigned char mpint[40];
    const unsigned long long mpint_size = server_mpint(shared, mpint);
    CliSha256 sha;
    EMBED_CALL(cli_digest.sha256_begin, CliDigestCfg, .sha = &sha);
    server_hashed(&sha, s_server.client_version,
                  cellul.len(&(CatenaFinitaCfg){.src = s_server.client_version, .cap = 64u}));
    server_hashed(&sha, TEST_SERVER_VERSION, EMBED_SIZEOF(TEST_SERVER_VERSION) - 1u);
    server_hashed(&sha, s_server.client_offer, s_server.client_offer_size);
    server_hashed(&sha, s_server.server_offer, s_server.server_offer_size);
    server_hashed(&sha, host_blob, host.at);
    server_hashed(&sha, client_public, 32ULL);
    server_hashed(&sha, server_public, 32ULL);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = mpint, .size = mpint_size);
    unsigned char exchange[32];
    EMBED_CALL(cli_digest.sha256_end, CliDigestCfg, .sha = &sha, .digest = exchange);
    if (!s_server.named)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_server.session, .src = exchange, .bytes = 32u});
        s_server.named = 1;
    }
    unsigned char signature[ED25519_SIGNATURE_BYTES];
    ed25519_signed(s_host_seed, s_host_public, exchange, 32u, signature);
    signature[0] ^= (unsigned char)(s_reply.signature_flipped ? 1u : 0u);
    unsigned char signature_blob[128];
    SshWriter signed_writer = {signature_blob, EMBED_SIZEOF(signature_blob), 0ULL, 0};
    ssh_put_text(&signed_writer, s_reply.signature_type);
    if (!s_reply.signature_cut)
    {
        ssh_put_string(&signed_writer, signature, s_reply.signature_size);
    }
    unsigned char reply[512];
    SshWriter writer = {reply, EMBED_SIZEOF(reply), 0ULL, 0};
    ssh_put_byte(&writer, SSH_KEX_ECDH_REPLY);
    ssh_put_string(&writer, host_blob, host.at);
    ssh_put_string(&writer, server_public, s_reply.public_size);
    if (!s_reply.blob_cut)
    {
        ssh_put_string(&writer, signature_blob, signed_writer.at);
    }
    server_sent(reply, writer.at);
    unsigned char next_out[64];
    server_key(mpint, mpint_size, exchange, 'C', s_server.next_in);
    server_key(mpint, mpint_size, exchange, 'D', next_out);
    s_server.exchanges += 1u;
    if (s_server_newkeys)
    {
        server_message(SSH_NEWKEYS, EMBED_NULL, 0ULL);
        memor.cpy(&(MemoriaCfg){.dst = s_server.key_out, .src = next_out, .bytes = EMBED_SIZEOF(next_out)});
        s_server.sealed_out = 1;
    }
}

// the sign-in of the client read: its reader, and whether its signature holds over the session's name and the request
static void server_sign_in_read(const unsigned char *payload, unsigned long long size)
{
    SshReader reader = {payload, size, 1ULL, 0};
    const unsigned char *field = EMBED_NULL;
    unsigned long long field_size = 0ULL;
    ssh_get_string(&reader, &field, &field_size);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_user_seen, .src = "", .cap = EMBED_SIZEOF(s_user_seen)});
    memor.cpy(&(MemoriaCfg){.dst = s_user_seen, .src = field, .bytes = (field_size < 63ULL) ? field_size : 63ULL});
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        ssh_get_string(&reader, &field, &field_size);
    }
    (void)ssh_get_byte(&reader);
    ssh_get_string(&reader, &field, &field_size);
    ssh_get_string(&reader, &field, &field_size);
    const unsigned long long signed_end = reader.at;
    const unsigned char *blob = EMBED_NULL;
    unsigned long long blob_size = 0ULL;
    ssh_get_string(&reader, &blob, &blob_size);
    SshReader inner = {blob, blob_size, 0ULL, 0};
    ssh_get_string(&inner, &field, &field_size);
    const unsigned char *signature = EMBED_NULL;
    unsigned long long signature_size = 0ULL;
    ssh_get_string(&inner, &signature, &signature_size);
    unsigned char data[1200];
    SshWriter writer = {data, EMBED_SIZEOF(data), 0ULL, 0};
    ssh_put_string(&writer, s_server.session, 32ULL);
    ssh_put(&writer, payload, signed_end);
    s_signature_good = !reader.bad && !inner.bad && (signature_size == 64ULL) &&
                       ed25519_verify(s_reader_public, data, writer.at, signature);
}

// one turn of the server: the client's version line, then each whole packet of the client answered
static void server_turn(void)
{
    if (!s_server.versioned)
    {
        const void *const end =
            memor.chr(&(MemoriaCfg){.src = &s_from[s_from_taken], .val = '\n', .bytes = s_from_size - s_from_taken});
        if (end == EMBED_NULL)
        {
            return;
        }
        const unsigned long long line = (unsigned long long)((const unsigned char *)end - &s_from[s_from_taken]);
        memor.cpy(&(MemoriaCfg){.dst = s_server.client_version, .src = &s_from[s_from_taken], .bytes = line - 1ULL});
        s_server.client_version[line - 1ULL] = '\0';
        s_from_taken += line + 1ULL;
        s_server.versioned = 1;
    }
    static unsigned char payload[40000];
    unsigned long long size = 0ULL;
    while (server_taken(payload, &size))
    {
        char kind_text[8];
        VerbaLinea kind_line = {kind_text, EMBED_SIZEOF(kind_text), 0ULL};
        mmgr_line_ch(&kind_line, ' ');
        mmgr_line_decimal(&kind_line, payload[0], 1u);
        (void)mmgr_line_finish(&kind_line);
        VerbaLinea kinds = {s_client_kinds, EMBED_SIZEOF(s_client_kinds),
                            cellul.len(&(CatenaFinitaCfg){.src = s_client_kinds, .cap = EMBED_SIZEOF(s_client_kinds)})};
        mmgr_line_put(&kinds, kind_text);
        (void)mmgr_line_finish(&kinds);
        SshReader reader = {payload, size, 1ULL, 0};
        const unsigned char *field = EMBED_NULL;
        unsigned long long field_size = 0ULL;
        unsigned char rest[32];
        if (payload[0] == SSH_KEXINIT)
        {
            memor.cpy(&(MemoriaCfg){.dst = s_server.client_offer, .src = payload, .bytes = size});
            s_server.client_offer_size = size;
            if (s_server_offers && !s_server.offered)
            {
                server_offer_sent();
            }
        }
        else if ((payload[0] == SSH_KEX_ECDH_INIT) && s_server_replies)
        {
            server_reply_sent(payload, size);
        }
        else if (payload[0] == SSH_NEWKEYS)
        {
            memor.cpy(&(MemoriaCfg){.dst = s_server.key_in, .src = s_server.next_in, .bytes = 64u});
            s_server.sealed_in = 1;
            s_server.offered = 0;
        }
        else if ((payload[0] == SSH_SERVICE_REQUEST) && (s_service_answer != 0u))
        {
            server_message(s_service_answer, EMBED_NULL, 0ULL);
        }
        else if ((payload[0] == SSH_USERAUTH_REQUEST) && (s_sign_in_answer != 0u))
        {
            server_sign_in_read(payload, size);
            server_message(s_sign_in_answer, EMBED_NULL, 0ULL);
        }
        else if ((payload[0] == SSH_CHANNEL_OPEN) && (s_channel_answer != 0u))
        {
            // the client's channel 0, the server's channel 7, its window and its most bytes of a packet
            four_put(rest, 0ULL);
            four_put(&rest[4], 7ULL);
            four_put(&rest[8], s_far_window);
            four_put(&rest[12], s_far_packet);
            server_message(s_channel_answer, rest, 16ULL);
        }
        else if (payload[0] == SSH_CHANNEL_REQUEST)
        {
            TEST_ASSERT_EQUAL_UINT64(7ULL, ssh_get_number(&reader));
            ssh_get_string(&reader, &field, &field_size);
            (void)ssh_get_byte(&reader);
            ssh_get_string(&reader, &field, &field_size);
            memor.cpy(&(MemoriaCfg){.dst = s_command_seen, .src = field, .bytes = field_size});
            s_command_seen[field_size] = '\0';
            four_put(rest, 0ULL);
            if (s_command_answer != 0u)
            {
                server_message(s_command_answer, rest, 4ULL);
            }
        }
        else if (payload[0] == SSH_CHANNEL_DATA)
        {
            TEST_ASSERT_EQUAL_UINT64(7ULL, ssh_get_number(&reader));
            ssh_get_string(&reader, &field, &field_size);
            memor.cpy(&(MemoriaCfg){.dst = &s_data_seen[s_data_seen_size], .src = field, .bytes = field_size});
            s_data_seen_size += field_size;
        }
        else if (payload[0] == SSH_CHANNEL_WINDOW_ADJUST)
        {
            TEST_ASSERT_EQUAL_UINT64(7ULL, ssh_get_number(&reader));
            s_window_seen += ssh_get_number(&reader);
        }
    }
    if (s_from_taken == s_from_size)
    {
        s_from_taken = 0ULL;
        s_from_size = 0ULL;
    }
}

// ---- the files of the case ----

// The shape of the reader's key file: each field as the case gives it. A cut takes bytes off the end of the key's
// bytes, and an inner cut stops its secret part before its private key
typedef struct
{
    const char *magic;
    const char *cipher;
    unsigned long long keys;
    unsigned long long check_again;
    const char *type;
    unsigned long long public_size;
    unsigned long long private_size;
    unsigned long long cut;
    int inner_cut;
} KeyShape;

static const KeyShape s_key_whole = {"openssh-key-v1", "none", 1ULL, 0ULL, "ssh-ed25519", 32ULL, 64ULL, 0ULL, 0};

// the bytes of a key of `shape` into `blob`: their count
static unsigned long long key_blob(const KeyShape *shape, unsigned char *blob)
{
    SshWriter writer = {blob, 2048ULL, 0ULL, 0};
    // the magic with its 0
    ssh_put(&writer, shape->magic, 15ULL);
    ssh_put_text(&writer, shape->cipher);
    ssh_put_text(&writer, "none");
    ssh_put_text(&writer, "");
    ssh_put_number(&writer, shape->keys);
    unsigned char public_blob[64];
    SshWriter public_writer = {public_blob, EMBED_SIZEOF(public_blob), 0ULL, 0};
    ssh_put_text(&public_writer, SSH_HOST_KEY);
    ssh_put_string(&public_writer, s_reader_public, 32ULL);
    ssh_put_string(&writer, public_blob, public_writer.at);
    unsigned char secret[256];
    SshWriter inner = {secret, EMBED_SIZEOF(secret), 0ULL, 0};
    ssh_put_number(&inner, 0x1234ULL);
    ssh_put_number(&inner, 0x1234ULL + shape->check_again);
    ssh_put_text(&inner, shape->type);
    ssh_put_string(&inner, s_reader_public, shape->public_size);
    if (!shape->inner_cut)
    {
        unsigned char private_key[64];
        memor.cpy(&(MemoriaCfg){.dst = private_key, .src = s_reader_seed, .bytes = 32u});
        memor.cpy(&(MemoriaCfg){.dst = &private_key[32], .src = s_reader_public, .bytes = 32u});
        ssh_put_string(&inner, private_key, shape->private_size);
        ssh_put_text(&inner, "t");
    }
    ssh_put_string(&writer, secret, inner.at);
    return writer.at - shape->cut;
}

// the reader's key file written in the frame of OpenSSH, its bytes of `shape`
static void key_written(const KeyShape *shape)
{
    unsigned char blob[2048];
    const unsigned long long size = key_blob(shape, blob);
    VerbaLinea line = {s_key_text, EMBED_SIZEOF(s_key_text), 0ULL};
    mmgr_line_put(&line, "-----BEGIN OPENSSH PRIVATE KEY-----\n");
    cli_base64(&(CliBase64Cfg){.out = &line, .bytes = blob, .size = size});
    mmgr_line_put(&line, "\n-----END OPENSSH PRIVATE KEY-----\n");
    (void)mmgr_line_finish(&line);
}

// a line of known_hosts put: its names, its type, and the base64 of a blob of ssh-ed25519 with `size` bytes of `key`
static void known_put(VerbaLinea *line, const char *names, const char *type, const unsigned char *key,
                      unsigned long long size)
{
    unsigned char blob[128];
    SshWriter writer = {blob, EMBED_SIZEOF(blob), 0ULL, 0};
    ssh_put_text(&writer, SSH_HOST_KEY);
    ssh_put_string(&writer, key, size);
    mmgr_line_put(line, names);
    mmgr_line_ch(line, ' ');
    mmgr_line_put(line, type);
    mmgr_line_ch(line, ' ');
    cli_base64(&(CliBase64Cfg){.out = line, .bytes = blob, .size = writer.at});
}

// known_hosts written with one line of the far host's key under `names`, and its end where `ended` is 1
static void known_written(const char *names, int ended)
{
    VerbaLinea line = {s_known_text, EMBED_SIZEOF(s_known_text), 0ULL};
    known_put(&line, names, SSH_HOST_KEY, s_host_public, 32ULL);
    if (ended)
    {
        mmgr_line_ch(&line, '\n');
    }
    (void)mmgr_line_finish(&line);
}

// the names that ssh-keygen -H gave for box, and for box on the port 2222
#define TEST_HASHED_BOX "|1|IpxqrXvUBn1UkI9dvNV6BjuNjcE=|hIuVEiVZmJDxO/u+0ffoJ4jIRaU="
#define TEST_HASHED_BOX_2222 "|1|8AaD/C/iGq/peAp4n6693NiOxxs=|CFp5DCzk/0z/XwXfPZch0e0JX14="

// ---- the steps of the case ----

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// the message `id` of the catalog with `name` set to `value`
static const char *message_of(const char *id, const char *name, const char *value)
{
    static char text[1024];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    command_line_message_put(&(MessageCfg){.id = id,
                                           .out = &line,
                                           .names = (const char *const[]){name},
                                           .values = (const char *const[]){value},
                                           .count = 1u});
    (void)mmgr_line_finish(&line);
    return text;
}

// the client begun: what the begin answers
static int begun(void)
{
    return cli_remote_ssh_begun(&(CliRemoteSshCfg){.ssh = &s_ssh,
                                                   .host = s_host,
                                                   .port = s_port,
                                                   .user = "u",
                                                   .command = "imp serve",
                                                   .rekey_bytes = s_rekey,
                                                   .key_path = "id",
                                                   .known_hosts_path = "known",
                                                   .now_ms = 0ULL,
                                                   .err_msg = &s_err});
}

// one step of the client: whether it did work
static int stepped(void)
{
    return cli_remote_ssh_step(&(CliRemoteSshCfg){.ssh = &s_ssh, .now_ms = s_now});
}

// `count` turns, each a step of the client and a turn of the server
static void turned(unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        (void)stepped();
        server_turn();
    }
}

// the client begun and joined, and the turns run until its channel opens
static void opened(void)
{
    TEST_ASSERT_TRUE(begun());
    s_joined = 1;
    for (unsigned int at = 0u; (at < 16u) && (s_ssh.state != CLI_SSH_OPEN); at += 1u)
    {
        turned(1u);
    }
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_OPEN, s_ssh.state);
}

// the client begun and joined, with the server's version read and the client's offer sent
static void keyed(void)
{
    TEST_ASSERT_TRUE(begun());
    s_joined = 1;
    (void)stepped();
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_KEYS, s_ssh.state);
}

// the transport of the client
static CliRemoteTransport transport(void)
{
    CliRemoteTransport out;
    cli_remote_ssh_transport(&(CliRemoteSshCfg){.ssh = &s_ssh, .transport_out = &out});
    return out;
}

// the client, the server and both ways of the connection made new, with the server's version on its way
static void fresh(void)
{
    memor.set(&(MemoriaCfg){.dst = &s_ssh, .val = 0, .bytes = EMBED_SIZEOF(s_ssh)});
    memor.set(&(MemoriaCfg){.dst = &s_server, .val = 0, .bytes = EMBED_SIZEOF(s_server)});
    s_to_size = 0ULL;
    s_to_taken = 0ULL;
    s_from_size = 0ULL;
    s_from_taken = 0ULL;
    s_client_kinds[0] = '\0';
    raw_sent(TEST_SERVER_VERSION "\r\n", EMBED_SIZEOF(TEST_SERVER_VERSION) + 1u);
}

static void remote_ssh_set_up(void)
{
    s_tree_own = 0;
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_tcp_begins = 1;
    s_joined = 0;
    s_tcp_host[0] = '\0';
    s_tcp_port = 0u;
    s_to_size = 0ULL;
    s_to_taken = 0ULL;
    s_from_size = 0ULL;
    s_from_taken = 0ULL;
    s_read_ended = 0;
    s_write_ended = 0;
    s_write_room = 1ULL << 20u;
    s_closes = 0u;
    s_sizes_given = 1;
    s_files_read = 1;
    s_known_unread = 0;
    s_size_extra = 0ULL;
    s_home = "/home/u";
    s_profile = EMBED_NULL;
    s_host = "box";
    s_port = 0u;
    s_rekey = 0ULL;
    s_now = 0ULL;
    s_err.at = 0ULL;
    s_why[0] = '\0';
    for (unsigned int at = 0u; at < 32u; at += 1u)
    {
        s_reader_seed[at] = (unsigned char)(at + 1u);
        s_host_seed[at] = (unsigned char)(0x80u + at);
    }
    ed25519_public_of(s_reader_seed, s_reader_public);
    ed25519_public_of(s_host_seed, s_host_public);
    key_written(&s_key_whole);
    known_written("box", 1);
    s_client_kinds[0] = '\0';
    s_offer_kex = SSH_KEX;
    s_offer_host_key = SSH_HOST_KEY;
    s_offer_cipher_out = SSH_CIPHER;
    s_offer_cipher_in = SSH_CIPHER;
    s_reply = s_reply_whole;
    s_server_offers = 1;
    s_server_replies = 1;
    s_server_newkeys = 1;
    s_service_answer = SSH_SERVICE_ACCEPT;
    s_sign_in_answer = SSH_USERAUTH_SUCCESS;
    s_channel_answer = SSH_CHANNEL_OPEN_CONFIRMATION;
    s_command_answer = SSH_CHANNEL_SUCCESS;
    s_far_window = 1ULL << 20u;
    s_far_packet = 1ULL << 16u;
    s_user_seen[0] = '\0';
    s_signature_good = 0;
    s_command_seen[0] = '\0';
    s_data_seen_size = 0ULL;
    s_window_seen = 0ULL;
    fresh();
}

static void remote_ssh_tear_down(void)
{
    cli_remote_ssh_ended(&(CliRemoteSshCfg){.ssh = &s_ssh});
    cli_unity_pool_emptied();
}

// ---- the begin ----

void test_a_begin_reads_the_key_and_the_host_key_and_starts_the_connection(void)
{
    TEST_ASSERT_TRUE(begun());
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_CONNECTING, s_ssh.state);
    TEST_ASSERT_EQUAL_STRING("box", s_tcp_host);
    TEST_ASSERT_EQUAL_UINT(22u, s_tcp_port);
    TEST_ASSERT_EQUAL_UINT64(CLI_SSH_REKEY_BYTES, s_ssh.rekey_bytes);
    TEST_ASSERT_EQUAL_MEMORY(s_reader_seed, s_ssh.seed, 32u);
    TEST_ASSERT_EQUAL_MEMORY(s_reader_public, s_ssh.public_key, 32u);
    TEST_ASSERT_EQUAL_MEMORY(s_host_public, s_ssh.host_key, 32u);
}

void test_a_begin_on_another_port_names_the_host_in_brackets(void)
{
    s_port = 2222u;
    s_rekey = 100ULL;
    known_written("[box]:2222", 1);
    TEST_ASSERT_TRUE(begun());
    TEST_ASSERT_EQUAL_UINT(2222u, s_tcp_port);
    TEST_ASSERT_EQUAL_UINT64(100ULL, s_ssh.rekey_bytes);
    known_written("box", 1);
    TEST_ASSERT_FALSE(begun());
    TEST_ASSERT_EQUAL_STRING(message_of("remote-ssh.known-hosts-no-ssh", "name", "[box]:2222"), why_read());
}

void test_a_key_that_cannot_be_read_says_so(void)
{
    s_files_read = 0;
    TEST_ASSERT_FALSE(begun());
    TEST_ASSERT_EQUAL_STRING(message_of("remote-ssh.cannot-read-key-remote", "path", "id"), why_read());
}

void test_a_key_outside_the_frame_of_openssh_is_no_key(void)
{
    static const char *const texts[] = {
        "no frame here\n", "-----BEGIN OPENSSH PRIVATE KEY-----\nAAAA\n",
        "-----BEGIN OPENSSH PRIVATE KEY-----\n!!!!\n-----END OPENSSH PRIVATE KEY-----\n"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_key_text, .src = texts[at], .cap = EMBED_SIZEOF(s_key_text)});
        s_err.at = 0ULL;
        TEST_ASSERT_FALSE(begun());
        TEST_ASSERT_EQUAL_STRING_MESSAGE(message_of("remote-ssh.key-remote-mode-no", "path", "id"), why_read(),
                                         texts[at]);
    }
}

void test_a_key_whose_bytes_break_its_format_is_no_key(void)
{
    KeyShape shapes[9];
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        shapes[at] = s_key_whole;
    }
    unsigned char blob[2048];
    // the magic alone, then a magic of another version, and bytes cut within the secret part
    shapes[0].cut = key_blob(&s_key_whole, blob) - 15ULL;
    shapes[1].magic = "openssh-key-v2";
    shapes[2].cut = 10ULL;
    shapes[3].inner_cut = 1;
    shapes[4].keys = 2ULL;
    shapes[5].check_again = 1ULL;
    shapes[6].type = "ssh-rsa";
    shapes[7].public_size = 31ULL;
    shapes[8].private_size = 63ULL;
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        key_written(&shapes[at]);
        s_err.at = 0ULL;
        TEST_ASSERT_FALSE_MESSAGE(begun(), "a shape of a key began");
        TEST_ASSERT_EQUAL_STRING(message_of("remote-ssh.key-remote-mode-no", "path", "id"), why_read());
    }
}

void test_a_key_that_a_passphrase_locks_says_so(void)
{
    KeyShape locked = s_key_whole;
    locked.cipher = "aes256-ctr";
    key_written(&locked);
    TEST_ASSERT_FALSE(begun());
    TEST_ASSERT_EQUAL_STRING(message_of("remote-ssh.key-remote-mode-locked", "path", "id"), why_read());
}

void test_known_hosts_that_cannot_be_read_names_no_key(void)
{
    const char *const box = message_of("remote-ssh.known-hosts-no-ssh", "name", "box");
    static char expected[1024];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = expected, .src = box, .cap = EMBED_SIZEOF(expected)});
    for (unsigned int way = 0u; way < 4u; way += 1u)
    {
        s_sizes_given = (way != 0u);
        s_size_extra = (way == 1u) ? (16ULL << 20u) : 0ULL;
        s_refused_size = (way == 2u) ? (cellul.len(&(CatenaFinitaCfg){.src = s_known_text, .cap = 4096u}) + 1u) : 0u;
        s_known_unread = (way == 3u);
        s_err.at = 0ULL;
        TEST_ASSERT_FALSE(begun());
        TEST_ASSERT_EQUAL_STRING(expected, why_read());
    }
}

void test_known_hosts_finds_the_key_on_a_hashed_line_past_the_others(void)
{
    VerbaLinea line = {s_known_text, EMBED_SIZEOF(s_known_text), 0ULL};
    known_put(&line, "other", SSH_HOST_KEY, s_reader_public, 32ULL);
    mmgr_line_ch(&line, '\n');
    known_put(&line, "box", "ssh-rsa", s_reader_public, 32ULL);
    mmgr_line_put(&line, "\r\n");
    known_put(&line, TEST_HASHED_BOX, SSH_HOST_KEY, s_host_public, 32ULL);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(begun());
    TEST_ASSERT_EQUAL_MEMORY(s_host_public, s_ssh.host_key, 32u);
}

void test_known_hosts_takes_a_salt_as_long_as_the_block_of_its_hash(void)
{
    // the name box under a salt of the bytes 0 to 63, whose hash came from the hmac of Python
    known_written("|1|AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8gISIjJCUmJygpKissLS4vMDEyMzQ1Njc4OTo7PD0+Pw==|"
                  "8s8Bz+lZW7MjmrKOpZ0IyEJfwNM=",
                  1);
    TEST_ASSERT_TRUE(begun());
}

void test_known_hosts_finds_the_hashed_name_of_a_host_on_another_port(void)
{
    s_port = 2222u;
    known_written(TEST_HASHED_BOX_2222, 1);
    TEST_ASSERT_TRUE(begun());
}

void test_known_hosts_passes_over_names_and_keys_that_do_not_hold(void)
{
    VerbaLinea line = {s_known_text, EMBED_SIZEOF(s_known_text), 0ULL};
    // a hash with no bar, a salt and a hash that are no base64, a hash of 19 bytes, and the hash of another host
    static const char *const names[] = {"|1|abcd",
                                        "|1|!!!!|aaaa",
                                        "|1|IpxqrXvUBn1UkI9dvNV6BjuNjcE=|!!!!",
                                        "|1|IpxqrXvUBn1UkI9dvNV6BjuNjcE=|hIuVEiVZmJDxO/u+0ffoJ4jIRQ==",
                                        TEST_HASHED_BOX_2222,
                                        "|1",
                                        "|1|",
                                        "a,b"};
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        known_put(&line, names[at], SSH_HOST_KEY, s_host_public, 32ULL);
        mmgr_line_ch(&line, '\n');
    }
    // the key's base64 broken, the blob cut short, and a key of 31 bytes
    mmgr_line_put(&line, "box ssh-ed25519 !!!!\n");
    mmgr_line_put(&line, "box ssh-ed25519 AAAAC3NzaC1lZDI1NTE5\n");
    known_put(&line, "box", SSH_HOST_KEY, s_host_public, 31ULL);
    mmgr_line_ch(&line, '\n');
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_FALSE(begun());
    TEST_ASSERT_EQUAL_STRING(message_of("remote-ssh.known-hosts-no-ssh", "name", "box"), why_read());
    // the same lines then name the far host in a list
    VerbaLinea more = {s_known_text, EMBED_SIZEOF(s_known_text),
                       cellul.len(&(CatenaFinitaCfg){.src = s_known_text, .cap = EMBED_SIZEOF(s_known_text)})};
    known_put(&more, "a,box", SSH_HOST_KEY, s_host_public, 32ULL);
    (void)mmgr_line_finish(&more);
    TEST_ASSERT_TRUE(begun());
}

void test_a_connection_that_cannot_begin_says_so(void)
{
    s_tcp_begins = 0;
    TEST_ASSERT_FALSE(begun());
    TEST_ASSERT_EQUAL_STRING(message_of("remote-ssh.no-connection-could-begin", "host", "box"), why_read());
}

// ---- the paths ----

void test_the_paths_come_from_the_home_of_the_reader(void)
{
    char key[PATH_MAX_LEN];
    char known[PATH_MAX_LEN];
    const CliRemoteSshCfg paths = {.key_path_out = key, .known_hosts_path_out = known};
    TEST_ASSERT_TRUE(cli_remote_ssh_paths(&paths));
    TEST_ASSERT_EQUAL_STRING("/home/u/.ssh/id_ed25519", key);
    TEST_ASSERT_EQUAL_STRING("/home/u/.ssh/known_hosts", known);
    s_home = EMBED_NULL;
    s_profile = "C:/Users/u";
    TEST_ASSERT_TRUE(cli_remote_ssh_paths(&paths));
    TEST_ASSERT_EQUAL_STRING("C:/Users/u/.ssh/known_hosts", known);
    s_profile = EMBED_NULL;
    TEST_ASSERT_FALSE(cli_remote_ssh_paths(&paths));
}

void test_a_home_past_the_room_of_a_path_gives_no_paths(void)
{
    char key[PATH_MAX_LEN];
    char known[PATH_MAX_LEN];
    const CliRemoteSshCfg paths = {.key_path_out = key, .known_hosts_path_out = known};
    static char home[PATH_MAX_LEN];
    // a home that leaves room for the key's path alone, and then for neither
    static const unsigned int cuts[2] = {17u, 2u};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        memor.set(&(MemoriaCfg){.dst = home, .val = 'h', .bytes = PATH_MAX_LEN - cuts[at]});
        home[PATH_MAX_LEN - cuts[at]] = '\0';
        s_home = home;
        TEST_ASSERT_FALSE(cli_remote_ssh_paths(&paths));
    }
}

// ---- the step ----

void test_a_step_of_a_client_that_did_not_begin_or_failed_does_no_work(void)
{
    TEST_ASSERT_EQUAL_INT(0, stepped());
    TEST_ASSERT_TRUE(begun());
    s_ssh.state = CLI_SSH_FAILED;
    TEST_ASSERT_EQUAL_INT(0, stepped());
    s_ssh.state = CLI_SSH_CONNECTING;
    s_ssh.streamed = 0;
    TEST_ASSERT_EQUAL_INT(0, stepped());
}

void test_a_step_waits_for_the_connection_and_then_sends_the_version(void)
{
    TEST_ASSERT_TRUE(begun());
    TEST_ASSERT_EQUAL_INT(0, stepped());
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_CONNECTING, s_ssh.state);
    s_joined = 1;
    s_to_size = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, stepped());
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_VERSION, s_ssh.state);
    TEST_ASSERT_EQUAL_MEMORY(SSH_CLIENT_VERSION "\r\n", s_from, EMBED_SIZEOF(SSH_CLIENT_VERSION) + 1u);
}

void test_a_connection_that_fails_fails_the_client(void)
{
    TEST_ASSERT_TRUE(begun());
    s_joined = -1;
    TEST_ASSERT_EQUAL_INT(1, stepped());
    TEST_ASSERT_EQUAL_STRING("the connection to the far host failed", s_ssh.why);
}

void test_the_version_comes_after_the_servers_own_lines(void)
{
    s_to_size = 0ULL;
    raw_sent("hello\r\n\nhello world\nSSH-1.5\nSSH-2.0-test\n", 41ULL);
    keyed();
    TEST_ASSERT_EQUAL_STRING(TEST_SERVER_VERSION, s_ssh.server_version);
    TEST_ASSERT_EQUAL_UINT(1u, s_ssh.offered);
}

void test_a_version_still_on_its_way_waits_and_a_long_line_with_none_fails(void)
{
    s_to_size = 0ULL;
    raw_sent("SSH-2.0", 7ULL);
    TEST_ASSERT_TRUE(begun());
    s_joined = 1;
    (void)stepped();
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_VERSION, s_ssh.state);
    static unsigned char filler[1100];
    memor.set(&(MemoriaCfg){.dst = filler, .val = 'x', .bytes = EMBED_SIZEOF(filler)});
    raw_sent(filler, EMBED_SIZEOF(filler));
    (void)stepped();
    TEST_ASSERT_EQUAL_STRING("the far host sent no version of ssh", s_ssh.why);
}

void test_a_version_past_its_room_fails(void)
{
    s_to_size = 0ULL;
    static char line[320];
    memor.set(&(MemoriaCfg){.dst = line, .val = 'v', .bytes = EMBED_SIZEOF(line)});
    memor.cpy(&(MemoriaCfg){.dst = line, .src = "SSH-2.0-", .bytes = 8u});
    line[EMBED_SIZEOF(line) - 1u] = '\n';
    raw_sent(line, EMBED_SIZEOF(line));
    TEST_ASSERT_TRUE(begun());
    s_joined = 1;
    (void)stepped();
    (void)stepped();
    TEST_ASSERT_EQUAL_STRING("the far host's version passes its bound", s_ssh.why);
}

void test_the_client_signs_in_and_opens_its_channel_and_runs_its_command(void)
{
    opened();
    TEST_ASSERT_EQUAL_STRING(" 20 30 21 5 50 90 98", s_client_kinds);
    TEST_ASSERT_EQUAL_STRING("u", s_user_seen);
    TEST_ASSERT_TRUE(s_signature_good);
    TEST_ASSERT_EQUAL_STRING("imp serve", s_command_seen);
    TEST_ASSERT_EQUAL_UINT(7u, s_ssh.far_channel);
    TEST_ASSERT_EQUAL_MEMORY(s_server.session, s_ssh.session_id, 32u);
}

void test_the_client_takes_the_old_name_of_the_exchange_from_a_list(void)
{
    s_offer_kex = "x,curve25519-sha256@libssh.org";
    opened();
}

void test_a_connection_that_ends_fails_the_client_before_its_channel_opens_and_ends_it_after(void)
{
    keyed();
    s_read_ended = 1;
    TEST_ASSERT_EQUAL_INT(1, stepped());
    TEST_ASSERT_EQUAL_STRING("the far host closed the connection", s_ssh.why);
    s_read_ended = 0;
    fresh();
    opened();
    s_read_ended = 1;
    TEST_ASSERT_EQUAL_INT(1, stepped());
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_ENDED, s_ssh.state);
}

void test_a_write_that_meets_the_end_fails_the_client_and_a_short_one_waits(void)
{
    TEST_ASSERT_TRUE(begun());
    s_joined = 1;
    s_write_room = 5ULL;
    TEST_ASSERT_EQUAL_INT(1, stepped());
    TEST_ASSERT_EQUAL_UINT64(5ULL, s_ssh.out_sent);
    s_write_ended = 1;
    TEST_ASSERT_EQUAL_INT(1, stepped());
    TEST_ASSERT_EQUAL_STRING("the far host closed the connection", s_ssh.why);
}

void test_a_channel_that_does_not_open_in_its_time_fails_the_client(void)
{
    opened();
    s_now = CLI_SSH_OPEN_MS + 1ULL;
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_OPEN, s_ssh.state);
    fresh();
    TEST_ASSERT_TRUE(begun());
    s_joined = 1;
    (void)stepped();
    TEST_ASSERT_EQUAL_STRING("the far host did not open the channel in its time", s_ssh.why);
}

// ---- the packets ----

void test_a_packet_whose_count_breaks_the_protocol_fails_the_client(void)
{
    static const unsigned char counts[2][4] = {{0u, 0u, 0u, 4u}, {0u, 0u, 0x88u, 0xB9u}};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        fresh();
        s_now = 0ULL;
        keyed();
        raw_sent(counts[at], 4ULL);
        // the time of the channel runs out in the same step, and the client keeps the first reason
        s_now = CLI_SSH_OPEN_MS + 1ULL;
        (void)stepped();
        TEST_ASSERT_EQUAL_STRING("a packet of the far host breaks the protocol or its tag", s_ssh.why);
    }
}

void test_a_packet_still_on_its_way_waits(void)
{
    keyed();
    static const unsigned char head[5] = {0u, 0u, 0u, 12u, 4u};
    raw_sent(head, 2ULL);
    (void)stepped();
    raw_sent(&head[2], 3ULL);
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_KEYS, s_ssh.state);
    TEST_ASSERT_EQUAL_UINT64(5ULL, s_ssh.in_size);
}

void test_a_packet_whose_padding_or_payload_passes_its_bound_fails_the_client(void)
{
    keyed();
    // a count of 8 with a padding of 8
    static const unsigned char padded[12] = {0u, 0u, 0u, 8u, 8u};
    raw_sent(padded, EMBED_SIZEOF(padded));
    (void)stepped();
    TEST_ASSERT_EQUAL_STRING("a packet of the far host breaks the protocol or its tag", s_ssh.why);
    fresh();
    keyed();
    // the most bytes of a packet with a padding of 4, whose payload passes SSH_PAYLOAD_MAX
    static unsigned char big[4u + CLI_SSH_PACKET_MAX];
    four_put(big, CLI_SSH_PACKET_MAX);
    big[4] = 4u;
    raw_sent(big, EMBED_SIZEOF(big));
    (void)stepped();
    TEST_ASSERT_EQUAL_STRING("a packet of the far host breaks the protocol or its tag", s_ssh.why);
}

void test_an_empty_packet_ends_the_turn_and_a_turn_with_no_cell_reads_none(void)
{
    keyed();
    static const unsigned char empty[9] = {0u, 0u, 0u, 5u, 4u};
    raw_sent(empty, EMBED_SIZEOF(empty));
    s_refused_size = EMBED_SIZEOF(CliSshPacketsTakenCell);
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT64(EMBED_SIZEOF(empty), s_ssh.in_size);
    s_refused_size = 0u;
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_ssh.in_size);
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_KEYS, s_ssh.state);
}

void test_a_sealed_packet_whose_tag_breaks_fails_the_client(void)
{
    opened();
    server_message(SSH_IGNORE, EMBED_NULL, 0ULL);
    s_to[s_to_size - 1ULL] ^= 1u;
    (void)stepped();
    TEST_ASSERT_EQUAL_STRING("a packet of the far host breaks the protocol or its tag", s_ssh.why);
}

// ---- the offers ----

void test_an_offer_past_its_bound_fails_the_client(void)
{
    keyed();
    static unsigned char offer[5000];
    offer[0] = SSH_KEXINIT;
    server_sent(offer, EMBED_SIZEOF(offer));
    (void)stepped();
    TEST_ASSERT_EQUAL_STRING("the far host's offer of algorithms passes its bound", s_ssh.why);
}

void test_an_offer_with_no_algorithm_of_the_client_fails_it(void)
{
    static const char *const lists[5][4] = {{"diffie-hellman-group14-sha256", SSH_HOST_KEY, SSH_CIPHER, SSH_CIPHER},
                                            {SSH_KEX, "ssh-rsa", SSH_CIPHER, SSH_CIPHER},
                                            {SSH_KEX, SSH_HOST_KEY, "aes128-ctr", SSH_CIPHER},
                                            {SSH_KEX, SSH_HOST_KEY, SSH_CIPHER, "aes128-ctr"},
                                            {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL}};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        fresh();
        keyed();
        if (lists[at][0] != EMBED_NULL)
        {
            s_offer_kex = lists[at][0];
            s_offer_host_key = lists[at][1];
            s_offer_cipher_out = lists[at][2];
            s_offer_cipher_in = lists[at][3];
            server_offer_sent();
        }
        else
        {
            // an offer of its cookie alone
            static const unsigned char cookie[17] = {SSH_KEXINIT};
            server_sent(cookie, EMBED_SIZEOF(cookie));
        }
        (void)stepped();
        TEST_ASSERT_EQUAL_STRING("the far host offers no " SSH_KEX ", " SSH_HOST_KEY " or " SSH_CIPHER, s_ssh.why);
    }
}

// ---- the reply ----

// the client keyed, and the server's reply of the shape `s_reply` taken
static void replied(void)
{
    keyed();
    turned(2u);
    (void)stepped();
}

void test_a_reply_that_breaks_the_protocol_fails_the_client(void)
{
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        fresh();
        s_reply = s_reply_whole;
        s_reply.blob_cut = (at == 0u);
        s_reply.host_key_cut = (at == 1u);
        s_reply.signature_cut = (at == 2u);
        s_reply.public_size = (at == 3u) ? 31ULL : 32ULL;
        s_reply.host_key_size = (at == 4u) ? 31ULL : 32ULL;
        s_reply.signature_size = (at == 5u) ? 63ULL : 64ULL;
        s_reply.host_type = (at == 6u) ? "ssh-rsa" : SSH_HOST_KEY;
        s_reply.signature_type = (at == 7u) ? "ssh-rsa" : SSH_HOST_KEY;
        replied();
        TEST_ASSERT_EQUAL_STRING_MESSAGE("the far host's reply of the key exchange breaks the protocol", s_ssh.why,
                                         "a shape of a reply held");
    }
}

void test_a_reply_with_another_host_key_fails_the_client(void)
{
    VerbaLinea line = {s_known_text, EMBED_SIZEOF(s_known_text), 0ULL};
    known_put(&line, "box", SSH_HOST_KEY, s_reader_public, 32ULL);
    (void)mmgr_line_finish(&line);
    replied();
    TEST_ASSERT_EQUAL_STRING("the far host's key is not the key that known_hosts names for it", s_ssh.why);
}

void test_a_reply_whose_key_gives_no_secret_fails_the_client(void)
{
    s_reply.public_zero = 1;
    replied();
    TEST_ASSERT_EQUAL_STRING("the far host's key of the exchange gives no secret", s_ssh.why);
}

void test_a_reply_whose_signature_does_not_verify_fails_the_client(void)
{
    s_reply.signature_flipped = 1;
    replied();
    TEST_ASSERT_EQUAL_STRING("the far host's signature of the key exchange does not verify", s_ssh.why);
}

// ---- the messages ----

void test_the_messages_that_say_no_more_change_nothing(void)
{
    opened();
    static const unsigned int kinds[] = {SSH_IGNORE,   SSH_DEBUG,           SSH_UNIMPLEMENTED,
                                         SSH_EXT_INFO, SSH_USERAUTH_BANNER, 200u};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        server_message(kinds[at], EMBED_NULL, 0ULL);
    }
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_OPEN, s_ssh.state);
}

void test_a_disconnect_fails_the_client_with_its_reason_cut_to_its_room(void)
{
    opened();
    unsigned char rest[320];
    four_put(rest, 11ULL);
    four_put(&rest[4], 300ULL);
    memor.set(&(MemoriaCfg){.dst = &rest[8], .val = 'r', .bytes = 300u});
    server_message(SSH_DISCONNECT, rest, 308ULL);
    (void)stepped();
    const unsigned long long head = cellul.len(
        &(CatenaFinitaCfg){.src = command_line_message("remote-ssh.far-host-ended-connection"), .cap = 256u});
    TEST_ASSERT_EQUAL_UINT64(head + 200ULL, cellul.len(&(CatenaFinitaCfg){.src = s_ssh.why, .cap = 512u}));
}

void test_a_disconnect_with_a_short_reason_gives_all_of_it(void)
{
    opened();
    unsigned char rest[11];
    four_put(rest, 11ULL);
    four_put(&rest[4], 3ULL);
    memor.cpy(&(MemoriaCfg){.dst = &rest[8], .src = "bye", .bytes = 3u});
    server_message(SSH_DISCONNECT, rest, EMBED_SIZEOF(rest));
    (void)stepped();
    static char expected[256];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, command_line_message("remote-ssh.far-host-ended-connection"));
    mmgr_line_put(&line, "bye");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_ssh.why);
}

void test_a_global_request_that_wants_an_answer_gets_a_refusal(void)
{
    opened();
    unsigned char rest[16];
    four_put(rest, 3ULL);
    memor.cpy(&(MemoriaCfg){.dst = &rest[4], .src = "abc", .bytes = 3u});
    rest[7] = 0u;
    server_message(SSH_GLOBAL_REQUEST, rest, 8ULL);
    // a request with no byte of its want
    server_message(SSH_GLOBAL_REQUEST, rest, 7ULL);
    rest[7] = 1u;
    server_message(SSH_GLOBAL_REQUEST, rest, 8ULL);
    turned(1u);
    TEST_ASSERT_EQUAL_STRING(" 20 30 21 5 50 90 98 82", s_client_kinds);
}

void test_a_refused_sign_in_channel_or_command_fails_the_client(void)
{
    static const char *const whys[3] = {"the far host refused the reader's key", "the far host refused the channel",
                                        "the far host refused the command"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        fresh();
        s_sign_in_answer = (at == 0u) ? SSH_USERAUTH_FAILURE : SSH_USERAUTH_SUCCESS;
        s_channel_answer = (at == 1u) ? SSH_CHANNEL_OPEN_FAILURE : SSH_CHANNEL_OPEN_CONFIRMATION;
        s_command_answer = (at == 2u) ? SSH_CHANNEL_FAILURE : SSH_CHANNEL_SUCCESS;
        TEST_ASSERT_TRUE(begun());
        s_joined = 1;
        turned(10u);
        TEST_ASSERT_EQUAL_STRING(whys[at], s_ssh.why);
    }
}

void test_the_channel_takes_its_window_its_data_and_its_errors(void)
{
    opened();
    unsigned char rest[32];
    four_put(rest, 0ULL);
    four_put(&rest[4], 5ULL);
    server_message(SSH_CHANNEL_WINDOW_ADJUST, rest, 8ULL);
    four_put(&rest[4], 3ULL);
    memor.cpy(&(MemoriaCfg){.dst = &rest[8], .src = "abc", .bytes = 3u});
    server_message(SSH_CHANNEL_DATA, rest, 11ULL);
    // the errors of stream 1, and bytes of another stream
    four_put(&rest[4], 1ULL);
    four_put(&rest[8], 2ULL);
    memor.cpy(&(MemoriaCfg){.dst = &rest[12], .src = "no", .bytes = 2u});
    server_message(SSH_CHANNEL_EXTENDED_DATA, rest, 14ULL);
    four_put(&rest[4], 2ULL);
    server_message(SSH_CHANNEL_EXTENDED_DATA, rest, 14ULL);
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT64((1ULL << 20u) + 5ULL, s_ssh.far_window);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_ssh.data_size);
    TEST_ASSERT_EQUAL_MEMORY("abc", s_ssh.data, 3u);
    TEST_ASSERT_EQUAL_STRING("no", s_ssh.errors);
    // data with no string
    server_message(SSH_CHANNEL_DATA, rest, 4ULL);
    (void)stepped();
    TEST_ASSERT_EQUAL_STRING("the far host's data breaks the protocol", s_ssh.why);
}

void test_data_past_the_window_fails_the_client_once_the_read_data_makes_no_room(void)
{
    opened();
    unsigned char rest[16];
    four_put(rest, 0ULL);
    four_put(&rest[4], 4ULL);
    memor.cpy(&(MemoriaCfg){.dst = &rest[8], .src = "abcd", .bytes = 4u});
    // a buffer whose read bytes make the room
    s_ssh.data_size = CLI_SSH_BUFFER - 2ULL;
    s_ssh.data_taken = 8ULL;
    server_message(SSH_CHANNEL_DATA, rest, 12ULL);
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT64(CLI_SSH_BUFFER - 6ULL, s_ssh.data_size);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_ssh.data_taken);
    // eight bytes more, past the room that stays
    four_put(&rest[4], 8ULL);
    memor.cpy(&(MemoriaCfg){.dst = &rest[8], .src = "abcdefgh", .bytes = 8u});
    server_message(SSH_CHANNEL_DATA, rest, 16ULL);
    (void)stepped();
    TEST_ASSERT_EQUAL_STRING("the far host sent past the channel's window", s_ssh.why);
}

void test_a_channel_request_that_wants_an_answer_gets_a_refusal(void)
{
    opened();
    unsigned char rest[16];
    four_put(rest, 0ULL);
    four_put(&rest[4], 1ULL);
    rest[8] = 'x';
    rest[9] = 0u;
    server_message(SSH_CHANNEL_REQUEST, rest, 10ULL);
    rest[9] = 1u;
    server_message(SSH_CHANNEL_REQUEST, rest, 10ULL);
    turned(1u);
    TEST_ASSERT_EQUAL_STRING(" 20 30 21 5 50 90 98 100", s_client_kinds);
}

void test_the_end_of_the_channel_ends_the_client(void)
{
    opened();
    unsigned char rest[4] = {0u};
    server_message(SSH_CHANNEL_EOF, rest, 4ULL);
    (void)stepped();
    TEST_ASSERT_TRUE(s_ssh.far_ended);
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_OPEN, s_ssh.state);
    server_message(SSH_CHANNEL_CLOSE, rest, 4ULL);
    turned(1u);
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_ENDED, s_ssh.state);
    TEST_ASSERT_EQUAL_STRING(" 20 30 21 5 50 90 98 97", s_client_kinds);
    // an ended client keeps no time for its channel
    s_now = CLI_SSH_OPEN_MS + 1ULL;
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_ENDED, s_ssh.state);
}

void test_a_close_before_the_command_runs_fails_the_client(void)
{
    s_command_answer = 0u;
    TEST_ASSERT_TRUE(begun());
    s_joined = 1;
    turned(10u);
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_CHANNEL, s_ssh.state);
    unsigned char rest[4] = {0u};
    server_message(SSH_CHANNEL_CLOSE, rest, 4ULL);
    (void)stepped();
    TEST_ASSERT_EQUAL_STRING("the far host closed the channel before the command ran", s_ssh.why);
}

void test_a_packet_past_the_room_of_the_buffer_fails_the_client(void)
{
    opened();
    s_ssh.out_size = CLI_SSH_BUFFER - 10ULL;
    s_ssh.out_sent = 0ULL;
    s_write_room = 0ULL;
    unsigned char rest[8];
    four_put(rest, 1ULL);
    rest[4] = 'x';
    rest[5] = 1u;
    server_message(SSH_GLOBAL_REQUEST, rest, 6ULL);
    (void)stepped();
    TEST_ASSERT_EQUAL_STRING("the buffer of the connection to the far host is full", s_ssh.why);
}

// ---- the new exchanges of keys ----

void test_a_new_exchange_by_time_keeps_its_answers_back_until_it_ends(void)
{
    opened();
    s_now = s_ssh.keys_ms + CLI_SSH_REKEY_MS;
    (void)stepped();
    TEST_ASSERT_TRUE(s_ssh.exchanging);
    // a request of the connection and of the channel, each of which wants an answer, during the exchange
    unsigned char rest[16];
    four_put(rest, 1ULL);
    rest[4] = 'x';
    rest[5] = 1u;
    server_message(SSH_GLOBAL_REQUEST, rest, 6ULL);
    four_put(rest, 0ULL);
    four_put(&rest[4], 1ULL);
    rest[8] = 'x';
    rest[9] = 1u;
    server_message(SSH_CHANNEL_REQUEST, rest, 10ULL);
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT(1u, s_ssh.owed_requests);
    TEST_ASSERT_EQUAL_UINT(1u, s_ssh.owed_channel);
    turned(4u);
    TEST_ASSERT_EQUAL_UINT(2u, s_ssh.exchanges);
    TEST_ASSERT_EQUAL_UINT(0u, s_ssh.owed_requests);
    TEST_ASSERT_EQUAL_STRING(" 20 30 21 5 50 90 98 20 30 21 82 100", s_client_kinds);
    TEST_ASSERT_EQUAL_MEMORY(s_server.session, s_ssh.session_id, 32u);
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_OPEN, s_ssh.state);
}

void test_a_new_exchange_that_the_server_starts_goes_on_through(void)
{
    opened();
    server_offer_sent();
    turned(4u);
    TEST_ASSERT_EQUAL_UINT(2u, s_ssh.exchanges);
    TEST_ASSERT_EQUAL_STRING(" 20 30 21 5 50 90 98 20 30 21", s_client_kinds);
}

void test_a_new_exchange_by_bytes_starts_on_a_step(void)
{
    s_rekey = 100ULL;
    opened();
    turned(5u);
    TEST_ASSERT_TRUE(s_ssh.exchanges >= 2u);
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_OPEN, s_ssh.state);
}

void test_a_newkeys_with_no_reply_leaves_the_exchange_open(void)
{
    opened();
    s_now = s_ssh.keys_ms + CLI_SSH_REKEY_MS;
    (void)stepped();
    server_message(SSH_NEWKEYS, EMBED_NULL, 0ULL);
    (void)stepped();
    TEST_ASSERT_EQUAL_UINT(2u, s_ssh.exchanges);
    TEST_ASSERT_TRUE(s_ssh.exchanging);
}

// ---- the transport ----

void test_the_transport_writes_nothing_before_the_channel_opens_and_ends_with_the_client(void)
{
    const CliRemoteTransport way = transport();
    TEST_ASSERT_TRUE(begun());
    TEST_ASSERT_EQUAL_INT64(0LL, way.write(way.context, (const unsigned char *)"x", 1ULL));
    s_ssh.state = CLI_SSH_FAILED;
    TEST_ASSERT_EQUAL_INT64(-1LL, way.write(way.context, (const unsigned char *)"x", 1ULL));
    s_ssh.state = CLI_SSH_ENDED;
    TEST_ASSERT_EQUAL_INT64(-1LL, way.write(way.context, (const unsigned char *)"x", 1ULL));
}

void test_the_transport_writes_as_far_as_the_window_the_packet_and_the_data_reach(void)
{
    opened();
    const CliRemoteTransport way = transport();
    static unsigned char bytes[CLI_SSH_DATA_MAX + 10u];
    memor.set(&(MemoriaCfg){.dst = bytes, .val = 'd', .bytes = EMBED_SIZEOF(bytes)});
    TEST_ASSERT_EQUAL_INT64(CLI_SSH_DATA_MAX, way.write(way.context, bytes, EMBED_SIZEOF(bytes)));
    s_ssh.far_packet = 2ULL;
    TEST_ASSERT_EQUAL_INT64(2LL, way.write(way.context, bytes, 5ULL));
    s_ssh.far_packet = 1ULL << 16u;
    s_ssh.far_window = 3ULL;
    TEST_ASSERT_EQUAL_INT64(3LL, way.write(way.context, bytes, 5ULL));
    TEST_ASSERT_EQUAL_INT64(0LL, way.write(way.context, bytes, 5ULL));
    turned(1u);
    TEST_ASSERT_EQUAL_UINT64(CLI_SSH_DATA_MAX + 5ULL, s_data_seen_size);
}

void test_the_transport_writes_nothing_past_the_buffer_or_without_a_cell(void)
{
    opened();
    const CliRemoteTransport way = transport();
    s_refused_size = EMBED_SIZEOF(CliSshTransportWriteCell);
    TEST_ASSERT_EQUAL_INT64(0LL, way.write(way.context, (const unsigned char *)"x", 1ULL));
    s_refused_size = 0u;
    s_ssh.out_size = CLI_SSH_BUFFER - 64ULL;
    TEST_ASSERT_EQUAL_INT64(0LL, way.write(way.context, (const unsigned char *)"x", 1ULL));
}

void test_the_transport_starts_a_new_exchange_once_the_keys_carry_their_bytes(void)
{
    opened();
    const CliRemoteTransport way = transport();
    s_ssh.keys_bytes = s_ssh.rekey_bytes;
    TEST_ASSERT_EQUAL_INT64(0LL, way.write(way.context, (const unsigned char *)"x", 1ULL));
    TEST_ASSERT_TRUE(s_ssh.exchanging);
    TEST_ASSERT_EQUAL_INT64(0LL, way.write(way.context, (const unsigned char *)"x", 1ULL));
}

void test_the_transport_reads_the_data_and_gives_the_window_back_at_half(void)
{
    opened();
    const CliRemoteTransport way = transport();
    unsigned char bytes[8];
    TEST_ASSERT_EQUAL_INT64(0LL, way.read(way.context, bytes, EMBED_SIZEOF(bytes)));
    memor.set(&(MemoriaCfg){.dst = s_ssh.data, .val = 'a', .bytes = CLI_SSH_WINDOW});
    s_ssh.data_size = CLI_SSH_WINDOW;
    TEST_ASSERT_EQUAL_INT64(8LL, way.read(way.context, bytes, EMBED_SIZEOF(bytes)));
    s_ssh.data_taken = (CLI_SSH_WINDOW / 2u) - 4u;
    s_ssh.taken_since_window = (CLI_SSH_WINDOW / 2u) - 4u;
    // an exchange keeps the window back, and the step after it gives the window
    s_ssh.exchanging = 1;
    TEST_ASSERT_EQUAL_INT64(8LL, way.read(way.context, bytes, EMBED_SIZEOF(bytes)));
    turned(1u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_seen);
    s_ssh.exchanging = 0;
    turned(1u);
    TEST_ASSERT_EQUAL_UINT64((CLI_SSH_WINDOW / 2u) + 4u, s_window_seen);
    TEST_ASSERT_EQUAL_INT64(4LL, way.read(way.context, bytes, 4ULL));
}

void test_the_transport_reads_the_end_once_the_data_is_gone(void)
{
    opened();
    const CliRemoteTransport way = transport();
    unsigned char bytes[8];
    // data that waits after the end, read with no window given back
    s_ssh.state = CLI_SSH_ENDED;
    s_ssh.data_size = 4ULL;
    s_ssh.taken_since_window = CLI_SSH_WINDOW;
    TEST_ASSERT_EQUAL_INT64(4LL, way.read(way.context, bytes, EMBED_SIZEOF(bytes)));
    TEST_ASSERT_EQUAL_UINT64(CLI_SSH_WINDOW + 4ULL, s_ssh.taken_since_window);
    s_ssh.state = CLI_SSH_OPEN;
    s_ssh.far_ended = 1;
    TEST_ASSERT_EQUAL_INT64(-1LL, way.read(way.context, bytes, EMBED_SIZEOF(bytes)));
    s_ssh.far_ended = 0;
    s_ssh.state = CLI_SSH_ENDED;
    TEST_ASSERT_EQUAL_INT64(-1LL, way.read(way.context, bytes, EMBED_SIZEOF(bytes)));
    s_ssh.state = CLI_SSH_FAILED;
    TEST_ASSERT_EQUAL_INT64(-1LL, way.read(way.context, bytes, EMBED_SIZEOF(bytes)));
}

void test_the_end_closes_the_connection_once_and_leaves_no_key(void)
{
    opened();
    cli_remote_ssh_ended(&(CliRemoteSshCfg){.ssh = &s_ssh});
    cli_remote_ssh_ended(&(CliRemoteSshCfg){.ssh = &s_ssh});
    TEST_ASSERT_EQUAL_UINT(1u, s_closes);
    TEST_ASSERT_EQUAL_UINT(CLI_SSH_NONE, s_ssh.state);
    static const unsigned char none[64] = {0};
    TEST_ASSERT_EQUAL_MEMORY(none, s_ssh.key_in, 64u);
    TEST_ASSERT_EQUAL_MEMORY(none, s_ssh.seed, 32u);
}

// ---- the cases of the first suite test_ssh ----

// the client of the case on a far host
static CliRemoteSsh ssh_s_ssh;

static void ssh_set_up(void)
{
    s_tree_own = 1;
    cli_unity_begun();
}

static void ssh_tear_down(void)
{
}

// The far host of the live cases, `user@host`, from ORIOR_REMOTE_TEST_HOST: its user into `user` and its host into
// `host`, each sized for 256. 1, or 0 where the variable names none
static int far_host_named(char *user, char *host)
{
    char named[512];
    if (platform_environment("ORIOR_REMOTE_TEST_HOST", named, EMBED_SIZEOF(named)) == 0ULL)
    {
        return 0;
    }
    const char *const at = cellul.chr(&(CatenaFinitaCfg){.src = named, .cap = EMBED_SIZEOF(named), .byte = '@'});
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
    char key_path[PATH_MAX_LEN];
    char known_path[PATH_MAX_LEN];
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_ssh.paths, CliRemoteSshCfg, .key_path_out = key_path,
                                .known_hosts_path_out = known_path));
    const int begun = EMBED_CALL(cli_remote_ssh.begun, CliRemoteSshCfg, .ssh = &ssh_s_ssh, .host = host, .port = 22u,
                                 .user = user, .command = command, .key_path = key_path, .known_hosts_path = known_path,
                                 .now_ms = clock_milliseconds(), .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(begun, why);
    CliRemoteTransport transport;
    EMBED_CALL(cli_remote_ssh.transport, CliRemoteSshCfg, .ssh = &ssh_s_ssh, .transport_out = &transport);
    static char s_data[4096];
    unsigned long long data_size = 0ULL;
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int found = 0;
    long long read = 0LL;
    while (!found && (read >= 0LL) && (ssh_s_ssh.state != CLI_SSH_FAILED) && (clock_milliseconds() < until))
    {
        if (!EMBED_CALL(cli_remote_ssh.step, CliRemoteSshCfg, .ssh = &ssh_s_ssh, .now_ms = clock_milliseconds()))
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 5u);
        }
        read = transport.read(transport.context, (unsigned char *)&s_data[data_size],
                              EMBED_SIZEOF(s_data) - 1u - data_size);
        data_size += (read > 0LL) ? (unsigned long long)read : 0ULL;
        s_data[data_size] = '\0';
        found =
            cellul.find(&(CatenaFinitaCfg){
                .src = s_data, .cap = EMBED_SIZEOF(s_data), .other = wanted, .other_cap = POOL_BYTES}) != EMBED_NULL;
    }
    static char s_failure[2048];
    VerbaLinea failure = {s_failure, EMBED_SIZEOF(s_failure), 0ULL};
    mmgr_line_put(&failure, "state ");
    mmgr_line_decimal(&failure, ssh_s_ssh.state, 1u);
    mmgr_line_put(&failure, ": ");
    mmgr_line_put(&failure, ssh_s_ssh.why);
    mmgr_line_put(&failure, "; data: ");
    mmgr_line_put(&failure, s_data);
    mmgr_line_put(&failure, "; errors: ");
    mmgr_line_put(&failure, ssh_s_ssh.errors);
    (void)mmgr_line_finish(&failure);
    EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &ssh_s_ssh);
    TEST_ASSERT_TRUE_MESSAGE(found, s_failure);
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
    char key_path[PATH_MAX_LEN];
    char known_path[PATH_MAX_LEN];
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_ssh.paths, CliRemoteSshCfg, .key_path_out = key_path,
                                .known_hosts_path_out = known_path));
    const int begun = EMBED_CALL(cli_remote_ssh.begun, CliRemoteSshCfg, .ssh = &ssh_s_ssh, .host = host, .port = 22u,
                                 .user = user, .command = command, .rekey_bytes = rekey_bytes, .key_path = key_path,
                                 .known_hosts_path = known_path, .now_ms = clock_milliseconds(), .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(begun, why);
    CliRemoteTransport transport;
    EMBED_CALL(cli_remote_ssh.transport, CliRemoteSshCfg, .ssh = &ssh_s_ssh, .transport_out = &transport);
    EMBED_CALL(cli_remote.attached, CliRemoteCfg, .link = &s_link, .transport = &transport,
               .now_ms = clock_milliseconds());
}

// the client and the link stepped until the echo gave back `count` bodies, thirty seconds at most
static void link_stepped_until(unsigned int count)
{
    const unsigned long long until = clock_milliseconds() + 30000ULL;
    while ((s_echo_count < count) && (ssh_s_ssh.state != CLI_SSH_FAILED) && (clock_milliseconds() < until))
    {
        const unsigned long long now_ms = clock_milliseconds();
        const int ssh = EMBED_CALL(cli_remote_ssh.step, CliRemoteSshCfg, .ssh = &ssh_s_ssh, .now_ms = now_ms);
        const int link = EMBED_CALL(cli_remote.step, CliRemoteCfg, .link = &s_link, .now_ms = now_ms);
        if (!ssh && !link)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 2u);
        }
    }
    TEST_ASSERT_EQUAL_UINT_MESSAGE(count, s_echo_count, (ssh_s_ssh.why[0] != '\0') ? ssh_s_ssh.why : ssh_s_ssh.errors);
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
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED,
                           EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = &s_link, .channel = CLI_REMOTE_ECHO,
                                      .bytes = s_body, .size = EMBED_SIZEOF(s_body), .err_msg = &err_msg));
}

void test_the_client_signs_in_on_the_far_host_and_reads_what_its_command_writes(void)
{
    far_command_ran("echo orior_ssh_channel_open", "orior_ssh_channel_open");
}

void test_the_link_runs_over_the_client_to_the_far_host_and_goes_on_over_a_new_connection(void)
{
    char user[256];
    char host[256];
    char imp[PATH_MAX_LEN];
    if (!far_host_named(user, host) || (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, EMBED_SIZEOF(imp)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_HOST and ORIOR_REMOTE_TEST_IMP name no far host and its imp");
    }
    char command[PATH_MAX_LEN + 32u];
    VerbaLinea line = {command, EMBED_SIZEOF(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve");
    (void)mmgr_line_finish(&line);
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    s_echo_count = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_link, .name = "remote_test_far_host",
                                .far = 0, .recv = echo_taken, .context = EMBED_NULL, .err_msg = &err_msg));
    link_over_ssh(user, host, command, 0ULL);
    for (unsigned long long at = 0ULL; at < 20ULL; at += 1ULL)
    {
        echo_sent(at);
    }
    link_stepped_until(20u);
    // the connection ends, as the near end's network drops, and the far host keeps the session
    EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &ssh_s_ssh);
    EMBED_CALL(cli_remote.detached, CliRemoteCfg, .link = &s_link, .now_ms = clock_milliseconds());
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
    EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &ssh_s_ssh);
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_link);
}

void test_the_client_starts_new_exchanges_of_keys_and_the_link_goes_on_through_each(void)
{
    char user[256];
    char host[256];
    char imp[PATH_MAX_LEN];
    if (!far_host_named(user, host) || (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, EMBED_SIZEOF(imp)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_HOST and ORIOR_REMOTE_TEST_IMP name no far host and its imp");
    }
    char command[PATH_MAX_LEN + 32u];
    VerbaLinea line = {command, EMBED_SIZEOF(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve");
    (void)mmgr_line_finish(&line);
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    s_echo_count = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_link, .name = "remote_test_rekeys", .far = 0,
                                .recv = echo_taken, .context = EMBED_NULL, .err_msg = &err_msg));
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
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(4u, ssh_s_ssh.exchanges);
    EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &ssh_s_ssh);
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_link);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_remote_ssh[] = {
    "test_a_begin_on_another_port_names_the_host_in_brackets",
    "test_a_begin_reads_the_key_and_the_host_key_and_starts_the_connection",
    "test_a_channel_request_that_wants_an_answer_gets_a_refusal",
    "test_a_channel_that_does_not_open_in_its_time_fails_the_client",
    "test_a_close_before_the_command_runs_fails_the_client",
    "test_a_connection_that_cannot_begin_says_so",
    "test_a_connection_that_ends_fails_the_client_before_its_channel_opens_and_ends_it_after",
    "test_a_connection_that_fails_fails_the_client",
    "test_a_disconnect_fails_the_client_with_its_reason_cut_to_its_room",
    "test_a_disconnect_with_a_short_reason_gives_all_of_it",
    "test_a_global_request_that_wants_an_answer_gets_a_refusal",
    "test_a_home_past_the_room_of_a_path_gives_no_paths",
    "test_a_key_outside_the_frame_of_openssh_is_no_key",
    "test_a_key_that_a_passphrase_locks_says_so",
    "test_a_key_that_cannot_be_read_says_so",
    "test_a_key_whose_bytes_break_its_format_is_no_key",
    "test_a_new_exchange_by_bytes_starts_on_a_step",
    "test_a_new_exchange_by_time_keeps_its_answers_back_until_it_ends",
    "test_a_new_exchange_that_the_server_starts_goes_on_through",
    "test_a_newkeys_with_no_reply_leaves_the_exchange_open",
    "test_a_packet_past_the_room_of_the_buffer_fails_the_client",
    "test_a_packet_still_on_its_way_waits",
    "test_a_packet_whose_count_breaks_the_protocol_fails_the_client",
    "test_a_packet_whose_padding_or_payload_passes_its_bound_fails_the_client",
    "test_a_refused_sign_in_channel_or_command_fails_the_client",
    "test_a_reply_that_breaks_the_protocol_fails_the_client",
    "test_a_reply_whose_key_gives_no_secret_fails_the_client",
    "test_a_reply_whose_signature_does_not_verify_fails_the_client",
    "test_a_reply_with_another_host_key_fails_the_client",
    "test_a_sealed_packet_whose_tag_breaks_fails_the_client",
    "test_a_step_of_a_client_that_did_not_begin_or_failed_does_no_work",
    "test_a_step_waits_for_the_connection_and_then_sends_the_version",
    "test_a_version_past_its_room_fails",
    "test_a_version_still_on_its_way_waits_and_a_long_line_with_none_fails",
    "test_a_write_that_meets_the_end_fails_the_client_and_a_short_one_waits",
    "test_an_empty_packet_ends_the_turn_and_a_turn_with_no_cell_reads_none",
    "test_an_offer_past_its_bound_fails_the_client",
    "test_an_offer_with_no_algorithm_of_the_client_fails_it",
    "test_data_past_the_window_fails_the_client_once_the_read_data_makes_no_room",
    "test_known_hosts_finds_the_hashed_name_of_a_host_on_another_port",
    "test_known_hosts_finds_the_key_on_a_hashed_line_past_the_others",
    "test_known_hosts_passes_over_names_and_keys_that_do_not_hold",
    "test_known_hosts_takes_a_salt_as_long_as_the_block_of_its_hash",
    "test_known_hosts_that_cannot_be_read_names_no_key",
    "test_the_channel_takes_its_window_its_data_and_its_errors",
    "test_the_client_signs_in_and_opens_its_channel_and_runs_its_command",
    "test_the_client_takes_the_old_name_of_the_exchange_from_a_list",
    "test_the_end_closes_the_connection_once_and_leaves_no_key",
    "test_the_end_of_the_channel_ends_the_client",
    "test_the_messages_that_say_no_more_change_nothing",
    "test_the_paths_come_from_the_home_of_the_reader",
    "test_the_transport_reads_the_data_and_gives_the_window_back_at_half",
    "test_the_transport_reads_the_end_once_the_data_is_gone",
    "test_the_transport_starts_a_new_exchange_once_the_keys_carry_their_bytes",
    "test_the_transport_writes_as_far_as_the_window_the_packet_and_the_data_reach",
    "test_the_transport_writes_nothing_before_the_channel_opens_and_ends_with_the_client",
    "test_the_transport_writes_nothing_past_the_buffer_or_without_a_cell",
    "test_the_version_comes_after_the_servers_own_lines",
    EMBED_NULL};
static const char *const s_fixture_ssh[] = {
    "test_the_client_signs_in_on_the_far_host_and_reads_what_its_command_writes",
    "test_the_link_runs_over_the_client_to_the_far_host_and_goes_on_over_a_new_connection",
    "test_the_client_starts_new_exchanges_of_keys_and_the_link_goes_on_through_each", EMBED_NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_remote_ssh))
    {
        remote_ssh_set_up();
    }
    if (fixture_holds(s_fixture_ssh))
    {
        ssh_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_remote_ssh))
    {
        remote_ssh_tear_down();
    }
    if (fixture_holds(s_fixture_ssh))
    {
        ssh_tear_down();
    }
}
