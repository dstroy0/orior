// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// x11_wire.c: the client of the X protocol that x11_wire.h declares. The connection opens as libxcb's xcb_util.c opens
// it. Its authorization comes from the file of libXau's AuFileName.c. The call reads that file as AuRead.c reads it,
// and matches it as AuGetBest.c matches it. The keys translate as libX11's KeyBind.c translates them with no XKB. Each
// request and each reply has the encoding of xorgproto's specs/xproto/encoding.xml, in the order of bytes LSB first
//
// This file holds the connection, its packets and its setup. The file x11_wire_requests.c holds the requests.
#if defined(__linux__)
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "x11_wire_internal.h"

static X11Wire s_wires[X11_WIRES];

// ---- the bytes of the encoding, least significant first, read and written through parva_extremitas ----

// an INT16 of the encoding
int x11_i16(const unsigned char *at)
{
    const unsigned int value =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = at, .width = MMGR_ENDIAN_16);
    // Explicit cast reads the two's complement of the 16 bits
    return (value >= 0x8000u) ? ((int)value - 0x10000) : (int)value;
}

// the bytes of padding that follow `bytes` bytes up to a multiple of 4
unsigned int x11_pad(unsigned long long bytes)
{
    // Explicit cast takes a remainder below 4
    return (unsigned int)((4u - (bytes & 3u)) & 3u);
}

// the bytes before the 0 of `text`, at max `max`
unsigned int x11_length(const char *text, unsigned int max)
{
    // Explicit cast narrows the length, at most max, to the width that max takes
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = max);
}

// whether `length` bytes of `text` are the 0-ended `word`
static int x11_equal(const char *text, unsigned int length, const char *word)
{
    // the word is the text where it is as long as the text and no byte of the two differs
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = (embed_word)length + 1u) == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text, .other = word, .bytes = length) == 0);
}

// The decimal number of `length` bytes at `text`, below 2^31, into `value`: 1, or 0 where the bytes are not digits
// alone or the number is too large
static int x11_decimal(const char *text, unsigned int length, unsigned int *value)
{
    unsigned long long number = 0ULL;
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        if ((text[at] < '0') || (text[at] > '9'))
        {
            return 0;
        }
        // Explicit cast reads a digit
        number = (number * 10ULL) + (unsigned long long)(text[at] - '0');
        if (number > 0x7fffffffULL)
        {
            return 0;
        }
    }
    // Explicit cast keeps a number below 2^31
    *value = (unsigned int)number;
    return length > 0u;
}

// the decimal text of `value` into `out` of 12 bytes at least, 0-ended: its bytes
static unsigned int x11_decimal_text(unsigned int value, char *out)
{
    char reversed[12];
    unsigned int count = 0u;
    do
    {
        // Explicit cast writes one digit
        reversed[count] = (char)('0' + (value % 10u));
        count += 1u;
        value /= 10u;
    } while (value != 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        out[at] = reversed[count - 1u - at];
    }
    out[count] = '\0';
    return count;
}

// ---- the buffer of requests ----

int x11_wire_flush(X11Wire *wire)
{
    unsigned int at = 0u;
    while (!wire->broken && (at < wire->out_used))
    {
        const kernel_ssize sent =
            kernel_send(wire->descriptor, wire->out + at, wire->out_used - at, KERNEL_MSG_NOSIGNAL);
        if (sent > 0)
        {
            // Explicit cast takes a count that the buffer bounds
            at += (unsigned int)sent;
        }
        else if ((sent < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        else
        {
            wire->broken = 1;
        }
    }
    wire->out_used = 0u;
    return !wire->broken;
}

// room for `bytes` bytes in the buffer of requests, at max 4: 1, or 0 where the connection broke
EMBED_INLINE int x11_room(X11Wire *wire, unsigned int bytes)
{
    return ((wire->out_used + bytes) <= X11_OUT_BYTES) ? !wire->broken : x11_wire_flush(wire);
}

void x11_put8(X11Wire *wire, unsigned int value)
{
    if (x11_room(wire, 1u))
    {
        // Explicit cast keeps the low 8 bits
        wire->out[wire->out_used] = (unsigned char)value;
        wire->out_used += 1u;
    }
}

void x11_put16(X11Wire *wire, unsigned int value)
{
    if (x11_room(wire, 2u))
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &wire->out[wire->out_used], .val = value,
                         .width = MMGR_ENDIAN_16);
        wire->out_used += 2u;
    }
}

void x11_put32(X11Wire *wire, embed_u32 value)
{
    if (x11_room(wire, 4u))
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &wire->out[wire->out_used], .val = value,
                         .width = MMGR_ENDIAN_32);
        wire->out_used += 4u;
    }
}

// an INT16 or an INT32 of the encoding, as its two's complement
void x11_put_i16(X11Wire *wire, int value)
{
    // Explicit cast writes the two's complement of the low 16 bits
    x11_put16(wire, (unsigned int)value & 0xffffu);
}

void x11_put_i32(X11Wire *wire, int value)
{
    // Explicit cast writes the two's complement
    x11_put32(wire, (embed_u32)value);
}

// `count` bytes of `bytes`, or of 0 where `bytes` is EMBED_NULL
void x11_put_bytes(X11Wire *wire, const void *bytes, unsigned long long count)
{
    const unsigned char *from = bytes;
    while (!wire->broken && (count > 0ULL))
    {
        if ((wire->out_used == X11_OUT_BYTES) && !x11_wire_flush(wire))
        {
            return;
        }
        const unsigned long long room = X11_OUT_BYTES - wire->out_used;
        // Explicit cast takes a part that the room bounds
        const unsigned int part = (unsigned int)((count < room) ? count : room);
        if (from != EMBED_NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = wire->out + wire->out_used, .src = from, .bytes = part);
            from += part;
        }
        else
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = wire->out + wire->out_used, .val = 0, .bytes = part);
        }
        wire->out_used += part;
        count -= part;
    }
}

// The header of a request: its opcode, its byte of data and its length in units of 4 bytes. The caller then puts
// exactly the rest of the units. 1, or 0 where the connection broke or the server takes no request that long
int x11_request(X11Wire *wire, unsigned int opcode, unsigned int data, unsigned long long units)
{
    if (wire->broken || (units == 0ULL) || (units > wire->max_request))
    {
        return 0;
    }
    x11_put8(wire, opcode);
    x11_put8(wire, data);
    // Explicit cast writes a length that the largest request bounds
    x11_put16(wire, (unsigned int)units);
    wire->sent += 1ULL;
    return !wire->broken;
}

// ---- the buffer of what the server sends ----

// More bytes of the server into the buffer. With `wait`, the call waits for them: 1, or 0 where none came and the
// call did not wait, or where the connection broke
static int x11_fill(X11Wire *wire, int wait)
{
    if (wire->broken)
    {
        return 0;
    }
    if (wire->in_at == wire->in_end)
    {
        wire->in_at = 0u;
        wire->in_end = 0u;
    }
    else if ((wire->in_end == X11_IN_BYTES) && (wire->in_at > 0u))
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = wire->in, .src = wire->in + wire->in_at,
                   .bytes = wire->in_end - wire->in_at);
        wire->in_end -= wire->in_at;
        wire->in_at = 0u;
    }
    if (wire->in_end == X11_IN_BYTES)
    {
        return 0;
    }
    if (!wait)
    {
        KernelWait one = {wire->descriptor, KERNEL_POLLIN, 0};
        if (kernel_poll(&one, 1u, 0) <= 0)
        {
            return 0;
        }
    }
    for (;;)
    {
        const kernel_ssize got = kernel_recv(wire->descriptor, wire->in + wire->in_end, X11_IN_BYTES - wire->in_end, 0);
        if (got > 0)
        {
            // Explicit cast takes a count that the buffer bounds
            wire->in_end += (unsigned int)got;
            return 1;
        }
        if ((got < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        wire->broken = 1;
        return 0;
    }
}

// `count` bytes of the server into `out`, or passed over where `out` is EMBED_NULL, with a wait for them: 1, or 0
static int x11_take(X11Wire *wire, void *out, unsigned long long count)
{
    unsigned char *to = out;
    while (count > 0ULL)
    {
        if ((wire->in_at == wire->in_end) && !x11_fill(wire, 1))
        {
            return 0;
        }
        const unsigned long long held = wire->in_end - wire->in_at;
        // Explicit cast takes a part that the buffer bounds
        const unsigned int part = (unsigned int)((count < held) ? count : held);
        if (to != EMBED_NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = wire->in + wire->in_at, .bytes = part);
            to += part;
        }
        wire->in_at += part;
        count -= part;
    }
    return 1;
}

// the rest of the tail of the reply passed over
void x11_reply_done(X11Wire *wire)
{
    if (wire->reply_left > 0ULL)
    {
        (void)x11_take(wire, EMBED_NULL, wire->reply_left);
        wire->reply_left = 0ULL;
    }
}

// `count` bytes of the tail of the reply into `out`, at max what remains of it: the bytes taken
unsigned long long x11_reply_take(X11Wire *wire, void *out, unsigned long long count)
{
    const unsigned long long part = (count < wire->reply_left) ? count : wire->reply_left;
    if (!x11_take(wire, out, part))
    {
        wire->reply_left = 0ULL;
        return 0ULL;
    }
    wire->reply_left -= part;
    return part;
}

// The 16-bit sequence of a packet widened to 64 bits after the last one read, as read_packet of xcb_in.c widens it
static void x11_sequence_read(X11Wire *wire, unsigned int sequence)
{
    const embed_u64 last = wire->read;
    wire->read = (last & 0xffffffffffff0000ULL) | sequence;
    if (wire->read < last)
    {
        wire->read += 0x10000ULL;
    }
}

// the event of `bytes` bytes at `record` put at the end of the ring, or counted as dropped where the ring is full
static void x11_event_queued(X11Wire *wire, const unsigned char *record, unsigned int bytes)
{
    if (wire->event_count == X11_EVENTS)
    {
        wire->events_dropped += 1ULL;
        return;
    }
    const unsigned int slot = (wire->event_first + wire->event_count) % X11_EVENTS;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = wire->events[slot], .src = record, .bytes = bytes);
    wire->event_bytes[slot] = bytes;
    wire->event_count += 1u;
}

// One packet of the server read, with a wait for it. A reply or an error to the request of `awaited` returns as
// X11_PACKET_REPLY or X11_PACKET_ERROR, its 32 bytes in `head`, and a reply leaves its tail for x11_reply_take. Any
// other reply passes over, any other error counts, and an event goes to the ring
static int x11_packet(X11Wire *wire, embed_u64 awaited, unsigned char head[32])
{
    x11_reply_done(wire);
    if (!x11_take(wire, head, 32ULL))
    {
        return X11_PACKET_BROKEN;
    }
    const unsigned int code = head[0] & 0x7fu;
    // KeymapNotify carries no sequence, as xcb_in.c reads it
    if (code != X11_KEYMAP_NOTIFY)
    {
        x11_sequence_read(
            wire, (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 2, .width = MMGR_ENDIAN_16));
    }
    if (head[0] == 1u)
    {
        const unsigned long long tail =
            (unsigned long long)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 4, .width = MMGR_ENDIAN_32) *
            4ULL;
        if (wire->read == awaited)
        {
            wire->reply_left = tail;
            return X11_PACKET_REPLY;
        }
        return x11_take(wire, EMBED_NULL, tail) ? X11_PACKET_OTHER : X11_PACKET_BROKEN;
    }
    if (head[0] == 0u)
    {
        if (wire->read == awaited)
        {
            return X11_PACKET_ERROR;
        }
        wire->errors += 1ULL;
        return X11_PACKET_OTHER;
    }
    if (code == X11_MAPPING_NOTIFY)
    {
        // Keyboard (1) and Modifier (0) change the map of the keys, which the next key reads again
        wire->keys_loaded = wire->keys_loaded && (head[4] == 2u);
        return X11_PACKET_OTHER;
    }
    unsigned char record[X11_EVENT_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record, .src = head, .bytes = 32u);
    unsigned int bytes = 32u;
    if (code == X11_GENERIC_EVENT)
    {
        const unsigned long long tail =
            (unsigned long long)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 4, .width = MMGR_ENDIAN_32) *
            4ULL;
        const unsigned long long retained = (tail < (X11_EVENT_BYTES - 32u)) ? tail : (X11_EVENT_BYTES - 32u);
        if (!x11_take(wire, record + 32, retained) || !x11_take(wire, EMBED_NULL, tail - retained))
        {
            return X11_PACKET_BROKEN;
        }
        // Explicit cast takes a count that the record bounds
        bytes += (unsigned int)retained;
    }
    x11_event_queued(wire, record, bytes);
    return X11_PACKET_OTHER;
}

// The reply to the request of `sequence`, after the call sends the buffer. Returns 1 with its head in `head` and its
// tail kept for x11_reply_take. Returns 0 where the server sent an error or the connection broke
int x11_reply(X11Wire *wire, embed_u64 sequence, unsigned char head[32])
{
    if (!x11_wire_flush(wire))
    {
        return 0;
    }
    for (;;)
    {
        const int kind = x11_packet(wire, sequence, head);
        if (kind == X11_PACKET_REPLY)
        {
            return 1;
        }
        if ((kind != X11_PACKET_OTHER) || (wire->read > sequence))
        {
            return 0;
        }
    }
}

// whether a whole packet waits in the buffer, which x11_packet reads with no wait
static int x11_packet_held(const X11Wire *wire)
{
    const unsigned int held = wire->in_end - wire->in_at;
    if (held < 32u)
    {
        return 0;
    }
    const unsigned char *const head = wire->in + wire->in_at;
    const unsigned int code = head[0] & 0x7fu;
    const unsigned long long tail = ((head[0] == 1u) || (code == X11_GENERIC_EVENT))
                                        ? ((unsigned long long)EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                                                          .src = head + 4, .width = MMGR_ENDIAN_32) *
                                           4ULL)
                                        : 0ULL;
    return (32ULL + tail) <= held;
}

unsigned int x11_wire_pending(X11Wire *wire)
{
    if (!x11_wire_flush(wire))
    {
        return wire->event_count;
    }
    unsigned char head[32];
    // the reads end where the packet breaks, and where no more bytes wait
    int going = 1;
    while (going)
    {
        while (x11_packet_held(wire))
        {
            // no request waits for a reply here, and the sequence of none matches
            (void)x11_packet(wire, ~0ULL, head);
        }
        if ((wire->in_at == 0u) && (wire->in_end == X11_IN_BYTES))
        {
            // a packet longer than the buffer, which x11_packet reads as the rest of it comes
            if (x11_packet(wire, ~0ULL, head) == X11_PACKET_BROKEN)
            {
                going = 0;
                continue;
            }
            continue;
        }
        if (!x11_fill(wire, 0))
        {
            going = 0;
            continue;
        }
    }
    return wire->event_count;
}

// the event of the record `record` of `bytes` bytes decoded into `event`
static void x11_event_decoded(const unsigned char *record, unsigned int bytes, X11Event *event)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = event, .val = 0, .bytes = EMBED_SIZEOF(*event));
    event->code = record[0] & 0x7fu;
    event->detail = record[1];
    event->record = record;
    event->record_length = bytes;
    switch (event->code)
    {
    case X11_KEY_PRESS:
    case X11_KEY_RELEASE:
    case X11_BUTTON_PRESS:
    case X11_BUTTON_RELEASE:
    case X11_MOTION_NOTIFY:
    case X11_ENTER_NOTIFY:
    case X11_LEAVE_NOTIFY:
        event->time = (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 4, .width = MMGR_ENDIAN_32);
        event->window =
            (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 12, .width = MMGR_ENDIAN_32);
        event->root_x = x11_i16(record + 20);
        event->root_y = x11_i16(record + 22);
        event->x = x11_i16(record + 24);
        event->y = x11_i16(record + 26);
        event->state =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 28, .width = MMGR_ENDIAN_16);
        event->mode = record[30];
        break;
    case X11_FOCUS_IN:
    case X11_FOCUS_OUT:
        event->window =
            (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 4, .width = MMGR_ENDIAN_32);
        event->mode = record[8];
        break;
    case X11_EXPOSE:
        event->window =
            (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 4, .width = MMGR_ENDIAN_32);
        event->x = (int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 8, .width = MMGR_ENDIAN_16);
        event->y = (int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 10, .width = MMGR_ENDIAN_16);
        event->width =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 12, .width = MMGR_ENDIAN_16);
        event->height =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 14, .width = MMGR_ENDIAN_16);
        event->count =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 16, .width = MMGR_ENDIAN_16);
        break;
    case X11_NO_EXPOSURE:
    case X11_DESTROY_NOTIFY:
    case X11_UNMAP_NOTIFY:
    case X11_MAP_NOTIFY:
        event->window =
            (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 4, .width = MMGR_ENDIAN_32);
        break;
    case X11_CONFIGURE_NOTIFY:
        event->window =
            (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 4, .width = MMGR_ENDIAN_32);
        event->x = x11_i16(record + 16);
        event->y = x11_i16(record + 18);
        event->width =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 20, .width = MMGR_ENDIAN_16);
        event->height =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 22, .width = MMGR_ENDIAN_16);
        break;
    case X11_PROPERTY_NOTIFY:
        event->window =
            (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 4, .width = MMGR_ENDIAN_32);
        event->atom = (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 8, .width = MMGR_ENDIAN_32);
        event->state = record[16];
        break;
    case X11_CLIENT_MESSAGE:
        event->format = record[1];
        event->window =
            (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 4, .width = MMGR_ENDIAN_32);
        event->atom = (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 8, .width = MMGR_ENDIAN_32);
        for (unsigned int at = 0u; at < 5u; at += 1u)
        {
            event->data[at] = (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 12u + (4u * at),
                                                    .width = MMGR_ENDIAN_32);
        }
        break;
    case X11_GENERIC_EVENT:
        event->extension = record[1];
        event->evtype =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 8, .width = MMGR_ENDIAN_16);
        event->body = record + 32;
        event->body_length = bytes - 32u;
        break;
    default:
        break;
    }
}

int x11_wire_next(X11Wire *wire, X11Event *event)
{
    (void)x11_wire_flush(wire);
    unsigned char head[32];
    while (wire->event_count == 0u)
    {
        if (x11_packet(wire, ~0ULL, head) == X11_PACKET_BROKEN)
        {
            return 0;
        }
    }
    const unsigned int slot = wire->event_first;
    const unsigned int bytes = wire->event_bytes[slot];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = wire->given, .src = wire->events[slot], .bytes = bytes);
    wire->event_first = (wire->event_first + 1u) % X11_EVENTS;
    wire->event_count -= 1u;
    x11_event_decoded(wire->given, bytes, event);
    return 1;
}

// ---- the display and the connection ----

// What DISPLAY names, as _xcb_parse_display parses it: the protocol before a slash, the host before the colon, the
// display and the screen. A path of a socket goes in `host` with the protocol "unix"
typedef struct
{
    char protocol[16];
    char host[X11_HOST_BYTES];
    unsigned int display;
    unsigned int screen;
} X11Display;

// `name`, a path of a socket, into `display`, as _xcb_parse_display_path_to_socket reads it. Where the path is no
// file, a screen can follow a dot at its end. Returns 1, or 0
static int x11_display_path(const char *name, X11Display *display)
{
    const unsigned int length = x11_length(name, X11_PATH_BYTES + 11u);
    if (length >= (X11_PATH_BYTES + 11u))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = display->host, .src = name, .bytes = length + 1u);
    display->screen = 0u;
    KernelFacts facts;
    if (kernel_stat(display->host, &facts) != 0)
    {
        const int number = kernel_error_last();
        if ((number != KERNEL_ENOENT) && (number != KERNEL_ENOTDIR))
        {
            return 0;
        }
        // the place past the last dot, 0 where none is. Explicit cast narrows the count, at most length
        const unsigned int dot = length - (unsigned int)EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg,
                                                                   .src = display->host, .cap = length, .other = ".");
        if ((dot == 0u) || (display->host[dot] < '1') || (display->host[dot] > '9') ||
            !x11_decimal(display->host + dot, length - dot, &display->screen))
        {
            return 0;
        }
        display->host[dot - 1u] = '\0';
        if (kernel_stat(display->host, &facts) != 0)
        {
            return 0;
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = display->protocol, .src = "unix", .bytes = 5u);
    display->display = 0u;
    return 1;
}

// DISPLAY parsed into `display`: 1, or 0 where there is none or it names no display
static int x11_display_parsed(X11Display *display)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = display, .val = 0, .bytes = EMBED_SIZEOF(*display));
    const char *name = kernel_getenv("DISPLAY");
    if ((name == EMBED_NULL) || (name[0] == '\0'))
    {
        return 0;
    }
    if (name[0] == '/')
    {
        return x11_display_path(name, display);
    }
    if ((name[0] == 'u') && (name[1] == 'n') && (name[2] == 'i') && (name[3] == 'x') && (name[4] == ':'))
    {
        return x11_display_path(name + 5, display);
    }
    const unsigned int length = x11_length(name, 1024u);
    unsigned int slash = length;
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        slash = (name[at] == '/') ? at : slash;
    }
    unsigned int from = 0u;
    if (slash < length)
    {
        if (slash >= EMBED_SIZEOF(display->protocol))
        {
            return 0;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = display->protocol, .src = name, .bytes = slash);
        from = slash + 1u;
    }
    unsigned int colon = length;
    for (unsigned int at = from; at < length; at += 1u)
    {
        colon = (name[at] == ':') ? at : colon;
    }
    if ((colon == length) || ((colon - from) >= X11_HOST_BYTES))
    {
        return 0;
    }
    // the digits after the colon. Explicit cast narrows the count, at most length
    const unsigned int dot =
        (colon + 1u) + (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = name + colon + 1u,
                                                .cap = (length > colon + 1u) ? (length - colon - 1u) : 0u,
                                                .other = "0123456789");
    if (!x11_decimal(name + colon + 1u, dot - colon - 1u, &display->display))
    {
        return 0;
    }
    if ((dot < length) && ((name[dot] != '.') || !x11_decimal(name + dot + 1u, length - dot - 1u, &display->screen)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = display->host, .src = name + from, .bytes = colon - from);
    return 1;
}

// The 16 bytes of the IPv6 address `text` of `length` bytes, as RFC 4291 section 2.2 writes it, into `address`: 1,
// or 0 where it is none
static int x11_ip6_parsed(const char *text, unsigned int length, unsigned char address[16])
{
    unsigned int groups[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    unsigned int count = 0u;
    unsigned int gap = 9u;
    unsigned int at = 0u;
    if ((length >= 2u) && (text[0] == ':') && (text[1] == ':'))
    {
        gap = 0u;
        at = 2u;
    }
    while (at < length)
    {
        unsigned int digits = 0u;
        unsigned int value = 0u;
        unsigned int end = at;
        while ((end < length) && (digits < 5u))
        {
            const char one = text[end];
            const int hex = ((one >= '0') && (one <= '9'))   ? (one - '0')
                            : ((one >= 'a') && (one <= 'f')) ? (one - 'a' + 10)
                            : ((one >= 'A') && (one <= 'F')) ? (one - 'A' + 10)
                                                             : -1;
            if (hex < 0)
            {
                break;
            }
            // Explicit cast reads one hexadecimal digit
            value = (value << 4u) | (unsigned int)hex;
            digits += 1u;
            end += 1u;
        }
        if ((end < length) && (text[end] == '.') && (count <= 6u))
        {
            // the last 32 bits as a dotted IPv4 address
            embed_u32 tail = 0u;
            unsigned int parts = 0u;
            unsigned int part = 0u;
            unsigned int part_digits = 0u;
            for (unsigned int each = at; each <= length; each += 1u)
            {
                if ((each == length) || (text[each] == '.'))
                {
                    if ((part_digits == 0u) || (part > 255u) || (parts == 4u))
                    {
                        return 0;
                    }
                    tail = (tail << 8u) | part;
                    parts += 1u;
                    part = 0u;
                    part_digits = 0u;
                }
                else if ((text[each] >= '0') && (text[each] <= '9') && (part_digits < 3u))
                {
                    // Explicit cast reads one digit
                    part = (part * 10u) + (unsigned int)(text[each] - '0');
                    part_digits += 1u;
                }
                else
                {
                    return 0;
                }
            }
            if (parts != 4u)
            {
                return 0;
            }
            groups[count] = tail >> 16u;
            groups[count + 1u] = tail & 0xffffu;
            count += 2u;
            // the address ends with its dotted tail, and the loop ends at the end of the text
            at = length;
            continue;
        }
        if ((digits == 0u) || (digits > 4u) || (count == 8u))
        {
            return 0;
        }
        groups[count] = value;
        count += 1u;
        at = end;
        if (at == length)
        {
            continue;
        }
        if (text[at] != ':')
        {
            return 0;
        }
        at += 1u;
        if ((at < length) && (text[at] == ':'))
        {
            if (gap != 9u)
            {
                return 0;
            }
            gap = count;
            at += 1u;
        }
        else if (at == length)
        {
            return 0;
        }
    }
    if (((gap == 9u) && (count != 8u)) || ((gap != 9u) && (count > 7u)))
    {
        return 0;
    }
    unsigned int placed[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    const unsigned int after = (gap == 9u) ? 0u : (count - gap);
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        const unsigned int to = ((gap != 9u) && (each >= gap)) ? (8u - after + (each - gap)) : each;
        placed[to] = groups[each];
    }
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        // each group in the order of the network, the high byte first
        (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = &address[2u * each], .val = placed[each],
                         .width = MMGR_ENDIAN_16);
    }
    return 1;
}

// a socket of `family` of a stream, with each option that _xcb_do_connect sets, connected to `address` of `length`:
// the descriptor, or -1
static int x11_stream_connected(int family, const void *address, kernel_socklen length)
{
    const int descriptor = kernel_socket(family, KERNEL_SOCK_STREAM | KERNEL_SOCK_CLOEXEC, 0);
    if (descriptor < 0)
    {
        return -1;
    }
    const int on = 1;
    (void)kernel_setsockopt(descriptor, KERNEL_IPPROTO_TCP, KERNEL_TCP_NODELAY, &on, EMBED_SIZEOF(on));
    (void)kernel_setsockopt(descriptor, KERNEL_SOL_SOCKET, KERNEL_SO_KEEPALIVE, &on, EMBED_SIZEOF(on));
    int answer = kernel_connect(descriptor, address, length);
    while ((answer != 0) && (kernel_error_last() == KERNEL_EINTR))
    {
        answer = kernel_connect(descriptor, address, length);
    }
    if (answer != 0)
    {
        (void)kernel_close(descriptor);
        return -1;
    }
    return descriptor;
}

// What the client connected to, which picks the entry of authorization: the family of the address, and the address
typedef struct
{
    unsigned int family;
    unsigned char address[16];
    unsigned int address_length;
} X11Peer;

// A connection of TCP to `host` at `port`, as _xcb_open_tcp opens it: the descriptor, or -1. A host in brackets is an
// IPv6 address, an empty host is localhost, and a protocol other than tcp, inet or inet6 opens none
static int x11_open_tcp(const X11Display *display, unsigned int port, X11Peer *peer)
{
    const char *const protocol = display->protocol;
    if ((protocol[0] != '\0') && !x11_equal(protocol, x11_length(protocol, 16u), "tcp") &&
        !x11_equal(protocol, x11_length(protocol, 16u), "inet") &&
        !x11_equal(protocol, x11_length(protocol, 16u), "inet6"))
    {
        return -1;
    }
    const char *host = (display->host[0] == '\0') ? "localhost" : display->host;
    unsigned int length = x11_length(host, X11_HOST_BYTES);
    if ((length >= 2u) && (host[0] == '[') && (host[length - 1u] == ']'))
    {
        host += 1;
        length -= 2u;
    }
    KernelAddressIp6 six;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &six, .val = 0, .bytes = EMBED_SIZEOF(six));
    if (x11_ip6_parsed(host, length, six.sin6_addr))
    {
#if defined(__APPLE__)
        six.sin6_len = EMBED_SIZEOF(six);
#endif
        six.sin6_family = KERNEL_AF_INET6;
        // Explicit cast narrows the port, which a port of TCP holds in 16 bits
        six.sin6_port = kernel_htons((unsigned short)port);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = peer->address, .src = six.sin6_addr, .bytes = 16u);
        peer->address_length = 16u;
        peer->family = X11_FAMILY_INTERNET6;
        return x11_stream_connected(KERNEL_AF_INET6, &six, EMBED_SIZEOF(six));
    }
    char name[X11_HOST_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = host, .bytes = length);
    name[length] = '\0';
    KernelAddressIp four;
    if (kernel_host_address(name, port, &four) != 0)
    {
        return -1;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = peer->address, .src = &four.sin_addr.s_addr, .bytes = 4u);
    peer->address_length = 4u;
    peer->family = X11_FAMILY_INTERNET;
    return x11_stream_connected(KERNEL_AF_INET, &four, EMBED_SIZEOF(four));
}

// A connection of the local socket at `path`, with its send buffer raised to 64 KiB as _xcb_open_unix raises it: the
// descriptor, or -1
static int x11_open_unix(const char *path, X11Peer *peer)
{
    KernelAddressLocal local;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &local, .val = 0, .bytes = EMBED_SIZEOF(local));
    const unsigned int length = x11_length(path, EMBED_SIZEOF(local.sun_path));
    if (length >= EMBED_SIZEOF(local.sun_path))
    {
        return -1;
    }
    local.sun_family = KERNEL_AF_UNIX;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = local.sun_path, .src = path, .bytes = length);
    const int descriptor = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM | KERNEL_SOCK_CLOEXEC, 0);
    if (descriptor < 0)
    {
        return -1;
    }
    int buffer = 0;
    kernel_socklen size = EMBED_SIZEOF(buffer);
    if ((kernel_getsockopt(descriptor, KERNEL_SOL_SOCKET, KERNEL_SO_SNDBUF, &buffer, &size) == 0) &&
        (buffer < (64 * 1024)))
    {
        buffer = 64 * 1024;
        (void)kernel_setsockopt(descriptor, KERNEL_SOL_SOCKET, KERNEL_SO_SNDBUF, &buffer, EMBED_SIZEOF(buffer));
    }
    if (kernel_connect(descriptor, &local, EMBED_SIZEOF(local)) != 0)
    {
        (void)kernel_close(descriptor);
        return -1;
    }
    peer->family = X11_FAMILY_LOCAL;
    peer->address_length = 0u;
    return descriptor;
}

// The connection that `display` names, as _xcb_open opens it: the descriptor, or -1
static int x11_open(const X11Display *display, X11Peer *peer)
{
    const unsigned int protocol_length = x11_length(display->protocol, 16u);
    const int unix_protocol = x11_equal(display->protocol, protocol_length, "unix");
    if (unix_protocol && (display->host[0] == '/'))
    {
        return x11_open_unix(display->host, peer);
    }
    if (!unix_protocol && (display->host[0] != '\0') &&
        !x11_equal(display->host, x11_length(display->host, X11_HOST_BYTES), "unix"))
    {
        return x11_open_tcp(display, X11_TCP_PORT + display->display, peer);
    }
    // a protocol other than unix opens no local socket, as _xcb_open_unix refuses it
    if ((protocol_length > 0u) && !unix_protocol)
    {
        return -1;
    }
    char path[X11_PATH_BYTES];
    const unsigned int base = EMBED_SIZEOF(X11_UNIX_BASE) - 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = X11_UNIX_BASE, .bytes = base);
    (void)x11_decimal_text(display->display, path + base);
    int descriptor = x11_open_unix(path, peer);
    if ((descriptor < 0) && (protocol_length == 0u) && (display->host[0] == '\0'))
    {
        descriptor = x11_open_tcp(display, X11_TCP_PORT + display->display, peer);
    }
    return descriptor;
}

// ---- the authorization ----

// the reader of the file of authorization: its descriptor and a chunk of its bytes
typedef struct
{
    int descriptor;
    unsigned char bytes[X11_AUTH_CHUNK_BYTES];
    unsigned int at;
    unsigned int end;
} X11AuthFile;

// `count` bytes of the file into `out`, or passed over where `out` is EMBED_NULL: 1, or 0 at its end
static int x11_auth_take(X11AuthFile *file, unsigned char *out, unsigned int count)
{
    while (count > 0u)
    {
        if (file->at == file->end)
        {
            const kernel_ssize got = kernel_read(file->descriptor, file->bytes, EMBED_SIZEOF(file->bytes));
            if (got <= 0)
            {
                return 0;
            }
            file->at = 0u;
            // Explicit cast takes a count that the chunk bounds
            file->end = (unsigned int)got;
        }
        const unsigned int part = ((file->end - file->at) < count) ? (file->end - file->at) : count;
        if (out != EMBED_NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = file->bytes + file->at, .bytes = part);
            out += part;
        }
        file->at += part;
        count -= part;
    }
    return 1;
}

// A counted field of an entry, as read_counted_string of AuRead.c reads it: its length of 16 bits, most significant
// first, then its bytes. The bytes go into `out` of X11_AUTH_FIELD_BYTES where they fit. Returns 1, or 0 at the end
// of the file
static int x11_auth_field(X11AuthFile *file, unsigned char *out, unsigned int *length)
{
    unsigned char counted[2];
    if (!x11_auth_take(file, counted, 2u))
    {
        return 0;
    }
    *length = ((unsigned int)counted[0] << 8u) | counted[1];
    return x11_auth_take(file, (*length <= X11_AUTH_FIELD_BYTES) ? out : EMBED_NULL, *length);
}

// whether a field read of `length` holds the `expected` bytes
static int x11_auth_same(const unsigned char *field, unsigned int length, const unsigned char *expected,
                         unsigned int expected_length)
{
    if ((length != expected_length) || (length > X11_AUTH_FIELD_BYTES))
    {
        return 0;
    }
    return (length == 0u) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = field, .other = expected, .bytes = length) == 0);
}

// The cookie of MIT-MAGIC-COOKIE-1 for `peer` and the display of `number`, into `cookie` of X11_AUTH_FIELD_BYTES. The
// call picks it as get_authptr of xcb_auth.c and XauGetBestAuthByAddr pick it. Returns its bytes, or 0 where the file
// has none
static unsigned int x11_auth_cookie(const X11Peer *peer, unsigned int number, unsigned char *cookie)
{
    char path[1024];
    const char *const named = kernel_getenv("XAUTHORITY");
    if ((named != EMBED_NULL) && (named[0] != '\0'))
    {
        const unsigned int length = x11_length(named, EMBED_SIZEOF(path));
        if (length >= EMBED_SIZEOF(path))
        {
            return 0u;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = named, .bytes = length + 1u);
    }
    else
    {
        const char *const home = kernel_getenv("HOME");
        if (home == EMBED_NULL)
        {
            return 0u;
        }
        // AuFileName.c writes no second slash after a home of "/"
        const unsigned int length = ((home[0] == '/') && (home[1] == '\0')) ? 0u : x11_length(home, EMBED_SIZEOF(path));
        if ((length + EMBED_SIZEOF("/.Xauthority")) > EMBED_SIZEOF(path))
        {
            return 0u;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = home, .bytes = length);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + length, .src = "/.Xauthority",
                   .bytes = EMBED_SIZEOF("/.Xauthority"));
    }
    // the family and the address of the peer: a local socket and the loopback go as the host's own name
    unsigned int family = peer->family;
    unsigned char address[X11_HOST_BYTES];
    unsigned int address_length = peer->address_length;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = address, .src = peer->address, .bytes = peer->address_length);
    static const unsigned char s_loop4[4] = {127u, 0u, 0u, 1u};
    static const unsigned char s_loop6[16] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u};
    static const unsigned char s_mapped[12] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0xffu, 0xffu};
    if ((family == X11_FAMILY_INTERNET6) && x11_auth_same(address, 12u, s_mapped, 12u))
    {
        // an IPv4 address mapped into IPv6 goes as the IPv4 address
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = address, .src = address + 12, .bytes = 4u);
        address_length = 4u;
        family = X11_FAMILY_INTERNET;
    }
    if (((family == X11_FAMILY_INTERNET) && x11_auth_same(address, address_length, s_loop4, 4u)) ||
        ((family == X11_FAMILY_INTERNET6) && x11_auth_same(address, address_length, s_loop6, 16u)))
    {
        family = X11_FAMILY_LOCAL;
    }
    if (family == X11_FAMILY_LOCAL)
    {
        char host[X11_HOST_BYTES];
        if (kernel_gethostname(host, EMBED_SIZEOF(host)) != 0)
        {
            return 0u;
        }
        address_length = x11_length(host, EMBED_SIZEOF(host));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = address, .src = host, .bytes = address_length);
    }
    char number_text[12];
    const unsigned int number_length = x11_decimal_text(number, number_text);
    static X11AuthFile s_file;
    s_file.descriptor = kernel_open(path, KERNEL_O_RDONLY | KERNEL_O_CLOEXEC, 0u);
    s_file.at = 0u;
    s_file.end = 0u;
    if (s_file.descriptor < 0)
    {
        return 0u;
    }
    unsigned int found = 0u;
    // the walk ends at the end of the file, and at the first entry that matches
    int going = 1;
    while (going)
    {
        unsigned char counted[2];
        unsigned char entry_address[X11_AUTH_FIELD_BYTES];
        unsigned char entry_number[X11_AUTH_FIELD_BYTES];
        unsigned char entry_name[X11_AUTH_FIELD_BYTES];
        unsigned int lengths[4] = {0u, 0u, 0u, 0u};
        if (!x11_auth_take(&s_file, counted, 2u) || !x11_auth_field(&s_file, entry_address, &lengths[0]) ||
            !x11_auth_field(&s_file, entry_number, &lengths[1]) || !x11_auth_field(&s_file, entry_name, &lengths[2]) ||
            !x11_auth_field(&s_file, cookie, &lengths[3]))
        {
            going = 0;
            continue;
        }
        const unsigned int entry_family = ((unsigned int)counted[0] << 8u) | counted[1];
        const int address_matches =
            (entry_family == X11_FAMILY_WILD) ||
            ((entry_family == family) && x11_auth_same(entry_address, lengths[0], address, address_length));
        // Explicit cast reads the digits of the number as bytes
        const int number_matches =
            (lengths[1] == 0u) ||
            x11_auth_same(entry_number, lengths[1], (const unsigned char *)number_text, number_length);
        const int cookie_named =
            x11_auth_same(entry_name, lengths[2], (const unsigned char *)X11_COOKIE_NAME, X11_COOKIE_NAME_BYTES);
        if (address_matches && number_matches && cookie_named && (lengths[3] <= X11_AUTH_FIELD_BYTES))
        {
            found = lengths[3];
            going = 0;
            continue;
        }
    }
    (void)kernel_close(s_file.descriptor);
    return found;
}

// ---- the setup ----

// The setup sent and the server's answer read, as the encoding of Connection Setup lays them. The call keeps the screen
// of `screen_number`. Returns 1, or 0 where the server refused or the screen is not there
static int x11_setup(X11Wire *wire, const unsigned char *cookie, unsigned int cookie_length, unsigned int screen_number)
{
    const unsigned int name_length = (cookie_length > 0u) ? X11_COOKIE_NAME_BYTES : 0u;
    x11_put8(wire, 0x6cu);
    x11_put8(wire, 0u);
    x11_put16(wire, 11u);
    x11_put16(wire, 0u);
    x11_put16(wire, name_length);
    x11_put16(wire, cookie_length);
    x11_put16(wire, 0u);
    x11_put_bytes(wire, X11_COOKIE_NAME, name_length);
    x11_put_bytes(wire, EMBED_NULL, x11_pad(name_length));
    x11_put_bytes(wire, cookie, cookie_length);
    x11_put_bytes(wire, EMBED_NULL, x11_pad(cookie_length));
    unsigned char head[40];
    if (!x11_wire_flush(wire) || !x11_take(wire, head, 8ULL))
    {
        return 0;
    }
    const unsigned long long rest =
        (unsigned long long)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 6, .width = MMGR_ENDIAN_16) * 4ULL;
    if (head[0] != 1u)
    {
        (void)x11_take(wire, EMBED_NULL, rest);
        return 0;
    }
    if ((rest < 32ULL) || !x11_take(wire, head + 8, 32ULL))
    {
        return 0;
    }
    unsigned long long left = rest - 32ULL;
    wire->id_base = (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 12, .width = MMGR_ENDIAN_32);
    const embed_u32 id_mask =
        (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 16, .width = MMGR_ENDIAN_32);
    wire->id_inc = id_mask & (~id_mask + 1u);
    wire->id_last = 0u;
    // the last id of the range is the mask's own, as xcb_xid.c ends it
    wire->id_max = id_mask;
    const unsigned int vendor =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 24, .width = MMGR_ENDIAN_16);
    wire->max_request =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 26, .width = MMGR_ENDIAN_16);
    const unsigned int screens = head[28];
    const unsigned int formats = head[29];
    wire->image_msb_first = head[30];
    wire->bitmap_pad = head[33];
    wire->min_keycode = head[34];
    wire->max_keycode = head[35];
    const unsigned long long skipped = (unsigned long long)vendor + x11_pad(vendor);
    if ((skipped > left) || !x11_take(wire, EMBED_NULL, skipped))
    {
        return 0;
    }
    left -= skipped;
    wire->format_count = 0u;
    for (unsigned int at = 0u; at < formats; at += 1u)
    {
        unsigned char format[8];
        if ((left < 8ULL) || !x11_take(wire, format, 8ULL))
        {
            return 0;
        }
        left -= 8ULL;
        if (wire->format_count < X11_FORMATS)
        {
            wire->formats[wire->format_count] = (X11Format){format[0], format[1], format[2]};
            wire->format_count += 1u;
        }
    }
    int retained = 0;
    for (unsigned int at = 0u; at < screens; at += 1u)
    {
        unsigned char screen[40];
        if ((left < 40ULL) || !x11_take(wire, screen, 40ULL))
        {
            return 0;
        }
        left -= 40ULL;
        const int ours = at == screen_number;
        if (ours)
        {
            wire->screen = (X11Screen){
                .number = at,
                .root = (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = screen, .width = MMGR_ENDIAN_32),
                .colormap =
                    (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = screen + 4, .width = MMGR_ENDIAN_32),
                .root_visual =
                    (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = screen + 32, .width = MMGR_ENDIAN_32),
                .root_depth = screen[38],
                .width = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = screen + 20,
                                                  .width = MMGR_ENDIAN_16),
                .height = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = screen + 22,
                                                   .width = MMGR_ENDIAN_16),
                .width_mm = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = screen + 24,
                                                     .width = MMGR_ENDIAN_16),
                .height_mm = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = screen + 26,
                                                      .width = MMGR_ENDIAN_16),
                .visual_32 = X11_NONE};
            retained = 1;
        }
        const unsigned int depths = screen[39];
        for (unsigned int depth_at = 0u; depth_at < depths; depth_at += 1u)
        {
            unsigned char depth[8];
            if ((left < 8ULL) || !x11_take(wire, depth, 8ULL))
            {
                return 0;
            }
            left -= 8ULL;
            const unsigned int visuals =
                (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = depth + 2, .width = MMGR_ENDIAN_16);
            for (unsigned int visual_at = 0u; visual_at < visuals; visual_at += 1u)
            {
                unsigned char visual[24];
                if ((left < 24ULL) || !x11_take(wire, visual, 24ULL))
                {
                    return 0;
                }
                left -= 24ULL;
                // the first visual of depth 32 of class TrueColor, as XMatchVisualInfo finds it
                if (ours && (depth[0] == 32u) && (visual[4] == X11_TRUE_COLOR) && (wire->screen.visual_32 == X11_NONE))
                {
                    wire->screen.visual_32 =
                        (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = visual, .width = MMGR_ENDIAN_32);
                }
            }
        }
    }
    return retained && x11_take(wire, EMBED_NULL, left);
}

X11Wire *x11_wire_open(void)
{
    X11Display display;
    if (!x11_display_parsed(&display))
    {
        return EMBED_NULL;
    }
    X11Wire *wire = EMBED_NULL;
    for (unsigned int at = 0u; (wire == EMBED_NULL) && (at < X11_WIRES); at += 1u)
    {
        wire = s_wires[at].taken ? EMBED_NULL : &s_wires[at];
    }
    if (wire == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    X11Peer peer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &peer, .val = 0, .bytes = EMBED_SIZEOF(peer));
    const int descriptor = x11_open(&display, &peer);
    if (descriptor < 0)
    {
        return EMBED_NULL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = wire, .val = 0, .bytes = EMBED_SIZEOF(*wire));
    wire->taken = 1;
    wire->descriptor = descriptor;
    unsigned char cookie[X11_AUTH_FIELD_BYTES];
    const unsigned int cookie_length = x11_auth_cookie(&peer, display.display, cookie);
    if (!x11_setup(wire, cookie, cookie_length, display.screen))
    {
        x11_wire_close(wire);
        return EMBED_NULL;
    }
    return wire;
}

#endif
