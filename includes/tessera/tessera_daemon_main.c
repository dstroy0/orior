// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_daemon_main.c: the daemon's arguments and main
#include "tessera_daemon_internal.h"

#include "../error_frame/error_note.h"
#include "../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the daemon itself, run by hand, or by the service's main on Windows
static int daemon_run(int count, char **arguments);

_Alignas(8) static const char s_daemon_lock_file[] = "daemon.lock";
_Alignas(8) static const
    char s_daemon_usage[] = "  tessera daemon: [--service] --idle <microseconds|never> --state <folder>\n";
_Alignas(8) static const char s_daemon_no_state[] = "  tessera daemon: no state directory could be made\n";
_Alignas(8) static const char s_daemon_gpu_unmeasured[] = "  tessera daemon: this GPU could not be measured, and is not "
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const ObsignatioSealRequest seal = {named, TESSERA_PEER_USER_TAG + bytes, owner->bytes, &error};
    return obsignatio_seal(&seal) == 0L;
}

int daemon_peer_owned(TesseraPeer *peer)
{
    char tag[TESSERA_PEER_USER_TAG];
    unsigned char name[TESSERA_PEER_USER_BYTES];
    unsigned int bytes = 0u;
    return tessera_peer_user(&peer->link, tag, name, &bytes) && daemon_peer_owner(&peer->owner, tag, name, bytes);
}

// the text `text` written to the terminal
static void daemon_said(const char *text)
{
    platform_terminal_write(1, text,
                            (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text,
                                                           .cap = PLATFORM_TEXT_TO_TERMINATOR));
}

// the note `text`, then the daemon's endpoint
static void daemon_endpoint_noted(const char *text)
{
    EngineNote engine_note;
    engine_note_begun(&engine_note);
    mmgr_line_put(&engine_note.line, text);
    mmgr_line_put(&engine_note.line, g_daemon.endpoint);
    mmgr_line_ch(&engine_note.line, '\n');
    engine_note_written(&engine_note);
}

// The devices of the system opened at their index in the ledger: the host's processors at index 0, then every GPU that
// NVML lists. The call notes a GPU whose memory does not measure and leaves it out. 0 where the host's cores do not
// read
static int daemon_devices_open(void)
{
    TesseraDaemonDevice *const host = &g_daemon.devices[0];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = host, .bytes = sizeof(*host), .val = 0);
    host->luid_known = 1;
    host->measure = tessera_measure_open(host->device, 0ULL);
    if (host->measure == NULL)
    {
        return 0;
    }
    g_daemon.device_count = 1u;
    unsigned char listed[TESSERA_LEDGER_DEVICES - 1u][TESSERA_DEVICE_BYTES];
    const unsigned int gpus = tessera_measure_devices(listed, TESSERA_LEDGER_DEVICES - 1u);
    for (unsigned int at = 0u; at < gpus; at += 1u)
    {
        TesseraDaemonDevice *const gpu = &g_daemon.devices[g_daemon.device_count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = gpu, .bytes = sizeof(*gpu), .val = 0);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = gpu->device, .src = listed[at], .bytes = TESSERA_DEVICE_BYTES);
        gpu->measure = tessera_measure_open(gpu->device, 0ULL);
        if (gpu->measure == NULL)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, s_daemon_gpu_unmeasured);
            tessera_bytes_hex(&engine_note.line, gpu->device, TESSERA_DEVICE_BYTES);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
            continue;
        }
        g_daemon.device_count += 1u;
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
    g_daemon.serve.frame_bytes = TESSERA_FRAME_BYTES;
    const TesseraServeOpen opened = tessera_serve_opened(&g_daemon.serve, g_daemon.endpoint, located ? lock_path : NULL);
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
    tessera_serve_handed(&g_daemon.serve);
    unsigned long long idle = 0ULL;
    if (!daemon_arguments(count, arguments, &idle, g_daemon.root))
    {
        daemon_said(s_daemon_usage);
        return 2;
    }
    if (!platform_folders_made(g_daemon.root, TESSERA_DAEMON_FOLDER_MODE) ||
        !tessera_path_endpoint(g_daemon.endpoint, ENGINE_PATH_CAPACITY))
    {
        daemon_said(s_daemon_no_state);
        return daemon_error();
    }
    // the daemon reads its history before the endpoint exists: no client reaches a daemon that then errors on it
    if (!tessera_ledger_open(&g_daemon.ledger, &g_daemon.ledger_room))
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
    g_daemon.ledger.next_identity = daemon_wall();
    if (!daemon_history_load() || !tessera_ledger_idle(&g_daemon.ledger, daemon_now(), idle))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera daemon: the history in ");
            mmgr_line_put(&engine_note.line, g_daemon.root);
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
    g_daemon.living = 1;
    // the daemon's thread lasts as long as the process, and no call joins it
    static PlatformWorker s_daemon_thread;
    if (!platform_worker_started(&s_daemon_thread, daemon_thread_run, NULL))
    {
        return 1;
    }
    tessera_service_told(TESSERA_SERVICE_RUNNING, 0ULL);
    for (;;)
    {
        TesseraPeerLink link;
        unsigned long long pid = 0ULL;
        const TesseraAccept accepted = tessera_serve_accepted(&g_daemon.serve, &link, &pid);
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
            daemon_stopping() ? NULL
                              : (TesseraPeer *)platform_cell_cleared(1u, sizeof(TesseraPeer),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_PERSISTENT);
        if (peer != NULL)
        {
            peer->link = link;
        }
        // The user of the peer comes from the system as the peer connects. Windows names it only after the daemon
        // reads data from the pipe, and the peer's thread reads it then
        const int named = (peer != NULL) && (TESSERA_PEER_USER_AFTER_READ || daemon_peer_owned(peer));
        if (!named || !daemon_peer_start(peer, pid))
        {
            tessera_peer_closed(&link);
            platform_cell_released(peer, platform_place_g_program_owner);
        }
    }
}
