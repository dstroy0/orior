// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// x11_wire.c: the client of the X protocol that x11_wire.h declares. The connection opens as libxcb's xcb_util.c opens
// it. Its authorization comes from the file of libXau's AuFileName.c. The call reads that file as AuRead.c reads it,
// and matches it as AuGetBest.c matches it. The keys translate as libX11's KeyBind.c translates them with no XKB. Each
// request and each reply has the encoding of xorgproto's specs/xproto/encoding.xml, in the order of bytes LSB first
#if defined(__linux__)

#include "x11_wire.h"
#include "../posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "memoria_operor/memoria_operor.h"
#include "x11_case_tables.h"

// the port of display 0 on TCP, and the folder of the sockets of the local displays, as xcb_util.c names them
#define X11_TCP_PORT 6000u
#define X11_UNIX_BASE "/tmp/.X11-unix/X"
// the families of an entry of authorization, as Xauth.h and the encoding number them
#define X11_FAMILY_INTERNET 0u
#define X11_FAMILY_INTERNET6 6u
#define X11_FAMILY_LOCAL 256u
#define X11_FAMILY_WILD 65535u
// the one protocol of authorization that the client speaks
#define X11_COOKIE_NAME "MIT-MAGIC-COOKIE-1"
#define X11_COOKIE_NAME_BYTES 18u
// the bytes of a field of an entry of authorization that the client keeps. A longer field of an address, a number or
// a name matches none of the client's, and a longer cookie is none of MIT-MAGIC-COOKIE-1
#define X11_AUTH_FIELD_BYTES 256u
// the bytes that the client reads of the file of authorization at once
#define X11_AUTH_CHUNK_BYTES 4096u
// the bytes of a host name, of the text of a display, and of a path of a socket
#define X11_HOST_BYTES 256u
#define X11_PATH_BYTES 108u
// the keycodes that a server has at most, 8 to 255, and the keysyms that one keycode has at most
#define X11_KEYCODES 248u
#define X11_KEYSYMS_PER_MAX 255u
// the bytes of the header of PutImage, and the units of the largest request that XPutImage sends
#define X11_PUT_IMAGE_HEADER 24u
#define X11_PUT_IMAGE_UNITS_MAX 65536u

// the kinds of a packet that the server sent
#define X11_PACKET_BROKEN 0
#define X11_PACKET_OTHER 1
#define X11_PACKET_REPLY 2
#define X11_PACKET_ERROR 3

// one pixmap format of the setup: its depth, its bits a pixel and its pad of a row in bits
typedef struct
{
    unsigned int depth;
    unsigned int bits;
    unsigned int pad;
} X11Format;

struct X11Wire
{
    int taken;
    int descriptor;
    int broken;
    unsigned char out[X11_OUT_BYTES];
    unsigned int out_used;
    unsigned char in[X11_IN_BYTES];
    unsigned int in_at;
    unsigned int in_end;
    // the sequence of the last request sent, and the sequence of the last packet read, each widened to 64 bits as
    // xcb_in.c widens them. Also the bytes of the tail of the reply that the caller has not taken
    embed_u64 sent;
    embed_u64 read;
    unsigned long long reply_left;
    // the events that the program has not read, in a ring, with the bytes of each. Also the events that the ring
    // had no room for, and the errors of requests that no call waited for
    unsigned char events[X11_EVENTS][X11_EVENT_BYTES];
    unsigned int event_bytes[X11_EVENTS];
    unsigned int event_first;
    unsigned int event_count;
    unsigned long long events_dropped;
    unsigned long long errors;
    // the record of the event that x11_wire_next gave last, which the body of a generic event points into
    unsigned char given[X11_EVENT_BYTES];
    // the range of ids, as xcb_xid.c keeps it
    embed_u32 id_base;
    embed_u32 id_inc;
    embed_u32 id_last;
    embed_u32 id_max;
    // the largest request in units of 4 bytes, the order of the bytes of an image, and the pad of a row of a bitmap.
    // Also the range of the keycodes, and the pixmap formats
    unsigned int max_request;
    unsigned int image_msb_first;
    unsigned int bitmap_pad;
    unsigned int min_keycode;
    unsigned int max_keycode;
    X11Format formats[X11_FORMATS];
    unsigned int format_count;
    X11Screen screen;
    // the keyboard, read when a key first needs it and again after a MappingNotify, as _XKeyInitialize reads it. That
    // is the keysyms of each keycode, `keysyms_per` a keycode, and the meanings of the modifiers that ResetModMap finds
    int keys_loaded;
    unsigned int keysyms_per;
    embed_u32 keysyms[X11_KEYCODES * X11_KEYSYMS_PER_MAX];
    embed_u32 lock_meaning;
    unsigned int mode_switch;
    unsigned int num_lock;
};

static X11Wire s_wires[X11_WIRES];

// ---- the bytes of the encoding, least significant first ----

EMBED_INLINE unsigned int x11_u16(const unsigned char *at)
{
    return (unsigned int)at[0] | ((unsigned int)at[1] << 8u);
}

EMBED_INLINE embed_u32 x11_u32(const unsigned char *at)
{
    return (embed_u32)at[0] | ((embed_u32)at[1] << 8u) | ((embed_u32)at[2] << 16u) | ((embed_u32)at[3] << 24u);
}

// an INT16 of the encoding
EMBED_INLINE int x11_i16(const unsigned char *at)
{
    const unsigned int value = x11_u16(at);
    // Explicit cast reads the two's complement of the 16 bits
    return (value >= 0x8000u) ? ((int)value - 0x10000) : (int)value;
}

// the bytes of padding that follow `bytes` bytes up to a multiple of 4
EMBED_INLINE unsigned int x11_pad(unsigned long long bytes)
{
    // Explicit cast takes a remainder below 4
    return (unsigned int)((4u - (bytes & 3u)) & 3u);
}

// the bytes before the 0 of `text`, at max `max`
static unsigned int x11_length(const char *text, unsigned int max)
{
    // Explicit cast narrows the length, at most max, to the width that max takes
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = max);
}

// whether `length` bytes of `text` are the 0-ended `word`
static int x11_equal(const char *text, unsigned int length, const char *word)
{
    // the word is the text where it is as long as the text and no byte of the two differs
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = (size_t)length + 1u) == length) &&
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

static void x11_put8(X11Wire *wire, unsigned int value)
{
    if (x11_room(wire, 1u))
    {
        // Explicit cast keeps the low 8 bits
        wire->out[wire->out_used] = (unsigned char)value;
        wire->out_used += 1u;
    }
}

static void x11_put16(X11Wire *wire, unsigned int value)
{
    x11_put8(wire, value & 0xffu);
    x11_put8(wire, (value >> 8u) & 0xffu);
}

static void x11_put32(X11Wire *wire, embed_u32 value)
{
    x11_put16(wire, value & 0xffffu);
    x11_put16(wire, (value >> 16u) & 0xffffu);
}

// an INT16 or an INT32 of the encoding, as its two's complement
static void x11_put_i16(X11Wire *wire, int value)
{
    // Explicit cast writes the two's complement of the low 16 bits
    x11_put16(wire, (unsigned int)value & 0xffffu);
}

static void x11_put_i32(X11Wire *wire, int value)
{
    // Explicit cast writes the two's complement
    x11_put32(wire, (embed_u32)value);
}

// `count` bytes of `bytes`, or of 0 where `bytes` is NULL
static void x11_put_bytes(X11Wire *wire, const void *bytes, unsigned long long count)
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
        if (from != NULL)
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
static int x11_request(X11Wire *wire, unsigned int opcode, unsigned int data, unsigned long long units)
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

// `count` bytes of the server into `out`, or passed over where `out` is NULL, with a wait for them: 1, or 0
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
        if (to != NULL)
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
static void x11_reply_done(X11Wire *wire)
{
    if (wire->reply_left > 0ULL)
    {
        (void)x11_take(wire, NULL, wire->reply_left);
        wire->reply_left = 0ULL;
    }
}

// `count` bytes of the tail of the reply into `out`, at max what remains of it: the bytes taken
static unsigned long long x11_reply_take(X11Wire *wire, void *out, unsigned long long count)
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
        x11_sequence_read(wire, x11_u16(head + 2));
    }
    if (head[0] == 1u)
    {
        const unsigned long long tail = (unsigned long long)x11_u32(head + 4) * 4ULL;
        if (wire->read == awaited)
        {
            wire->reply_left = tail;
            return X11_PACKET_REPLY;
        }
        return x11_take(wire, NULL, tail) ? X11_PACKET_OTHER : X11_PACKET_BROKEN;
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
        const unsigned long long tail = (unsigned long long)x11_u32(head + 4) * 4ULL;
        const unsigned long long kept = (tail < (X11_EVENT_BYTES - 32u)) ? tail : (X11_EVENT_BYTES - 32u);
        if (!x11_take(wire, record + 32, kept) || !x11_take(wire, NULL, tail - kept))
        {
            return X11_PACKET_BROKEN;
        }
        // Explicit cast takes a count that the record bounds
        bytes += (unsigned int)kept;
    }
    x11_event_queued(wire, record, bytes);
    return X11_PACKET_OTHER;
}

// The reply to the request of `sequence`, after the call sends the buffer. Returns 1 with its head in `head` and its
// tail kept for x11_reply_take. Returns 0 where the server sent an error or the connection broke
static int x11_reply(X11Wire *wire, embed_u64 sequence, unsigned char head[32])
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
    const unsigned long long tail =
        ((head[0] == 1u) || (code == X11_GENERIC_EVENT)) ? ((unsigned long long)x11_u32(head + 4) * 4ULL) : 0ULL;
    return (32ULL + tail) <= held;
}

unsigned int x11_wire_pending(X11Wire *wire)
{
    if (!x11_wire_flush(wire))
    {
        return wire->event_count;
    }
    unsigned char head[32];
    for (;;)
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
                break;
            }
            continue;
        }
        if (!x11_fill(wire, 0))
        {
            break;
        }
    }
    return wire->event_count;
}

// the event of the record `record` of `bytes` bytes decoded into `event`
static void x11_event_decoded(const unsigned char *record, unsigned int bytes, X11Event *event)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = event, .val = 0, .bytes = sizeof(*event));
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
        event->window = x11_u32(record + 12);
        event->root_x = x11_i16(record + 20);
        event->root_y = x11_i16(record + 22);
        event->x = x11_i16(record + 24);
        event->y = x11_i16(record + 26);
        event->state = x11_u16(record + 28);
        event->mode = record[30];
        break;
    case X11_FOCUS_IN:
    case X11_FOCUS_OUT:
        event->window = x11_u32(record + 4);
        event->mode = record[8];
        break;
    case X11_EXPOSE:
        event->window = x11_u32(record + 4);
        event->x = (int)x11_u16(record + 8);
        event->y = (int)x11_u16(record + 10);
        event->width = x11_u16(record + 12);
        event->height = x11_u16(record + 14);
        event->count = x11_u16(record + 16);
        break;
    case X11_DESTROY_NOTIFY:
    case X11_UNMAP_NOTIFY:
    case X11_MAP_NOTIFY:
        event->window = x11_u32(record + 4);
        break;
    case X11_CONFIGURE_NOTIFY:
        event->window = x11_u32(record + 4);
        event->x = x11_i16(record + 16);
        event->y = x11_i16(record + 18);
        event->width = x11_u16(record + 20);
        event->height = x11_u16(record + 22);
        break;
    case X11_PROPERTY_NOTIFY:
        event->window = x11_u32(record + 4);
        event->atom = x11_u32(record + 8);
        event->state = record[16];
        break;
    case X11_CLIENT_MESSAGE:
        event->format = record[1];
        event->window = x11_u32(record + 4);
        event->atom = x11_u32(record + 8);
        for (unsigned int at = 0u; at < 5u; at += 1u)
        {
            event->data[at] = x11_u32(record + 12u + (4u * at));
        }
        break;
    case X11_GENERIC_EVENT:
        event->extension = record[1];
        event->evtype = x11_u16(record + 8);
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = display, .val = 0, .bytes = sizeof(*display));
    const char *name = kernel_getenv("DISPLAY");
    if ((name == NULL) || (name[0] == '\0'))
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
        if (slash >= sizeof(display->protocol))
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
    if (dot < length)
    {
        if ((name[dot] != '.') || !x11_decimal(name + dot + 1u, length - dot - 1u, &display->screen))
        {
            return 0;
        }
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
            at = length;
            break;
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
            break;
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
        // Explicit cast keeps each byte of a group, in the order of the network
        address[2u * each] = (unsigned char)(placed[each] >> 8u);
        address[(2u * each) + 1u] = (unsigned char)(placed[each] & 0xffu);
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
    (void)kernel_setsockopt(descriptor, KERNEL_IPPROTO_TCP, KERNEL_TCP_NODELAY, &on, sizeof(on));
    (void)kernel_setsockopt(descriptor, KERNEL_SOL_SOCKET, KERNEL_SO_KEEPALIVE, &on, sizeof(on));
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &six, .val = 0, .bytes = sizeof(six));
    if (x11_ip6_parsed(host, length, six.sin6_addr))
    {
#if defined(__APPLE__)
        six.sin6_len = sizeof(six);
#endif
        six.sin6_family = KERNEL_AF_INET6;
        // Explicit cast narrows the port, which a port of TCP holds in 16 bits
        six.sin6_port = kernel_htons((unsigned short)port);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = peer->address, .src = six.sin6_addr, .bytes = 16u);
        peer->address_length = 16u;
        peer->family = X11_FAMILY_INTERNET6;
        return x11_stream_connected(KERNEL_AF_INET6, &six, sizeof(six));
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
    return x11_stream_connected(KERNEL_AF_INET, &four, sizeof(four));
}

// A connection of the local socket at `path`, with its send buffer raised to 64 KiB as _xcb_open_unix raises it: the
// descriptor, or -1
static int x11_open_unix(const char *path, X11Peer *peer)
{
    KernelAddressLocal local;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &local, .val = 0, .bytes = sizeof(local));
    const unsigned int length = x11_length(path, sizeof(local.sun_path));
    if (length >= sizeof(local.sun_path))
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
    kernel_socklen size = sizeof(buffer);
    if ((kernel_getsockopt(descriptor, KERNEL_SOL_SOCKET, KERNEL_SO_SNDBUF, &buffer, &size) == 0) &&
        (buffer < (64 * 1024)))
    {
        buffer = 64 * 1024;
        (void)kernel_setsockopt(descriptor, KERNEL_SOL_SOCKET, KERNEL_SO_SNDBUF, &buffer, sizeof(buffer));
    }
    if (kernel_connect(descriptor, &local, sizeof(local)) != 0)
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
    const unsigned int base = sizeof(X11_UNIX_BASE) - 1u;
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

// `count` bytes of the file into `out`, or passed over where `out` is NULL: 1, or 0 at its end
static int x11_auth_take(X11AuthFile *file, unsigned char *out, unsigned int count)
{
    while (count > 0u)
    {
        if (file->at == file->end)
        {
            const kernel_ssize got = kernel_read(file->descriptor, file->bytes, sizeof(file->bytes));
            if (got <= 0)
            {
                return 0;
            }
            file->at = 0u;
            // Explicit cast takes a count that the chunk bounds
            file->end = (unsigned int)got;
        }
        const unsigned int part = ((file->end - file->at) < count) ? (file->end - file->at) : count;
        if (out != NULL)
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
    return x11_auth_take(file, (*length <= X11_AUTH_FIELD_BYTES) ? out : NULL, *length);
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
    if ((named != NULL) && (named[0] != '\0'))
    {
        const unsigned int length = x11_length(named, sizeof(path));
        if (length >= sizeof(path))
        {
            return 0u;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = named, .bytes = length + 1u);
    }
    else
    {
        const char *const home = kernel_getenv("HOME");
        if (home == NULL)
        {
            return 0u;
        }
        // AuFileName.c writes no second slash after a home of "/"
        const unsigned int length = ((home[0] == '/') && (home[1] == '\0')) ? 0u : x11_length(home, sizeof(path));
        if ((length + sizeof("/.Xauthority")) > sizeof(path))
        {
            return 0u;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = home, .bytes = length);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + length, .src = "/.Xauthority", .bytes = sizeof("/.Xauthority"));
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
        if (kernel_gethostname(host, sizeof(host)) != 0)
        {
            return 0u;
        }
        address_length = x11_length(host, sizeof(host));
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
    for (;;)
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
            break;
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
            break;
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
    x11_put_bytes(wire, NULL, x11_pad(name_length));
    x11_put_bytes(wire, cookie, cookie_length);
    x11_put_bytes(wire, NULL, x11_pad(cookie_length));
    unsigned char head[40];
    if (!x11_wire_flush(wire) || !x11_take(wire, head, 8ULL))
    {
        return 0;
    }
    const unsigned long long rest = (unsigned long long)x11_u16(head + 6) * 4ULL;
    if (head[0] != 1u)
    {
        (void)x11_take(wire, NULL, rest);
        return 0;
    }
    if ((rest < 32ULL) || !x11_take(wire, head + 8, 32ULL))
    {
        return 0;
    }
    unsigned long long left = rest - 32ULL;
    wire->id_base = x11_u32(head + 12);
    const embed_u32 mask = x11_u32(head + 16);
    wire->id_inc = mask & (~mask + 1u);
    wire->id_last = 0u;
    // the last id of the range is the mask's own, as xcb_xid.c ends it
    wire->id_max = mask;
    const unsigned int vendor = x11_u16(head + 24);
    wire->max_request = x11_u16(head + 26);
    const unsigned int screens = head[28];
    const unsigned int formats = head[29];
    wire->image_msb_first = head[30];
    wire->bitmap_pad = head[33];
    wire->min_keycode = head[34];
    wire->max_keycode = head[35];
    const unsigned long long skipped = (unsigned long long)vendor + x11_pad(vendor);
    if ((skipped > left) || !x11_take(wire, NULL, skipped))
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
    int kept = 0;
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
            wire->screen = (X11Screen){.number = at,
                                       .root = x11_u32(screen),
                                       .colormap = x11_u32(screen + 4),
                                       .root_visual = x11_u32(screen + 32),
                                       .root_depth = screen[38],
                                       .width = x11_u16(screen + 20),
                                       .height = x11_u16(screen + 22),
                                       .width_mm = x11_u16(screen + 24),
                                       .height_mm = x11_u16(screen + 26),
                                       .visual_32 = X11_NONE};
            kept = 1;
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
            const unsigned int visuals = x11_u16(depth + 2);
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
                    wire->screen.visual_32 = x11_u32(visual);
                }
            }
        }
    }
    return kept && x11_take(wire, NULL, left);
}

X11Wire *x11_wire_open(void)
{
    X11Display display;
    if (!x11_display_parsed(&display))
    {
        return NULL;
    }
    X11Wire *wire = NULL;
    for (unsigned int at = 0u; (wire == NULL) && (at < X11_WIRES); at += 1u)
    {
        wire = s_wires[at].taken ? NULL : &s_wires[at];
    }
    if (wire == NULL)
    {
        return NULL;
    }
    X11Peer peer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &peer, .val = 0, .bytes = sizeof(peer));
    const int descriptor = x11_open(&display, &peer);
    if (descriptor < 0)
    {
        return NULL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = wire, .val = 0, .bytes = sizeof(*wire));
    wire->taken = 1;
    wire->descriptor = descriptor;
    unsigned char cookie[X11_AUTH_FIELD_BYTES];
    const unsigned int cookie_length = x11_auth_cookie(&peer, display.display, cookie);
    if (!x11_setup(wire, cookie, cookie_length, display.screen))
    {
        x11_wire_close(wire);
        return NULL;
    }
    return wire;
}

void x11_wire_close(X11Wire *wire)
{
    if ((wire == NULL) || !wire->taken)
    {
        return;
    }
    (void)x11_wire_flush(wire);
    (void)kernel_close(wire->descriptor);
    wire->taken = 0;
}

const X11Screen *x11_wire_screen(const X11Wire *wire)
{
    return &wire->screen;
}

int x11_wire_descriptor(const X11Wire *wire)
{
    return wire->descriptor;
}

X11Id x11_wire_id(X11Wire *wire)
{
    // the first id is the base, and each next one steps by the lowest bit of the mask, as xcb_generate_id steps.
    // With no XC-MISC the range ends at the mask
    if (wire->id_last == 0u)
    {
        wire->id_last = wire->id_inc;
        return wire->id_base;
    }
    if ((wire->id_inc == 0u) || (wire->id_last > wire->id_max))
    {
        return X11_NONE;
    }
    const embed_u32 id = wire->id_last | wire->id_base;
    wire->id_last += wire->id_inc;
    return id;
}

unsigned long long x11_wire_errors(const X11Wire *wire)
{
    return wire->errors;
}

unsigned long long x11_wire_dropped(const X11Wire *wire)
{
    return wire->events_dropped;
}

int x11_wire_sync(X11Wire *wire)
{
    unsigned char head[32];
    if (!x11_request(wire, 43u, 0u, 1ULL))
    {
        return 0;
    }
    return x11_reply(wire, wire->sent, head);
}

// ---- the requests of the core protocol ----

X11Id x11_intern_atom(X11Wire *wire, const char *name, int only_if_exists)
{
    const unsigned int length = x11_length(name, 0xffffu);
    unsigned char head[32];
    // Explicit cast writes the BOOL of only-if-exists
    if (!x11_request(wire, 16u, (unsigned int)(only_if_exists != 0), 2ULL + ((length + 3ULL) / 4ULL)))
    {
        return X11_NONE;
    }
    x11_put16(wire, length);
    x11_put16(wire, 0u);
    x11_put_bytes(wire, name, length);
    x11_put_bytes(wire, NULL, x11_pad(length));
    return x11_reply(wire, wire->sent, head) ? x11_u32(head + 8) : X11_NONE;
}

// the values of `attributes` in the order of their bits, and their count
static unsigned int x11_values_count(const X11Attributes *attributes)
{
    static const embed_u32 s_bits[7] = {
        X11_CW_BACK_PIXMAP, X11_CW_BACK_PIXEL, X11_CW_BORDER_PIXEL, X11_CW_OVERRIDE_REDIRECT,
        X11_CW_EVENT_MASK,  X11_CW_COLORMAP,   X11_CW_CURSOR};
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        count += ((attributes->mask & s_bits[at]) != 0u) ? 1u : 0u;
    }
    return count;
}

static void x11_values_put(X11Wire *wire, const X11Attributes *attributes)
{
    if (attributes->mask & X11_CW_BACK_PIXMAP)
    {
        x11_put32(wire, attributes->background_pixmap);
    }
    if (attributes->mask & X11_CW_BACK_PIXEL)
    {
        x11_put32(wire, attributes->background_pixel);
    }
    if (attributes->mask & X11_CW_BORDER_PIXEL)
    {
        x11_put32(wire, attributes->border_pixel);
    }
    if (attributes->mask & X11_CW_OVERRIDE_REDIRECT)
    {
        // a BOOL in the low byte of its value of 4 bytes
        x11_put32(wire, attributes->override_redirect ? 1u : 0u);
    }
    if (attributes->mask & X11_CW_EVENT_MASK)
    {
        x11_put32(wire, attributes->event_mask);
    }
    if (attributes->mask & X11_CW_COLORMAP)
    {
        x11_put32(wire, attributes->colormap);
    }
    if (attributes->mask & X11_CW_CURSOR)
    {
        x11_put32(wire, attributes->cursor);
    }
}

// the bits of `attributes` that x11_values_put writes
#define X11_CW_KNOWN                                                                                                   \
    (X11_CW_BACK_PIXMAP | X11_CW_BACK_PIXEL | X11_CW_BORDER_PIXEL | X11_CW_OVERRIDE_REDIRECT | X11_CW_EVENT_MASK |     \
     X11_CW_COLORMAP | X11_CW_CURSOR)

void x11_create_window(X11Wire *wire, const X11WindowCfg *cfg)
{
    const unsigned int values = x11_values_count(&cfg->attributes);
    if (!x11_request(wire, 1u, cfg->depth, 8ULL + values))
    {
        return;
    }
    x11_put32(wire, cfg->window);
    x11_put32(wire, cfg->parent);
    x11_put_i16(wire, cfg->x);
    x11_put_i16(wire, cfg->y);
    x11_put16(wire, cfg->width);
    x11_put16(wire, cfg->height);
    x11_put16(wire, cfg->border);
    x11_put16(wire, cfg->window_class);
    x11_put32(wire, cfg->visual);
    x11_put32(wire, cfg->attributes.mask & X11_CW_KNOWN);
    x11_values_put(wire, &cfg->attributes);
}

void x11_change_attributes(X11Wire *wire, X11Id window, const X11Attributes *attributes)
{
    if (!x11_request(wire, 2u, 0u, 3ULL + x11_values_count(attributes)))
    {
        return;
    }
    x11_put32(wire, window);
    x11_put32(wire, attributes->mask & X11_CW_KNOWN);
    x11_values_put(wire, attributes);
}

// a request of one window and no reply: DestroyWindow, MapWindow or UnmapWindow
static void x11_window_request(X11Wire *wire, unsigned int opcode, X11Id window)
{
    if (x11_request(wire, opcode, 0u, 2ULL))
    {
        x11_put32(wire, window);
    }
}

void x11_destroy_window(X11Wire *wire, X11Id window)
{
    x11_window_request(wire, 4u, window);
}

void x11_map_window(X11Wire *wire, X11Id window)
{
    x11_window_request(wire, 8u, window);
}

void x11_unmap_window(X11Wire *wire, X11Id window)
{
    x11_window_request(wire, 10u, window);
}

void x11_configure_window(X11Wire *wire, X11Id window, unsigned int mask, int x, int y, unsigned int width,
                          unsigned int height)
{
    const unsigned int known =
        mask & (X11_CONFIG_X | X11_CONFIG_Y | X11_CONFIG_WIDTH | X11_CONFIG_HEIGHT | X11_CONFIG_STACK_MODE);
    unsigned int values = 0u;
    for (unsigned int bit = 1u; bit <= X11_CONFIG_STACK_MODE; bit <<= 1u)
    {
        values += ((known & bit) != 0u) ? 1u : 0u;
    }
    if (!x11_request(wire, 12u, 0u, 3ULL + values))
    {
        return;
    }
    x11_put32(wire, window);
    x11_put16(wire, known);
    x11_put16(wire, 0u);
    // each value takes 4 bytes, an INT16 as a 32-bit two's complement
    if (known & X11_CONFIG_X)
    {
        x11_put_i32(wire, x);
    }
    if (known & X11_CONFIG_Y)
    {
        x11_put_i32(wire, y);
    }
    if (known & X11_CONFIG_WIDTH)
    {
        x11_put32(wire, width);
    }
    if (known & X11_CONFIG_HEIGHT)
    {
        x11_put32(wire, height);
    }
    if (known & X11_CONFIG_STACK_MODE)
    {
        x11_put32(wire, X11_STACK_ABOVE);
    }
}

int x11_get_geometry(X11Wire *wire, X11Id drawable, unsigned int *width, unsigned int *height)
{
    unsigned char head[32];
    if (!x11_request(wire, 14u, 0u, 2ULL))
    {
        return 0;
    }
    x11_put32(wire, drawable);
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    *width = x11_u16(head + 16);
    *height = x11_u16(head + 18);
    return 1;
}

void x11_change_property(X11Wire *wire, X11Id window, X11Id property, X11Id type, unsigned int format, const void *data,
                         unsigned long long count)
{
    const unsigned long long bytes = count * (format / 8u);
    if (((format != 8u) && (format != 16u) && (format != 32u)) ||
        !x11_request(wire, 18u, X11_PROP_MODE_REPLACE, 6ULL + ((bytes + 3ULL) / 4ULL)))
    {
        return;
    }
    x11_put32(wire, window);
    x11_put32(wire, property);
    x11_put32(wire, type);
    x11_put8(wire, format);
    x11_put8(wire, 0u);
    x11_put16(wire, 0u);
    // Explicit cast writes a count that the largest request bounds
    x11_put32(wire, (embed_u32)count);
    if (format == 8u)
    {
        x11_put_bytes(wire, data, bytes);
    }
    else if (format == 16u)
    {
        const embed_u16 *const words = data;
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            x11_put16(wire, words[at]);
        }
    }
    else
    {
        const embed_u32 *const words = data;
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            x11_put32(wire, words[at]);
        }
    }
    x11_put_bytes(wire, NULL, x11_pad(bytes));
}

int x11_get_property(X11Wire *wire, X11Id window, X11Id property, X11Id type, X11Property *property_out)
{
    property_out->type = X11_NONE;
    property_out->format = 0u;
    property_out->bytes = 0ULL;
    property_out->after = 0ULL;
    unsigned char head[32];
    if ((property_out->capacity < 4ULL) || !x11_request(wire, 20u, 0u, 6ULL))
    {
        return 0;
    }
    x11_put32(wire, window);
    x11_put32(wire, property);
    x11_put32(wire, type);
    x11_put32(wire, 0u);
    // Explicit cast writes the units of 4 bytes that the buffer holds, at max what a CARD32 counts
    x11_put32(wire, (embed_u32)(((property_out->capacity / 4ULL) < 0xffffffffULL) ? (property_out->capacity / 4ULL)
                                                                                  : 0xffffffffULL));
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    property_out->format = head[1];
    property_out->type = x11_u32(head + 8);
    property_out->after = x11_u32(head + 12);
    const unsigned long long value = (unsigned long long)x11_u32(head + 16) * (property_out->format / 8u);
    const unsigned long long kept = (value < property_out->capacity) ? value : property_out->capacity;
    property_out->bytes = x11_reply_take(wire, property_out->out, kept);
    if (property_out->format == 16u)
    {
        // each unit of 16 bits from the order of the wire into the order of the host
        unsigned char *const bytes = property_out->out;
        for (unsigned long long at = 0ULL; (at + 1ULL) < property_out->bytes; at += 2ULL)
        {
            const embed_u16 word = (embed_u16)x11_u16(bytes + at);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + at, .src = &word, .bytes = 2u);
        }
    }
    else if (property_out->format == 32u)
    {
        unsigned char *const bytes = property_out->out;
        for (unsigned long long at = 0ULL; (at + 3ULL) < property_out->bytes; at += 4ULL)
        {
            const embed_u32 word = x11_u32(bytes + at);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + at, .src = &word, .bytes = 4u);
        }
    }
    x11_reply_done(wire);
    return 1;
}

X11Id x11_get_selection_owner(X11Wire *wire, X11Id selection)
{
    unsigned char head[32];
    if (!x11_request(wire, 23u, 0u, 2ULL))
    {
        return X11_NONE;
    }
    x11_put32(wire, selection);
    return x11_reply(wire, wire->sent, head) ? x11_u32(head + 8) : X11_NONE;
}

void x11_client_message(X11Wire *wire, X11Id destination, embed_u32 mask, X11Id window, X11Id type,
                        const embed_u32 data[5])
{
    if (!x11_request(wire, 25u, 0u, 11ULL))
    {
        return;
    }
    x11_put32(wire, destination);
    x11_put32(wire, mask);
    // the event: its code, its format, a sequence of 0, its window, its type and its 20 bytes of data
    x11_put8(wire, X11_CLIENT_MESSAGE);
    x11_put8(wire, 32u);
    x11_put16(wire, 0u);
    x11_put32(wire, window);
    x11_put32(wire, type);
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        x11_put32(wire, data[at]);
    }
}

int x11_grab_pointer(X11Wire *wire, X11Id window, int owner_events, unsigned int mask, X11Id confine)
{
    unsigned char head[32];
    // Explicit cast writes the BOOL of owner-events
    if (!x11_request(wire, 26u, (unsigned int)(owner_events != 0), 6ULL))
    {
        return -1;
    }
    x11_put32(wire, window);
    x11_put16(wire, mask & 0xffffu);
    // the pointer and the keyboard go on Asynchronous, and the grab has no cursor of its own and the time CurrentTime
    x11_put8(wire, 1u);
    x11_put8(wire, 1u);
    x11_put32(wire, confine);
    x11_put32(wire, X11_NONE);
    x11_put32(wire, 0u);
    return x11_reply(wire, wire->sent, head) ? (int)head[1] : -1;
}

void x11_ungrab_pointer(X11Wire *wire)
{
    if (x11_request(wire, 27u, 0u, 2ULL))
    {
        x11_put32(wire, 0u);
    }
}

int x11_translate(X11Wire *wire, X11Id from, X11Id to, int x, int y, int *to_x, int *to_y)
{
    unsigned char head[32];
    if (!x11_request(wire, 40u, 0u, 4ULL))
    {
        return 0;
    }
    x11_put32(wire, from);
    x11_put32(wire, to);
    x11_put_i16(wire, x);
    x11_put_i16(wire, y);
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    *to_x = x11_i16(head + 12);
    *to_y = x11_i16(head + 14);
    return 1;
}

void x11_warp_pointer(X11Wire *wire, X11Id to, int x, int y)
{
    if (!x11_request(wire, 41u, 0u, 6ULL))
    {
        return;
    }
    // no source window, and a source rectangle of 0, 0, 0, 0
    x11_put32(wire, X11_NONE);
    x11_put32(wire, to);
    x11_put_i16(wire, 0);
    x11_put_i16(wire, 0);
    x11_put16(wire, 0u);
    x11_put16(wire, 0u);
    x11_put_i16(wire, x);
    x11_put_i16(wire, y);
}

void x11_create_pixmap(X11Wire *wire, X11Id pixmap, X11Id drawable, unsigned int depth, unsigned int width,
                       unsigned int height)
{
    if (!x11_request(wire, 53u, depth, 4ULL))
    {
        return;
    }
    x11_put32(wire, pixmap);
    x11_put32(wire, drawable);
    x11_put16(wire, width);
    x11_put16(wire, height);
}

// a request of one resource and no reply: FreePixmap, FreeGC, FreeColormap or FreeCursor
static void x11_free_request(X11Wire *wire, unsigned int opcode, X11Id resource)
{
    if (x11_request(wire, opcode, 0u, 2ULL))
    {
        x11_put32(wire, resource);
    }
}

void x11_free_pixmap(X11Wire *wire, X11Id pixmap)
{
    x11_free_request(wire, 54u, pixmap);
}

void x11_create_gc(X11Wire *wire, X11Id gc, X11Id drawable)
{
    if (!x11_request(wire, 55u, 0u, 4ULL))
    {
        return;
    }
    x11_put32(wire, gc);
    x11_put32(wire, drawable);
    x11_put32(wire, 0u);
}

void x11_free_gc(X11Wire *wire, X11Id gc)
{
    x11_free_request(wire, 60u, gc);
}

void x11_clear_area(X11Wire *wire, X11Id window, int x, int y, unsigned int width, unsigned int height)
{
    if (!x11_request(wire, 61u, 0u, 4ULL))
    {
        return;
    }
    x11_put32(wire, window);
    x11_put_i16(wire, x);
    x11_put_i16(wire, y);
    x11_put16(wire, width);
    x11_put16(wire, height);
}

// whether the host keeps the least significant byte of a word first
#define X11_HOST_LSB_FIRST (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)

// One request of PutImage of ZPixmap: `rows` rows of `columns` pixels from `row`, `column` of the image. Each row has
// its pad to `row_bytes`, and its bytes go in the order of an image of the server
static void x11_put_image_part(X11Wire *wire, const X11ImageCfg *cfg, unsigned int row, unsigned int column,
                               unsigned int rows, unsigned int columns, unsigned int row_bytes)
{
    const unsigned long long bytes = (unsigned long long)row_bytes * rows;
    if (!x11_request(wire, 72u, 2u, (X11_PUT_IMAGE_HEADER + bytes + 3ULL) / 4ULL))
    {
        return;
    }
    x11_put32(wire, cfg->drawable);
    x11_put32(wire, cfg->gc);
    x11_put16(wire, columns);
    x11_put16(wire, rows);
    // Explicit cast places a part inside a drawable, whose sides fit an INT16
    x11_put_i16(wire, cfg->x + (int)column);
    x11_put_i16(wire, cfg->y + (int)row);
    x11_put8(wire, 0u);
    x11_put8(wire, cfg->depth);
    x11_put16(wire, 0u);
    const int same_order = (wire->image_msb_first == 0u) == X11_HOST_LSB_FIRST;
    for (unsigned int each = 0u; each < rows; each += 1u)
    {
        const embed_u32 *const from =
            cfg->pixels + ((unsigned long long)(cfg->top + row + each) * cfg->row_pixels) + cfg->left + column;
        if (same_order)
        {
            x11_put_bytes(wire, from, (unsigned long long)columns * 4ULL);
        }
        else
        {
            for (unsigned int pixel = 0u; pixel < columns; pixel += 1u)
            {
                // each pixel with its bytes in the order that the server takes
                x11_put32(wire, wire->image_msb_first ? __builtin_bswap32(from[pixel]) : from[pixel]);
            }
        }
        x11_put_bytes(wire, NULL, row_bytes - (columns * 4u));
    }
    x11_put_bytes(wire, NULL, x11_pad(bytes));
}

int x11_put_image(X11Wire *wire, const X11ImageCfg *cfg)
{
    unsigned int pad = 0u;
    for (unsigned int at = 0u; at < wire->format_count; at += 1u)
    {
        pad =
            ((wire->formats[at].depth == cfg->depth) && (wire->formats[at].bits == 32u)) ? wire->formats[at].pad : pad;
    }
    if ((pad == 0u) || (cfg->width == 0u) || (cfg->height == 0u))
    {
        return pad != 0u;
    }
    // the bytes that one request carries past its header, as PutSubImage of PutImage.c counts them
    const unsigned long long units =
        (wire->max_request < X11_PUT_IMAGE_UNITS_MAX) ? wire->max_request : X11_PUT_IMAGE_UNITS_MAX;
    const unsigned long long available = (units * 4ULL) - X11_PUT_IMAGE_HEADER;
    // the bytes of a row of `columns` pixels, padded to the pad of the format
    const unsigned long long pad_bytes = pad / 8u;
    const unsigned long long whole_row =
        ((((unsigned long long)cfg->width * 4ULL) + pad_bytes - 1ULL) / pad_bytes) * pad_bytes;
    if (whole_row <= available)
    {
        // Explicit cast takes the rows that fit one request, at least one
        const unsigned int rows_each = (unsigned int)(available / whole_row);
        for (unsigned int row = 0u; row < cfg->height; row += rows_each)
        {
            const unsigned int rows = ((cfg->height - row) < rows_each) ? (cfg->height - row) : rows_each;
            // Explicit cast takes a row that fits one request
            x11_put_image_part(wire, cfg, row, 0u, rows, cfg->width, (unsigned int)whole_row);
        }
        return 1;
    }
    // a row wider than one request goes in parts of the pixels that fit, as PutSubImage splits it.
    // Explicit cast takes the pixels of one request, far below 2^32
    const unsigned int columns_each = (unsigned int)((((available * 8ULL) / pad) * pad) / 32ULL);
    for (unsigned int row = 0u; row < cfg->height; row += 1u)
    {
        for (unsigned int column = 0u; column < cfg->width; column += columns_each)
        {
            const unsigned int columns = ((cfg->width - column) < columns_each) ? (cfg->width - column) : columns_each;
            const unsigned long long row_bytes =
                ((((unsigned long long)columns * 4ULL) + pad_bytes - 1ULL) / pad_bytes) * pad_bytes;
            // Explicit cast takes a part that fits one request
            x11_put_image_part(wire, cfg, row, column, 1u, columns, (unsigned int)row_bytes);
        }
    }
    return 1;
}

void x11_put_bitmap_cleared(X11Wire *wire, X11Id pixmap, X11Id gc, unsigned int width, unsigned int height)
{
    // XYPixmap of depth 1 with no left pad: each row of `width` bits padded to the server's bitmap-format-scanline-pad
    const unsigned int pad = (wire->bitmap_pad != 0u) ? wire->bitmap_pad : 32u;
    const unsigned long long row_bytes = (((unsigned long long)width + pad - 1ULL) / pad) * (pad / 8u);
    const unsigned long long bytes = row_bytes * height;
    if (!x11_request(wire, 72u, 1u, (X11_PUT_IMAGE_HEADER + bytes + 3ULL) / 4ULL))
    {
        return;
    }
    x11_put32(wire, pixmap);
    x11_put32(wire, gc);
    x11_put16(wire, width);
    x11_put16(wire, height);
    x11_put_i16(wire, 0);
    x11_put_i16(wire, 0);
    x11_put8(wire, 0u);
    x11_put8(wire, 1u);
    x11_put16(wire, 0u);
    x11_put_bytes(wire, NULL, bytes + x11_pad(bytes));
}

void x11_create_colormap(X11Wire *wire, X11Id colormap, X11Id window, X11Id visual)
{
    // alloc None: the colormap has no entry of its own
    if (!x11_request(wire, 78u, 0u, 4ULL))
    {
        return;
    }
    x11_put32(wire, colormap);
    x11_put32(wire, window);
    x11_put32(wire, visual);
}

void x11_free_colormap(X11Wire *wire, X11Id colormap)
{
    x11_free_request(wire, 79u, colormap);
}

void x11_create_cursor(X11Wire *wire, X11Id cursor, X11Id source, X11Id mask)
{
    if (!x11_request(wire, 93u, 0u, 8ULL))
    {
        return;
    }
    x11_put32(wire, cursor);
    x11_put32(wire, source);
    x11_put32(wire, mask);
    // the fore and the back black, and the hot spot at 0, 0
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        x11_put16(wire, 0u);
    }
}

void x11_free_cursor(X11Wire *wire, X11Id cursor)
{
    x11_free_request(wire, 95u, cursor);
}

int x11_query_extension(X11Wire *wire, const char *name, unsigned int *opcode, unsigned int *first_event,
                        unsigned int *first_error)
{
    const unsigned int length = x11_length(name, 0xffffu);
    unsigned char head[32];
    if (!x11_request(wire, 98u, 0u, 2ULL + ((length + 3ULL) / 4ULL)))
    {
        return 0;
    }
    x11_put16(wire, length);
    x11_put16(wire, 0u);
    x11_put_bytes(wire, name, length);
    x11_put_bytes(wire, NULL, x11_pad(length));
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    *opcode = head[9];
    *first_event = head[10];
    *first_error = head[11];
    return head[8] != 0u;
}

// ---- the extensions ----

int x11_xi_query_version(X11Wire *wire, unsigned int opcode, unsigned int major, unsigned int minor,
                         unsigned int *major_out, unsigned int *minor_out)
{
    unsigned char head[32];
    if (!x11_request(wire, opcode, 47u, 2ULL))
    {
        return 0;
    }
    x11_put16(wire, major);
    x11_put16(wire, minor);
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    *major_out = x11_u16(head + 8);
    *minor_out = x11_u16(head + 10);
    return *major_out >= 2u;
}

void x11_xi_select_events(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int device, embed_u32 mask)
{
    // the header, the window, one mask, and the mask's device, its length and its one word
    if (!x11_request(wire, opcode, 46u, 5ULL))
    {
        return;
    }
    x11_put32(wire, window);
    x11_put16(wire, 1u);
    x11_put16(wire, 0u);
    x11_put16(wire, device);
    x11_put16(wire, 1u);
    x11_put32(wire, mask);
}

int x11_xi_raw_axis(const X11Event *event, unsigned int axis, double *value)
{
    // xXIRawEvent of XI2proto.h: 32 bytes, its valuators_len at 22, then the mask, the values and the raw values
    if ((event->code != X11_GENERIC_EVENT) || (event->record_length < 32u))
    {
        return 0;
    }
    const unsigned long long mask_bytes = (unsigned long long)x11_u16(event->record + 22) * 4ULL;
    const unsigned char *const mask = event->record + 32;
    if (((32ULL + mask_bytes) > event->record_length) || (axis >= (mask_bytes * 8ULL)) ||
        !(mask[axis / 8u] & (1u << (axis % 8u))))
    {
        return 0;
    }
    unsigned long long bits = 0ULL;
    unsigned long long before = 0ULL;
    for (unsigned long long bit = 0ULL; bit < (mask_bytes * 8ULL); bit += 1ULL)
    {
        const int set = (mask[bit / 8u] & (1u << (bit % 8u))) != 0;
        bits += set ? 1ULL : 0ULL;
        before += (set && (bit < axis)) ? 1ULL : 0ULL;
    }
    // each FP3232 is an INT32 and a CARD32, 8 bytes, and the raw values follow the `bits` transformed ones
    const unsigned long long at = 32ULL + mask_bytes + (8ULL * (bits + before));
    if ((at + 8ULL) > event->record_length)
    {
        return 0;
    }
    // Explicit cast reads the INT32 of the integral part as its two's complement
    const embed_i32 integral = (embed_i32)x11_u32(event->record + at);
    const embed_u32 fraction = x11_u32(event->record + at + 4u);
    *value = (double)integral + ((double)fraction / (1 << 16) / (1 << 16));
    return 1;
}

void x11_shape_cleared(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int kind)
{
    if (!x11_request(wire, opcode, 1u, 4ULL))
    {
        return;
    }
    x11_put8(wire, X11_SHAPE_SET);
    x11_put8(wire, kind);
    x11_put8(wire, X11_SHAPE_UNSORTED);
    x11_put8(wire, 0u);
    x11_put32(wire, window);
    x11_put_i16(wire, 0);
    x11_put_i16(wire, 0);
}

// The rectangles of a request, a RECTANGLE each: x and y an INT16, the width and the height a CARD16
static void x11_put_rectangles(X11Wire *wire, const X11Rectangle *rectangles, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        x11_put_i16(wire, rectangles[at].x);
        x11_put_i16(wire, rectangles[at].y);
        x11_put16(wire, rectangles[at].width);
        x11_put16(wire, rectangles[at].height);
    }
}

void x11_shape_rectangles(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int kind, unsigned int ordering,
                          const X11Rectangle *rectangles, unsigned int count)
{
    // the request is 16 bytes and 8 for each rectangle: its length 4+2n words (shape.xml)
    if (!x11_request(wire, opcode, 1u, 4ULL + (2ULL * count)))
    {
        return;
    }
    x11_put8(wire, X11_SHAPE_SET);
    x11_put8(wire, kind);
    x11_put8(wire, ordering);
    x11_put8(wire, 0u);
    x11_put32(wire, window);
    x11_put_i16(wire, 0);
    x11_put_i16(wire, 0);
    x11_put_rectangles(wire, rectangles, count);
}

void x11_shape_removed(X11Wire *wire, unsigned int opcode, X11Id window, unsigned int kind)
{
    // ShapeMask: 20 bytes, its length 5 words, and a source of None, which is 0 (shape.xml)
    if (!x11_request(wire, opcode, 2u, 5ULL))
    {
        return;
    }
    x11_put8(wire, X11_SHAPE_SET);
    x11_put8(wire, kind);
    x11_put16(wire, 0u);
    x11_put32(wire, window);
    x11_put_i16(wire, 0);
    x11_put_i16(wire, 0);
    x11_put32(wire, X11_NONE);
}

void x11_change_gc_foreground(X11Wire *wire, X11Id gc, embed_u32 pixel)
{
    // ChangeGC: opcode 56, its length 3+n words with one value (x11protocol.xml)
    if (!x11_request(wire, 56u, 0u, 4ULL))
    {
        return;
    }
    x11_put32(wire, gc);
    x11_put32(wire, X11_GC_FOREGROUND);
    x11_put32(wire, pixel);
}

void x11_poly_fill_rectangle(X11Wire *wire, X11Id drawable, X11Id gc, const X11Rectangle *rectangles,
                             unsigned int count)
{
    // PolyFillRectangle: opcode 70, its length 3+2n words (x11protocol.xml)
    if ((count == 0u) || !x11_request(wire, 70u, 0u, 3ULL + (2ULL * count)))
    {
        return;
    }
    x11_put32(wire, drawable);
    x11_put32(wire, gc);
    x11_put_rectangles(wire, rectangles, count);
}

// ---- the keyboard, as KeyBind.c translates it ----

// the keysyms that KeyBind.c names
#define X11_XK_SPACE 0x0020u
#define X11_XK_SSHARP 0x00dfu
#define X11_XK_BACKSPACE 0xff08u
#define X11_XK_CLEAR 0xff0bu
#define X11_XK_RETURN 0xff0du
#define X11_XK_ESCAPE 0xff1bu
#define X11_XK_MODE_SWITCH 0xff7eu
#define X11_XK_NUM_LOCK 0xff7fu
#define X11_XK_KP_SPACE 0xff80u
#define X11_XK_KP_TAB 0xff89u
#define X11_XK_KP_ENTER 0xff8du
#define X11_XK_KP_MULTIPLY 0xffaau
#define X11_XK_KP_9 0xffb9u
#define X11_XK_KP_EQUAL 0xffbdu
#define X11_XK_CAPS_LOCK 0xffe5u
#define X11_XK_SHIFT_LOCK 0xffe6u
#define X11_XK_ISO_LOCK 0xfe01u
#define X11_XK_DELETE 0xffffu
#define X11_XK_VOID_SYMBOL 0xffffffu

// the delta of `code` in `ranges` of `count`, 0 where no range holds it
static embed_i32 x11_case_delta(const X11CaseRange *ranges, unsigned int count, embed_u32 code)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (ranges[middle].last < code)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    if ((low < count) && (ranges[low].first <= code) && (((code - ranges[low].first) % ranges[low].step) == 0u))
    {
        return ranges[low].delta;
    }
    return 0;
}

// The lower and the upper case of the code point `code`, as UCSConvertCase gives them, from the simple mappings of
// Unicode that x11_case_tables.h holds
static void x11_ucs_case(embed_u32 code, embed_u32 *lower, embed_u32 *upper)
{
    // Explicit cast adds a delta that keeps a code point inside the range of Unicode
    *lower = (embed_u32)((embed_i32)code + x11_case_delta(X11_CASE_LOWER, X11_CASE_LOWER_COUNT, code));
    *upper = (embed_u32)((embed_i32)code + x11_case_delta(X11_CASE_UPPER, X11_CASE_UPPER_COUNT, code));
}

// the code point of the legacy keysym `keysym`, from the exact mappings of keysymdef.h: 1, or 0 where it has none
static int x11_legacy_point(embed_u32 keysym, embed_u32 *point)
{
    unsigned int low = 0u;
    unsigned int high = X11_KEYSYM_POINT_COUNT;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (X11_KEYSYM_POINT[middle].keysym < keysym)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    if ((low < X11_KEYSYM_POINT_COUNT) && (X11_KEYSYM_POINT[low].keysym == keysym))
    {
        *point = X11_KEYSYM_POINT[low].point;
        return 1;
    }
    return 0;
}

// The keysym of the code point `point`: the code point itself in Latin-1, else the legacy keysym that maps to it, else
// the Unicode keysym. XConvertCase gives a legacy keysym for a legacy one, and the way back keeps that
static embed_u32 x11_point_keysym(embed_u32 point)
{
    if (point < 0x100u)
    {
        return point;
    }
    unsigned int low = 0u;
    unsigned int high = X11_POINT_KEYSYM_COUNT;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (X11_POINT_KEYSYM[middle].point < point)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    if ((low < X11_POINT_KEYSYM_COUNT) && (X11_POINT_KEYSYM[low].point == point))
    {
        return X11_POINT_KEYSYM[low].keysym;
    }
    return 0x01000000u | point;
}

void x11_keysym_case(embed_u32 keysym, embed_u32 *lower, embed_u32 *upper)
{
    *lower = keysym;
    *upper = keysym;
    if (keysym == X11_XK_SSHARP)
    {
        // Unicode gives sharp s no simple uppercase, and XConvertCase gives it U+1E9E
        *upper = 0x1001e9eu;
        return;
    }
    if ((keysym & 0xff000000u) == 0x01000000u)
    {
        x11_ucs_case(keysym & 0x00ffffffu, lower, upper);
        // the mask of a Unicode keysym only past Latin-1, as XConvertCase sets it
        *upper |= (*upper >= 0x100u) ? 0x01000000u : 0u;
        *lower |= (*lower >= 0x100u) ? 0x01000000u : 0u;
        return;
    }
    // a keysym of Latin-1 is its own code point, and a legacy keysym maps to one through keysymdef.h
    embed_u32 point = keysym;
    if ((keysym >= 0x100u) && !x11_legacy_point(keysym, &point))
    {
        return;
    }
    embed_u32 lower_point = point;
    embed_u32 upper_point = point;
    x11_ucs_case(point, &lower_point, &upper_point);
    // a case that changes nothing keeps the keysym, and a changed one goes back to the keysym of its code point
    *lower = (lower_point == point) ? keysym : x11_point_keysym(lower_point);
    *upper = (upper_point == point) ? keysym : x11_point_keysym(upper_point);
}

// The keysym of the column `column` of the keysyms `syms` of a keycode, `per` of them, as KeyCodetoKeySym gives it
static embed_u32 x11_column(const embed_u32 *syms, unsigned int per, int column)
{
    if ((column < 0) || (((unsigned int)column >= per) && (column > 3)))
    {
        return X11_NO_SYMBOL;
    }
    if (column < 4)
    {
        if (column > 1)
        {
            while ((per > 2u) && (syms[per - 1u] == X11_NO_SYMBOL))
            {
                per -= 1u;
            }
            if (per < 3u)
            {
                column -= 2;
            }
        }
        // Explicit cast reads a column of 0 to 3
        const unsigned int odd = (unsigned int)column | 1u;
        if ((per <= odd) || (syms[odd] == X11_NO_SYMBOL))
        {
            embed_u32 lower = 0u;
            embed_u32 upper = 0u;
            x11_keysym_case(syms[(unsigned int)column & ~1u], &lower, &upper);
            if (!(column & 1))
            {
                return lower;
            }
            return (upper == lower) ? X11_NO_SYMBOL : upper;
        }
    }
    // Explicit cast reads a column that the keycode has
    return syms[(unsigned int)column];
}

// the keysyms of `keycode`, or NULL where the server has no such keycode
static const embed_u32 *x11_keycode_syms(const X11Wire *wire, unsigned int keycode)
{
    if ((keycode < wire->min_keycode) || (keycode > wire->max_keycode))
    {
        return NULL;
    }
    return wire->keysyms + ((unsigned long long)(keycode - wire->min_keycode) * wire->keysyms_per);
}

// The map of the keys and of the modifiers read from the server, as _XKeyInitialize and InitModMap read them. Also the
// meanings of Lock and of the modifiers of Mode_switch and Num_Lock, as ResetModMap finds them. Returns 1, or 0
static int x11_keys_loaded(X11Wire *wire)
{
    if (wire->keys_loaded)
    {
        return 1;
    }
    const unsigned int count = wire->max_keycode - wire->min_keycode + 1u;
    unsigned char head[32];
    if ((wire->max_keycode < wire->min_keycode) || (count > X11_KEYCODES) || !x11_request(wire, 101u, 0u, 2ULL))
    {
        return 0;
    }
    x11_put8(wire, wire->min_keycode);
    x11_put8(wire, count);
    x11_put16(wire, 0u);
    if (!x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    wire->keysyms_per = head[1];
    const unsigned long long words = (unsigned long long)wire->keysyms_per * count;
    unsigned char word[4];
    for (unsigned long long at = 0ULL; at < words; at += 1ULL)
    {
        if (x11_reply_take(wire, word, 4ULL) != 4ULL)
        {
            return 0;
        }
        wire->keysyms[at] = x11_u32(word);
    }
    x11_reply_done(wire);
    // the modifier map: 8 rows of `per_modifier` keycodes, Shift, Lock, Control, then Mod1 to Mod5
    if (!x11_request(wire, 119u, 0u, 1ULL) || !x11_reply(wire, wire->sent, head))
    {
        return 0;
    }
    const unsigned int per_modifier = head[1];
    unsigned char map[8u * 255u];
    if (x11_reply_take(wire, map, 8ULL * per_modifier) != (8ULL * per_modifier))
    {
        return 0;
    }
    x11_reply_done(wire);
    // Lock is Caps_Lock where a key of its row has Caps_Lock or ISO_Lock, else Shift_Lock where one has that
    wire->lock_meaning = X11_NO_SYMBOL;
    for (unsigned int at = per_modifier; at < (2u * per_modifier); at += 1u)
    {
        const embed_u32 *const syms = x11_keycode_syms(wire, map[at]);
        for (unsigned int column = 0u; (syms != NULL) && (column < wire->keysyms_per); column += 1u)
        {
            // Explicit cast reads a column below the keysyms of a keycode
            const embed_u32 sym = x11_column(syms, wire->keysyms_per, (int)column);
            if ((sym == X11_XK_CAPS_LOCK) || (sym == X11_XK_ISO_LOCK))
            {
                wire->lock_meaning = X11_XK_CAPS_LOCK;
                break;
            }
            if (sym == X11_XK_SHIFT_LOCK)
            {
                wire->lock_meaning = X11_XK_SHIFT_LOCK;
            }
        }
    }
    // the bits of the rows of Mod1 to Mod5 that hold Mode_switch and Num_Lock
    wire->mode_switch = 0u;
    wire->num_lock = 0u;
    for (unsigned int at = 3u * per_modifier; at < (8u * per_modifier); at += 1u)
    {
        const embed_u32 *const syms = x11_keycode_syms(wire, map[at]);
        for (unsigned int column = 0u; (syms != NULL) && (column < wire->keysyms_per); column += 1u)
        {
            // Explicit cast reads a column below the keysyms of a keycode
            const embed_u32 sym = x11_column(syms, wire->keysyms_per, (int)column);
            wire->mode_switch |= (sym == X11_XK_MODE_SWITCH) ? (1u << (at / per_modifier)) : 0u;
            wire->num_lock |= (sym == X11_XK_NUM_LOCK) ? (1u << (at / per_modifier)) : 0u;
        }
    }
    wire->keys_loaded = 1;
    return 1;
}

// whether a keysym is one of the keypad's, as IsKeypadKey and IsPrivateKeypadKey of Xutil.h find it
EMBED_INLINE int x11_keypad(embed_u32 sym)
{
    return ((sym >= X11_XK_KP_SPACE) && (sym <= X11_XK_KP_EQUAL)) || ((sym >= 0x11000000u) && (sym <= 0x1100ffffu));
}

// The keysym of `keycode` with the modifiers `state`, as _XTranslateKey picks it
static embed_u32 x11_key_translated(const X11Wire *wire, unsigned int keycode, unsigned int state)
{
    const embed_u32 *syms = x11_keycode_syms(wire, keycode);
    if ((syms == NULL) || (wire->keysyms_per == 0u))
    {
        return X11_NO_SYMBOL;
    }
    unsigned int per = wire->keysyms_per;
    while ((per > 2u) && (syms[per - 1u] == X11_NO_SYMBOL))
    {
        per -= 1u;
    }
    if ((per > 2u) && (state & wire->mode_switch))
    {
        syms += 2;
        per -= 2u;
    }
    embed_u32 lower = 0u;
    embed_u32 upper = 0u;
    embed_u32 sym = X11_NO_SYMBOL;
    if ((state & wire->num_lock) && (per > 1u) && x11_keypad(syms[1]))
    {
        sym = ((state & X11_SHIFT_MASK) || ((state & X11_LOCK_MASK) && (wire->lock_meaning == X11_XK_SHIFT_LOCK)))
                  ? syms[0]
                  : syms[1];
    }
    else if (!(state & X11_SHIFT_MASK) && (!(state & X11_LOCK_MASK) || (wire->lock_meaning == X11_NO_SYMBOL)))
    {
        if ((per == 1u) || (syms[1] == X11_NO_SYMBOL))
        {
            x11_keysym_case(syms[0], &sym, &upper);
        }
        else
        {
            sym = syms[0];
        }
    }
    else if (!(state & X11_LOCK_MASK) || (wire->lock_meaning != X11_XK_CAPS_LOCK))
    {
        if ((per == 1u) || (syms[1] == X11_NO_SYMBOL))
        {
            x11_keysym_case(syms[0], &lower, &upper);
        }
        else
        {
            upper = syms[1];
        }
        sym = upper;
    }
    else
    {
        embed_u32 chosen = ((per == 1u) || (syms[1] == X11_NO_SYMBOL)) ? syms[0] : syms[1];
        x11_keysym_case(chosen, &lower, &upper);
        if (!(state & X11_SHIFT_MASK) && (chosen != syms[0]) && ((chosen != upper) || (lower == upper)))
        {
            x11_keysym_case(syms[0], &lower, &upper);
        }
        sym = upper;
    }
    return (sym == X11_XK_VOID_SYMBOL) ? X11_NO_SYMBOL : sym;
}

unsigned int x11_key_lookup(X11Wire *wire, unsigned int keycode, unsigned int state, embed_u32 *keysym, char *text,
                            unsigned int capacity)
{
    *keysym = x11_keys_loaded(wire) ? x11_key_translated(wire, keycode, state) : X11_NO_SYMBOL;
    const embed_u32 sym = *keysym;
    // the text of the keysym in Latin-1, as _XTranslateKeySym writes it with no keysym rebound
    const embed_u32 high = sym >> 8u;
    if ((sym == X11_NO_SYMBOL) || (capacity == 0u) ||
        !((high == 0u) ||
          ((high == 0xffu) && (((sym >= X11_XK_BACKSPACE) && (sym <= X11_XK_CLEAR)) || (sym == X11_XK_RETURN) ||
                               (sym == X11_XK_ESCAPE) || (sym == X11_XK_KP_SPACE) || (sym == X11_XK_KP_TAB) ||
                               (sym == X11_XK_KP_ENTER) || ((sym >= X11_XK_KP_MULTIPLY) && (sym <= X11_XK_KP_9)) ||
                               (sym == X11_XK_KP_EQUAL) || (sym == X11_XK_DELETE)))))
    {
        return 0u;
    }
    // Explicit cast keeps the low 7 bits of a keysym of the 0xff page, or the byte of one of Latin-1
    unsigned char one = (sym == X11_XK_KP_SPACE) ? (X11_XK_SPACE & 0x7fu)
                        : (high == 0xffu)        ? (unsigned char)(sym & 0x7fu)
                                                 : (unsigned char)(sym & 0xffu);
    if (state & X11_CONTROL_MASK)
    {
        // the control key only where it means something, as _XTranslateKeySym applies it
        if (((one >= '@') && (one < 0x7fu)) || (one == ' '))
        {
            one &= 0x1fu;
        }
        else if (one == '2')
        {
            one = 0u;
        }
        else if ((one >= '3') && (one <= '7'))
        {
            // Explicit cast moves '3' to '7' onto ESC to US
            one = (unsigned char)(one - ('3' - 0x1bu));
        }
        else if (one == '8')
        {
            one = 0x7fu;
        }
        else if (one == '/')
        {
            one = '_' & 0x1fu;
        }
    }
    // Explicit cast writes the byte of the text
    text[0] = (char)one;
    return 1u;
}

#endif
