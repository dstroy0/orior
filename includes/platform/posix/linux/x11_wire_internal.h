// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// x11_wire_internal.h: what the files of the X client share. It holds their defines and types, their state
// that two files read, and the calls that one file makes into another (x11_wire.c)
#ifndef X11_WIRE_INTERNAL_H
#define X11_WIRE_INTERNAL_H

#include "../posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "memoria_operor/memoria_operor.h"
#include "x11_case_tables.h"
#include "x11_wire.h"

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

// The calls that one of the x11_wire files makes into another. The file that defines each one describes it
unsigned int x11_u16(const unsigned char *at);
embed_u32 x11_u32(const unsigned char *at);
int x11_i16(const unsigned char *at);
unsigned int x11_pad(unsigned long long bytes);
unsigned int x11_length(const char *text, unsigned int max);
void x11_put8(X11Wire *wire, unsigned int value);
void x11_put16(X11Wire *wire, unsigned int value);
void x11_put32(X11Wire *wire, embed_u32 value);
void x11_put_i16(X11Wire *wire, int value);
void x11_put_i32(X11Wire *wire, int value);
void x11_put_bytes(X11Wire *wire, const void *bytes, unsigned long long count);
int x11_request(X11Wire *wire, unsigned int opcode, unsigned int data, unsigned long long units);
void x11_reply_done(X11Wire *wire);
unsigned long long x11_reply_take(X11Wire *wire, void *out, unsigned long long count);
int x11_reply(X11Wire *wire, embed_u64 sequence, unsigned char head[32]);

#endif
