// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_internal.h: what the files of the link share. They share the kinds of frame and the bytes of a frame's head,
// and the calls that one file makes in the other
#ifndef REMOTE_INTERNAL_H
#define REMOTE_INTERNAL_H
#include "../../../../includes/base/pool/pool.h"
#include "remote.h"

// The kinds of frame. A hello and an acknowledgment have no number. A body, a payload's piece and a payload's name have
// a number, and each stays in the ring until the other end acknowledges it
#define REMOTE_HELLO 1u
#define REMOTE_ACKNOWLEDGED 2u
#define REMOTE_BODY 3u
#define REMOTE_PIECE 4u
#define REMOTE_NAMED 5u

// the bytes of a frame's head: its count, its kind and its number
#define REMOTE_HEAD 13ULL

// The fields of a piece: the payload's name, its size, its packed size and the place of the piece in the packed bytes.
// The fields of a named payload: its channel, its name and its size
#define REMOTE_PIECE_FIELDS (CLI_REMOTE_NAME + 24ULL)
#define REMOTE_NAMED_FIELDS (4ULL + CLI_REMOTE_NAME + 8ULL)

// `value` written as `count` bytes at `bytes`, the low byte first; and `count` such bytes read back
void remote_number_put(unsigned char *bytes, unsigned long long value, unsigned int count);
unsigned long long remote_number_read(const unsigned char *bytes, unsigned int count);

// The frame of `kind` put in the ring with the next number. Its body is the `fields_size` bytes of `fields`, then the
// `body_size` bytes of `body`. 1, or 0 where the ring has no room for it now
int remote_frame_put(CliRemoteLink *link, unsigned int kind, const unsigned char *fields,
                     unsigned long long fields_size, const unsigned char *body, unsigned long long body_size);

// the bytes that the ring has room for now
unsigned long long remote_ring_room(const CliRemoteLink *link);

// The 64 lowercase hex digits of a payload's name into `key`, ended by a 0, the key of the stores
void remote_name_key(const unsigned char name[CLI_REMOTE_NAME], char key[(2u * CLI_REMOTE_NAME) + 1u]);

// The payload of `size` bytes of `bytes` sent on `channel`. It goes as a name where the other end keeps it, else in
// pieces. CLI_REMOTE_QUEUED, CLI_REMOTE_BUSY or CLI_REMOTE_REFUSED with why given (remote_payload.c)
unsigned int remote_payload_sent(CliRemoteLink *link, unsigned int channel, const unsigned char *bytes,
                                 unsigned long long size, VerbaLinea *err_msg);

// the pieces of the payload that goes out put in the ring, as many as it has room for: 1 where it put any
int remote_payload_step(CliRemoteLink *link);

// a piece that came, `size` bytes of `body`; and a named payload that came, given to the receiver
void remote_piece_taken(CliRemoteLink *link, const unsigned char *body, unsigned long long size);
void remote_named_taken(CliRemoteLink *link, const unsigned char *body, unsigned long long size);

// The stores begun. For a new session, the payloads in flight and the names that the other end keeps go. At the end,
// every cell of the payloads goes back
void remote_payloads_begun(CliRemoteLink *link);
void remote_payloads_fresh(CliRemoteLink *link);
void remote_payloads_ended(CliRemoteLink *link);

#endif
