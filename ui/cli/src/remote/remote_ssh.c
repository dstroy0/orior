// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_ssh.c: the ssh of the remote mode's near end. The transport is RFC 4253 and the key exchange RFC 8731. The
// sign-in is RFC 4252 and the channel RFC 4254. The cipher is chacha20-poly1305@openssh.com, as the file
// PROTOCOL.chacha20poly1305 of OpenSSH states it (remote_ssh.h)
#include "remote_ssh.h"
#include "../../../../includes/codecs/chacha20/chacha20.h"
#include "../../../../includes/codecs/ed25519/ed25519.h"
#include "../../../../includes/codecs/ed25519/x25519.h"
#include "../../../../includes/text/messages/messages.h"
#include "../text/base64.h"
#include "../text/digest.h"

// the messages of the protocol that the client sends or reads (RFC 4250, section 4.1.2)
#define SSH_DISCONNECT 1u
#define SSH_IGNORE 2u
#define SSH_UNIMPLEMENTED 3u
#define SSH_DEBUG 4u
#define SSH_SERVICE_REQUEST 5u
#define SSH_SERVICE_ACCEPT 6u
#define SSH_EXT_INFO 7u
#define SSH_KEXINIT 20u
#define SSH_NEWKEYS 21u
#define SSH_KEX_ECDH_INIT 30u
#define SSH_KEX_ECDH_REPLY 31u
#define SSH_USERAUTH_REQUEST 50u
#define SSH_USERAUTH_FAILURE 51u
#define SSH_USERAUTH_SUCCESS 52u
#define SSH_USERAUTH_BANNER 53u
#define SSH_GLOBAL_REQUEST 80u
#define SSH_REQUEST_FAILURE 82u
#define SSH_CHANNEL_OPEN 90u
#define SSH_CHANNEL_OPEN_CONFIRMATION 91u
#define SSH_CHANNEL_OPEN_FAILURE 92u
#define SSH_CHANNEL_WINDOW_ADJUST 93u
#define SSH_CHANNEL_DATA 94u
#define SSH_CHANNEL_EXTENDED_DATA 95u
#define SSH_CHANNEL_EOF 96u
#define SSH_CHANNEL_CLOSE 97u
#define SSH_CHANNEL_REQUEST 98u
#define SSH_CHANNEL_SUCCESS 99u
#define SSH_CHANNEL_FAILURE 100u

// the version that the client sends, and the names of the algorithms that it offers
#define SSH_CLIENT_VERSION "SSH-2.0-orior_1.0"
#define SSH_KEX "curve25519-sha256"
#define SSH_KEX_OLD "curve25519-sha256@libssh.org"
#define SSH_HOST_KEY "ssh-ed25519"
#define SSH_CIPHER "chacha20-poly1305@openssh.com"
#define SSH_MAC "hmac-sha2-256"

// the bytes of a packet that the client builds or reads at most, and of a tag
#define SSH_PAYLOAD_MAX (CLI_SSH_PACKET_MAX - 64u)
#define SSH_TAG 16ULL

// The bytes of a message as they grow: their cell, its capacity, the count written, and whether a write passed it
typedef struct
{
    unsigned char *bytes;
    unsigned long long capacity;
    unsigned long long at;
    int full;
} SshWriter;

// The bytes of a message as a read goes through them: their cell, their count, the count read, and whether a read
// passed their end
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
    unsigned long long at;
    int bad;
} SshReader;

// `size` bytes of `bytes` put after the bytes before them
static void ssh_put(SshWriter *writer, const void *bytes, unsigned long long size)
{
    // Each cell holds the largest message of its writer, as the user and the command stop at the room of their fields.
    // No write passes its cell, and the coverage report drops the test
    if ((writer->at + size) > writer->capacity) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {                                           // GCOVR_EXCL_START
        writer->full = 1;
        return;
    } // GCOVR_EXCL_STOP
    memor.cpy(&(MemoriaCfg){.dst = &writer->bytes[writer->at], .src = bytes, .bytes = size});
    writer->at += size;
}

static void ssh_put_byte(SshWriter *writer, unsigned int value)
{
    // a byte of the protocol, below 256
    const unsigned char byte = (unsigned char)value;
    ssh_put(writer, &byte, 1ULL);
}

// `value` put as four bytes, the high byte first
static void ssh_put_number(SshWriter *writer, unsigned long long value)
{
    unsigned char bytes[4];
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        // each byte of the low 32 bits, the high one first
        bytes[at] = (unsigned char)((value >> (8u * (3u - at))) & 0xFFULL);
    }
    ssh_put(writer, bytes, 4ULL);
}

static void ssh_put_string(SshWriter *writer, const void *bytes, unsigned long long size)
{
    ssh_put_number(writer, size);
    ssh_put(writer, bytes, size);
}

static void ssh_put_text(SshWriter *writer, const char *text)
{
    ssh_put_string(writer, text, cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}));
}

// The 32 bytes of `big` put as an mpint: its bytes past its leading zeros, and a zero first where its high bit is 1
static void ssh_put_mpint(SshWriter *writer, const unsigned char big[32])
{
    const unsigned long long first = memor.run(&(MemoriaCfg){.src = big, .bytes = 32u, .val = 0u});
    // The reply refuses a secret of zeros before any mpint of it, and each secret holds a byte past its zeros. The
    // coverage report drops the test of `first`, which never fails
    const int signed_high = (first < 32ULL) && ((big[first] & 0x80u) != 0u); // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    ssh_put_number(writer, (32ULL - first) + (signed_high ? 1ULL : 0ULL));
    if (signed_high)
    {
        ssh_put_byte(writer, 0u);
    }
    ssh_put(writer, &big[first], 32ULL - first);
}

static unsigned int ssh_get_byte(SshReader *reader)
{
    if (reader->at >= reader->size)
    {
        reader->bad = 1;
        return 0u;
    }
    reader->at += 1ULL;
    return reader->bytes[reader->at - 1ULL];
}

static unsigned long long ssh_get_number(SshReader *reader)
{
    if ((reader->at + 4ULL) > reader->size)
    {
        reader->bad = 1;
        return 0ULL;
    }
    const unsigned char *const four = &reader->bytes[reader->at];
    reader->at += 4ULL;
    return ((unsigned long long)four[0] << 24u) | ((unsigned long long)four[1] << 16u) |
           ((unsigned long long)four[2] << 8u) | (unsigned long long)four[3];
}

// a string read: its bytes into `bytes` [BORROWS] and its count into `size`
static void ssh_get_string(SshReader *reader, const unsigned char **bytes, unsigned long long *size)
{
    const unsigned long long count = ssh_get_number(reader);
    if (reader->bad || ((reader->at + count) > reader->size))
    {
        reader->bad = 1;
        *bytes = EMBED_NULL;
        *size = 0ULL;
        return;
    }
    *bytes = &reader->bytes[reader->at];
    *size = count;
    reader->at += count;
}

// 1 where the `size` bytes of `bytes` are the text `text`
static int ssh_same(const unsigned char *bytes, unsigned long long size, const char *text)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
    // Each caller reads `bytes` from a whole reader, a list or a file, and no caller gives EMBED_NULL. The coverage
    // report drops the test of EMBED_NULL, which never fails
    return (bytes != EMBED_NULL) && (size == length) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
           (memor.cmp(&(MemoriaCfg){.src = bytes, .other = text, .bytes = size}) == 0);
}

// 1 where the comma list of `size` bytes of `list` names `name`
static int ssh_listed(const unsigned char *list, unsigned long long size, const char *name)
{
    unsigned long long at = 0ULL;
    // Both callers give a list: the offer once its reader is whole, and the names of a line of known_hosts. The test of
    // EMBED_NULL never fails, and the coverage report drops it
    while ((list != EMBED_NULL) && (at <= size)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        const void *const comma = memor.chr(&(MemoriaCfg){.src = &list[at], .val = ',', .bytes = size - at});
        // the comma lies within the list, after `at`
        const unsigned long long end =
            (comma != EMBED_NULL) ? (unsigned long long)((const unsigned char *)comma - list) : size;
        if (ssh_same(&list[at], end - at, name))
        {
            return 1;
        }
        at = end + 1ULL;
    }
    return 0;
}

// the client failed, with why
static void ssh_failed(CliRemoteSsh *ssh, const char *why)
{
    if (ssh->state == CLI_SSH_FAILED)
    {
        return;
    }
    VerbaLinea line = {ssh->why, EMBED_SIZEOF(ssh->why), 0ULL};
    mmgr_line_put(&line, why);
    (void)mmgr_line_finish(&line);
    ssh->state = CLI_SSH_FAILED;
}

// the nonce of the packet numbered `number`: four zeros, then the number in eight bytes, the high byte first
static void ssh_nonce(unsigned int number, unsigned char nonce[CHACHA20_NONCE_BYTES])
{
    memor.set(&(MemoriaCfg){.dst = nonce, .val = 0, .bytes = CHACHA20_NONCE_BYTES});
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        // each byte of the number, the high one first
        nonce[8u + at] = (unsigned char)((number >> (8u * (3u - at))) & 0xFFu);
    }
}

// The payload sent as one packet. Before new keys a packet is plain. After them its count goes under the second key,
// and its rest under the first. Poly1305 tags both, and its key is the first block of the first key
static void ssh_packet_sent(CliRemoteSsh *ssh, const unsigned char *payload, unsigned long long size)
{
    const unsigned long long counted = ssh->sealed_out ? 0ULL : 4ULL;
    unsigned long long padding = 8ULL - ((counted + 1ULL + size) % 8ULL);
    padding += (padding < 4ULL) ? 8ULL : 0ULL;
    const unsigned long long length = 1ULL + size + padding;
    const unsigned long long total = 4ULL + length + (ssh->sealed_out ? SSH_TAG : 0ULL);
    if (ssh->out_sent == ssh->out_size)
    {
        ssh->out_sent = 0ULL;
        ssh->out_size = 0ULL;
    }
    if ((ssh->out_size + total) > CLI_SSH_BUFFER)
    {
        ssh_failed(ssh, "the buffer of the connection to the far host is full");
        return;
    }
    unsigned char *const packet = &ssh->out[ssh->out_size];
    SshWriter writer = {packet, total, 0ULL, 0};
    ssh_put_number(&writer, length);
    ssh_put_byte(&writer, (unsigned int)padding);
    ssh_put(&writer, payload, size);
    (void)EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .size = padding,
                     .bytes_out = &packet[5ULL + size]);
    if (ssh->sealed_out)
    {
        unsigned char nonce[CHACHA20_NONCE_BYTES];
        ssh_nonce(ssh->number_out, nonce);
        chacha20_xored(&ssh->key_out[32], 0u, nonce, packet, packet, 4ULL);
        unsigned char block[CHACHA20_BLOCK_BYTES];
        chacha20_block(ssh->key_out, 0u, nonce, block);
        chacha20_xored(ssh->key_out, 1u, nonce, &packet[4], &packet[4], length);
        poly1305(block, packet, 4ULL + length, &packet[4ULL + length]);
    }
    ssh->out_size += total;
    ssh->keys_bytes += size;
    ssh->number_out = (ssh->number_out + 1u) & 0xFFFFFFFFu;
}

// The next whole packet of `in` read, its payload into `payload`, at most SSH_PAYLOAD_MAX bytes, its count into
// `size`. 1, 0 where no whole packet waits, or -1 where a packet breaks the protocol or its tag
static int ssh_packet_taken(CliRemoteSsh *ssh, unsigned char *payload, unsigned long long *size)
{
    if (ssh->in_size < 4ULL)
    {
        return 0;
    }
    unsigned char head[4];
    memor.cpy(&(MemoriaCfg){.dst = head, .src = ssh->in, .bytes = 4u});
    unsigned char nonce[CHACHA20_NONCE_BYTES];
    ssh_nonce(ssh->number_in, nonce);
    if (ssh->sealed_in)
    {
        chacha20_xored(&ssh->key_in[32], 0u, nonce, head, head, 4ULL);
    }
    SshReader reader = {head, 4ULL, 0ULL, 0};
    const unsigned long long length = ssh_get_number(&reader);
    if ((length < 5ULL) || (length > CLI_SSH_PACKET_MAX))
    {
        return -1;
    }
    const unsigned long long total = 4ULL + length + (ssh->sealed_in ? SSH_TAG : 0ULL);
    if (ssh->in_size < total)
    {
        return 0;
    }
    unsigned char *const packet = ssh->in;
    if (ssh->sealed_in)
    {
        unsigned char block[CHACHA20_BLOCK_BYTES];
        chacha20_block(ssh->key_in, 0u, nonce, block);
        unsigned char tag[POLY1305_TAG_BYTES];
        poly1305(block, packet, 4ULL + length, tag);
        if (memor.cmp(&(MemoriaCfg){.src = tag, .other = &packet[4ULL + length], .bytes = SSH_TAG}) != 0)
        {
            return -1;
        }
        chacha20_xored(ssh->key_in, 1u, nonce, &packet[4], &packet[4], length);
    }
    const unsigned long long padding = packet[4];
    if ((padding + 1ULL) > length)
    {
        return -1;
    }
    *size = length - padding - 1ULL;
    if (*size > SSH_PAYLOAD_MAX)
    {
        return -1;
    }
    memor.cpy(&(MemoriaCfg){.dst = payload, .src = &packet[5], .bytes = *size});
    memor.move_down(&(MemoriaCfg){.dst = ssh->in, .src = &ssh->in[total], .bytes = ssh->in_size - total});
    ssh->in_size -= total;
    ssh->number_in = (ssh->number_in + 1u) & 0xFFFFFFFFu;
    ssh->keys_bytes += *size;
    return 1;
}

// a string's count and bytes taken by the hash `sha`
static void ssh_hashed_string(CliSha256 *sha, const void *bytes, unsigned long long size)
{
    unsigned char count[4];
    SshWriter writer = {count, EMBED_SIZEOF(count), 0ULL, 0};
    ssh_put_number(&writer, size);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = sha, .bytes = count, .size = 4ULL);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = sha, .bytes = bytes, .size = size);
}

// The key of `letter` derived from the secret `shared`, the hash of the exchange, and the session's name. Its 64 bytes
// go into `key`: the first hash and the hash that extends it (RFC 4253, section 7.2)
static void ssh_key_derived(const CliRemoteSsh *ssh, const unsigned char shared[32], const unsigned char exchange[32],
                            char letter, unsigned char key[64])
{
    unsigned char secret[40];
    SshWriter writer = {secret, EMBED_SIZEOF(secret), 0ULL, 0};
    ssh_put_mpint(&writer, shared);
    CliSha256 sha;
    EMBED_CALL(cli_digest.sha256_begin, CliDigestCfg, .sha = &sha);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = secret, .size = writer.at);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = exchange, .size = 32ULL);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = &letter, .size = 1ULL);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = ssh->session_id, .size = 32ULL);
    EMBED_CALL(cli_digest.sha256_end, CliDigestCfg, .sha = &sha, .digest = key);
    EMBED_CALL(cli_digest.sha256_begin, CliDigestCfg, .sha = &sha);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = secret, .size = writer.at);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = exchange, .size = 32ULL);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = key, .size = 32ULL);
    EMBED_CALL(cli_digest.sha256_end, CliDigestCfg, .sha = &sha, .digest = &key[32]);
}

// the offer of the client's algorithms built and sent, and kept for the hash of the exchange
static void ssh_offer_sent(CliRemoteSsh *ssh)
{
    SshWriter writer = {ssh->client_offer, EMBED_SIZEOF(ssh->client_offer), 0ULL, 0};
    ssh_put_byte(&writer, SSH_KEXINIT);
    unsigned char cookie[16];
    (void)EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .size = EMBED_SIZEOF(cookie), .bytes_out = cookie);
    ssh_put(&writer, cookie, EMBED_SIZEOF(cookie));
    ssh_put_text(&writer, SSH_KEX "," SSH_KEX_OLD);
    ssh_put_text(&writer, SSH_HOST_KEY);
    ssh_put_text(&writer, SSH_CIPHER);
    ssh_put_text(&writer, SSH_CIPHER);
    ssh_put_text(&writer, SSH_MAC);
    ssh_put_text(&writer, SSH_MAC);
    ssh_put_text(&writer, "none");
    ssh_put_text(&writer, "none");
    ssh_put_text(&writer, "");
    ssh_put_text(&writer, "");
    ssh_put_byte(&writer, 0u);
    ssh_put_number(&writer, 0ULL);
    ssh->client_offer_size = writer.at;
    ssh_packet_sent(ssh, ssh->client_offer, writer.at);
    ssh->offered = 1;
    ssh->exchanging = 1;
}

// The server's offer taken and kept. Its lists must name the algorithms that the client offers. Then the client's key
// of the exchange goes
static void ssh_offer_taken(CliRemoteSsh *ssh, const unsigned char *payload, unsigned long long size)
{
    if (size > EMBED_SIZEOF(ssh->server_offer))
    {
        ssh_failed(ssh, "the far host's offer of algorithms passes its bound");
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = ssh->server_offer, .src = payload, .bytes = size});
    ssh->server_offer_size = size;
    // the server's offer starts a new exchange, and the client answers with an offer of its own where it sent none
    if (!ssh->offered)
    {
        ssh_offer_sent(ssh);
    }
    SshReader reader = {payload, size, 17ULL, 0};
    const unsigned char *lists[6];
    unsigned long long sizes[6];
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        ssh_get_string(&reader, &lists[at], &sizes[at]);
    }
    const int agreed = !reader.bad &&
                       (ssh_listed(lists[0], sizes[0], SSH_KEX) || ssh_listed(lists[0], sizes[0], SSH_KEX_OLD)) &&
                       ssh_listed(lists[1], sizes[1], SSH_HOST_KEY) && ssh_listed(lists[2], sizes[2], SSH_CIPHER) &&
                       ssh_listed(lists[3], sizes[3], SSH_CIPHER);
    if (!agreed)
    {
        ssh_failed(ssh, "the far host offers no " SSH_KEX ", " SSH_HOST_KEY " or " SSH_CIPHER);
        return;
    }
    (void)EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .size = 32ULL, .bytes_out = ssh->exchange_secret);
    x25519_public_of(ssh->exchange_public, ssh->exchange_secret);
    unsigned char message[64];
    SshWriter writer = {message, EMBED_SIZEOF(message), 0ULL, 0};
    ssh_put_byte(&writer, SSH_KEX_ECDH_INIT);
    ssh_put_string(&writer, ssh->exchange_public, 32ULL);
    ssh_packet_sent(ssh, message, writer.at);
    ssh->state = (ssh->exchanges == 0u) ? CLI_SSH_KEYS : ssh->state;
}

// The server's reply of the exchange taken. Its host key must be the known one, and its signature of the hash of the
// exchange must verify. The keys of each way come from the shared secret, and the client sends NEWKEYS
static void ssh_reply_taken(CliRemoteSsh *ssh, const unsigned char *payload, unsigned long long size)
{
    SshReader reader = {payload, size, 1ULL, 0};
    const unsigned char *host_blob = EMBED_NULL;
    unsigned long long host_blob_size = 0ULL;
    const unsigned char *far_public = EMBED_NULL;
    unsigned long long far_public_size = 0ULL;
    const unsigned char *signature_blob = EMBED_NULL;
    unsigned long long signature_blob_size = 0ULL;
    ssh_get_string(&reader, &host_blob, &host_blob_size);
    ssh_get_string(&reader, &far_public, &far_public_size);
    ssh_get_string(&reader, &signature_blob, &signature_blob_size);
    SshReader host = {host_blob, host_blob_size, 0ULL, 0};
    const unsigned char *host_type = EMBED_NULL;
    unsigned long long host_type_size = 0ULL;
    const unsigned char *host_key = EMBED_NULL;
    unsigned long long host_key_size = 0ULL;
    ssh_get_string(&host, &host_type, &host_type_size);
    ssh_get_string(&host, &host_key, &host_key_size);
    SshReader signed_reader = {signature_blob, signature_blob_size, 0ULL, 0};
    const unsigned char *signature_type = EMBED_NULL;
    unsigned long long signature_type_size = 0ULL;
    const unsigned char *signature = EMBED_NULL;
    unsigned long long signature_size = 0ULL;
    ssh_get_string(&signed_reader, &signature_type, &signature_type_size);
    ssh_get_string(&signed_reader, &signature, &signature_size);
    if (reader.bad || host.bad || signed_reader.bad || (far_public_size != 32ULL) || (host_key_size != 32ULL) ||
        (signature_size != 64ULL) || !ssh_same(host_type, host_type_size, SSH_HOST_KEY) ||
        !ssh_same(signature_type, signature_type_size, SSH_HOST_KEY))
    {
        ssh_failed(ssh, "the far host's reply of the key exchange breaks the protocol");
        return;
    }
    if (memor.cmp(&(MemoriaCfg){.src = host_key, .other = ssh->host_key, .bytes = 32u}) != 0)
    {
        ssh_failed(ssh, "the far host's key is not the key that known_hosts names for it");
        return;
    }
    unsigned char shared[32];
    x25519(shared, ssh->exchange_secret, far_public);
    unsigned char none[32] = {0};
    if (memor.cmp(&(MemoriaCfg){.src = shared, .other = none, .bytes = 32u}) == 0)
    {
        ssh_failed(ssh, "the far host's key of the exchange gives no secret");
        return;
    }
    // the hash of the exchange: both versions, both offers, the host key, both keys of the exchange and the secret
    CliSha256 sha;
    EMBED_CALL(cli_digest.sha256_begin, CliDigestCfg, .sha = &sha);
    ssh_hashed_string(&sha, SSH_CLIENT_VERSION, EMBED_SIZEOF(SSH_CLIENT_VERSION) - 1u);
    ssh_hashed_string(&sha, ssh->server_version, ssh->server_version_size);
    ssh_hashed_string(&sha, ssh->client_offer, ssh->client_offer_size);
    ssh_hashed_string(&sha, ssh->server_offer, ssh->server_offer_size);
    ssh_hashed_string(&sha, host_blob, host_blob_size);
    ssh_hashed_string(&sha, ssh->exchange_public, 32ULL);
    ssh_hashed_string(&sha, far_public, 32ULL);
    unsigned char secret[40];
    SshWriter writer = {secret, EMBED_SIZEOF(secret), 0ULL, 0};
    ssh_put_mpint(&writer, shared);
    EMBED_CALL(cli_digest_sha.sha256_alloc, CliDigestShaCfg, .sha = &sha, .bytes = secret, .size = writer.at);
    unsigned char exchange[32];
    EMBED_CALL(cli_digest.sha256_end, CliDigestCfg, .sha = &sha, .digest = exchange);
    if (!ed25519_verify(host_key, exchange, 32u, signature))
    {
        ssh_failed(ssh, "the far host's signature of the key exchange does not verify");
        return;
    }
    // the hash of the first exchange names the session, and every later exchange keeps that name
    if (ssh->exchanges == 0u)
    {
        memor.cpy(&(MemoriaCfg){.dst = ssh->session_id, .src = exchange, .bytes = 32u});
    }
    ssh_key_derived(ssh, shared, exchange, 'C', ssh->next_out);
    ssh_key_derived(ssh, shared, exchange, 'D', ssh->next_in);
    memor.set(&(MemoriaCfg){.dst = ssh->exchange_secret, .val = 0, .bytes = EMBED_SIZEOF(ssh->exchange_secret)});
    // NEWKEYS goes under the old keys, and each packet after it under the new ones
    const unsigned char newkeys = SSH_NEWKEYS;
    ssh_packet_sent(ssh, &newkeys, 1ULL);
    memor.cpy(&(MemoriaCfg){.dst = ssh->key_out, .src = ssh->next_out, .bytes = EMBED_SIZEOF(ssh->key_out)});
    ssh->sealed_out = 1;
    ssh->exchanging = 0;
}

// the answers that the client owes, kept back through an exchange of keys and sent once it ends
static void ssh_owed_sent(CliRemoteSsh *ssh)
{
    for (; ssh->owed_requests > 0u; ssh->owed_requests -= 1u)
    {
        const unsigned char failure = SSH_REQUEST_FAILURE;
        ssh_packet_sent(ssh, &failure, 1ULL);
    }
    for (; ssh->owed_channel > 0u; ssh->owed_channel -= 1u)
    {
        unsigned char message[8];
        SshWriter writer = {message, EMBED_SIZEOF(message), 0ULL, 0};
        ssh_put_byte(&writer, SSH_CHANNEL_FAILURE);
        ssh_put_number(&writer, ssh->far_channel);
        ssh_packet_sent(ssh, message, writer.at);
    }
}

// the request of the sign-in with the reader's key, signed over the session's name and the request
static void ssh_sign_in_sent(CliRemoteSsh *ssh)
{
    unsigned char blob[64];
    SshWriter key = {blob, EMBED_SIZEOF(blob), 0ULL, 0};
    ssh_put_text(&key, SSH_HOST_KEY);
    ssh_put_string(&key, ssh->public_key, 32ULL);
    unsigned char request[1024];
    SshWriter writer = {request, EMBED_SIZEOF(request), 0ULL, 0};
    ssh_put_byte(&writer, SSH_USERAUTH_REQUEST);
    ssh_put_text(&writer, ssh->user);
    ssh_put_text(&writer, "ssh-connection");
    ssh_put_text(&writer, "publickey");
    ssh_put_byte(&writer, 1u);
    ssh_put_text(&writer, SSH_HOST_KEY);
    ssh_put_string(&writer, blob, key.at);
    unsigned char signed_data[1200];
    SshWriter data = {signed_data, EMBED_SIZEOF(signed_data), 0ULL, 0};
    ssh_put_string(&data, ssh->session_id, 32ULL);
    ssh_put(&data, request, writer.at);
    unsigned char signature[ED25519_SIGNATURE_BYTES];
    ed25519_signed(ssh->seed, ssh->public_key, signed_data, data.at, signature);
    unsigned char signature_blob[96];
    SshWriter signed_writer = {signature_blob, EMBED_SIZEOF(signature_blob), 0ULL, 0};
    ssh_put_text(&signed_writer, SSH_HOST_KEY);
    ssh_put_string(&signed_writer, signature, ED25519_SIGNATURE_BYTES);
    ssh_put_string(&writer, signature_blob, signed_writer.at);
    // No write passes its cell (ssh_put), and the test never passes. The coverage report drops it
    if (writer.full || data.full) // GCOVR_EXCL_BR_WITHOUT_HIT: 2/4
    {                             // GCOVR_EXCL_START
        ssh_failed(ssh, "the request of the sign-in passes its bound");
        return;
    } // GCOVR_EXCL_STOP
    ssh_packet_sent(ssh, request, writer.at);
}

// the channel's data that came put after the data before it, where the window left room for it
static void ssh_data_taken(CliRemoteSsh *ssh, const unsigned char *bytes, unsigned long long size)
{
    if (ssh->data_taken == ssh->data_size)
    {
        ssh->data_taken = 0ULL;
        ssh->data_size = 0ULL;
    }
    if ((ssh->data_size + size) > CLI_SSH_BUFFER)
    {
        memor.move_down(&(MemoriaCfg){
            .dst = ssh->data, .src = &ssh->data[ssh->data_taken], .bytes = ssh->data_size - ssh->data_taken});
        ssh->data_size -= ssh->data_taken;
        ssh->data_taken = 0ULL;
    }
    if ((ssh->data_size + size) > CLI_SSH_BUFFER)
    {
        ssh_failed(ssh, "the far host sent past the channel's window");
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = &ssh->data[ssh->data_size], .src = bytes, .bytes = size});
    ssh->data_size += size;
}

// a message of the channel or of the connection sent where the channel is up: the channel's number and the rest
static void ssh_channel_sent(CliRemoteSsh *ssh, unsigned int kind, const unsigned char *rest, unsigned long long size)
{
    unsigned char message[64];
    SshWriter writer = {message, EMBED_SIZEOF(message), 0ULL, 0};
    ssh_put_byte(&writer, kind);
    ssh_put_number(&writer, ssh->far_channel);
    ssh_put(&writer, rest, size);
    ssh_packet_sent(ssh, message, writer.at);
}

// The messages after the keys, by the client's state: the service, the sign-in, the channel, and its data
static void ssh_message_taken(CliRemoteSsh *ssh, const unsigned char *payload, unsigned long long size)
{
    const unsigned int kind = payload[0];
    SshReader reader = {payload, size, 1ULL, 0};
    if ((kind == SSH_IGNORE) || (kind == SSH_DEBUG) || (kind == SSH_UNIMPLEMENTED) || (kind == SSH_EXT_INFO) ||
        (kind == SSH_USERAUTH_BANNER))
    {
        return;
    }
    if (kind == SSH_DISCONNECT)
    {
        (void)ssh_get_number(&reader);
        const unsigned char *reason = EMBED_NULL;
        unsigned long long reason_size = 0ULL;
        ssh_get_string(&reader, &reason, &reason_size);
        char why[256];
        VerbaLinea line = {why, EMBED_SIZEOF(why), 0ULL};
        mmgr_line_put(&line, command_line_message("remote-ssh.far-host-ended-connection"));
        mmgr_line_put_n(&line, (const char *)reason, (reason_size < 200ULL) ? reason_size : 200ULL);
        (void)mmgr_line_finish(&line);
        ssh_failed(ssh, why);
        return;
    }
    if (kind == SSH_GLOBAL_REQUEST)
    {
        const unsigned char *name = EMBED_NULL;
        unsigned long long name_size = 0ULL;
        ssh_get_string(&reader, &name, &name_size);
        if (ssh_get_byte(&reader) != 0u)
        {
            ssh->owed_requests += 1u;
            if (!ssh->exchanging)
            {
                ssh_owed_sent(ssh);
            }
        }
        return;
    }
    if (kind == SSH_SERVICE_ACCEPT)
    {
        ssh_sign_in_sent(ssh);
        return;
    }
    if (kind == SSH_USERAUTH_FAILURE)
    {
        ssh_failed(ssh, "the far host refused the reader's key");
        return;
    }
    if (kind == SSH_USERAUTH_SUCCESS)
    {
        unsigned char message[64];
        SshWriter writer = {message, EMBED_SIZEOF(message), 0ULL, 0};
        ssh_put_byte(&writer, SSH_CHANNEL_OPEN);
        ssh_put_text(&writer, "session");
        ssh_put_number(&writer, 0ULL);
        ssh_put_number(&writer, CLI_SSH_WINDOW);
        ssh_put_number(&writer, CLI_SSH_DATA_MAX);
        ssh_packet_sent(ssh, message, writer.at);
        ssh->state = CLI_SSH_CHANNEL;
        return;
    }
    if (kind == SSH_CHANNEL_OPEN_CONFIRMATION)
    {
        (void)ssh_get_number(&reader);
        // a channel's number of the far host, its window and its most bytes of a packet, each 32 bits
        ssh->far_channel = (unsigned int)ssh_get_number(&reader);
        ssh->far_window = ssh_get_number(&reader);
        ssh->far_packet = ssh_get_number(&reader);
        unsigned char rest[600];
        SshWriter writer = {rest, EMBED_SIZEOF(rest), 0ULL, 0};
        ssh_put_text(&writer, "exec");
        ssh_put_byte(&writer, 1u);
        ssh_put_text(&writer, ssh->command);
        unsigned char message[640];
        SshWriter request = {message, EMBED_SIZEOF(message), 0ULL, 0};
        ssh_put_byte(&request, SSH_CHANNEL_REQUEST);
        ssh_put_number(&request, ssh->far_channel);
        ssh_put(&request, rest, writer.at);
        ssh_packet_sent(ssh, message, request.at);
        return;
    }
    if (kind == SSH_CHANNEL_OPEN_FAILURE)
    {
        ssh_failed(ssh, "the far host refused the channel");
        return;
    }
    if (kind == SSH_CHANNEL_SUCCESS)
    {
        ssh->state = CLI_SSH_OPEN;
        return;
    }
    if (kind == SSH_CHANNEL_FAILURE)
    {
        ssh_failed(ssh, "the far host refused the command");
        return;
    }
    if (kind == SSH_CHANNEL_WINDOW_ADJUST)
    {
        (void)ssh_get_number(&reader);
        ssh->far_window += ssh_get_number(&reader);
        return;
    }
    if ((kind == SSH_CHANNEL_DATA) || (kind == SSH_CHANNEL_EXTENDED_DATA))
    {
        (void)ssh_get_number(&reader);
        const unsigned long long stream = (kind == SSH_CHANNEL_EXTENDED_DATA) ? ssh_get_number(&reader) : 0ULL;
        const unsigned char *bytes = EMBED_NULL;
        unsigned long long bytes_size = 0ULL;
        ssh_get_string(&reader, &bytes, &bytes_size);
        if (reader.bad)
        {
            ssh_failed(ssh, "the far host's data breaks the protocol");
        }
        else if (kind == SSH_CHANNEL_DATA)
        {
            ssh_data_taken(ssh, bytes, bytes_size);
        }
        else if (stream == 1ULL)
        {
            // the far command's errors, the last of them kept
            VerbaLinea line = {ssh->errors, EMBED_SIZEOF(ssh->errors), 0ULL};
            mmgr_line_put_n(&line, (const char *)bytes, bytes_size);
            ssh->errors_size = mmgr_line_finish(&line);
        }
        return;
    }
    if (kind == SSH_CHANNEL_REQUEST)
    {
        (void)ssh_get_number(&reader);
        const unsigned char *name = EMBED_NULL;
        unsigned long long name_size = 0ULL;
        ssh_get_string(&reader, &name, &name_size);
        if (ssh_get_byte(&reader) != 0u)
        {
            ssh->owed_channel += 1u;
            if (!ssh->exchanging)
            {
                ssh_owed_sent(ssh);
            }
        }
        return;
    }
    if ((kind == SSH_CHANNEL_EOF) || (kind == SSH_CHANNEL_CLOSE))
    {
        ssh->far_ended = 1;
        if (kind == SSH_CHANNEL_CLOSE)
        {
            ssh_channel_sent(ssh, SSH_CHANNEL_CLOSE, EMBED_NULL, 0ULL);
            ssh->state = (ssh->state == CLI_SSH_OPEN) ? CLI_SSH_ENDED : ssh->state;
            if (ssh->state != CLI_SSH_ENDED)
            {
                ssh_failed(ssh, "the far host closed the channel before the command ran");
            }
        }
        return;
    }
}

// The server's version line read, where one came whole, and the client's offer sent after it. Lines before it are the
// server's own, and the client passes over them
static void ssh_version_taken(CliRemoteSsh *ssh)
{
    while ((ssh->state == CLI_SSH_VERSION) && (ssh->in_size > 0ULL))
    {
        const void *const end = memor.chr(&(MemoriaCfg){.src = ssh->in, .val = '\n', .bytes = ssh->in_size});
        if (end == EMBED_NULL)
        {
            if (ssh->in_size > 1024ULL)
            {
                ssh_failed(ssh, "the far host sent no version of ssh");
            }
            return;
        }
        // the end of the line lies within the bytes read
        const unsigned long long line = (unsigned long long)((const unsigned char *)end - ssh->in) + 1ULL;
        unsigned long long text = line - 1ULL;
        text -= ((text > 0ULL) && (ssh->in[text - 1ULL] == '\r')) ? 1ULL : 0ULL;
        if ((text >= 8ULL) && (memor.cmp(&(MemoriaCfg){.src = ssh->in, .other = "SSH-2.0-", .bytes = 8u}) == 0))
        {
            if (text >= EMBED_SIZEOF(ssh->server_version))
            {
                ssh_failed(ssh, "the far host's version passes its bound");
                return;
            }
            memor.cpy(&(MemoriaCfg){.dst = ssh->server_version, .src = ssh->in, .bytes = text});
            ssh->server_version_size = text;
            ssh->state = CLI_SSH_KEYS;
            ssh_offer_sent(ssh);
        }
        memor.move_down(&(MemoriaCfg){.dst = ssh->in, .src = &ssh->in[line], .bytes = ssh->in_size - line});
        ssh->in_size -= line;
    }
}

// What one call of ssh_packets_taken works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned char payload[SSH_PAYLOAD_MAX];
} CliSshPacketsTakenCell;

// ssh_packets_taken, working in `cell`
static void ssh_packets_taken_with(CliRemoteSsh *ssh, CliSshPacketsTakenCell *cell)
{
    unsigned long long size = 0ULL;
    while ((ssh->state != CLI_SSH_FAILED) && (ssh->state != CLI_SSH_VERSION))
    {
        const int taken = ssh_packet_taken(ssh, cell->payload, &size);
        if (taken < 0)
        {
            ssh_failed(ssh, "a packet of the far host breaks the protocol or its tag");
            return;
        }
        if ((taken == 0) || (size == 0ULL))
        {
            return;
        }
        const unsigned int kind = cell->payload[0];
        if (kind == SSH_KEXINIT)
        {
            ssh_offer_taken(ssh, cell->payload, size);
        }
        else if (kind == SSH_KEX_ECDH_REPLY)
        {
            ssh_reply_taken(ssh, cell->payload, size);
        }
        else if (kind == SSH_NEWKEYS)
        {
            // each packet after the server's NEWKEYS comes under the new keys, and the exchange ends
            memor.cpy(&(MemoriaCfg){.dst = ssh->key_in, .src = ssh->next_in, .bytes = EMBED_SIZEOF(ssh->key_in)});
            ssh->sealed_in = 1;
            ssh->exchanges += 1u;
            ssh->offered = 0;
            ssh->keys_bytes = 0ULL;
            ssh->keys_ms = ssh->now_ms;
            if (ssh->exchanges == 1u)
            {
                unsigned char message[32];
                SshWriter writer = {message, EMBED_SIZEOF(message), 0ULL, 0};
                ssh_put_byte(&writer, SSH_SERVICE_REQUEST);
                ssh_put_text(&writer, "ssh-userauth");
                ssh_packet_sent(ssh, message, writer.at);
                ssh->state = CLI_SSH_SIGN_IN;
            }
            else if (!ssh->exchanging)
            {
                ssh_owed_sent(ssh);
            }
        }
        else
        {
            ssh_message_taken(ssh, cell->payload, size);
        }
    }
}

// Each whole packet taken by the client's state: the offers, the reply and NEWKEYS of the exchange, then the rest
static void ssh_packets_taken(CliRemoteSsh *ssh)
{
    CliSshPacketsTakenCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_remote_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    ssh_packets_taken_with(ssh, cell);
    g_platform_guard->buf_release(cell, g_remote_owner);
}

// The reader's ssh-ed25519 key read from the file at `path`, of OpenSSH's format with no passphrase: its seed and its
// public key. 1, or 0 with why given
static int ssh_key_read(CliRemoteSsh *ssh, const char *path, VerbaLinea *err_msg)
{
    char text_text[8192];
    unsigned char blob[4096];
    unsigned long long size = 0ULL;
    if (!platform_file_read(path, text_text, EMBED_SIZEOF(text_text) - 1u, &size))
    {
        command_line_message_put(&(MessageCfg){.id = "remote-ssh.cannot-read-key-remote",
                                               .out = err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
        return 0;
    }
    text_text[size] = '\0';
    const char *const begin =
        cellul.find(&(CatenaFinitaCfg){.src = text_text, .cap = size, .other = "KEY-----", .other_cap = POOL_BYTES});
    const char *const end =
        (begin != EMBED_NULL) ? cellul.find(&(CatenaFinitaCfg){
                                    .src = begin + 8, .cap = POOL_BYTES, .other = "-----END", .other_cap = POOL_BYTES})
                              : EMBED_NULL;
    unsigned long long blob_size = 0ULL;
    // the base64 lies between the two lines of the key's frame
    const int decoded =
        (end != EMBED_NULL) && EMBED_CALL(cli_base64_text.unbase64, CliBase64TextCfg, .text = begin + 8,
                                          .length = (unsigned long long)(end - (begin + 8)), .out_bytes = blob,
                                          .capacity = EMBED_SIZEOF(blob), .size_pointer = &blob_size);
    static const char s_magic[] = "openssh-key-v1";
    SshReader reader = {blob, blob_size, EMBED_SIZEOF(s_magic), 0};
    const unsigned char *cipher = EMBED_NULL;
    unsigned long long cipher_size = 0ULL;
    const unsigned char *field = EMBED_NULL;
    unsigned long long field_size = 0ULL;
    ssh_get_string(&reader, &cipher, &cipher_size);
    ssh_get_string(&reader, &field, &field_size);
    ssh_get_string(&reader, &field, &field_size);
    const unsigned long long keys = ssh_get_number(&reader);
    ssh_get_string(&reader, &field, &field_size);
    const unsigned char *secret = EMBED_NULL;
    unsigned long long secret_size = 0ULL;
    ssh_get_string(&reader, &secret, &secret_size);
    SshReader inner = {secret, secret_size, 0ULL, 0};
    const unsigned long long check = ssh_get_number(&inner);
    const unsigned long long check_again = ssh_get_number(&inner);
    const unsigned char *type = EMBED_NULL;
    unsigned long long type_size = 0ULL;
    ssh_get_string(&inner, &type, &type_size);
    const unsigned char *public_key = EMBED_NULL;
    unsigned long long public_size = 0ULL;
    ssh_get_string(&inner, &public_key, &public_size);
    const unsigned char *private_key = EMBED_NULL;
    unsigned long long private_size = 0ULL;
    ssh_get_string(&inner, &private_key, &private_size);
    const int whole = decoded && (blob_size > EMBED_SIZEOF(s_magic)) &&
                      (memor.cmp(&(MemoriaCfg){.src = blob, .other = s_magic, .bytes = EMBED_SIZEOF(s_magic)}) == 0) &&
                      !reader.bad && !inner.bad && (keys == 1ULL) && (check == check_again) &&
                      ssh_same(type, type_size, SSH_HOST_KEY) && (public_size == 32ULL) && (private_size == 64ULL);
    if (!whole || !ssh_same(cipher, cipher_size, "none"))
    {
        command_line_message_put(
            &(MessageCfg){.id = whole ? "remote-ssh.key-remote-mode-locked" : "remote-ssh.key-remote-mode-no",
                          .out = err_msg,
                          .names = (const char *const[]){"path"},
                          .values = (const char *const[]){path},
                          .count = 1u});
        memor.set(&(MemoriaCfg){.dst = blob, .val = 0, .bytes = EMBED_SIZEOF(blob)});
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = ssh->seed, .src = private_key, .bytes = 32u});
    memor.cpy(&(MemoriaCfg){.dst = ssh->public_key, .src = public_key, .bytes = 32u});
    // the secret leaves no copy behind in the buffers of the read
    memor.set(&(MemoriaCfg){.dst = blob, .val = 0, .bytes = EMBED_SIZEOF(blob)});
    memor.set(&(MemoriaCfg){.dst = text_text, .val = 0, .bytes = EMBED_SIZEOF(text_text)});
    return 1;
}

// The HMAC-SHA1 of `message` with `key` into `digest`, as RFC 2104 states it, for the names that known_hosts hashes
static void ssh_hmac_sha1(const unsigned char *key, unsigned long long key_size, const char *message,
                          unsigned char digest[20])
{
    unsigned char padded[64] = {0};
    memor.cpy(&(MemoriaCfg){.dst = padded, .src = key, .bytes = (key_size < 64ULL) ? key_size : 64ULL});
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = message, .cap = 512u});
    unsigned char inner[64u + 512u];
    unsigned char outer[64u + 20u];
    for (unsigned int at = 0u; at < 64u; at += 1u)
    {
        inner[at] = (unsigned char)(padded[at] ^ 0x36u);
        outer[at] = (unsigned char)(padded[at] ^ 0x5Cu);
    }
    memor.cpy(&(MemoriaCfg){.dst = &inner[64], .src = message, .bytes = length});
    EMBED_CALL(cli_digest_bytes_size.sha1_bytes, CliDigestBytesSizeCfg, .bytes = inner, .size = 64ULL + length,
               .digest = &outer[64]);
    EMBED_CALL(cli_digest_bytes_size.sha1_bytes, CliDigestBytesSizeCfg, .bytes = outer, .size = EMBED_SIZEOF(outer),
               .digest = digest);
}

// 1 where the names of a line of known_hosts, `size` bytes of `names`, name `host`, plainly or as a hash
static int ssh_names_host(const char *names, unsigned long long size, const char *host)
{
    if ((size > 3ULL) && (memor.cmp(&(MemoriaCfg){.src = names, .other = "|1|", .bytes = 3u}) == 0))
    {
        const void *const bar = memor.chr(&(MemoriaCfg){.src = &names[3], .val = '|', .bytes = size - 3ULL});
        if (bar == EMBED_NULL)
        {
            return 0;
        }
        // the bar lies within the names
        const unsigned long long salt_end = (unsigned long long)((const char *)bar - names);
        unsigned char salt[64];
        unsigned char hash[64];
        unsigned long long salt_size = 0ULL;
        unsigned long long hash_size = 0ULL;
        const int read =
            EMBED_CALL(cli_base64_text.unbase64, CliBase64TextCfg, .text = &names[3], .length = salt_end - 3ULL,
                       .out_bytes = salt, .capacity = EMBED_SIZEOF(salt), .size_pointer = &salt_size) &&
            EMBED_CALL(cli_base64_text.unbase64, CliBase64TextCfg, .text = &names[salt_end + 1ULL],
                       .length = size - salt_end - 1ULL, .out_bytes = hash, .capacity = EMBED_SIZEOF(hash),
                       .size_pointer = &hash_size);
        unsigned char digest[20];
        ssh_hmac_sha1(salt, salt_size, host, digest);
        return read && (hash_size == 20ULL) &&
               (memor.cmp(&(MemoriaCfg){.src = digest, .other = hash, .bytes = 20u}) == 0);
    }
    return ssh_listed((const unsigned char *)names, size, host);
}

// The host key of `host` read from the file at `path`: the key of its ssh-ed25519 line. 1, or 0 with why given
static int ssh_known_read(CliRemoteSsh *ssh, const char *path, VerbaLinea *err_msg)
{
    unsigned long long size = 0ULL;
    // the file is temporary here, and the call takes the one key that it needs
    char *const text = (platform_file_size(path, &size) && (size < (16ULL << 20u)))
                           ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_remote_owner)
                           : EMBED_NULL;
    int found = (text != EMBED_NULL) && platform_file_read(path, text, size, &size);
    // the name of a host on a port past 22 is the host in brackets, then the port
    char name[300];
    VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
    if (ssh->port != 22u)
    {
        mmgr_line_ch(&named, '[');
    }
    mmgr_line_put(&named, ssh->host);
    if (ssh->port != 22u)
    {
        mmgr_line_put(&named, "]:");
        mmgr_line_decimal(&named, ssh->port, 1u);
    }
    (void)mmgr_line_finish(&named);
    int matched = 0;
    unsigned long long at = 0ULL;
    while (found && !matched && (at < size))
    {
        const void *const end = memor.chr(&(MemoriaCfg){.src = &text[at], .val = '\n', .bytes = size - at});
        // the end of the line lies within the file
        const unsigned long long line_end = (end != EMBED_NULL) ? (unsigned long long)((const char *)end - text) : size;
        const unsigned long long names_end =
            at + cellul.span_not(&(CatenaFinitaCfg){.src = &text[at], .cap = line_end - at, .other = " \t"});
        const unsigned long long type_at =
            names_end +
            cellul.span(&(CatenaFinitaCfg){.src = &text[names_end], .cap = line_end - names_end, .other = " \t"});
        const unsigned long long type_end =
            type_at +
            cellul.span_not(&(CatenaFinitaCfg){.src = &text[type_at], .cap = line_end - type_at, .other = " \t"});
        const unsigned long long key_at =
            type_end +
            cellul.span(&(CatenaFinitaCfg){.src = &text[type_end], .cap = line_end - type_end, .other = " \t"});
        const unsigned long long key_end =
            key_at +
            cellul.span_not(&(CatenaFinitaCfg){.src = &text[key_at], .cap = line_end - key_at, .other = " \t\r"});
        if (ssh_same((const unsigned char *)&text[type_at], type_end - type_at, SSH_HOST_KEY) &&
            ssh_names_host(&text[at], names_end - at, name))
        {
            unsigned char blob[128];
            unsigned long long blob_size = 0ULL;
            const int decoded = EMBED_CALL(cli_base64_text.unbase64, CliBase64TextCfg, .text = &text[key_at],
                                           .length = key_end - key_at, .out_bytes = blob,
                                           .capacity = EMBED_SIZEOF(blob), .size_pointer = &blob_size);
            SshReader reader = {blob, blob_size, 0ULL, 0};
            const unsigned char *type = EMBED_NULL;
            unsigned long long type_size = 0ULL;
            const unsigned char *key = EMBED_NULL;
            unsigned long long key_size = 0ULL;
            ssh_get_string(&reader, &type, &type_size);
            ssh_get_string(&reader, &key, &key_size);
            if (decoded && !reader.bad && (key_size == 32ULL))
            {
                memor.cpy(&(MemoriaCfg){.dst = ssh->host_key, .src = key, .bytes = 32u});
                matched = 1;
            }
        }
        at = line_end + 1ULL;
    }
    g_platform_guard->buf_release(text, g_remote_owner);
    if (!matched)
    {
        command_line_message_put(&(MessageCfg){.id = "remote-ssh.known-hosts-no-ssh",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
    }
    return matched;
}

int cli_remote_ssh_paths(const CliRemoteSshCfg *args)
{
    char home[PATH_MAX_LEN];
    const int named = (platform_environment("HOME", home, EMBED_SIZEOF(home)) != 0ULL) ||
                      (platform_environment("USERPROFILE", home, EMBED_SIZEOF(home)) != 0ULL);
    VerbaLinea key = {args->key_path_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&key, home);
    mmgr_line_put(&key, "/.ssh/id_ed25519");
    VerbaLinea known = {args->known_hosts_path_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&known, home);
    mmgr_line_put(&known, "/.ssh/known_hosts");
    return named && (mmgr_line_finish(&key) != 0ULL) && (mmgr_line_finish(&known) != 0ULL);
}

int cli_remote_ssh_begun(const CliRemoteSshCfg *args)
{
    CliRemoteSsh *const ssh = args->ssh;
    memor.set(&(MemoriaCfg){.dst = ssh, .val = 0, .bytes = EMBED_SIZEOF(*ssh)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = ssh->host, .src = args->host, .cap = EMBED_SIZEOF(ssh->host)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = ssh->user, .src = args->user, .cap = EMBED_SIZEOF(ssh->user)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = ssh->command, .src = args->command, .cap = EMBED_SIZEOF(ssh->command)});
    ssh->port = (args->port != 0u) ? args->port : 22u;
    ssh->rekey_bytes = (args->rekey_bytes != 0ULL) ? args->rekey_bytes : CLI_SSH_REKEY_BYTES;
    if (!ssh_key_read(ssh, args->key_path, args->err_msg) ||
        !ssh_known_read(ssh, args->known_hosts_path, args->err_msg))
    {
        return 0;
    }
    if (!platform_tcp_begun(ssh->host, ssh->port, &ssh->stream))
    {
        command_line_message_put(&(MessageCfg){.id = "remote-ssh.no-connection-could-begin",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"host"},
                                               .values = (const char *const[]){ssh->host},
                                               .count = 1u});
        return 0;
    }
    ssh->streamed = 1;
    ssh->state = CLI_SSH_CONNECTING;
    ssh->begun_ms = args->now_ms;
    return 1;
}

// The window given back to the far host once the link read half of it, while no exchange of keys runs. The step calls
// it too. A window that an exchange kept back then goes once the exchange ends
static void ssh_window_given(CliRemoteSsh *ssh)
{
    if ((ssh->taken_since_window >= (CLI_SSH_WINDOW / 2u)) && (ssh->state == CLI_SSH_OPEN) && !ssh->exchanging)
    {
        unsigned char amount[4];
        SshWriter writer = {amount, EMBED_SIZEOF(amount), 0ULL, 0};
        ssh_put_number(&writer, ssh->taken_since_window);
        ssh_channel_sent(ssh, SSH_CHANNEL_WINDOW_ADJUST, amount, EMBED_SIZEOF(amount));
        ssh->taken_since_window = 0ULL;
    }
}

int cli_remote_ssh_step(const CliRemoteSshCfg *args)
{
    CliRemoteSsh *const ssh = args->ssh;
    if ((ssh->state == CLI_SSH_FAILED) || (ssh->state == CLI_SSH_NONE) || !ssh->streamed)
    {
        return 0;
    }
    if (ssh->state == CLI_SSH_CONNECTING)
    {
        const int joined = platform_tcp_joined(ssh->stream);
        if (joined < 0)
        {
            ssh_failed(ssh, "the connection to the far host failed");
            return 1;
        }
        if (joined == 0)
        {
            return 0;
        }
        static const char s_version[] = SSH_CLIENT_VERSION "\r\n";
        memor.cpy(&(MemoriaCfg){.dst = ssh->out, .src = s_version, .bytes = EMBED_SIZEOF(s_version) - 1u});
        ssh->out_size = EMBED_SIZEOF(s_version) - 1u;
        ssh->state = CLI_SSH_VERSION;
    }
    ssh->now_ms = args->now_ms;
    // the client starts a new exchange of keys once the keys carry their bytes or live their time
    if ((ssh->state == CLI_SSH_OPEN) && !ssh->offered &&
        ((ssh->keys_bytes >= ssh->rekey_bytes) || ((args->now_ms - ssh->keys_ms) >= CLI_SSH_REKEY_MS)))
    {
        ssh_offer_sent(ssh);
    }
    int worked = 0;
    const long long got = platform_stream_read(ssh->stream, &ssh->in[ssh->in_size], CLI_SSH_BUFFER - ssh->in_size);
    if ((got < 0LL) && (ssh->state == CLI_SSH_OPEN))
    {
        ssh->state = CLI_SSH_ENDED;
        return 1;
    }
    if (got < 0LL)
    {
        ssh_failed(ssh, "the far host closed the connection");
        return 1;
    }
    // a count of bytes at most the room of the buffer
    ssh->in_size += (unsigned long long)got;
    worked = (got > 0LL);
    if (ssh->state == CLI_SSH_VERSION)
    {
        ssh_version_taken(ssh);
    }
    ssh_packets_taken(ssh);
    ssh_window_given(ssh);
    if (ssh->out_sent < ssh->out_size)
    {
        const long long put =
            platform_stream_written(ssh->stream, &ssh->out[ssh->out_sent], ssh->out_size - ssh->out_sent);
        if (put < 0LL)
        {
            ssh_failed(ssh, "the far host closed the connection");
            return 1;
        }
        ssh->out_sent += (unsigned long long)put;
        worked = worked || (put > 0LL);
    }
    if ((ssh->state != CLI_SSH_OPEN) && (ssh->state != CLI_SSH_ENDED) &&
        ((args->now_ms - ssh->begun_ms) > CLI_SSH_OPEN_MS))
    {
        ssh_failed(ssh, "the far host did not open the channel in its time");
    }
    return worked;
}

// What one call of ssh_transport_write works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned char message[CLI_SSH_DATA_MAX + 16u];
} CliSshTransportWriteCell;

// ssh_transport_write, working in `cell`
static long long ssh_transport_write_with(void *context, const unsigned char *bytes, unsigned long long size,
                                          CliSshTransportWriteCell *cell)
{
    CliRemoteSsh *const ssh = context;
    if ((ssh->state == CLI_SSH_FAILED) || (ssh->state == CLI_SSH_ENDED))
    {
        return -1LL;
    }
    // Keys that carried their bytes start a new exchange before the next packet, and the channel's data waits through
    // each exchange
    if ((ssh->state == CLI_SSH_OPEN) && !ssh->offered && (ssh->keys_bytes >= ssh->rekey_bytes))
    {
        ssh_offer_sent(ssh);
    }
    if ((ssh->state != CLI_SSH_OPEN) || ssh->exchanging)
    {
        return 0LL;
    }
    unsigned long long count = size;
    count = (count < ssh->far_window) ? count : ssh->far_window;
    count = (count < ssh->far_packet) ? count : ssh->far_packet;
    count = (count < CLI_SSH_DATA_MAX) ? count : CLI_SSH_DATA_MAX;
    if ((count == 0ULL) || ((ssh->out_size + count + 128ULL) > CLI_SSH_BUFFER))
    {
        return 0LL;
    }
    SshWriter writer = {cell->message, EMBED_SIZEOF(cell->message), 0ULL, 0};
    ssh_put_byte(&writer, SSH_CHANNEL_DATA);
    ssh_put_number(&writer, ssh->far_channel);
    ssh_put_string(&writer, bytes, count);
    ssh_packet_sent(ssh, cell->message, writer.at);
    ssh->far_window -= count;
    // a count of at most CLI_SSH_DATA_MAX
    return (long long)count;
}

// the bytes of the link written to the channel, as far as the far window and the buffer have room
static long long ssh_transport_write(void *context, const unsigned char *bytes, unsigned long long size)
{
    CliSshTransportWriteCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_remote_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const long long done = ssh_transport_write_with(context, bytes, size, cell);
    g_platform_guard->buf_release(cell, g_remote_owner);
    return done;
}

// the channel's data read for the link, and the window given back once the link reads half of it
static long long ssh_transport_read(void *context, unsigned char *bytes, unsigned long long capacity)
{
    CliRemoteSsh *const ssh = context;
    const unsigned long long waiting = ssh->data_size - ssh->data_taken;
    if (waiting == 0ULL)
    {
        const int ended = (ssh->state == CLI_SSH_FAILED) || (ssh->state == CLI_SSH_ENDED) || ssh->far_ended;
        return ended ? -1LL : 0LL;
    }
    const unsigned long long count = (waiting < capacity) ? waiting : capacity;
    memor.cpy(&(MemoriaCfg){.dst = bytes, .src = &ssh->data[ssh->data_taken], .bytes = count});
    ssh->data_taken += count;
    ssh->taken_since_window += count;
    ssh_window_given(ssh);
    // a count of at most the capacity of the read
    return (long long)count;
}

void cli_remote_ssh_transport(const CliRemoteSshCfg *args)
{
    *args->transport_out = (CliRemoteTransport){ssh_transport_write, ssh_transport_read, args->ssh};
}

void cli_remote_ssh_ended(const CliRemoteSshCfg *args)
{
    CliRemoteSsh *const ssh = args->ssh;
    if (ssh->streamed)
    {
        platform_stream_closed(ssh->stream);
    }
    // the keys leave no copy behind
    memor.set(&(MemoriaCfg){.dst = ssh->seed, .val = 0, .bytes = EMBED_SIZEOF(ssh->seed)});
    memor.set(&(MemoriaCfg){.dst = ssh->exchange_secret, .val = 0, .bytes = EMBED_SIZEOF(ssh->exchange_secret)});
    memor.set(&(MemoriaCfg){.dst = ssh->key_out, .val = 0, .bytes = EMBED_SIZEOF(ssh->key_out)});
    memor.set(&(MemoriaCfg){.dst = ssh->key_in, .val = 0, .bytes = EMBED_SIZEOF(ssh->key_in)});
    memor.set(&(MemoriaCfg){.dst = ssh->next_out, .val = 0, .bytes = EMBED_SIZEOF(ssh->next_out)});
    memor.set(&(MemoriaCfg){.dst = ssh->next_in, .val = 0, .bytes = EMBED_SIZEOF(ssh->next_in)});
    ssh->streamed = 0;
    ssh->state = CLI_SSH_NONE;
}
