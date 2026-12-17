// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// comms_internal.h: what the comms sources share. That is the parts, the listeners and each channel's traffic, which
// only a job of the comms reads and writes. Also what a grant names (comms_grants.c)
#ifndef COMMS_INTERNAL_H
#define COMMS_INTERNAL_H

#include "../../../../includes/pool/pool.h"
#include "comms.h"
#include "embed_atomic.h"
#include "memoria_anularis/memoria_anularis.h"

// the max parts, listeners and channels, and the places that each of their tables takes at first. Also how many of each
// channel's last messages the code stores. Also the segments of the ring that stores them, a power of two over that.
// Also the bytes past which the code gives a stored body by its size
#define CLI_COMMS_PARTS 256u
#define CLI_COMMS_LISTENERS 512u
#define CLI_COMMS_CHANNELS 256u
#define CLI_COMMS_STORED_MAX 20u
#define CLI_COMMS_STORED_RING 32u
#define CLI_COMMS_STORED_BODY_MAX 2048u
EMBED_STATIC_ASSERT(MMGR_RING_POW2(CLI_COMMS_STORED_RING) && (CLI_COMMS_STORED_RING >= CLI_COMMS_STORED_MAX),
                    "a channel's stored ring has a power of two of segments over the messages stored");

// A part: whether the place is in use, its key, its name, and the process that got its key. Also whether the interface
// takes its key from any process. Also its grants to listen and to send, both in one movable cell of their count. The
// grants to listen come first and those to send after them, each CLI_NAME_MAX_LEN bytes. Also how many messages it
// sent, and how many the layer refused
typedef struct
{
    int reserved;
    char key[CLI_COMMS_KEY];
    char name[CLI_NAME_MAX_LEN];
    int has_process;
    unsigned int process;
    int persistent;
    const CarcerMovableEntry *grants;
    unsigned int listens;
    unsigned int send_grants;
    unsigned long long sent_count;
    unsigned long long refused;
} CliCommsPart;

// A listener: whether the place is in use, the part it is of, and the channel or grant it listens on. Also whether the
// code passes it each message during the walk over the listeners, and not after it. Also where messages go
typedef struct
{
    int reserved;
    unsigned int part;
    char pattern[CLI_NAME_MAX_LEN];
    int queued;
    CliCommsRecvFn recv;
    void *context;
} CliCommsListener;

// A message stored as a channel's last, in a movable cell of `capacity` bytes. That is the part that sent it, ended by
// a 0, `from_size` bytes with the 0, and then its body. The body is whole where it is shorter than
// CLI_COMMS_STORED_BODY_MAX, and else the code gives it by its size, `size` bytes
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long from_size;
    unsigned long long size;
    unsigned long long capacity;
} CliCommsStoredMsg;

// A channel's traffic: its name, how many messages and bytes it carried, and the bytes that went through the transfer
// layer. Also how many messages it refused. Its last messages are in the stored ring at the traffic's place
typedef struct
{
    char name[CLI_NAME_MAX_LEN];
    unsigned long long messages;
    unsigned long long bytes;
    unsigned long long transferred;
    unsigned long long refused;
} CliCommsTraffic;

// A channel's last messages: MMgr's ring over its segments, a stored message each, and the messages, the channel's span
// of the rings block. Also the bytes that one channel's messages take, and the bytes that every channel's take, the
// comms' part of it
typedef struct
{
    mmgr_ring ring;
    CliCommsStoredMsg *last;
} CliCommsStored;
#define CLI_COMMS_STORED_BYTES ((unsigned long long)CLI_COMMS_STORED_RING * sizeof(CliCommsStoredMsg))
#define CLI_COMMS_RING_BYTES ((unsigned long long)CLI_COMMS_CHANNELS * CLI_COMMS_STORED_BYTES)

// The comms layer: its parts, listeners and channels, the three tables in one movable cell of `*_capacity` places at
// their max. The cell is NULL until the first use. Also each channel's stored ring, CLI_COMMS_CHANNELS of them fixed
// outside the pool and emptied with the tables. The code lays out a ring as it makes its channel's traffic. Also the
// change stamp, which every register, bind, leave, listen, unlisten, send and transfer moves on. The view compares it
// with the stamp it last read, and lists the layer again only where the layer moved
typedef struct
{
    const CarcerMovableEntry *tables;
    CliCommsStored *stored;
    unsigned int parts_capacity;
    unsigned int listeners_capacity;
    unsigned int channels;
    unsigned int channels_capacity;
    embed_atomic_u32 stamp;
} CliCommsWorkState;

extern CliCommsWorkState g_cli_comms;
// `run` with `context` run as one job of the comms, after the jobs pushed before it, and returned from as it ends.
// A job that runs a job of the comms runs it at once (cli_comms.c)
void cli_comms_run(void (*run)(void *context), void *context);

// where each table starts in the tables' movable cell, and the cell's bytes: the parts, the listeners, then each
// channel's traffic. The code reads and writes a record at its place through the guard
#define COMMS_PARTS_AT 0ULL
#define COMMS_LISTENERS_AT (COMMS_PARTS_AT + ((unsigned long long)CLI_COMMS_PARTS * sizeof(CliCommsPart)))
#define COMMS_TRAFFIC_AT (COMMS_LISTENERS_AT + ((unsigned long long)CLI_COMMS_LISTENERS * sizeof(CliCommsListener)))
#define COMMS_TABLES_BYTES (COMMS_TRAFFIC_AT + ((unsigned long long)CLI_COMMS_CHANNELS * sizeof(CliCommsTraffic)))

#endif
