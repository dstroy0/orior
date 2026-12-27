// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_daemon_main.c: the system's one daemon. It holds its arguments and entry, its state and history, its peers,
// and the admission of their jobs
#include "../../base/error_frame/error_note.h"
#include "../../base/ticket_order/ticket_order.h"
#include "../../codecs/obsignatio/obsignatio.h"
#include "../../platform/platform.h"
#include "../engine/engine_tessera_serve/engine_tessera_serve_calls.h"
#include "tessera_ledger.h"
#include "tessera_measure.h"
#include "tessera_text.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_ticket_ring.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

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
    // the peer's pipe instance or socket, and the wake of its thread
    TesseraPeerLink link;
    unsigned long long pid;
    // the user of the peer's process, as the system names it (daemon_peer_owned)
    EngineSignum owner;
    TesseraProcess *process;
    // the device that the peer's submit named, EMBED_NULL until then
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
    // the arrays of the ledger, each at its bound, for the life of the daemon
    TesseraLedgerRoom ledger_room;
    TesseraDaemonDevice devices[TESSERA_LEDGER_DEVICES];
    unsigned int device_count;
    char root[ENGINE_PATH_CAPACITY];
    char endpoint[ENGINE_PATH_CAPACITY];
    TesseraPeer *peers;
    unsigned long long peer_count;
    // the endpoint that the daemon listens at, its own or the socket that the service manager handed to it
    TesseraServe serve;
    int living;
} TesseraDaemon;

// the file `name` in the daemon's root
static int daemon_state_file(const char *name, char *path);

static int daemon_history_load(void);

static int daemon_history_save(void);

static unsigned long long daemon_now(void);

static unsigned long long daemon_wall(void);

static int daemon_ticket_write(unsigned long long identity, const TesseraPeer *peer, unsigned long long peak,
                               unsigned long long measured, const char *reason);

static int daemon_ticket_note(unsigned long long identity, const TesseraPeer *peer, const char *note);

// a frame of `type` for the job `identity` on `device`, which names the host's processors where it is EMBED_NULL
static void daemon_frame_start(TesseraFrame *frame, const TesseraDaemonDevice *device, unsigned int type,
                               unsigned long long identity);

// every device's capacity and use read into the ledger
static void daemon_devices_read(void);

static void daemon_job_dropped(TesseraPeer *peer, unsigned long long now, const char *reason);

static void daemon_handle(TesseraPeer *peer, const TesseraFrame *frame);

// the events of the ledger that are due fired, and the time of the next in `*when`, or TESSERA_DAEMON_FOREVER
static void daemon_deadlines_fired(unsigned long long *when);

// the notices of `peer` that wait pushed on its ring where the ring has room, and its thread woken
static void daemon_peer_delivered(TesseraPeer *peer);

// The daemon's thread: the one thread that reads and writes the state of the daemon. It pops the messages of the
// peers in the order of their tickets. It fires the events of the ledger, and sleeps until the next of either
static void daemon_thread_run(void *unused);

static int daemon_peer_start(TesseraPeer *peer, unsigned long long pid);

// `--idle <microseconds> --state <folder>`: the idle time into `idle`, and the daemon's own folder into `root`
static int daemon_arguments(int count, char **arguments, unsigned long long *idle, char *root);

static int daemon_error(void);

// The stop that the system asked for: SIGTERM or SIGINT on Linux and macOS, the service's stop on Windows. A handler of
// a signal calls it. From then on the daemon admits no new job and takes no new connection. It ends once the jobs that
// it holds end and their peers go
static void daemon_stop_asked(void);

// 1 once the system asked the daemon to stop
static int daemon_stopping(void);

// The daemon's end: its history saved, the socket file that it bound removed, and the service told on Windows. The
// process exits 0
static void daemon_ended(void);

// The owner of `peer` sealed from the user that the system names for its process. The daemon reads the user from the
// system, never from a frame. 1, or 0 where the user does not read or the seal fails
static int daemon_peer_owned(TesseraPeer *peer);

static TesseraDaemon s_daemon;

// the daemon itself, run by hand, or by the service's main on Windows
static int daemon_run(int count, char **arguments);

_Alignas(8) static const char s_daemon_lock_file[] = "daemon.lock";
_Alignas(8) static const
    char s_daemon_usage[] = "  tessera daemon: [--service] --idle <microseconds|never> --state <folder>\n";
_Alignas(8) static const char s_daemon_no_state[] = "  tessera daemon: no state directory could be made\n";
_Alignas(8) static const
    char s_daemon_gpu_unmeasured[] = "  tessera daemon: this GPU could not be measured, and is not "
                                     "gated: ";
_Alignas(8) static const
    char s_daemon_long_socket[] = "  tessera daemon: the socket path is longer than a Unix socket allows: ";
_Alignas(8) static const char s_daemon_unbound[] = "  tessera daemon: this socket could not be bound: ";
_Alignas(8) static const char s_daemon_answered[] = "  tessera daemon: another daemon already answers at this socket: ";
_Alignas(8) static const char s_daemon_no_cores[] =
    "  tessera daemon: the host's cores could not be read, and no processor could be given to jobs\n";
_Alignas(8) static const char s_daemon_no_pipe[] = "  tessera daemon: the next pipe instance could not be made\n";
_Alignas(8) static const char s_daemon_no_security[] = "  tessera daemon: the security of its pipe could not be made\n";
// the name of the service, which the service manager knows the daemon by
_Alignas(8) static char s_daemon_service_name[] = TESSERA_SERVICE_NAME;

// The owner of a peer: the seal of the user that the system names for the peer's process. The bytes before the seal
// are a tag of the kind of name, then the name. The tag keeps a uid and a SID apart. A peer then reaches no job and no
// tracked peak of another user. 1, or 0 where the seal fails
static int daemon_peer_owner(EngineSignum *owner, const char tag[TESSERA_PEER_USER_TAG], const unsigned char *name,
                             unsigned int bytes)
{
    _Alignas(8) unsigned char named[TESSERA_PEER_USER_TAG + TESSERA_PEER_USER_BYTES];
    if (bytes > TESSERA_PEER_USER_BYTES)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = named, .src = tag, .bytes = TESSERA_PEER_USER_TAG);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = named + TESSERA_PEER_USER_TAG, .src = name, .bytes = bytes);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioSealRequest seal = {named, TESSERA_PEER_USER_TAG + bytes, owner->bytes, &error};
    return obsignatio_seal(&seal) == 0L;
}

static int daemon_peer_owned(TesseraPeer *peer)
{
    char tag[TESSERA_PEER_USER_TAG];
    unsigned char name[TESSERA_PEER_USER_BYTES];
    unsigned int bytes = 0u;
    return tessera_peer_user(&peer->link, tag, name, &bytes) && daemon_peer_owner(&peer->owner, tag, name, bytes);
}

// the text `text` written to the terminal
static void daemon_said(const char *text)
{
    platform_terminal_write(
        1, text,
        (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR));
}

// the note `text`, then the daemon's endpoint
static void daemon_endpoint_noted(const char *text)
{
    EngineNote engine_note;
    engine_note_begun(&engine_note);
    mmgr_line_put(&engine_note.line, text);
    mmgr_line_put(&engine_note.line, s_daemon.endpoint);
    mmgr_line_ch(&engine_note.line, '\n');
    engine_note_written(&engine_note);
}

// The devices of the system opened at their index in the ledger: the host's processors at index 0, then every GPU that
// NVML lists. The call notes a GPU whose memory does not measure and leaves it out. 0 where the host's cores do not
// read
static int daemon_devices_open(void)
{
    TesseraDaemonDevice *const host = &s_daemon.devices[0];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = host, .bytes = EMBED_SIZEOF(*host), .val = 0);
    host->luid_known = 1;
    host->measure = tessera_measure_open(host->device, 0ULL);
    if (host->measure == EMBED_NULL)
    {
        return 0;
    }
    s_daemon.device_count = 1u;
    unsigned char listed[TESSERA_LEDGER_DEVICES - 1u][TESSERA_DEVICE_BYTES];
    const unsigned int gpus = tessera_measure_devices(listed, TESSERA_LEDGER_DEVICES - 1u);
    for (unsigned int at = 0u; at < gpus; at += 1u)
    {
        TesseraDaemonDevice *const gpu = &s_daemon.devices[s_daemon.device_count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = gpu, .bytes = EMBED_SIZEOF(*gpu), .val = 0);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = gpu->device, .src = listed[at], .bytes = TESSERA_DEVICE_BYTES);
        gpu->measure = tessera_measure_open(gpu->device, 0ULL);
        if (gpu->measure == EMBED_NULL)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, s_daemon_gpu_unmeasured);
            tessera_bytes_hex(&engine_note.line, gpu->device, TESSERA_DEVICE_BYTES);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
            continue;
        }
        s_daemon.device_count += 1u;
    }
    return 1;
}

#if !defined(_WIN32)
// SIGTERM from the service manager, or SIGINT from the terminal: the daemon stops once its jobs end
static void daemon_stop_heard(int number)
{
    (void)number;
    daemon_stop_asked();
}
#endif

int program_main(int count, char **arguments)
{
    // `--service` first: the service manager started the daemon, and runs it through its own dispatcher
    if ((count > 1) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "--service", .ci = EMBED_FALSE))
    {
        const int code =
            tessera_service_dispatched(s_daemon_service_name, count - 1, arguments + 1, daemon_run, daemon_stop_asked);
        if (code >= 0)
        {
            return code;
        }
    }
    return daemon_run(count, arguments);
}

// The daemon's endpoint opened: 1, or 0 with the code that the process exits with in `*code`
static int daemon_endpoint_opened(int *code)
{
    char lock_path[ENGINE_PATH_CAPACITY];
    const int located = daemon_state_file(s_daemon_lock_file, lock_path);
    s_daemon.serve.frame_bytes = TESSERA_FRAME_BYTES;
    const TesseraServeOpen opened =
        tessera_serve_opened(&s_daemon.serve, s_daemon.endpoint, located ? lock_path : EMBED_NULL);
    *code = 1;
    switch (opened)
    {
    case TESSERA_SERVE_OPENED:
        return 1;
    case TESSERA_SERVE_LOCKED:
        // another daemon holds the lock, and this one ends with no error
        *code = 0;
        break;
    case TESSERA_SERVE_UNSECURED:
        daemon_said(s_daemon_no_security);
        break;
    case TESSERA_SERVE_LONG:
        daemon_endpoint_noted(s_daemon_long_socket);
        break;
    case TESSERA_SERVE_ANSWERED:
        daemon_endpoint_noted(s_daemon_answered);
        break;
    case TESSERA_SERVE_UNBOUND:
        daemon_endpoint_noted(s_daemon_unbound);
        break;
    default:
        break;
    }
    return 0;
}

static int daemon_run(int count, char **arguments)
{
    // the service manager hands over the socket that it made once, before any error closes the connections on it
    tessera_serve_handed(&s_daemon.serve);
    unsigned long long idle = 0ULL;
    if (!daemon_arguments(count, arguments, &idle, s_daemon.root))
    {
        daemon_said(s_daemon_usage);
        return 2;
    }
    if (!platform_folders_made(s_daemon.root, TESSERA_DAEMON_FOLDER_MODE) ||
        !tessera_path_endpoint(s_daemon.endpoint, ENGINE_PATH_CAPACITY))
    {
        daemon_said(s_daemon_no_state);
        return daemon_error();
    }
    // the daemon reads its history before the endpoint exists: no client reaches a daemon that then errors on it
    if (!tessera_ledger_open(&s_daemon.ledger, &s_daemon.ledger_room))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera daemon: the ledger could not be opened");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return daemon_error();
    }
    s_daemon.ledger.next_identity = daemon_wall();
    if (!daemon_history_load() || !tessera_ledger_idle(&s_daemon.ledger, daemon_now(), idle))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera daemon: the history in ");
            mmgr_line_put(&engine_note.line, s_daemon.root);
            mmgr_line_put(&engine_note.line, " could not be read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return daemon_error();
    }
    int code = 1;
    if (!daemon_endpoint_opened(&code))
    {
        return code;
    }
#if !defined(_WIN32)
    // The console of Windows gives only the interrupt, and the service manager stops a service through its control
    (void)platform_signal_handled(PLATFORM_SIGNAL_TERMINATE, daemon_stop_heard);
    (void)platform_signal_handled(PLATFORM_SIGNAL_INTERRUPT, daemon_stop_heard);
#endif
    if (!daemon_devices_open())
    {
        daemon_said(s_daemon_no_cores);
        return daemon_error();
    }
    daemon_devices_read();
    s_daemon.living = 1;
    // the daemon's thread lasts as long as the process, and no call joins it
    static PlatformWorker s_daemon_thread;
    if (!platform_worker_started(&s_daemon_thread, daemon_thread_run, EMBED_NULL))
    {
        return 1;
    }
    tessera_service_told(TESSERA_SERVICE_RUNNING, 0ULL);
    for (;;)
    {
        TesseraPeerLink link;
        unsigned long long pid = 0ULL;
        const TesseraAccept accepted = tessera_serve_accepted(&s_daemon.serve, &link, &pid);
        if (accepted == TESSERA_ACCEPT_FAILED)
        {
            daemon_said(s_daemon_no_pipe);
            return 1;
        }
        if (accepted != TESSERA_ACCEPT_PEER)
        {
            continue;
        }
        // Once the system asks the daemon to stop, it takes no new connection, and the client errs. The peer lasts
        // past this call until the daemon closes it. No call below the daemon holds that life: the persistent tier
        TesseraPeer *const peer =
            daemon_stopping()
                ? EMBED_NULL
                : (TesseraPeer *)platform_cell_cleared(1u, EMBED_SIZEOF(TesseraPeer), platform_place_g_program_owner,
                                                       PLATFORM_TIER_PERSISTENT);
        if (peer != EMBED_NULL)
        {
            peer->link = link;
        }
        // The user of the peer comes from the system as the peer connects. Windows names it only after the daemon
        // reads data from the pipe, and the peer's thread reads it then
        const int named = (peer != EMBED_NULL) && (TESSERA_PEER_USER_AFTER_READ || daemon_peer_owned(peer));
        if (!named || !daemon_peer_start(peer, pid))
        {
            tessera_peer_closed(&link);
            platform_cell_released(peer, platform_place_g_program_owner);
        }
    }
}

// The daemon's lock, clocks, state file, history and tickets
//
// the internal header comes first, since it sets the macros of the system before any header

_Alignas(8) static const char s_daemon_history[] = "history";
_Alignas(8) static const char s_daemon_history_fresh[] = "history.fresh";
_Alignas(8) static const char s_daemon_ticket[] = "ticket";
_Alignas(8) static const char s_daemon_identity[] = "identity ";
_Alignas(8) static const char s_daemon_pid[] = "\npid ";
_Alignas(8) static const char s_daemon_declared[] = "\ndeclared ";
_Alignas(8) static const char s_daemon_peak[] = "\npeak ";
_Alignas(8) static const char s_daemon_measured[] = "\nmeasured ";
_Alignas(8) static const char s_daemon_grace[] = "\ngrace_microseconds ";
_Alignas(8) static const char s_daemon_sweep[] = "\nsweep_microseconds ";
_Alignas(8) static const char s_daemon_reason[] = "\nreason ";
_Alignas(8) static const char s_daemon_signum[] = "\nsignum ";
_Alignas(8) static const char s_daemon_seal[] = "seal ";
// the name at the head of the history file, 8 bytes with no terminator read
_Alignas(8) static const char s_daemon_history_name[] = "tesshist";
_Alignas(8) static const
    char s_daemon_history_bad[] = "  tessera daemon: the history did not read, or its seal did not verify: ";
_Alignas(8) static const
    char s_daemon_history_unsaved[] = "  tessera daemon: the history could not be sealed and saved in ";

static unsigned long long daemon_now(void)
{
    // the platform's monotonic clock, which the sleep of the daemon's thread counts on too
    return platform_clock_ns() / 1000ULL;
}

static unsigned long long daemon_wall(void)
{
    return platform_epoch_microseconds();
}

static int daemon_state_file(const char *name, char *path)
{
    VerbaLinea formed_line = mmgr_line_over(path, ENGINE_PATH_CAPACITY);
    mmgr_line_put(&formed_line, s_daemon.root);
#if defined(_WIN32)
    mmgr_line_ch(&formed_line, '\\');
#else
    mmgr_line_ch(&formed_line, '/');
#endif
    mmgr_line_put(&formed_line, name);
    (void)mmgr_line_finish(&formed_line);
    // the line's count, or its capacity once a write did not fit
    const int written = (int)formed_line.at;
    // the check compares a non-negative length whole against the capacity
    return (written >= 0) && ((unsigned int)written < ENGINE_PATH_CAPACITY);
}

// the long `value` at `bytes`, its low byte first
static void daemon_put_long(unsigned char *bytes, unsigned long long value)
{
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = bytes, .val = value, .width = MMGR_ENDIAN_64);
}

// the long at `bytes`, its low byte first
static unsigned long long daemon_get_long(const unsigned char *bytes)
{
    return EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes, .width = MMGR_ENDIAN_64);
}

static int daemon_history_load(void)
{
    char path[ENGINE_PATH_CAPACITY];
    if (!daemon_state_file(s_daemon_history, path))
    {
        return 0;
    }
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == EMBED_NULL)
    {
        return 1;
    }
    // the file is its whole records, then the seal over them; any other length is a broken history
    int ok = platform_file_seek(file, 0L, PLATFORM_FILE_FROM_END) == 0;
    const long length = ok ? platform_file_tell(file) : -1L;
    ok = ok && (length >= (long)(TESSERA_HISTORY_HEAD + OBSIGNATIO_SIGNUM_BYTES)) &&
         ((((unsigned long long)length - TESSERA_HISTORY_HEAD - OBSIGNATIO_SIGNUM_BYTES) % TESSERA_HISTORY_RECORD) ==
          0ULL) &&
         (platform_file_seek(file, 0L, PLATFORM_FILE_FROM_START) == 0);
    // a length checked non-negative above is the file's byte count
    const unsigned long long total = ok ? (unsigned long long)length : 0ULL;
    unsigned char *const bytes = ok ? (unsigned char *)platform_cell_taken(
                                          (embed_word)total, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                                    : EMBED_NULL;
    ok = ok && (bytes != EMBED_NULL) &&
         (platform_file_read_items(bytes, 1u, (embed_word)total, file) == (embed_word)total);
    platform_file_close(file);
    const unsigned long long sealed = total - OBSIGNATIO_SIGNUM_BYTES;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioSealRequest seal = {bytes, sealed, (bytes != EMBED_NULL) ? bytes + sealed : EMBED_NULL, &error};
    ok = ok && (obsignatio_seal_verify(&seal) == 1L) &&
         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = s_daemon_history_name, .bytes = 8u) == 0) &&
         (daemon_get_long(bytes + 8u) == TESSERA_HISTORY_FORM);
    // the records, each in turn, until one does not go into the ledger
    unsigned long long at = TESSERA_HISTORY_HEAD;
    while (ok && (at < sealed))
    {
        TesseraHistory entry;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry.owner.bytes, .src = bytes + at, .bytes = ENGINE_SIGNUM_BYTES);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry.signum.bytes, .src = bytes + at + ENGINE_SIGNUM_BYTES,
                   .bytes = ENGINE_SIGNUM_BYTES);
        entry.peak = daemon_get_long(bytes + at + (2u * ENGINE_SIGNUM_BYTES));
        entry.duration = daemon_get_long(bytes + at + (2u * ENGINE_SIGNUM_BYTES) + 8u);
        ok = tessera_ledger_remember(&s_daemon.ledger, &entry);
        at += TESSERA_HISTORY_RECORD;
    }
    platform_cell_released(bytes, platform_place_g_program_owner);
    if (!ok)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, s_daemon_history_bad);
        mmgr_line_put(&engine_note.line, path);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return ok;
}

static int daemon_history_save(void)
{
    char path[ENGINE_PATH_CAPACITY];
    char fresh[ENGINE_PATH_CAPACITY];
    if (!daemon_state_file(s_daemon_history, path) || !daemon_state_file(s_daemon_history_fresh, fresh))
    {
        return 0;
    }
    // the head, every record, then the seal over them all. The daemon reports a history that it does not save, and
    // never drops it
    const unsigned long long sealed = TESSERA_HISTORY_HEAD + (s_daemon.ledger.history_count * TESSERA_HISTORY_RECORD);
    const unsigned long long total = sealed + OBSIGNATIO_SIGNUM_BYTES;
    unsigned char *const bytes = (unsigned char *)platform_cell_taken((embed_word)total, platform_place_g_program_owner,
                                                                      PLATFORM_TIER_TEMPORARY);
    if (bytes == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, s_daemon_history_unsaved);
            mmgr_line_put(&engine_note.line, path);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes, .src = s_daemon_history_name, .bytes = 8u);
    daemon_put_long(bytes + 8u, TESSERA_HISTORY_FORM);
    for (unsigned long long at = 0ULL; at < s_daemon.ledger.history_count; at += 1ULL)
    {
        const TesseraHistory *const entry = &s_daemon.ledger.history[at];
        unsigned char *const record = bytes + TESSERA_HISTORY_HEAD + (at * TESSERA_HISTORY_RECORD);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record, .src = entry->owner.bytes, .bytes = ENGINE_SIGNUM_BYTES);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record + ENGINE_SIGNUM_BYTES, .src = entry->signum.bytes,
                   .bytes = ENGINE_SIGNUM_BYTES);
        daemon_put_long(record + (2u * ENGINE_SIGNUM_BYTES), entry->peak);
        daemon_put_long(record + (2u * ENGINE_SIGNUM_BYTES) + 8u, entry->duration);
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioSealRequest seal = {bytes, sealed, bytes + sealed, &error};
    int ok = obsignatio_seal(&seal) == 0L;
    PlatformFile *const file = ok ? platform_file_open(fresh, "wb") : EMBED_NULL;
    ok = ok && (file != EMBED_NULL) &&
         (platform_file_write_items(bytes, 1u, (embed_word)total, file) == (embed_word)total);
    ok = (file != EMBED_NULL) && (platform_file_close(file) == 0) && ok;
    platform_cell_released(bytes, platform_place_g_program_owner);
    ok = ok && (platform_file_relocated(fresh, path) == PLATFORM_MOVE_DONE);
    if (!ok)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, s_daemon_history_unsaved);
        mmgr_line_put(&engine_note.line, path);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return ok;
}

static int daemon_ticket_path(unsigned long long identity, const TesseraPeer *peer, int make, char *path)
{
    char folder[ENGINE_PATH_CAPACITY];
    if ((peer->device == EMBED_NULL) ||
        !tessera_path_lost(s_daemon.root, peer->device->device, identity, &peer->signum, folder,
                           ENGINE_PATH_CAPACITY) ||
        (make && !platform_folders_made(folder, TESSERA_DAEMON_FOLDER_MODE)))
    {
        return 0;
    }
    VerbaLinea formed_line_1 = mmgr_line_over(path, ENGINE_PATH_CAPACITY);
    mmgr_line_put(&formed_line_1, folder);
    mmgr_line_ch(&formed_line_1, (char)(TESSERA_DAEMON_SEPARATOR));
    mmgr_line_put(&formed_line_1, s_daemon_ticket);
    (void)mmgr_line_finish(&formed_line_1);
    const int written = (int)formed_line_1.at;
    // the check compares a non-negative length whole against the capacity
    return (written >= 0) && ((unsigned int)written < ENGINE_PATH_CAPACITY);
}

static int daemon_ticket_seal_write(const char *path, const char *text, unsigned long long length)
{
    // the ticket's text, then a last line that seals every byte above it
    unsigned char signum[OBSIGNATIO_SIGNUM_BYTES];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioSealRequest seal = {(const unsigned char *)text, length, signum, &error};
    if (obsignatio_seal(&seal) != 0L)
    {
        return 0;
    }
    char line[(2u * OBSIGNATIO_SIGNUM_BYTES) + 1u];
    VerbaLinea hex_line = mmgr_line_over(line, EMBED_SIZEOF(line));
    tessera_bytes_hex(&hex_line, signum, OBSIGNATIO_SIGNUM_BYTES);
    (void)mmgr_line_finish(&hex_line);
    PlatformFile *const file = platform_file_open(path, "wb");
    if (file == EMBED_NULL)
    {
        return 0;
    }
    int printed = (platform_file_write_items(text, 1u, (embed_word)length, file) == (embed_word)length);
    // the seal follows the text only where the text went whole
    if (printed)
    {
        const unsigned long long seal_mark = platform_file_mark(file);
        VerbaLinea *const seal_line = platform_file_line(file);
        mmgr_line_put(seal_line, s_daemon_seal);
        mmgr_line_put(seal_line, line);
        mmgr_line_put(seal_line, "\n");
        printed = (platform_file_written_since(file, seal_mark) > 0);
    }
    return (platform_file_close(file) == 0) && printed;
}

static int daemon_ticket_write(unsigned long long identity, const TesseraPeer *peer, unsigned long long peak,
                               unsigned long long measured, const char *reason)
{
    char path[ENGINE_PATH_CAPACITY];
    char text[TESSERA_TICKET_CAPACITY];
    if (!daemon_ticket_path(identity, peer, 1, path))
    {
        return 0;
    }
    // the ticket names its job's signum whole, so that its request finds a lost job again
    char signum[(2u * ENGINE_SIGNUM_BYTES) + 1u];
    VerbaLinea signum_line = mmgr_line_over(signum, EMBED_SIZEOF(signum));
    tessera_bytes_hex(&signum_line, peer->signum.bytes, ENGINE_SIGNUM_BYTES);
    (void)mmgr_line_finish(&signum_line);
    VerbaLinea formed_line_2 = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&formed_line_2, s_daemon_identity);
    mmgr_line_hex(&formed_line_2, identity, 16u);
    mmgr_line_put(&formed_line_2, s_daemon_signum);
    mmgr_line_put(&formed_line_2, signum);
    mmgr_line_put(&formed_line_2, s_daemon_pid);
    mmgr_line_decimal(&formed_line_2, peer->pid, 1u);
    mmgr_line_put(&formed_line_2, s_daemon_declared);
    mmgr_line_decimal(&formed_line_2, peer->declared, 1u);
    mmgr_line_put(&formed_line_2, s_daemon_peak);
    mmgr_line_decimal(&formed_line_2, peak, 1u);
    mmgr_line_put(&formed_line_2, s_daemon_measured);
    mmgr_line_decimal(&formed_line_2, measured, 1u);
    mmgr_line_put(&formed_line_2, s_daemon_grace);
    mmgr_line_decimal(&formed_line_2, peer->grace_microseconds, 1u);
    mmgr_line_put(&formed_line_2, s_daemon_sweep);
    mmgr_line_decimal(&formed_line_2, peer->sweep_microseconds, 1u);
    mmgr_line_put(&formed_line_2, s_daemon_reason);
    mmgr_line_put(&formed_line_2, reason);
    mmgr_line_put(&formed_line_2, "\n");
    (void)mmgr_line_finish(&formed_line_2);
    const int written = (int)formed_line_2.at;
    // the check compares a non-negative length whole against the capacity
    return (written >= 0) && ((unsigned int)written < TESSERA_TICKET_CAPACITY) &&
           daemon_ticket_seal_write(path, text, (unsigned long long)written);
}

static int daemon_ticket_note(unsigned long long identity, const TesseraPeer *peer, const char *note)
{
    // the note goes in only on a ticket whose seal verifies, and the code seals the ticket again with it
    char path[ENGINE_PATH_CAPACITY];
    char text[TESSERA_TICKET_CAPACITY];
    if (!daemon_ticket_path(identity, peer, 0, path))
    {
        return 0;
    }
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == EMBED_NULL)
    {
        return 0;
    }
    const embed_word length = platform_file_read_items(text, 1u, EMBED_SIZEOF(text) - 1u, file);
    const int at_end = platform_file_ended(file) != 0;
    platform_file_close(file);
    const embed_word seal_line = (EMBED_SIZEOF(s_daemon_seal) - 1u) + (2u * OBSIGNATIO_SIGNUM_BYTES) + 1u;
    if (!at_end || (length < seal_line) || (text[length - 1u] != '\n') ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + (length - seal_line), .other = s_daemon_seal,
                    .bytes = EMBED_SIZEOF(s_daemon_seal) - 1u) != 0))
    {
        return 0;
    }
    const embed_word body = length - seal_line;
    unsigned char signum[OBSIGNATIO_SIGNUM_BYTES];
    if (!tessera_hex_bytes(text + body + (EMBED_SIZEOF(s_daemon_seal) - 1u), signum, OBSIGNATIO_SIGNUM_BYTES))
    {
        return 0;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioSealRequest seal = {(const unsigned char *)text, body, signum, &error};
    // the note is a whole line, its newline included
    const embed_word added = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = note, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((obsignatio_seal_verify(&seal) != 1L) || ((body + added) >= EMBED_SIZEOF(text)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text + body, .src = note, .bytes = added);
    return daemon_ticket_seal_write(path, text, body + added);
}

// The daemon's thread, the peers' threads, and the rings between them.
//
// The daemon's thread alone reads and writes the state of the daemon. The accept and each peer's
// thread give it messages on one ticket ring of embedded_types behind its turnstiles. A sender takes a ticket, waits
// for the room of its place, grants the place and pushes its message. The daemon's thread pops the tickets in order,
// handles each message and releases its place. A message is a record of its peer, and a peer sends its next frame after
// the daemon's thread released the last.
//
// The daemon's thread gives each peer its frames on a ring of the peer, and the peer's thread pops them in order and
// writes them. The daemon's thread pushes where the ring has room, and keeps a notice that waits for the next room. It
// never waits on a peer.
//
// Every wait sleeps on one generation word. Each push, each release and each pop moves it, and wakes the threads that
// sleep on it.
//
// the internal header comes first, since it sets the macros of the system before any header

_Alignas(8) static const char s_daemon_reason_closed[] = "its connection closed";

// the places of the ring of the messages as a shift, also the max messages in flight
#define TESSERA_DAEMON_MESSAGES_SHIFT 10u

// The ring of the messages over its places, its turnstiles, zeros at rest, and the next ticket that a sender takes. The
// generation word that every wait sleeps on
static EmbedTicketRingSlot s_message_slots[1u << TESSERA_DAEMON_MESSAGES_SHIFT];
static EmbedTicketRing s_messages = {.mask = (1u << TESSERA_DAEMON_MESSAGES_SHIFT) - 1u, .slots = s_message_slots};
static EmbedTurnstiles s_message_turnstiles;
static embed_atomic_u32 s_message_ticket;
static embed_atomic_word s_daemon_wake;
// 0 until the system asks the daemon to stop, then 1 for the rest of its life
static embed_atomic_word s_daemon_stop;

// the generation word read, before a test that a sleep follows
static embed_atomic_word_value daemon_wake_read(void)
{
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_daemon_wake);
}

// the generation word moved, and each thread that sleeps on it woken
static void daemon_wake_all(void)
{
    (void)EMBED_CALL(embed_atomic_word_table.fetch_add, EmbedAtomicWordFetchAddCfg, .word = &s_daemon_wake,
                     .value = 1u);
    EMBED_CALL(embed_word_wake, EmbedWordWakeCfg, .word = &s_daemon_wake);
}

// A sleep while the generation word holds `seen`, for at max `nanoseconds`. The wait compares the word before it
// sleeps. A wake that lands first ends it at once
static void daemon_wake_waited(embed_atomic_word_value seen, embed_word nanoseconds)
{
    (void)EMBED_CALL(embed_word_wait, EmbedWordWaitCfg, .word = &s_daemon_wake, .old_value = seen,
                     .nanoseconds = nanoseconds);
}

// The message pushed on the ring of the daemon's thread under a ticket of the caller, and the ticket. The call waits
// while the place of the ticket holds the ticket of one lap before
static embed_u32 daemon_message_sent(TesseraMessage *message)
{
    const embed_u32 ticket = EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &s_message_ticket, 1u);
    for (;;)
    {
        const embed_atomic_word_value seen = daemon_wake_read();
        if (ticket_order_room(&s_messages, ticket))
        {
            break;
        }
        daemon_wake_waited(seen, EMBED_WAIT_INFINITE);
    }
    const embed_word stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the address of the message as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)message;
    embed_word found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_message_turnstiles, address,
                     &s_messages, stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_message_turnstiles, address,
                     &s_messages, stamp, message, &found);
    daemon_wake_all();
    return ticket;
}

static int daemon_write(const TesseraPeer *peer, const TesseraFrame *frame)
{
    unsigned char bytes[TESSERA_FRAME_BYTES];
    if (!tessera_frame_pack(frame, bytes))
    {
        return 0;
    }
    return tessera_peer_written(&peer->link, bytes, TESSERA_FRAME_BYTES);
}

// the thread of `peer` woken, which then writes the frames on its ring
static void daemon_peer_wake(const TesseraPeer *peer)
{
    tessera_peer_woken(&peer->link);
}

// The frame pushed on the ring of `peer` by the daemon's thread: 1, or 0 where the ring has no room. The frame goes
// into the record of its place, which the peer's thread reads until it releases the place
static int daemon_peer_frame_pushed(TesseraPeer *peer, const TesseraFrame *frame)
{
    const embed_u32 ticket = peer->out_ticket;
    if (!ticket_order_room(&peer->out, ticket))
    {
        return 0;
    }
    TesseraFrame *const retained = &peer->out_frames[ticket & (TESSERA_PEER_OUT_SLOTS - 1u)];
    *retained = *frame;
    const embed_word stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the address of the record as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)retained;
    embed_word found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &peer->out_turnstiles, address,
                     &peer->out, stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &peer->out_turnstiles, address,
                     &peer->out, stamp, retained, &found);
    peer->out_ticket = ticket + 1u;
    return 1;
}

static void daemon_peer_delivered(TesseraPeer *peer)
{
    // the growth goes before the decisive notice, as the peer reads them in that order
    int pushed = 0;
    if (peer->has_grew)
    {
        TesseraFrame grew;
        daemon_frame_start(&grew, peer->device, TESSERA_NOTICE_GREW, peer->identity);
        grew.signum = peer->signum;
        grew.bytes = peer->declared;
        grew.measured = peer->grew_to;
        if (daemon_peer_frame_pushed(peer, &grew))
        {
            peer->has_grew = 0;
            pushed = 1;
        }
    }
    if (!peer->has_grew && peer->has_decisive && daemon_peer_frame_pushed(peer, &peer->decisive))
    {
        peer->has_decisive = 0;
        pushed = 1;
    }
    if (pushed)
    {
        daemon_peer_wake(peer);
    }
}

// The thread of `peer` writes each frame on its ring in order and releases its place: 1, or 0 where a write failed
static int daemon_peer_written(TesseraPeer *peer)
{
    for (;;)
    {
        embed_word stamp = 0u;
        if (!ticket_order_pushed(&peer->out, peer->out_taken, &stamp))
        {
            return 1;
        }
        // Explicit cast carries the address of a local of this thread as the place that the passes enter at
        const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
        void *popped = EMBED_NULL;
        embed_word found = 0u;
        (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &peer->out_turnstiles, address,
                         &peer->out, stamp, &popped, &found);
        const int written = (popped == EMBED_NULL) || daemon_write(peer, (const TesseraFrame *)popped);
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &peer->out_turnstiles,
                         &peer->out, stamp, &found);
        peer->out_taken += 1u;
        // the daemon's thread pushes the notices that waited for the room
        daemon_wake_all();
        if (!written)
        {
            return 0;
        }
    }
}

// the arrival of `peer`, on the daemon's thread: the peer joins the list
static void daemon_peer_arrived(TesseraPeer *peer)
{
    peer->next = s_daemon.peers;
    s_daemon.peers = peer;
    s_daemon.peer_count += 1ULL;
}

// The end of `peer`, on the daemon's thread: its job dropped, the peer off the list, and its thread joined. The thread
// sent this message as its last act, and so the join waits only for its return
static void daemon_peer_gone(TesseraPeer *peer)
{
    const unsigned long long now = daemon_now();
    if (peer->identity != 0ULL)
    {
        daemon_job_dropped(peer, now, s_daemon_reason_closed);
    }
    TesseraPeer **link = &s_daemon.peers;
    while ((*link != EMBED_NULL) && (*link != peer))
    {
        link = &(*link)->next;
    }
    if (*link == peer)
    {
        *link = peer->next;
    }
    s_daemon.peer_count -= 1ULL;
    if ((s_daemon.peer_count == 0ULL) && (s_daemon.ledger.job_count == 0ULL))
    {
        tessera_ledger_idle(&s_daemon.ledger, now, s_daemon.ledger.idle_microseconds);
    }
    platform_worker_joined(&peer->worker);
    tessera_process_release(peer->process);
    tessera_peer_closed(&peer->link);
    platform_cell_released(peer, platform_place_g_program_owner);
}

// The message of the ticket `ticket` popped and handled on the daemon's thread, and its place released: 1, or 0 where
// no message waits under the ticket
static int daemon_message_received(embed_u32 ticket)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_messages, ticket, &stamp))
    {
        return 0;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = EMBED_NULL;
    embed_word found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_message_turnstiles, address, &s_messages,
                     stamp, &popped, &found);
    // Explicit cast reads the job of the place as the message that its sender pushed
    TesseraMessage *const message = (TesseraMessage *)popped;
    if (message != EMBED_NULL)
    {
        switch (message->type)
        {
        case TESSERA_MESSAGE_ARRIVED:
            daemon_peer_arrived(message->peer);
            break;
        case TESSERA_MESSAGE_FRAME:
            daemon_handle(message->peer, &message->frame);
            break;
        case TESSERA_MESSAGE_GONE:
            daemon_peer_gone(message->peer);
            break;
        default:
            break;
        }
    }
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_message_turnstiles,
                     &s_messages, stamp, &found);
    // the senders that wait for room, and the peer that waits for the release of its frame
    daemon_wake_all();
    return 1;
}

static void daemon_stop_asked(void)
{
    // a store and a wake, each of which a handler of a signal may make
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_daemon_stop, .value = 1u);
    daemon_wake_all();
}

static int daemon_stopping(void)
{
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_daemon_stop) != 0u;
}

// Whether a peer that holds no job has nothing left to read. No notice waits for it, and its thread wrote every frame
// that the daemon's thread pushed to it. A peer that released its job then holds its last answer
static int daemon_peer_settled(const TesseraPeer *peer)
{
    return (peer->identity == 0ULL) && (peer->lost_identity == 0ULL) && !peer->has_decisive && !peer->has_grew &&
           ((peer->out_ticket == 0u) || ticket_order_done(&peer->out, peer->out_ticket - 1u));
}

// A step of the stop. The first says how many jobs the daemon waits for. The daemon ends once it holds no job and
// each peer left has had its last answer. A peer that keeps its connection with no job does not hold the stop
static void daemon_stop_stepped(int *heard)
{
    if (!*heard)
    {
        *heard = 1;
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  tessera daemon: asked to stop, with jobs held: ");
        mmgr_line_decimal(&engine_note.line, s_daemon.ledger.job_count, 0u);
        mmgr_line_put(&engine_note.line, ". It admits no new job, and ends once they end");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    tessera_service_told(TESSERA_SERVICE_STOPPING, TESSERA_DAEMON_STOP_BEAT);
    int settled = (s_daemon.ledger.job_count == 0ULL);
    for (const TesseraPeer *peer = s_daemon.peers; settled && (peer != EMBED_NULL); peer = peer->next)
    {
        settled = daemon_peer_settled(peer);
    }
    if (settled)
    {
        daemon_ended();
    }
}

static void daemon_thread_run(void *unused)
{
    (void)unused;
    embed_u32 taken = 0u;
    int stop_heard = 0;
    // the daemon's life: the idle teardown in daemon_fired ends the process from inside this loop
    while (s_daemon.living)
    {
        const embed_atomic_word_value seen = daemon_wake_read();
        while (daemon_message_received(taken))
        {
            taken += 1u;
        }
        unsigned long long when = TESSERA_DAEMON_FOREVER;
        daemon_deadlines_fired(&when);
        for (TesseraPeer *peer = s_daemon.peers; peer != EMBED_NULL; peer = peer->next)
        {
            if (peer->has_grew || peer->has_decisive)
            {
                daemon_peer_delivered(peer);
            }
        }
        const unsigned long long now = daemon_now();
        if (daemon_stopping())
        {
            daemon_stop_stepped(&stop_heard);
            // the daemon looks at the stop again on each beat, and a service manager that waits hears from it
            when = (when > (now + TESSERA_DAEMON_STOP_BEAT)) ? (now + TESSERA_DAEMON_STOP_BEAT) : when;
        }
        if ((when != TESSERA_DAEMON_FOREVER) && (when <= now))
        {
            continue;
        }
        // Explicit cast carries the microseconds to the next event as nanoseconds, below the width of a word of 64 bits
        daemon_wake_waited(seen, (when == TESSERA_DAEMON_FOREVER) ? EMBED_WAIT_INFINITE
                                                                  : (embed_word)((when - now) * 1000ULL));
    }
}

// The frame in `bytes` sent to the daemon's thread. The record of the frame of `peer` is free once the daemon's thread
// released the frame before, whose ticket is in `*last` where `*sent` is 1
static void daemon_frame_arrived(TesseraPeer *peer, const unsigned char bytes[TESSERA_FRAME_BYTES], int *open,
                                 embed_u32 *last, int *sent)
{
    TesseraFrame frame;
    if (!tessera_frame_unpack(bytes, &frame))
    {
        *open = 0;
        return;
    }
    for (;;)
    {
        const embed_atomic_word_value seen = daemon_wake_read();
        if (!*sent || ticket_order_done(&s_messages, *last))
        {
            break;
        }
        daemon_wake_waited(seen, EMBED_WAIT_INFINITE);
    }
    peer->received.frame = frame;
    *last = daemon_message_sent(&peer->received);
    *sent = 1;
}

static void daemon_peer(void *argument)
{
    // Explicit cast reads the context that the start gave as the peer of this thread
    TesseraPeer *const peer = (TesseraPeer *)argument;
    unsigned char bytes[TESSERA_FRAME_BYTES];
    unsigned int got = 0u;
    int open = tessera_peer_reading_begun(&peer->link);
    embed_u32 last = 0u;
    int sent = 0;
    // The start read the user of the peer, except where the system names it only after a read. Windows lets the
    // daemon act as the pipe's client only after a read. The daemon's thread reads the user only for a frame, which
    // comes after
    int owned = !TESSERA_PEER_USER_AFTER_READ;
    while (open)
    {
        unsigned int moved = 0u;
        const TesseraPeerWait waited = tessera_peer_waited(&peer->link, bytes + got, TESSERA_FRAME_BYTES - got, &moved);
        if (waited == TESSERA_PEER_WOKEN)
        {
            open = daemon_peer_written(peer);
            continue;
        }
        if (waited != TESSERA_PEER_READ)
        {
            break;
        }
        got += moved;
        if (!owned && !daemon_peer_owned(peer))
        {
            break;
        }
        owned = 1;
        if (got == TESSERA_FRAME_BYTES)
        {
            got = 0u;
            daemon_frame_arrived(peer, bytes, &open, &last, &sent);
        }
    }
    tessera_peer_reading_ended(&peer->link);
    (void)daemon_message_sent(&peer->gone);
}

static int daemon_peer_start(TesseraPeer *peer, unsigned long long pid)
{
    peer->pid = pid;
    peer->process = tessera_process_open(pid);
    if (peer->process == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &peer->out, peer->out_slots, TESSERA_PEER_OUT_SHIFT);
    peer->arrived.type = TESSERA_MESSAGE_ARRIVED;
    peer->arrived.peer = peer;
    peer->received.type = TESSERA_MESSAGE_FRAME;
    peer->received.peer = peer;
    peer->gone.type = TESSERA_MESSAGE_GONE;
    peer->gone.peer = peer;
    (void)daemon_message_sent(&peer->arrived);
    // A peer whose thread did not start goes at once. The daemon's thread then ends it as it ends any peer, and so the
    // daemon holds the peer from here on
    if (!platform_worker_started(&peer->worker, daemon_peer, peer))
    {
        (void)daemon_message_sent(&peer->gone);
    }
    return 1;
}

static int daemon_arguments(int count, char **arguments, unsigned long long *idle, char *root)
{
    const char *end = EMBED_NULL;
    if ((count != 5) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = "--idle", .ci = EMBED_FALSE) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[3], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = "--state", .ci = EMBED_FALSE))
    {
        return 0;
    }
    // `never` keeps the daemon to the end of the process: a service that no socket starts again holds its idle so
    const int never = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = "never", .ci = EMBED_FALSE);
    *idle = never ? TESSERA_DAEMON_FOREVER
                  : EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = arguments[2], .end = &end, .base = 10);
    end = never ? (arguments[2] + 5) : end;
    // the daemon's own folder, which its service names: its lock, its history and its tickets
    VerbaLinea line = mmgr_line_over(root, ENGINE_PATH_CAPACITY);
    mmgr_line_put(&line, arguments[4]);
    return (end != arguments[2]) && (*end == '\0') && (arguments[4][0] != '\0') && (mmgr_line_finish(&line) != 0ULL);
}

static int daemon_error(void)
{
    // The connections that made the service manager start this daemon wait on its socket. The call closes each with no
    // answer. Its client gives an error, and the manager has none left to start the daemon again for
    tessera_serve_refused(&s_daemon.serve);
    return 1;
}

// Frames, admission, the handler and the deadlines. Each runs on the daemon's thread
// the internal header comes first, since it sets the macros of the system before any header

_Alignas(8) static const char s_daemon_precalc[] = "precalc saved\n";
_Alignas(8) static const char s_daemon_reason_grace[] = "reserved past its grace time over its signum's last peak";
_Alignas(8) static const char s_daemon_reason_ended[] = "its process ended";

static void daemon_frame_start(TesseraFrame *frame, const TesseraDaemonDevice *device, unsigned int type,
                               unsigned long long identity)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame, .bytes = EMBED_SIZEOF(*frame), .val = 0);
    frame->magic = TESSERA_MAGIC;
    frame->version = TESSERA_VERSION;
    frame->type = type;
    if (device != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = frame->device, .src = device->device, .bytes = TESSERA_DEVICE_BYTES);
        frame->luid = device->luid;
    }
    frame->identity = identity;
}

// the device of the system that `device` names, or EMBED_NULL where the daemon gates none of that name
static TesseraDaemonDevice *daemon_device_of(const unsigned char device[TESSERA_DEVICE_BYTES])
{
    for (unsigned int at = 0u; at < s_daemon.device_count; at += 1u)
    {
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_daemon.devices[at].device, .other = device,
                       .bytes = TESSERA_DEVICE_BYTES) == 0)
        {
            return &s_daemon.devices[at];
        }
    }
    return EMBED_NULL;
}

// the index of `device` in the ledger
static unsigned int daemon_device_index(const TesseraDaemonDevice *device)
{
    // the device points into the table, and its distance from the start is its index
    return (unsigned int)(device - s_daemon.devices);
}

// The peer's decisive notice. The delivery copies the frame into the peer's ring at once. This call therefore sets
// every field of the frame before the delivery
static void daemon_decided(TesseraPeer *peer, unsigned int type, unsigned long long identity, unsigned long long bytes,
                           unsigned long long measured, unsigned long long declared)
{
    daemon_frame_start(&peer->decisive, peer->device, type, identity);
    peer->decisive.signum = peer->signum;
    peer->decisive.bytes = bytes;
    peer->decisive.measured = measured;
    peer->decisive.declared = declared;
    peer->has_decisive = 1;
    daemon_peer_delivered(peer);
}

static void daemon_post(TesseraPeer *peer, unsigned int type, unsigned long long identity, unsigned long long bytes,
                        unsigned long long measured)
{
    daemon_decided(peer, type, identity, bytes, measured, 0ULL);
}

static TesseraPeer *daemon_peer_of(unsigned long long identity)
{
    for (TesseraPeer *peer = s_daemon.peers; peer != EMBED_NULL; peer = peer->next)
    {
        if ((identity != 0ULL) && (peer->identity == identity))
        {
            return peer;
        }
    }
    return EMBED_NULL;
}

static void daemon_devices_read(void)
{
    for (unsigned int index = 0u; index < s_daemon.device_count; index += 1u)
    {
        TesseraMeasure *const measure = s_daemon.devices[index].measure;
        unsigned long long capacity = 0ULL;
        unsigned long long in_use = 0ULL;
        if (!tessera_measure_device(measure, &capacity, &in_use))
        {
            continue;
        }
        // the jobs that run on the host's processors use them, as each reports. The desktop's own work runs on the
        // cores that the jobs do not get, and the ledger does not count it
        for (unsigned long long at = 0ULL; tessera_measure_host(measure) && (at < s_daemon.ledger.job_count);
             at += 1ULL)
        {
            const TesseraJob *const job = &s_daemon.ledger.jobs[at];
            in_use += ((job->state == TESSERA_JOB_RUNNING) && (job->request.device == index)) ? job->used : 0ULL;
        }
        tessera_ledger_device(&s_daemon.ledger, index, capacity, in_use);
    }
}

static void daemon_admit(unsigned long long now)
{
    daemon_devices_read();
    const unsigned long long start_limit = s_daemon.ledger.job_count;
    if (start_limit == 0ULL)
    {
        return;
    }
    TesseraEvent *const events = (TesseraEvent *)platform_cell_cleared(
        (unsigned long long)((embed_word)start_limit), (unsigned long long)(EMBED_SIZEOF(TesseraEvent)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (events == EMBED_NULL)
    {
        return;
    }
    const unsigned long long made = tessera_ledger_admit(&s_daemon.ledger, now, events, start_limit);
    for (unsigned long long at = 0ULL; at < made; at += 1ULL)
    {
        TesseraPeer *const peer = daemon_peer_of(events[at].identity);
        if ((peer != EMBED_NULL) && (events[at].type == TESSERA_EVENT_REFUSED))
        {
            // the ledger dropped the job, and its client errs with the bytes that it needs and the device's room
            daemon_post(peer, TESSERA_NOTICE_REFUSED, events[at].identity, events[at].bytes, events[at].measured);
            peer->identity = 0ULL;
            continue;
        }
        if (peer != EMBED_NULL)
        {
            // An admission gives the job its whole declaration as the daemon records it. That is the bytes that its
            // process allocated as it requested, and the bytes that it declared on top
            daemon_decided(peer, TESSERA_NOTICE_ADMITTED, events[at].identity, events[at].bytes, events[at].measured,
                           peer->located + peer->declared);
        }
    }
    platform_cell_released(events, (unsigned int)platform_place_g_engine_owner);
}

static void daemon_job_dropped(TesseraPeer *peer, unsigned long long now, const char *reason)
{
    const TesseraJob *const job = tessera_ledger_job(&s_daemon.ledger, peer->identity);
    if (job == EMBED_NULL)
    {
        return;
    }
    daemon_ticket_write(peer->identity, peer, job->peak, job->used, reason);
    tessera_ledger_release(&s_daemon.ledger, peer->identity, now, 0);
    peer->identity = 0ULL;
    daemon_admit(now);
}

static void daemon_handle(TesseraPeer *peer, const TesseraFrame *frame)
{
    const unsigned long long now = daemon_now();
    if (frame->type == TESSERA_REQUEST_SUBMIT)
    {
        // a job names a device of the system, whose LUID the first job on it reports and every later one repeats
        TesseraDaemonDevice *const device = daemon_device_of(frame->device);
        const int known = (device != EMBED_NULL) && (!device->luid_known || (frame->luid == device->luid));
        // once the system asks the daemon to stop, it admits no new job, and the job's client errs. A declaration of 0
        // is a job whose process already holds all that it needs
        const int acceptable = !daemon_stopping() && (peer->identity == 0ULL) && (peer->lost_identity == 0ULL) &&
                               known && (frame->sweep_microseconds != 0ULL);
        if (acceptable && !device->luid_known)
        {
            device->luid = frame->luid;
            device->luid_known = 1;
            tessera_measure_luid_set(device->measure, frame->luid);
        }
        peer->device = acceptable ? device : peer->device;
        TesseraJobRequest request;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
        request.signum = frame->signum;
        request.owner = peer->owner;
        request.declared = frame->declared;
        request.grace_microseconds = frame->grace_microseconds;
        request.sweep_microseconds = frame->sweep_microseconds;
        request.override_budget = frame->override_budget;
        request.device = acceptable ? daemon_device_index(device) : TESSERA_LEDGER_DEVICES;
        // The job that the submit's process runs inside, as tessera_run passes it down. The ledger lends that job's
        // room where it runs on the same device
        request.parent = acceptable ? frame->identity : 0ULL;
        // The bytes that the job's process already allocated as it requests. They hold its context and what it kept
        // from an earlier job. The daemon reads them by its pid, or takes its own report where it reads no pid
        if (acceptable && tessera_measure_reported(device->measure))
        {
            request.located = frame->measured;
        }
        else if (acceptable && !tessera_measure_process(device->measure, peer->pid, &request.located))
        {
            request.located = 0ULL;
        }
        unsigned long long identity = 0ULL;
        TesseraEvent event;
        if (!acceptable || !tessera_ledger_submit(&s_daemon.ledger, &request, now, &identity, &event))
        {
            daemon_post(peer, TESSERA_NOTICE_ERROR, 0ULL, frame->declared, 0ULL);
            return;
        }
        peer->identity = identity;
        peer->signum = frame->signum;
        peer->declared = frame->declared;
        peer->located = request.located;
        peer->grace_microseconds = frame->grace_microseconds;
        peer->sweep_microseconds = frame->sweep_microseconds;
        if (event.type == TESSERA_EVENT_OVER_BUDGET)
        {
            daemon_post(peer, TESSERA_NOTICE_OVER_BUDGET, identity, event.bytes, event.measured);
        }
        daemon_admit(now);
        return;
    }
    if ((frame->type == TESSERA_REQUEST_OVERRIDE) && (frame->identity == peer->identity) &&
        tessera_ledger_override(&s_daemon.ledger, peer->identity, now))
    {
        daemon_admit(now);
        return;
    }
    if ((frame->type == TESSERA_REQUEST_RELEASE) && (frame->identity == peer->identity) && (peer->identity != 0ULL))
    {
        const TesseraJob *const job = tessera_ledger_job(&s_daemon.ledger, peer->identity);
        const unsigned long long reservation = (job != EMBED_NULL) ? job->reservation : 0ULL;
        const unsigned long long peak = (job != EMBED_NULL) ? job->peak : 0ULL;
        if ((job != EMBED_NULL) && tessera_ledger_release(&s_daemon.ledger, peer->identity, now, 1))
        {
            (void)daemon_history_save();
            daemon_post(peer, TESSERA_NOTICE_RELEASED, peer->identity, reservation, peak);
            peer->identity = 0ULL;
            daemon_admit(now);
            return;
        }
    }
    if (frame->type == TESSERA_REQUEST_MEASURED)
    {
        // a process's own report is its measure only where the daemon reads no pid; it gets no answer
        TesseraEvent grew;
        if ((peer->device != EMBED_NULL) && tessera_measure_reported(peer->device->measure) &&
            (frame->identity == peer->identity) && (peer->identity != 0ULL) &&
            tessera_ledger_measure(&s_daemon.ledger, peer->identity, frame->measured, &grew) &&
            (grew.type == TESSERA_EVENT_GREW))
        {
            peer->grew_to = grew.measured;
            peer->has_grew = 1;
            daemon_peer_delivered(peer);
        }
        daemon_admit(now);
        return;
    }
    if ((frame->type == TESSERA_REQUEST_PRECALC_SAVED) && (peer->lost_identity != 0ULL) &&
        daemon_ticket_note(peer->lost_identity, peer, s_daemon_precalc))
    {
        daemon_post(peer, TESSERA_NOTICE_RELEASED, peer->lost_identity, 0ULL, 0ULL);
        peer->lost_identity = 0ULL;
        return;
    }
    daemon_post(peer, TESSERA_NOTICE_ERROR, frame->identity, 0ULL, 0ULL);
}

static void daemon_ended(void)
{
    (void)daemon_history_save();
    tessera_serve_closed(&s_daemon.serve);
    tessera_service_told(TESSERA_SERVICE_STOPPED, 0ULL);
    platform_process_ended(0);
}

static void daemon_fired(const TesseraEvent *event, unsigned long long now)
{
    if (event->type == TESSERA_EVENT_IDLE)
    {
        if (s_daemon.peer_count == 0ULL)
        {
            daemon_ended();
        }
        return;
    }
    TesseraPeer *const peer = daemon_peer_of(event->identity);
    if (peer == EMBED_NULL)
    {
        return;
    }
    if (event->type == TESSERA_EVENT_LOST)
    {
        const TesseraHistory *const previous = tessera_ledger_history(&s_daemon.ledger, &peer->owner, &peer->signum);
        const unsigned long long last_peak = (previous != EMBED_NULL) ? previous->peak : 0ULL;
        daemon_ticket_write(peer->identity, peer, last_peak, 0ULL, s_daemon_reason_grace);
        daemon_post(peer, TESSERA_NOTICE_LOST, peer->identity, peer->declared, last_peak);
        peer->lost_identity = peer->identity;
        peer->identity = 0ULL;
        daemon_admit(now);
        return;
    }
    if (event->type == TESSERA_EVENT_SWEEP)
    {
        if (!tessera_process_lives(peer->process))
        {
            daemon_job_dropped(peer, now, s_daemon_reason_ended);
            return;
        }
        unsigned long long used = 0ULL;
        TesseraEvent grew;
        if ((peer->device != EMBED_NULL) && tessera_measure_process(peer->device->measure, peer->pid, &used) &&
            tessera_ledger_measure(&s_daemon.ledger, peer->identity, used, &grew) && (grew.type == TESSERA_EVENT_GREW))
        {
            peer->grew_to = grew.measured;
            peer->has_grew = 1;
            daemon_peer_delivered(peer);
        }
        daemon_admit(now);
    }
}

static void daemon_deadlines_fired(unsigned long long *when)
{
    const unsigned long long now = daemon_now();
    TesseraEvent event;
    while (tessera_ledger_fire(&s_daemon.ledger, now, &event))
    {
        daemon_fired(&event, now);
    }
    TesseraDeadline root;
    *when = tessera_ledger_next(&s_daemon.ledger, &root) ? root.when : TESSERA_DAEMON_FOREVER;
}
