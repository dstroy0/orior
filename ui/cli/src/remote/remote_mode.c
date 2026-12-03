// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_mode.c: the near end of the remote mode. Its thread alone steps the ssh, the link and the programs. Every
// other thread gives the link a message on the outbound ring. It joins the far host again where a connection ends
// (remote_mode.h)
#include "remote_mode.h"
#include "remote_programs.h"
#include "remote_tree.h"
#include "remote_symbols.h"
#include "remote_views.h"

// The mode: whether it runs, what it joins, its link, its ssh, the moment of its next join, and its thread. The
// mode's thread alone reads and writes the link and the ssh while it runs
static struct
{
    embed_atomic_u32 running;
    char host[256];
    char user[64];
    char command[512];
    unsigned long long rekey_bytes;
    CliRemoteLink link;
    CliRemoteSsh ssh;
    int joined;
    unsigned long long retry_ms;
    PlatformWorker worker;
    char key_path[CLI_PATH_MAX_LEN];
    char known_path[CLI_PATH_MAX_LEN];
} s_mode;

// the state of the link as the mode's thread read it at the end of its last turn, which other threads read
static embed_atomic_u32 s_link_state;

// the places of the outbound ring as a shift, also the max messages in flight
#define MODE_OUT_SHIFT 10u

// The messages that wait for the link: a ticket ring of embedded_types over its places, behind its turnstiles. A
// thread of any part pushes each message's cell under the next ticket, and the mode's thread pops them in order. The
// wake moves at each pop. The mode's thread alone reads and writes the next ticket that it pops, and the message that
// waits for the link's room
static EmbedTicketRingSlot s_out_slots[1u << MODE_OUT_SHIFT];
static EmbedTicketRing s_out = {.mask = (1u << MODE_OUT_SHIFT) - 1u, .slots = s_out_slots};
static EmbedTurnstiles s_out_turnstiles;
static embed_atomic_u32 s_out_ticket;
static embed_u32 s_out_taken;
static CliWake s_out_wake = CLI_WAKE_INIT;
static const CarcerMovableEntry *s_out_waiting;

// the wake that the mode's thread rests on: a push of a message and the end of the mode move it
static CliWake s_mode_wake = CLI_WAKE_INIT;

// One message's cell: its channel and its bytes, then the bytes
typedef struct
{
    unsigned long long channel;
    unsigned long long size;
} ModeOutHead;

unsigned int cli_remote_mode_sent(unsigned int channel, const unsigned char *bytes, unsigned long long size,
                                  VerbaLinea *err_msg)
{
    if (EMBED_ATOMIC_LOAD(&s_mode.running) == 0u)
    {
        mmgr_line_put(err_msg, "the remote mode does not run");
        return CLI_REMOTE_REFUSED;
    }
    const ModeOutHead head = {channel, size};
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(sizeof(head) + ((size != 0ULL) ? size : 1ULL), g_cli_remote_owner);
    const int written =
        (cell != NULL) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &head, .bytes = sizeof(head)}) &&
        ((size == 0ULL) || g_platform_guard->movable_buf_write(
                               &(CarcerMovableCfg){.cell = cell, .offset = sizeof(head), .src = bytes, .bytes = size}));
    if (!written)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_cli_remote_owner);
        mmgr_line_put(err_msg, "not enough memory for a message to the remote host");
        return CLI_REMOTE_REFUSED;
    }
    // the sender waits while the place of its ticket holds the ticket of one lap before
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_out_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_out_wake);
        if (cli_ticket_room(&s_out, ticket))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_out_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, cli_ticket_epoch(), ticket);
    // Explicit cast carries the token of the cell as the place that the passes enter at, and as the job of the place
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)cell;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_out_turnstiles, address, &s_out,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_out_turnstiles, address, &s_out,
                     stamp, (void *)(embed_word)cell, &found);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_mode_wake);
    return CLI_REMOTE_QUEUED;
}

// The cell of the next message on the outbound ring, popped and its place released, on the mode's thread. The cell,
// or NULL where no message waits. The caller gives the cell back
static const CarcerMovableEntry *mode_out_taken(void)
{
    embed_word stamp = 0u;
    if (!cli_ticket_pushed(&s_out, s_out_taken, &stamp))
    {
        return NULL;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_out_turnstiles, address, &s_out, stamp,
                     &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_out_turnstiles, &s_out,
                     stamp, &found);
    s_out_taken += 1u;
    // the sender that waits for the room of its place
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_out_wake);
    // Explicit cast reads the job of the place as the token of the cell that the sender pushed
    return (const CarcerMovableEntry *)popped;
}

// Each message that waits sent into the link in its order, on the mode's thread, until the link is busy. The message
// that finds it busy waits as the next one. The programs learn of each of their messages that went. 1 where one went
static int mode_out_step(void)
{
    int worked = 0;
    for (;;)
    {
        const CarcerMovableEntry *const cell = (s_out_waiting != NULL) ? s_out_waiting : mode_out_taken();
        s_out_waiting = NULL;
        if (cell == NULL)
        {
            return worked;
        }
        ModeOutHead head = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
        unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(
            (head.size != 0ULL) ? head.size : 1ULL, g_cli_remote_owner);
        if (bytes == NULL)
        {
            s_out_waiting = cell;
            return worked;
        }
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = sizeof(head), .dst = bytes, .bytes = head.size});
        char why[128];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        // a channel of the link, below what an unsigned int counts
        const unsigned int channel = (unsigned int)head.channel;
        const unsigned int answer = EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = &s_mode.link, .channel = channel,
                                               .bytes = bytes, .size = head.size, .err_msg = &err_msg);
        if ((answer != CLI_REMOTE_BUSY) && (channel == CLI_REMOTE_PROGRAMS))
        {
            cli_remote_programs_went(bytes, head.size);
        }
        g_platform_guard->persistent_buf_release(bytes, g_cli_remote_owner);
        if (answer == CLI_REMOTE_BUSY)
        {
            s_out_waiting = cell;
            return worked;
        }
        (void)g_platform_guard->movable_buf_release(cell, g_cli_remote_owner);
        worked = 1;
    }
}

// every message that waits for the link given back unsent, on the mode's thread or once it ended
static void mode_out_dropped(void)
{
    (void)g_platform_guard->movable_buf_release(s_out_waiting, g_cli_remote_owner);
    s_out_waiting = NULL;
    for (const CarcerMovableEntry *cell = mode_out_taken(); cell != NULL; cell = mode_out_taken())
    {
        (void)g_platform_guard->movable_buf_release(cell, g_cli_remote_owner);
    }
}

// A body of the link that came: the programs, the tree, the views and the symbols each take their own. A new session
// ends the programs before it, and the near end asks for the tree again
static void mode_recv(void *context, unsigned int channel, const unsigned char *bytes, unsigned long long size)
{
    (void)context;
    if (channel == CLI_REMOTE_PROGRAMS)
    {
        cli_remote_programs_taken(bytes, size);
    }
    else if (channel == CLI_REMOTE_TREE)
    {
        cli_remote_tree_taken(bytes, size);
    }
    else if (channel == CLI_REMOTE_VIEWS)
    {
        cli_remote_views_taken(bytes, size);
    }
    else if (channel == CLI_REMOTE_SYMBOLS)
    {
        cli_remote_symbols_taken(bytes, size);
    }
    else if (channel == CLI_REMOTE_FRESH)
    {
        cli_remote_programs_fresh();
        (void)cli_remote_tree_asked(&s_mode.link);
    }
}

// a new ssh to the far host begun and its channel given to the link: 1, or 0 where it could not begin
static int mode_joined(unsigned long long now_ms)
{
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_remote_ssh.begun, CliRemoteSshCfg, .ssh = &s_mode.ssh, .host = s_mode.host, .port = 22u,
                    .user = s_mode.user, .command = s_mode.command, .rekey_bytes = s_mode.rekey_bytes,
                    .key_path = s_mode.key_path, .known_hosts_path = s_mode.known_path, .now_ms = now_ms,
                    .err_msg = &err_msg))
    {
        return 0;
    }
    CliRemoteTransport transport;
    EMBED_CALL(cli_remote_ssh.transport, CliRemoteSshCfg, .ssh = &s_mode.ssh, .transport_out = &transport);
    EMBED_CALL(cli_remote.attached, CliRemoteCfg, .link = &s_mode.link, .transport = &transport, .now_ms = now_ms);
    return 1;
}

// One turn of the mode's thread: a join where none holds the link, then the messages that wait, then a step of each
// part. 1 where it did work, and 0 where the mode ends
static int mode_turn(int *worked)
{
    const unsigned long long now_ms = cli_clock_milliseconds();
    const unsigned int ssh_state = s_mode.ssh.state;
    if (s_mode.joined && ((ssh_state == CLI_SSH_FAILED) || (ssh_state == CLI_SSH_ENDED) || !s_mode.link.attached))
    {
        EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &s_mode.ssh);
        EMBED_CALL(cli_remote.detached, CliRemoteCfg, .link = &s_mode.link, .now_ms = now_ms);
        s_mode.joined = 0;
        s_mode.retry_ms = now_ms + CLI_REMOTE_MODE_RETRY_MS;
    }
    if (!s_mode.joined && (now_ms >= s_mode.retry_ms))
    {
        s_mode.joined = mode_joined(now_ms);
        s_mode.retry_ms = now_ms + CLI_REMOTE_MODE_RETRY_MS;
    }
    *worked = 0;
    if (s_mode.joined)
    {
        *worked = EMBED_CALL(cli_remote_ssh.step, CliRemoteSshCfg, .ssh = &s_mode.ssh, .now_ms = now_ms);
    }
    *worked = mode_out_step() || *worked;
    *worked = EMBED_CALL(cli_remote.step, CliRemoteCfg, .link = &s_mode.link, .now_ms = now_ms) || *worked;
    *worked = cli_remote_programs_step() || *worked;
    // the asks that wait read the state of the link again as it moves
    if (EMBED_ATOMIC_EXCHANGE_32(&s_link_state, s_mode.link.state) != s_mode.link.state)
    {
        cli_remote_symbols_woken();
    }
    return EMBED_ATOMIC_LOAD(&s_mode.running) != 0u;
}

// The thread of the mode: a turn, then a rest where no work waited, until the mode ends. A push of a message or the end
// of the mode ends the rest. The rest also ends at CLI_REMOTE_MODE_REST_MS, as the turn reads the link's socket
static void mode_thread(void *context)
{
    (void)context;
    int going = 1;
    while (going)
    {
        int worked = 0;
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_mode_wake);
        going = mode_turn(&worked);
        if (going && !worked)
        {
            (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &s_mode_wake, .seen = seen,
                             .milliseconds_u64 = CLI_REMOTE_MODE_REST_MS);
        }
    }
}

int cli_remote_mode_begun(const CliRemoteModeCfg *args)
{
    if (EMBED_ATOMIC_LOAD(&s_mode.running) != 0u)
    {
        mmgr_line_put(args->err_msg, "the remote mode runs already");
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = &s_mode, .val = 0, .bytes = sizeof(s_mode)});
    // a message that a sender pushed as the mode before this one ended goes back unsent
    mode_out_dropped();
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_mode.host, .src = args->host, .cap = sizeof(s_mode.host)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_mode.user, .src = args->user, .cap = sizeof(s_mode.user)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_mode.command, .src = args->command, .cap = sizeof(s_mode.command)});
    s_mode.rekey_bytes = args->rekey_bytes;
    if (!EMBED_CALL(cli_remote_ssh.paths, CliRemoteSshCfg, .key_path_out = s_mode.key_path,
                    .known_hosts_path_out = s_mode.known_path))
    {
        mmgr_line_put(args->err_msg, "the system has no home folder for the ssh key of the user");
        return 0;
    }
    char name[CLI_NAME_MAX_LEN];
    VerbaLinea named = {name, sizeof(name), 0ULL};
    mmgr_line_put(&named, s_mode.user);
    mmgr_line_ch(&named, '@');
    mmgr_line_put(&named, s_mode.host);
    (void)mmgr_line_finish(&named);
    if (!EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_mode.link, .name = name, .far = 0, .recv = mode_recv,
                    .context = NULL, .err_msg = args->err_msg))
    {
        return 0;
    }
    char why[512];
    VerbaLinea first = {why, sizeof(why), 0ULL};
    // the first join reports why it failed, and the thread tries again after it
    if (!EMBED_CALL(cli_remote_ssh.begun, CliRemoteSshCfg, .ssh = &s_mode.ssh, .host = s_mode.host, .port = 22u,
                    .user = s_mode.user, .command = s_mode.command, .rekey_bytes = s_mode.rekey_bytes,
                    .key_path = s_mode.key_path, .known_hosts_path = s_mode.known_path,
                    .now_ms = cli_clock_milliseconds(), .err_msg = &first))
    {
        (void)mmgr_line_finish(&first);
        mmgr_line_put(args->err_msg, why);
        EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_mode.link);
        return 0;
    }
    CliRemoteTransport transport;
    EMBED_CALL(cli_remote_ssh.transport, CliRemoteSshCfg, .ssh = &s_mode.ssh, .transport_out = &transport);
    EMBED_CALL(cli_remote.attached, CliRemoteCfg, .link = &s_mode.link, .transport = &transport,
               .now_ms = cli_clock_milliseconds());
    s_mode.joined = 1;
    EMBED_ATOMIC_STORE(&s_link_state, s_mode.link.state);
    EMBED_ATOMIC_STORE(&s_mode.running, 1u);
    // the ask for the far tree waits in the link until the far host takes it
    (void)cli_remote_tree_asked(&s_mode.link);
    EMBED_CALL(cli_remote_programs_linked, CliRemoteProgramsCfg, .link = &s_mode.link);
    if (!platform_worker_started(&s_mode.worker, mode_thread, NULL))
    {
        EMBED_ATOMIC_STORE(&s_mode.running, 0u);
        EMBED_CALL(cli_remote_programs_linked, CliRemoteProgramsCfg, .link = NULL);
        EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &s_mode.ssh);
        EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_mode.link);
        mmgr_line_put(args->err_msg, "the thread of the remote mode did not start");
        return 0;
    }
    return 1;
}

void cli_remote_mode_ended(void)
{
    if (EMBED_ATOMIC_LOAD(&s_mode.running) == 0u)
    {
        return;
    }
    // the mode ends at the end of the turn under way, and every part ends once the mode's thread ended
    EMBED_ATOMIC_STORE(&s_mode.running, 0u);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_mode_wake);
    platform_worker_joined(&s_mode.worker);
    EMBED_CALL(cli_remote_programs_linked, CliRemoteProgramsCfg, .link = NULL);
    mode_out_dropped();
    cli_remote_programs_fresh();
    cli_remote_tree_ended();
    cli_remote_views_ended();
    cli_remote_symbols_ended();
    EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &s_mode.ssh);
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_mode.link);
}

unsigned int cli_remote_mode_state(void)
{
    return (EMBED_ATOMIC_LOAD(&s_mode.running) != 0u) ? EMBED_ATOMIC_LOAD(&s_link_state) : CLI_REMOTE_NONE;
}
