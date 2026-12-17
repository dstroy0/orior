// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the tessera_daemon_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef TESSERA_DAEMON_INTERNAL_H
#define TESSERA_DAEMON_INTERNAL_H

#if !defined(_WIN32)
#endif

#include "../../../../../includes/codecs/obsignatio/obsignatio.h"
#include "tessera_ledger.h"
#include "tessera_measure.h"
#include "tessera_text.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#else
#include "../../../../../includes/platform/posix/posix_kernel.h"
#endif
#include "../../../../../includes/platform/platform.h"
#include "embed_ticket_ring.h"

// the permission bits of each folder of the daemon's state, the reader's own alone (platform_folders_made)
#define TESSERA_DAEMON_FOLDER_MODE 0700u
#define TESSERA_DAEMON_FOREVER 0xFFFFFFFFFFFFFFFFULL
#define TESSERA_DAEMON_MILLION 1000000ULL
// how often the daemon looks at its jobs again once the system asks it to stop, in microseconds
#define TESSERA_DAEMON_STOP_BEAT 2000000ULL
#define TESSERA_HISTORY_RECORD ((2u * ENGINE_SIGNUM_BYTES) + 16u)
// The head of the history file: its name, then the number of its form. A file of another form holds no head of
// this form, and the daemon reads it as broken. A file from before records named their owner is such a file. Its
// records of another size would else read as records of this one
#define TESSERA_HISTORY_HEAD 16u
#define TESSERA_HISTORY_FORM 2ULL
#define TESSERA_TICKET_CAPACITY 4096u
#if defined(_WIN32)
#define TESSERA_DAEMON_SEPARATOR '\\'
#else
#define TESSERA_DAEMON_SEPARATOR '/'
#endif

// One device of the system, at its index in the one ledger. It holds its UUID's bytes, all zero for the host's
// processors at index 0. Then it holds the adapter LUID that the first job on it reports, and its measure
typedef struct
{
    unsigned char device[TESSERA_DEVICE_BYTES];
    unsigned long long luid;
    int luid_known;
    TesseraMeasure *measure;
} TesseraDaemonDevice;

// the places of the ring of the frames of one peer as a shift, and their count
#define TESSERA_PEER_OUT_SHIFT 2u
#define TESSERA_PEER_OUT_SLOTS (1u << TESSERA_PEER_OUT_SHIFT)

// What a peer tells the daemon's thread: it arrived, a frame of it arrived, or it went
typedef enum
{
    TESSERA_MESSAGE_ARRIVED = 0,
    TESSERA_MESSAGE_FRAME = 1,
    TESSERA_MESSAGE_GONE = 2
} TesseraMessageType;

struct TesseraPeer;

// one message on the ring of the daemon's thread: its type, its peer, and the frame of a frame message
typedef struct
{
    TesseraMessageType type;
    struct TesseraPeer *peer;
    TesseraFrame frame;
} TesseraMessage;

// A peer. The daemon's thread alone reads and writes its fields, past the three below. The messages are the peer's
// own records on the ring of the daemon's thread. `out` is the ring of the frames that the daemon's thread pushes
// to the peer's thread, which writes them to the peer in order. `out_ticket` is the next ticket that the daemon's
// thread pushes, and `out_taken` the next that the peer's thread pops
typedef struct TesseraPeer
{
    struct TesseraPeer *next;
#if defined(_WIN32)
    HANDLE pipe;
    HANDLE wake;
#else
    int socket_descriptor;
    int wake[2];
#endif
    unsigned long long pid;
    // the user of the peer's process, as the system names it as the peer connects (daemon_peer_owner)
    EngineSignum owner;
    TesseraProcess *process;
    // the device that the peer's submit named, NULL until then
    TesseraDaemonDevice *device;
    unsigned long long identity;
    unsigned long long lost_identity;
    EngineSignum signum;
    unsigned long long declared;
    unsigned long long located;
    unsigned long long grace_microseconds;
    unsigned long long sweep_microseconds;
    int has_decisive;
    TesseraFrame decisive;
    int has_grew;
    unsigned long long grew_to;
    TesseraMessage arrived;
    TesseraMessage received;
    TesseraMessage gone;
    PlatformWorker worker;
    EmbedTicketRingSlot out_slots[TESSERA_PEER_OUT_SLOTS];
    EmbedTicketRing out;
    EmbedTurnstiles out_turnstiles;
    TesseraFrame out_frames[TESSERA_PEER_OUT_SLOTS];
    embed_u32 out_ticket;
    embed_u32 out_taken;
} TesseraPeer;

// The system's one daemon. It holds its one ledger of every job on every device, and the devices by their index in
// it. Then it holds the folder of its lock and its history, its endpoint, and its peers
typedef struct
{
    TesseraLedger ledger;
    TesseraDaemonDevice devices[TESSERA_LEDGER_DEVICES];
    unsigned int device_count;
    char root[ENGINE_PATH_CAPACITY];
    char endpoint[ENGINE_PATH_CAPACITY];
    TesseraPeer *peers;
    unsigned long long peer_count;
    // 1 where the system's service manager handed the daemon its socket (platform_socket_handed)
    int socket_activated;
#if !defined(_WIN32)
    // the socket that the daemon listens on, its own or the one handed to it
    int listening;
    // the socket file this daemon bound: it removes that file and never one bound after it at the same path
    embed_u64 endpoint_device;
    embed_u64 endpoint_inode;
#endif
    int living;
} TesseraDaemon;

extern TesseraDaemon g_daemon;

unsigned long long daemon_now(void);

unsigned long long daemon_wall(void);

// the file `name` in the daemon's root
int daemon_state_file(const char *name, char *path);

int daemon_history_load(void);

int daemon_history_save(void);

int daemon_ticket_write(unsigned long long identity, const TesseraPeer *peer, unsigned long long peak,
                        unsigned long long measured, const char *reason);

int daemon_ticket_note(unsigned long long identity, const TesseraPeer *peer, const char *note);

// a frame of `type` for the job `identity` on `device`, which names the host's processors where it is NULL
void daemon_frame_start(TesseraFrame *frame, const TesseraDaemonDevice *device, unsigned int type,
                        unsigned long long identity);

// every device's capacity and use read into the ledger
void daemon_devices_read(void);

void daemon_job_dropped(TesseraPeer *peer, unsigned long long now, const char *reason);

void daemon_handle(TesseraPeer *peer, const TesseraFrame *frame);

// the events of the ledger that are due fired, and the time of the next in `*when`, or TESSERA_DAEMON_FOREVER
void daemon_deadlines_fired(unsigned long long *when);

// the notices of `peer` that wait pushed on its ring where the ring has room, and its thread woken
void daemon_peer_delivered(TesseraPeer *peer);

// The daemon's thread: the one thread that reads and writes the state of the daemon. It pops the messages of the
// peers in the order of their tickets. It fires the events of the ledger, and sleeps until the next of either
void daemon_thread_run(void *unused);

int daemon_peer_start(TesseraPeer *peer, unsigned long long pid);

// `--idle <microseconds> --state <folder>`: the idle time into `idle`, and the daemon's own folder into `root`
int daemon_arguments(int count, char **arguments, unsigned long long *idle, char *root);

int daemon_error(void);

// The stop that the system asked for: SIGTERM or SIGINT on Linux and macOS, the service's stop on Windows. A handler of
// a signal calls it. From then on the daemon admits no new job and takes no new connection. It ends once the jobs that
// it holds end and their peers go
void daemon_stop_asked(void);

// 1 once the system asked the daemon to stop
int daemon_stopping(void);

// The daemon's end: its history saved, the socket file that it bound removed, and the service told on Windows. The
// process exits 0
void daemon_ended(void);

#if defined(_WIN32)
// Where the daemon runs as a service, the service manager told that it runs, or that it stops. Each beat tells the
// stop again while jobs hold it, with its count of beats moved on
void daemon_service_status_set(DWORD state);

// The user of the client of `pipe`, sealed into `owner`. The daemon reads data from the pipe before the call, since
// Windows lets a server act as a pipe's client only after that. 1, or 0 where the user does not read
int daemon_pipe_owner(HANDLE pipe, EngineSignum *owner);
#endif

#endif
