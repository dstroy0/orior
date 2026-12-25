// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_link.c: the session of a link. The ring holds each numbered frame until the other end acknowledges it. The
// hellos join and resume the session. Each step writes what waits, reads what came and keeps the times (remote.h)
#include "../../../../includes/text/messages/messages.h"
#include "../machine/overseer.h"
#include "remote_internal.h"

// the bytes of the ring that one write to the transport takes at most
#define REMOTE_CHUNK (16u << 10u)
// the frames that an end takes before it acknowledges them with no wait
#define REMOTE_ACKNOWLEDGE_EVERY 32ULL

void remote_number_put(unsigned char *bytes, unsigned long long value, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // each byte of the value in turn, the low one first
        bytes[at] = (unsigned char)((value >> (8u * at)) & 0xFFULL);
    }
}

unsigned long long remote_number_read(const unsigned char *bytes, unsigned int count)
{
    unsigned long long value = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        value |= (unsigned long long)bytes[at] << (8u * at);
    }
    return value;
}

// `size` bytes of `bytes` written into the ring at the count `at`, in two parts where they pass the ring's end
static void remote_ring_write(const CliRemoteLink *link, unsigned long long at, const unsigned char *bytes,
                              unsigned long long size)
{
    const unsigned long long offset = at % CLI_REMOTE_RING;
    const unsigned long long first = ((CLI_REMOTE_RING - offset) < size) ? (CLI_REMOTE_RING - offset) : size;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = link->ring, .offset = offset, .src = bytes, .bytes = first});
    if (first < size)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = link->ring, .offset = 0u, .src = bytes + first, .bytes = size - first});
    }
}

// `size` bytes of the ring at the count `at` read into `bytes`, in two parts where they pass the ring's end
static void remote_ring_read(const CliRemoteLink *link, unsigned long long at, unsigned char *bytes,
                             unsigned long long size)
{
    const unsigned long long offset = at % CLI_REMOTE_RING;
    const unsigned long long first = ((CLI_REMOTE_RING - offset) < size) ? (CLI_REMOTE_RING - offset) : size;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = link->ring, .offset = offset, .dst = bytes, .bytes = first});
    if (first < size)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = link->ring, .offset = 0u, .dst = bytes + first, .bytes = size - first});
    }
}

unsigned long long remote_ring_room(const CliRemoteLink *link)
{
    return CLI_REMOTE_RING - (link->head - link->tail);
}

int remote_frame_put(CliRemoteLink *link, unsigned int kind, const unsigned char *fields,
                     unsigned long long fields_size, const unsigned char *body, unsigned long long body_size)
{
    const unsigned long long total = REMOTE_HEAD + fields_size + body_size;
    if ((total > CLI_REMOTE_FRAME_MAX) || (total > remote_ring_room(link)))
    {
        return 0;
    }
    unsigned char head[REMOTE_HEAD];
    remote_number_put(head, total - 4ULL, 4u);
    // a kind of frame, below 256
    head[4] = (unsigned char)kind;
    remote_number_put(&head[5], link->next_number, 8u);
    link->next_number += 1ULL;
    remote_ring_write(link, link->head, head, REMOTE_HEAD);
    remote_ring_write(link, link->head + REMOTE_HEAD, fields, fields_size);
    remote_ring_write(link, link->head + REMOTE_HEAD + fields_size, body, body_size);
    link->head += total;
    return 1;
}

// the event `event` of the link reported to the overseer, under its name, as a remote record
static void remote_reported(const CliRemoteLink *link, unsigned int event)
{
    EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = link->name, .role = CLI_OVERSEER_REMOTE, .event = event);
}

// A frame of no number put in `control`, its kind and its `size` bytes of `fields`: 1, or 0 where one waits there
static int remote_control_put(CliRemoteLink *link, unsigned int kind, const unsigned char *fields,
                              unsigned long long size, unsigned long long now_ms)
{
    if (link->control_size != 0ULL)
    {
        return 0;
    }
    remote_number_put(link->control, REMOTE_HEAD + size - 4ULL, 4u);
    // a kind of frame, below 256
    link->control[4] = (unsigned char)kind;
    remote_number_put(&link->control[5], 0ULL, 8u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &link->control[REMOTE_HEAD], .src = fields, .bytes = size);
    link->control_size = REMOTE_HEAD + size;
    link->control_sent = 0ULL;
    link->said_ms = now_ms;
    return 1;
}

// the hello of the link put in `control`: its token and the number of the next frame that it expects
static void remote_hello_put(CliRemoteLink *link, unsigned long long now_ms)
{
    unsigned char fields[CLI_REMOTE_TOKEN + 8u];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = fields, .src = link->token, .bytes = CLI_REMOTE_TOKEN);
    remote_number_put(&fields[CLI_REMOTE_TOKEN], link->expected, 8u);
    // a hello waits for nothing: an acknowledgment that waits gives way, as the hello carries the same number
    link->control_size = 0ULL;
    (void)remote_control_put(link, REMOTE_HELLO, fields, sizeof(fields), now_ms);
    link->acknowledged = link->expected;
}

// the acknowledgment of the link put in `control`, where none waits there
static void remote_acknowledgment_put(CliRemoteLink *link, unsigned long long now_ms)
{
    unsigned char fields[8];
    remote_number_put(fields, link->expected, 8u);
    if (remote_control_put(link, REMOTE_ACKNOWLEDGED, fields, sizeof(fields), now_ms))
    {
        link->acknowledged = link->expected;
    }
}

// each frame of the ring that the other end took, the frames before `expected`, let go
static void remote_acknowledged_to(CliRemoteLink *link, unsigned long long expected)
{
    while (link->tail < link->head)
    {
        unsigned char head[REMOTE_HEAD];
        remote_ring_read(link, link->tail, head, REMOTE_HEAD);
        const unsigned long long number = remote_number_read(&head[5], 8u);
        if (number >= expected)
        {
            break;
        }
        link->tail += 4ULL + remote_number_read(head, 4u);
        link->tail_number = number + 1ULL;
    }
    if (link->sent < link->tail)
    {
        link->sent = link->tail;
        link->boundary = link->tail;
    }
}

// The session begun again with nothing in it, as the far end gave no session of this token. Each frame of the ring and
// each payload in flight goes, and the receiver hears CLI_REMOTE_FRESH
static void remote_fresh(CliRemoteLink *link)
{
    link->tail = link->head;
    link->sent = link->head;
    link->boundary = link->head;
    link->tail_number = 1ULL;
    link->next_number = 1ULL;
    link->expected = 1ULL;
    link->acknowledged = 1ULL;
    remote_payloads_fresh(link);
    link->recv(link->context, CLI_REMOTE_FRESH, NULL, 0ULL);
}

// The hello that came, its token and the number of the next frame that the other end expects. The far end takes a
// token of its own session as a resume, and any other as a new session, and it answers. The near end takes the far
// end's token, and a token other than its own as a new session. Each end then sends again from the first frame that
// the other end did not take
static void remote_hello_taken(CliRemoteLink *link, const unsigned char *body, unsigned long long size,
                               unsigned long long now_ms)
{
    if (size < (CLI_REMOTE_TOKEN + 8ULL))
    {
        return;
    }
    const unsigned long long expected = remote_number_read(&body[CLI_REMOTE_TOKEN], 8u);
    unsigned char none[CLI_REMOTE_TOKEN] = {0};
    const int had = memor.cmp(&(MemoriaCfg){.src = link->token, .other = none, .bytes = CLI_REMOTE_TOKEN}) != 0;
    // a token of all 0 asks for a new session, and it is never the token of one
    const int same =
        had && (memor.cmp(&(MemoriaCfg){.src = body, .other = link->token, .bytes = CLI_REMOTE_TOKEN}) == 0);
    if (link->far && !same)
    {
        if (had)
        {
            remote_fresh(link);
        }
        (void)EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .size = CLI_REMOTE_TOKEN,
                         .bytes_out = link->token);
    }
    if (!link->far && !same)
    {
        if (had)
        {
            remote_fresh(link);
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = link->token, .src = body, .bytes = CLI_REMOTE_TOKEN);
    }
    // a new session starts its count of the other end's frames from 1
    remote_acknowledged_to(link, (link->far && !same) ? 0ULL : expected);
    link->sent = link->tail;
    link->boundary = link->tail;
    if (link->far)
    {
        remote_hello_put(link, now_ms);
    }
    if (link->state != CLI_REMOTE_UP)
    {
        link->state = CLI_REMOTE_UP;
        remote_reported(link, CLI_OVERSEER_READY);
    }
}

// The frame that came, its kind, its number and its `size` bytes of body: 1, or 0 where it breaks the session's order
static int remote_frame_taken(CliRemoteLink *link, unsigned int kind, unsigned long long number,
                              const unsigned char *body, unsigned long long size, unsigned long long now_ms)
{
    if (kind == REMOTE_HELLO)
    {
        remote_hello_taken(link, body, size, now_ms);
        return 1;
    }
    if (kind == REMOTE_ACKNOWLEDGED)
    {
        if (size >= 8ULL)
        {
            remote_acknowledged_to(link, remote_number_read(body, 8u));
        }
        return 1;
    }
    if (link->state != CLI_REMOTE_UP)
    {
        return 0;
    }
    if (number < link->expected)
    {
        // a frame that came before, sent again where the transport ended before its acknowledgment
        return 1;
    }
    if (number > link->expected)
    {
        return 0;
    }
    link->expected += 1ULL;
    if ((kind == REMOTE_BODY) && (size >= 4ULL))
    {
        // a channel of four bytes
        link->recv(link->context, (unsigned int)remote_number_read(body, 4u), body + 4ULL, size - 4ULL);
    }
    else if (kind == REMOTE_PIECE)
    {
        remote_piece_taken(link, body, size);
    }
    else if (kind == REMOTE_NAMED)
    {
        remote_named_taken(link, body, size);
    }
    return 1;
}

int cli_remote_begun(const CliRemoteCfg *args)
{
    CliRemoteLink *const link = args->link;
    memor.set(&(MemoriaCfg){.dst = link, .val = 0, .bytes = sizeof(*link)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = link->name, .src = args->name, .cap = NAME_MAX_LEN});
    link->far = args->far;
    link->recv = args->recv;
    link->context = args->context;
    link->ring = g_platform_guard->movable_buf_alloc(CLI_REMOTE_RING, g_remote_owner);
    if (link->ring == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("remote-link.not-enough-memory-ring"));
        return 0;
    }
    link->tail_number = 1ULL;
    link->next_number = 1ULL;
    link->expected = 1ULL;
    link->acknowledged = 1ULL;
    remote_payloads_begun(link);
    remote_reported(link, CLI_OVERSEER_CONNECTING);
    return 1;
}

void cli_remote_attached(const CliRemoteCfg *args)
{
    CliRemoteLink *const link = args->link;
    link->transport = *args->transport;
    link->attached = 1;
    link->in_at = 0ULL;
    link->control_size = 0ULL;
    link->sent = link->tail;
    link->boundary = link->tail;
    link->heard_ms = args->now_ms;
    link->said_ms = args->now_ms;
    link->state = CLI_REMOTE_JOINING;
    remote_reported(link, CLI_OVERSEER_CONNECTING);
    if (!link->far)
    {
        remote_hello_put(link, args->now_ms);
    }
}

void cli_remote_detached(const CliRemoteCfg *args)
{
    CliRemoteLink *const link = args->link;
    if (!link->attached)
    {
        return;
    }
    link->attached = 0;
    link->held_ms = args->now_ms;
    link->state = CLI_REMOTE_HELD;
    remote_reported(link, CLI_OVERSEER_LINK_ERROR);
}

unsigned int cli_remote_sent(const CliRemoteCfg *args)
{
    CliRemoteLink *const link = args->link;
    if (link->state == CLI_REMOTE_LOST)
    {
        mmgr_line_put(args->err_msg, command_line_message("remote-link.session-link-lost"));
        return CLI_REMOTE_REFUSED;
    }
    // a body waits behind a payload in flight, and so the bodies of a channel come in the order that they went
    if (link->outgoing.cell != NULL)
    {
        return CLI_REMOTE_BUSY;
    }
    if (args->size > CLI_REMOTE_SMALL)
    {
        return remote_payload_sent(link, args->channel, args->bytes, args->size, args->err_msg);
    }
    unsigned char channel[4];
    remote_number_put(channel, args->channel, 4u);
    return remote_frame_put(link, REMOTE_BODY, channel, sizeof(channel), args->bytes, args->size) ? CLI_REMOTE_QUEUED
                                                                                                  : CLI_REMOTE_BUSY;
}

// What waits written to the transport, CLI_REMOTE_STEP_BYTES at most. The frame of no number goes only between two
// frames of the ring. The frames of the ring go only once the session is open. The count written, or -1 where the
// transport ended
static long long remote_written(CliRemoteLink *link)
{
    unsigned long long written = 0ULL;
    int moved = 1;
    while (moved && (written < CLI_REMOTE_STEP_BYTES))
    {
        const unsigned char *bytes = NULL;
        unsigned long long size = 0ULL;
        unsigned char chunk[REMOTE_CHUNK];
        const int between = (link->sent == link->boundary);
        if (between && (link->control_sent < link->control_size))
        {
            bytes = &link->control[link->control_sent];
            size = link->control_size - link->control_sent;
        }
        else if ((link->state == CLI_REMOTE_UP) && (link->sent < link->head))
        {
            if (between)
            {
                unsigned char count[4];
                remote_ring_read(link, link->sent, count, 4u);
                link->boundary = link->sent + 4ULL + remote_number_read(count, 4u);
            }
            const unsigned long long left = link->boundary - link->sent;
            size = (left < REMOTE_CHUNK) ? left : REMOTE_CHUNK;
            remote_ring_read(link, link->sent, chunk, size);
            bytes = chunk;
        }
        // nothing to send, and a transport that takes nothing, end the step. Its count of nothing changes no place
        const long long took = (size != 0ULL) ? link->transport.write(link->transport.context, bytes, size) : 0LL;
        if (took < 0LL)
        {
            return -1LL;
        }
        moved = took > 0LL;
        // a count of bytes that the transport took, at most `size`
        const unsigned long long taken = moved ? (unsigned long long)took : 0ULL;
        if (bytes == chunk)
        {
            link->sent += taken;
        }
        else
        {
            link->control_sent += taken;
            if (link->control_sent == link->control_size)
            {
                link->control_size = 0ULL;
                link->control_sent = 0ULL;
            }
        }
        written += taken;
    }
    // a count of at most CLI_REMOTE_STEP_BYTES and a few frames' bytes
    return (long long)written;
}

// What came read from the transport, CLI_REMOTE_STEP_BYTES at most, and each whole frame taken. The count read, or -1
// where the transport ended or a frame broke the session's order
static long long remote_read(CliRemoteLink *link, unsigned long long now_ms)
{
    unsigned long long read = 0ULL;
    while (read < CLI_REMOTE_STEP_BYTES)
    {
        const long long got =
            link->transport.read(link->transport.context, &link->in[link->in_at], CLI_REMOTE_FRAME_MAX - link->in_at);
        if (got < 0LL)
        {
            return -1LL;
        }
        if (got == 0LL)
        {
            break;
        }
        // a count of bytes read, at most the room of the frame
        link->in_at += (unsigned long long)got;
        read += (unsigned long long)got;
        link->heard_ms = now_ms;
        unsigned long long at = 0ULL;
        while ((link->in_at - at) >= 4ULL)
        {
            const unsigned long long count = remote_number_read(&link->in[at], 4u);
            if (((4ULL + count) > CLI_REMOTE_FRAME_MAX) || (count < (REMOTE_HEAD - 4ULL)))
            {
                return -1LL;
            }
            if ((link->in_at - at) < (4ULL + count))
            {
                break;
            }
            const unsigned char *const frame = &link->in[at];
            if (!remote_frame_taken(link, frame[4], remote_number_read(&frame[5], 8u), frame + REMOTE_HEAD,
                                    count + 4ULL - REMOTE_HEAD, now_ms))
            {
                return -1LL;
            }
            at += 4ULL + count;
        }
        if (at > 0ULL)
        {
            memor.move_down(&(MemoriaCfg){.dst = link->in, .src = &link->in[at], .bytes = link->in_at - at});
            link->in_at -= at;
        }
    }
    // a count of at most CLI_REMOTE_STEP_BYTES and one frame's bytes
    return (long long)read;
}

int cli_remote_step(const CliRemoteCfg *args)
{
    CliRemoteLink *const link = args->link;
    const unsigned long long now_ms = args->now_ms;
    if (!link->attached)
    {
        if ((link->state == CLI_REMOTE_HELD) && ((now_ms - link->held_ms) > CLI_REMOTE_GRACE_MS))
        {
            link->state = CLI_REMOTE_LOST;
            remote_reported(link, CLI_OVERSEER_LINK_LOST);
        }
        return 0;
    }
    const int pieces = remote_payload_step(link);
    const long long read = remote_read(link, now_ms);
    if ((read >= 0LL) && (link->state == CLI_REMOTE_UP) &&
        (((link->expected - link->acknowledged) >= REMOTE_ACKNOWLEDGE_EVERY) ||
         ((now_ms - link->said_ms) >= CLI_REMOTE_HEARTBEAT_MS)))
    {
        remote_acknowledgment_put(link, now_ms);
    }
    const long long written = (read < 0LL) ? -1LL : remote_written(link);
    if ((written < 0LL) || ((now_ms - link->heard_ms) > CLI_REMOTE_QUIET_MS))
    {
        EMBED_CALL(cli_remote.detached, CliRemoteCfg, .link = link, .now_ms = now_ms);
        return 1;
    }
    return pieces || (read > 0LL) || (written > 0LL);
}

unsigned int cli_remote_state(const CliRemoteCfg *args)
{
    return args->link->state;
}

unsigned long long cli_remote_room(const CliRemoteCfg *args)
{
    const CliRemoteLink *const link = args->link;
    const unsigned long long room = remote_ring_room(link);
    const unsigned long long head = REMOTE_HEAD + 4ULL;
    // a body waits behind a payload in flight, and a body takes the room of a frame past its head at most
    if ((link->outgoing.cell != NULL) || (link->state == CLI_REMOTE_LOST) || (room <= head))
    {
        return 0ULL;
    }
    return ((room - head) < CLI_REMOTE_SMALL) ? (room - head) : CLI_REMOTE_SMALL;
}

void cli_remote_ended(const CliRemoteCfg *args)
{
    CliRemoteLink *const link = args->link;
    remote_payloads_ended(link);
    (void)g_platform_guard->movable_buf_release(link->ring, g_remote_owner);
    link->ring = NULL;
    link->attached = 0;
    link->state = CLI_REMOTE_NONE;
    remote_reported(link, CLI_OVERSEER_STOPPED);
}
