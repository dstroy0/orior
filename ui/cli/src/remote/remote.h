// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote.h: the link of the remote mode, between a window that starts no process and an imp on another host. The link
// is a session over a stream of bytes, the transport, which the caller gives. One step of the link does the work that
// waits and returns, and no call waits on the transport. The caller steps the link from its own loop.
//
// A frame starts with the count of the bytes after it, in four bytes with the low byte first. Then come its kind's
// byte, its number in eight bytes, and its body. The near end opens a session with a hello. The hello holds its token,
// all 0 for a new session, and the number of the next frame that it expects. The far end answers with its own hello.
//
// A frame with a number stays in the sender's ring until the other end acknowledges it. The acknowledgment holds the
// number of the next frame that the other end expects. A transport that ends leaves the session whole. With a new
// transport and the same token, each end goes on from the first frame that the other end did not take.
//
// A body past CLI_REMOTE_SMALL goes as a payload. Its BLAKE3 names it, zstd packs it, and it goes in pieces. Each end
// keeps each payload that it sent or took, by its name. A payload that the other end keeps goes as its name alone.
//
// The link reports its state to the overseer under its name, as a remote record. The dot of a join blinks green, and
// an open link shows green. A link with no transport blinks yellow, and a lost link shows red (remote_link.c,
// remote_payload.c)
#ifndef REMOTE_H
#define REMOTE_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/keyed.h"
#include "embed_dispatch_layout.h"

typedef struct CliRemoteCfg CliRemoteCfg;

// The most bytes of a body that goes in one frame, and of a payload's piece. Then come the most bytes of a frame and
// the bytes of the ring. Last come the most bytes of a payload, and the bytes of a transport's work in one step
#define CLI_REMOTE_SMALL (64u << 10u)
#define CLI_REMOTE_PIECE (60u << 10u)
#define CLI_REMOTE_FRAME_MAX (CLI_REMOTE_SMALL + 128u)
#define CLI_REMOTE_RING (8ULL << 20u)
#define CLI_REMOTE_PAYLOAD_MAX (64ULL << 20u)
#define CLI_REMOTE_STEP_BYTES (256u << 10u)

// The bytes of a token and of a payload's name. Then come three spans of quiet, in milliseconds. After the first, an
// end sends an acknowledgment. After the second, it takes the transport as ended. After the third, the link loses a
// session with no transport
#define CLI_REMOTE_TOKEN 32u
#define CLI_REMOTE_NAME 32u
#define CLI_REMOTE_HEARTBEAT_MS 5000ULL
#define CLI_REMOTE_QUIET_MS 20000ULL
#define CLI_REMOTE_GRACE_MS 600000ULL

// the states of a link: not joined, its hello sent, open, kept with no transport, and lost
#define CLI_REMOTE_NONE 0u
#define CLI_REMOTE_JOINING 1u
#define CLI_REMOTE_UP 2u
#define CLI_REMOTE_HELD 3u
#define CLI_REMOTE_LOST 4u

// What a send gives: the body queued, no room now and a later step makes some, or the body refused with why given
#define CLI_REMOTE_QUEUED 0u
#define CLI_REMOTE_BUSY 1u
#define CLI_REMOTE_REFUSED 2u

// The channel that the receiver takes with no body where the far end began a new session. The far end has no body sent
// before it, and the caller sends again what the far end needs
#define CLI_REMOTE_FRESH 0xFFFFFFFFu

// A stream of bytes. `write` takes `size` bytes of `bytes` and gives the count that it took, 0 where it takes none
// now, or -1 where the stream ended. `read` puts at most `capacity` bytes into `bytes` and gives their count, 0 where
// none waits, or -1 where the stream ended. Neither waits
typedef struct
{
    long long (*write)(void *context, const unsigned char *bytes, unsigned long long size);
    long long (*read)(void *context, unsigned char *bytes, unsigned long long capacity);
    void *context;
} CliRemoteTransport;

// a body that came on `channel`, `size` bytes of `bytes` [BORROWS], which the receiver reads before it returns
typedef void (*CliRemoteRecvFn)(void *context, unsigned int channel, const unsigned char *bytes,
                                unsigned long long size);

// A payload that goes out in pieces. It holds its packed bytes in a movable cell, their count and the count sent. Then
// come its size, its name and its channel. `cell` is EMBED_NULL where none goes
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long packed;
    unsigned long long sent;
    unsigned long long size;
    unsigned char name[CLI_REMOTE_NAME];
    unsigned int channel;
} CliRemoteOutgoing;

// A payload that comes in pieces: its packed bytes in a movable cell, their count and the count come, its size and its
// name. `cell` is EMBED_NULL where none comes
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long packed;
    unsigned long long got;
    unsigned long long size;
    unsigned char name[CLI_REMOTE_NAME];
} CliRemoteIncoming;

// One link. It holds its name in the overseer, whether it is the far end, its token and its state. It holds the moments
// of its last read, of its last write and of its loss of the transport. Then come the transport and the ring of the
// frames that it sent, by the count of bytes ever put in it.
//
// The number of the next frame that it numbers comes next. Then come the frame that it reads, and the number of the
// next frame that it expects. A small frame of no number waits in `control`. Last come the payloads in flight, the
// stores of the payloads by name, and the receiver
typedef struct
{
    char name[NAME_MAX_LEN];
    int far;
    unsigned char token[CLI_REMOTE_TOKEN];
    unsigned int state;
    unsigned long long heard_ms;
    unsigned long long said_ms;
    unsigned long long held_ms;
    CliRemoteTransport transport;
    int attached;
    const CarcerMovableEntry *ring;
    unsigned long long tail;
    unsigned long long head;
    unsigned long long sent;
    unsigned long long boundary;
    unsigned long long tail_number;
    unsigned long long next_number;
    unsigned char in[CLI_REMOTE_FRAME_MAX];
    unsigned long long in_at;
    unsigned long long expected;
    unsigned long long acknowledged;
    unsigned char control[64];
    unsigned long long control_size;
    unsigned long long control_sent;
    CliRemoteOutgoing outgoing;
    CliRemoteIncoming incoming;
    Keyed held;
    Keyed peer_holds;
    CliRemoteRecvFn recv;
    void *context;
} CliRemoteLink;

// The link begun under `name`, the far end where `far` is 1, with `recv` and `context`: 1, or 0 with why given where
// the pool cannot meet its ring. It has no transport until cli_remote_attached gives one
int cli_remote_begun(const CliRemoteCfg *args);
// The transport `transport` given to the link at `now_ms`. The near end sends its hello at once, and the far end waits
// for one
void cli_remote_attached(const CliRemoteCfg *args);
// the transport of the link let go at `now_ms`. The session stays whole for CLI_REMOTE_GRACE_MS
void cli_remote_detached(const CliRemoteCfg *args);
// `size` bytes of `bytes` sent on `channel`: CLI_REMOTE_QUEUED, CLI_REMOTE_BUSY, or CLI_REMOTE_REFUSED with why given
unsigned int cli_remote_sent(const CliRemoteCfg *args);
// One step of the link at `now_ms`: what waits written, what came read and given to the receiver, and the times kept.
// 1 where it did work, and a step at once does more, else 0
int cli_remote_step(const CliRemoteCfg *args);
// the state of the link, CLI_REMOTE_NONE and the rest
unsigned int cli_remote_state(const CliRemoteCfg *args);
// the bytes of a body that the link takes now, 0 where it takes none
unsigned long long cli_remote_room(const CliRemoteCfg *args);
// the link ended: its cells given back and its record taken out of the overseer
void cli_remote_ended(const CliRemoteCfg *args);

// The far end of the remote mode. One host runs for each reader, tree and build of imp on the far machine. It keeps the
// sessions, CLI_REMOTE_SESSIONS at most, each by its token, and it listens on a local socket in orior's own folder. The
// hello of each connection names its session, and a token of no session begins a new one. A connection that ends
// leaves its session whole for the next one.
//
// The serve is what the near end's ssh runs. It joins the host. Where none listens, the serve is the host, on a thread
// of its own process, and starts no other process. It then passes its input to the host and the host's bytes to its
// output, until either end ends. A serve that is the host ends once the host holds no session.
//
// A serve that names a tree joins the host of that tree. The BLAKE3 of the tree's path and of the program's size and
// last change names the host's socket. Thus a build of imp never joins the host of another build. The host keeps the
// tree open for its sessions (remote_host.c)
#define CLI_REMOTE_SESSIONS 16u
// the milliseconds that a connection has for its hello, and that a host with no session waits before it ends
#define CLI_REMOTE_HELLO_MS 10000ULL
#define CLI_REMOTE_HOST_IDLE_MS (CLI_REMOTE_GRACE_MS + 60000ULL)
// the channel on which the host sends each body back to its sender, which a test of the link reads
#define CLI_REMOTE_ECHO 0u
// the channel of the programs that the far host runs for the near end (remote_programs.c)
#define CLI_REMOTE_PROGRAMS 1u
// the channel of the far host's tree (remote_tree.c)
#define CLI_REMOTE_TREE 2u
// the channel of the far files that the window edits (remote_views.c)
#define CLI_REMOTE_VIEWS 3u
// the channel of the asks of the far tree's symbols (remote_symbols.c)
#define CLI_REMOTE_SYMBOLS 4u

// The host begun on the socket at `path`: 1, or 0 with why given
int cli_remote_host_begun(const CliRemoteCfg *args);
// One step of the host at `now_ms`, after a wait of `wait_ms` at most for a stream: 1 where it did work, else 0
int cli_remote_host_step(const CliRemoteCfg *args);
// the sessions that the host holds
unsigned int cli_remote_host_sessions(void);
// the host ended: each connection closed, each session ended
void cli_remote_host_ended(void);
// The host of `tree`, or of no tree where it is EMBED_NULL, run on its socket in orior's own folder. It runs until it
// holds no session for CLI_REMOTE_HOST_IDLE_MS. 1, or 0 with why given
int cli_remote_host(const CliRemoteCfg *args);
// The serve of `tree` run. It joins the host, or this process is the host where none listens. It then passes the
// standard streams through to the host until either end ends. 1, or 0 with why given
int cli_remote_serve(const CliRemoteCfg *args);
// The path of the socket of the host of `tree` in orior's own folder into `path`, sized for PATH_MAX_LEN, its
// folder made. 1, or 0 with why given
int cli_remote_host_path(const CliRemoteCfg *args);
// the tree that the host keeps open, or EMBED_NULL where it keeps none
const char *cli_remote_host_tree(void);

struct CliRemoteCfg
{
    const char *path;
    const char *tree;
    char *path_out;
    unsigned long long wait_ms;
    CliRemoteLink *link;
    const char *name;
    int far;
    CliRemoteRecvFn recv;
    void *context;
    const CliRemoteTransport *transport;
    unsigned long long now_ms;
    unsigned int channel;
    const unsigned char *bytes;
    unsigned long long size;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*begun)(const CliRemoteCfg *args);
    void (*attached)(const CliRemoteCfg *args);
    void (*detached)(const CliRemoteCfg *args);
    unsigned int (*sent)(const CliRemoteCfg *args);
    int (*step)(const CliRemoteCfg *args);
    unsigned int (*state)(const CliRemoteCfg *args);
    unsigned long long (*room)(const CliRemoteCfg *args);
    void (*ended)(const CliRemoteCfg *args);
} CliRemoteNs;
EMBED_TABLE_LAYOUT(CliRemoteNs, begun, attached, detached, sent, step, state, room, ended);
EMBED_TABLE_STORAGE CliRemoteNs cli_remote EMBED_UNUSED = {
    .begun = cli_remote_begun,
    .attached = cli_remote_attached,
    .detached = cli_remote_detached,
    .sent = cli_remote_sent,
    .step = cli_remote_step,
    .state = cli_remote_state,
    .room = cli_remote_room,
    .ended = cli_remote_ended,
};

typedef struct
{
    int (*begun)(const CliRemoteCfg *args);
    int (*step)(const CliRemoteCfg *args);
    int (*run)(const CliRemoteCfg *args);
    int (*serve)(const CliRemoteCfg *args);
    int (*path)(const CliRemoteCfg *args);
} CliRemoteHostNs;
EMBED_TABLE_LAYOUT(CliRemoteHostNs, begun, step, run, serve, path);
EMBED_TABLE_STORAGE CliRemoteHostNs cli_remote_host_table EMBED_UNUSED = {
    .begun = cli_remote_host_begun,
    .step = cli_remote_host_step,
    .run = cli_remote_host,
    .serve = cli_remote_serve,
    .path = cli_remote_host_path,
};

#endif
