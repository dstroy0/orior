// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_payload.c: the payloads of a link. A payload goes as its BLAKE3 name alone where the other end holds it.
// Else zstd packs it, and it goes in pieces, then its name. Each end holds each payload that it sent or took, by its
// name, and the names that the other end holds (remote.h)
#include "../../../../includes/codecs/blake3/blake3.h"
#include "../../../../includes/codecs/zstd/zstd.h"
#include "../messages/messages.h"
#include "remote_internal.h"

// the payloads that each store of a link holds at most
#define REMOTE_HELD_MAX 4096u

void remote_name_key(const unsigned char name[CLI_REMOTE_NAME], char key[(2u * CLI_REMOTE_NAME) + 1u])
{
    static const char s_digits[16] = {'0', '1', '2', '3', '4', '5', '6', '7',
                                      '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
    for (unsigned int at = 0u; at < CLI_REMOTE_NAME; at += 1u)
    {
        key[2u * at] = s_digits[name[at] >> 4u];
        key[(2u * at) + 1u] = s_digits[name[at] & 0x0Fu];
    }
    key[2u * CLI_REMOTE_NAME] = '\0';
}

// the movable cell `cell` of a payload given back, where one is there
static void remote_cell_released(const CarcerMovableEntry *cell)
{
    if (cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_cli_remote_owner);
    }
}

// the name `key` put in the store `keyed`, with the `size` bytes of `bytes` as its text: 1, or 0 where it does not fit
static int remote_keyed_put(CliKeyed *keyed, const char *key, const unsigned char *bytes, unsigned long long size)
{
    return EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = keyed, .key = key,
                      .adjacent_value = "", .text = (const char *)bytes, .size_value = size);
}

// 1 where the store `keyed` holds the name `key`
static int remote_holds(const CliKeyed *keyed, const char *key)
{
    return EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = keyed, .key = key) !=
           CLI_KEYED_NONE;
}

void remote_payloads_begun(CliRemoteLink *link)
{
    EMBED_CALL(cli_keyed_name.begin, CliKeyedNameCfg, .keyed_out = &link->held, .name = "remote_held",
               .entries_max = REMOTE_HELD_MAX);
    EMBED_CALL(cli_keyed_name.begin, CliKeyedNameCfg, .keyed_out = &link->peer_holds, .name = "remote_peer_holds",
               .entries_max = REMOTE_HELD_MAX);
}

// the cells of the payloads in flight given back
static void remote_flights_ended(CliRemoteLink *link)
{
    remote_cell_released(link->outgoing.cell);
    remote_cell_released(link->incoming.cell);
    memor.set(&(MemoriaCfg){.dst = &link->outgoing, .val = 0, .bytes = sizeof(link->outgoing)});
    memor.set(&(MemoriaCfg){.dst = &link->incoming, .val = 0, .bytes = sizeof(link->incoming)});
}

void remote_payloads_fresh(CliRemoteLink *link)
{
    remote_flights_ended(link);
    EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &link->peer_holds);
}

void remote_payloads_ended(CliRemoteLink *link)
{
    remote_flights_ended(link);
    EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &link->peer_holds);
    EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &link->held);
}

// the frame that names a payload, its channel, its name and its size: 1, or 0 where the ring has no room now
static int remote_named_put(CliRemoteLink *link, unsigned int channel, const unsigned char name[CLI_REMOTE_NAME],
                            unsigned long long size)
{
    unsigned char fields[REMOTE_NAMED_FIELDS];
    remote_number_put(fields, channel, 4u);
    memor.cpy(&(MemoriaCfg){.dst = &fields[4], .src = name, .bytes = CLI_REMOTE_NAME});
    remote_number_put(&fields[4u + CLI_REMOTE_NAME], size, 8u);
    return remote_frame_put(link, REMOTE_NAMED, fields, sizeof(fields), NULL, 0ULL);
}

unsigned int remote_payload_sent(CliRemoteLink *link, unsigned int channel, const unsigned char *bytes,
                                 unsigned long long size, VerbaLinea *err_msg)
{
    if (size > CLI_REMOTE_PAYLOAD_MAX)
    {
        mmgr_line_put(err_msg, cli_message("remote-payload.payload-link-holds-64"));
        return CLI_REMOTE_REFUSED;
    }
    unsigned char name[CLI_REMOTE_NAME];
    blake3(bytes, size, name);
    char key[(2u * CLI_REMOTE_NAME) + 1u];
    remote_name_key(name, key);
    if (remote_holds(&link->peer_holds, key))
    {
        return remote_named_put(link, channel, name, size) ? CLI_REMOTE_QUEUED : CLI_REMOTE_BUSY;
    }
    // the packed bytes are temporary here, and they wait in a movable cell until their last piece goes
    const unsigned long long bound = zstd_encode_bound(size);
    unsigned char *const packed = g_platform_guard->temporary_buf_alloc(bound, g_cli_remote_owner);
    const long long count =
        (packed == NULL) ? ENGINE_BYTES_ERROR
                         : zstd_encode(&(EngineBytesRequest){
                               .in = bytes, .in_bytes = size, .out = packed, .out_capacity = bound});
    const CarcerMovableEntry *const cell =
        (count > 0LL) ? g_platform_guard->movable_buf_alloc((unsigned long long)count, g_cli_remote_owner) : NULL;
    if (cell != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0u, .src = packed, .bytes = (unsigned long long)count});
    }
    g_platform_guard->persistent_buf_release(packed, g_cli_remote_owner);
    if (cell == NULL)
    {
        mmgr_line_put(err_msg, cli_message("remote-payload.not-enough-memory-payload"));
        return CLI_REMOTE_REFUSED;
    }
    // a count that zstd_encode gave, above 0
    link->outgoing = (CliRemoteOutgoing){cell, (unsigned long long)count, 0ULL, size, {0}, channel};
    memor.cpy(&(MemoriaCfg){.dst = link->outgoing.name, .src = name, .bytes = CLI_REMOTE_NAME});
    (void)remote_keyed_put(&link->held, key, bytes, size);
    return CLI_REMOTE_QUEUED;
}

int remote_payload_step(CliRemoteLink *link)
{
    CliRemoteOutgoing *const out = &link->outgoing;
    if (out->cell == NULL)
    {
        return 0;
    }
    int put = 0;
    // a piece is temporary here, read out of the packed bytes and put in the ring
    unsigned char *const piece = g_platform_guard->temporary_buf_alloc(CLI_REMOTE_PIECE, g_cli_remote_owner);
    while ((piece != NULL) && (out->sent < out->packed))
    {
        const unsigned long long left = out->packed - out->sent;
        const unsigned long long size = (left < CLI_REMOTE_PIECE) ? left : CLI_REMOTE_PIECE;
        if (remote_ring_room(link) < (REMOTE_HEAD + REMOTE_PIECE_FIELDS + size))
        {
            break;
        }
        unsigned char fields[REMOTE_PIECE_FIELDS];
        memor.cpy(&(MemoriaCfg){.dst = fields, .src = out->name, .bytes = CLI_REMOTE_NAME});
        remote_number_put(&fields[CLI_REMOTE_NAME], out->size, 8u);
        remote_number_put(&fields[CLI_REMOTE_NAME + 8u], out->packed, 8u);
        remote_number_put(&fields[CLI_REMOTE_NAME + 16u], out->sent, 8u);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = out->cell, .offset = out->sent, .dst = piece, .bytes = size});
        (void)remote_frame_put(link, REMOTE_PIECE, fields, sizeof(fields), piece, size);
        out->sent += size;
        put = 1;
    }
    g_platform_guard->persistent_buf_release(piece, g_cli_remote_owner);
    if ((out->sent == out->packed) && remote_named_put(link, out->channel, out->name, out->size))
    {
        char key[(2u * CLI_REMOTE_NAME) + 1u];
        remote_name_key(out->name, key);
        (void)remote_keyed_put(&link->peer_holds, key, (const unsigned char *)"", 0ULL);
        remote_cell_released(out->cell);
        memor.set(&(MemoriaCfg){.dst = out, .val = 0, .bytes = sizeof(*out)});
        put = 1;
    }
    return put;
}

// The payload that came whole read back from its packed bytes and kept by its name, where its BLAKE3 is its name. The
// call drops a payload whose bytes do not give its name
static void remote_incoming_whole(CliRemoteLink *link)
{
    CliRemoteIncoming *const in = &link->incoming;
    // the packed bytes and the payload are temporary here, and the store copies the payload
    unsigned char *const packed = g_platform_guard->temporary_buf_alloc(in->packed, g_cli_remote_owner);
    unsigned char *const bytes =
        g_platform_guard->temporary_buf_alloc((in->size != 0ULL) ? in->size : 1ULL, g_cli_remote_owner);
    if ((packed != NULL) && (bytes != NULL))
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = in->cell, .offset = 0u, .dst = packed, .bytes = in->packed});
        const long long count = zstd_decode(
            &(EngineBytesRequest){.in = packed, .in_bytes = in->packed, .out = bytes, .out_capacity = in->size});
        unsigned char name[CLI_REMOTE_NAME];
        blake3(bytes, in->size, name);
        // a count that zstd_decode gave, compared with the size that the pieces named
        if ((count == (long long)in->size) &&
            (memor.cmp(&(MemoriaCfg){.src = name, .other = in->name, .bytes = CLI_REMOTE_NAME}) == 0))
        {
            char key[(2u * CLI_REMOTE_NAME) + 1u];
            remote_name_key(name, key);
            (void)remote_keyed_put(&link->held, key, bytes, in->size);
            (void)remote_keyed_put(&link->peer_holds, key, (const unsigned char *)"", 0ULL);
        }
    }
    g_platform_guard->persistent_buf_release(bytes, g_cli_remote_owner);
    g_platform_guard->persistent_buf_release(packed, g_cli_remote_owner);
    remote_cell_released(in->cell);
    memor.set(&(MemoriaCfg){.dst = in, .val = 0, .bytes = sizeof(*in)});
}

void remote_piece_taken(CliRemoteLink *link, const unsigned char *body, unsigned long long size)
{
    if (size < REMOTE_PIECE_FIELDS)
    {
        return;
    }
    CliRemoteIncoming *const in = &link->incoming;
    const unsigned long long whole = remote_number_read(&body[CLI_REMOTE_NAME], 8u);
    const unsigned long long packed = remote_number_read(&body[CLI_REMOTE_NAME + 8u], 8u);
    const unsigned long long at = remote_number_read(&body[CLI_REMOTE_NAME + 16u], 8u);
    const unsigned long long piece = size - REMOTE_PIECE_FIELDS;
    if ((at == 0ULL) && (whole <= CLI_REMOTE_PAYLOAD_MAX) && (packed <= zstd_encode_bound(whole)))
    {
        remote_cell_released(in->cell);
        *in = (CliRemoteIncoming){g_platform_guard->movable_buf_alloc(packed, g_cli_remote_owner), packed, 0ULL,
                                  whole, {0}};
        memor.cpy(&(MemoriaCfg){.dst = in->name, .src = body, .bytes = CLI_REMOTE_NAME});
    }
    if ((in->cell == NULL) || (at != in->got) || ((at + piece) > in->packed))
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = in->cell, .offset = at, .src = &body[REMOTE_PIECE_FIELDS], .bytes = piece});
    in->got += piece;
    if (in->got == in->packed)
    {
        remote_incoming_whole(link);
    }
}

void remote_named_taken(CliRemoteLink *link, const unsigned char *body, unsigned long long size)
{
    if (size < REMOTE_NAMED_FIELDS)
    {
        return;
    }
    // a channel of four bytes
    const unsigned int channel = (unsigned int)remote_number_read(body, 4u);
    char key[(2u * CLI_REMOTE_NAME) + 1u];
    remote_name_key(&body[4], key);
    const unsigned int place =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &link->held, .key = key);
    if (place == CLI_KEYED_NONE)
    {
        return;
    }
    (void)remote_keyed_put(&link->peer_holds, key, (const unsigned char *)"", 0ULL);
    CliKeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = link->held.page[place / CLI_KEYED_PAGE],
                                                                 .offset = (place % CLI_KEYED_PAGE) * sizeof(one),
                                                                 .dst = &one,
                                                                 .bytes = sizeof(one)});
    // the payload is temporary here: the receiver reads it before it returns
    unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(
        (one.text_size != 0ULL) ? one.text_size : 1ULL, g_cli_remote_owner);
    if (bytes == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = one.cell, .offset = one.text_at, .dst = bytes, .bytes = one.text_size});
    link->recv(link->context, channel, bytes, one.text_size);
    g_platform_guard->persistent_buf_release(bytes, g_cli_remote_owner);
}
