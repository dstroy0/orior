// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_mode.c: the near end of the remote mode. Its thread alone steps the ssh or the way's program, the link and the
// programs. Every other thread gives the link a message on the outbound ring. It joins the far host again where a
// connection ends (remote_mode.h)
#include "remote_mode.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/messages/messages.h"
#include "../comms/link.h"
#include "remote_programs.h"
#include "remote_symbols.h"
#include "remote_tree.h"
#include "remote_views.h"

// The mode: whether it runs, what it joins and the way it joins it, its link, and its ssh. Over docker, wsl or this
// machine, the program of the way carries the link on its pipes, and `piped_ended` is 1 once a pipe ended. Then the
// moment of its next join, its thread, and whether that thread lives. The mode's thread alone reads and writes the
// link, the ssh and the program while it runs
static struct
{
    embed_atomic_u32 running;
    embed_atomic_u32 thread_live;
    unsigned int way;
    char host[PATH_MAX_LEN];
    char user[64];
    char command[512];
    char program[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    unsigned long long rekey_bytes;
    CliRemoteLink link;
    CliRemoteSsh ssh;
    PlatformProgram piped;
    int piped_ended;
    int joined;
    unsigned long long retry_ms;
    Thread thread;
    char key_path[PATH_MAX_LEN];
    char known_path[PATH_MAX_LEN];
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
static Wake s_out_wake = WAKE_INIT;
static const CarcerMovableEntry *s_out_waiting;

// the wake that the mode's thread rests on: a push of a message and the end of the mode move it. The end of the mode's
// thread moves it too, for the wait of cli_remote_mode_ended
static Wake s_mode_wake = WAKE_INIT;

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
        mmgr_line_put(err_msg, command_line_message("remote-mode.remote-mode-does-not"));
        return CLI_REMOTE_REFUSED;
    }
    const ModeOutHead head = {channel, size};
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(head) + ((size != 0ULL) ? size : 1ULL), g_remote_owner);
    // The writes land in this call's cell, sized to both. MMgr refuses a write only past a cell's end or on a free
    // entry, and neither write fails. The coverage report drops their tests
    const int written =
        (cell != EMBED_NULL) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell,
                                .offset = 0ULL,
                                .src = &head,
                                .bytes = EMBED_SIZEOF(head)}) && // GCOVR_EXCL_BR_WITHOUT_HIT: 2/4
        ((size == 0ULL) || g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                               .cell = cell, .offset = EMBED_SIZEOF(head), .src = bytes, .bytes = size}));
    if (!written)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_remote_owner);
        mmgr_line_put(err_msg, command_line_message("remote-mode.not-enough-memory-message"));
        return CLI_REMOTE_REFUSED;
    }
    // the sender waits while the place of its ticket holds the ticket of one lap before
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_out_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_out_wake);
        if (ticket_order_room(&s_out, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_out_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the token of the cell as the place that the passes enter at, and as the job of the place
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)cell;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_out_turnstiles, address, &s_out,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_out_turnstiles, address, &s_out, stamp,
                     (void *)(embed_word)cell, &found);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_mode_wake);
    return CLI_REMOTE_QUEUED;
}

// The cell of the next message on the outbound ring, popped and its place released, on the mode's thread. The cell,
// or EMBED_NULL where no message waits. The caller gives the cell back
static const CarcerMovableEntry *mode_out_taken(void)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_out, s_out_taken, &stamp))
    {
        return EMBED_NULL;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = EMBED_NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_out_turnstiles, address, &s_out, stamp,
                     &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_out_turnstiles, &s_out, stamp,
                     &found);
    s_out_taken += 1u;
    // the sender that waits for the room of its place
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_out_wake);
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
        const CarcerMovableEntry *const cell = (s_out_waiting != EMBED_NULL) ? s_out_waiting : mode_out_taken();
        s_out_waiting = EMBED_NULL;
        if (cell == EMBED_NULL)
        {
            return worked;
        }
        ModeOutHead head = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
        unsigned char *const bytes =
            g_platform_guard->temporary_buf_alloc((head.size != 0ULL) ? head.size : 1ULL, g_remote_owner);
        if (bytes == EMBED_NULL)
        {
            s_out_waiting = cell;
            return worked;
        }
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = EMBED_SIZEOF(head), .dst = bytes, .bytes = head.size});
        char why[128];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        // a channel of the link, below what an unsigned int counts
        const unsigned int channel = (unsigned int)head.channel;
        const unsigned int answer = EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = &s_mode.link, .channel = channel,
                                               .bytes = bytes, .size = head.size, .err_msg = &err_msg);
        if ((answer != CLI_REMOTE_BUSY) && (channel == CLI_REMOTE_PROGRAMS))
        {
            cli_remote_programs_went(bytes, head.size);
        }
        g_platform_guard->buf_release(bytes, g_remote_owner);
        if (answer == CLI_REMOTE_BUSY)
        {
            s_out_waiting = cell;
            return worked;
        }
        (void)g_platform_guard->movable_buf_release(cell, g_remote_owner);
        worked = 1;
    }
}

// every message that waits for the link given back unsent, on the mode's thread or once it ended
static void mode_out_dropped(void)
{
    (void)g_platform_guard->movable_buf_release(s_out_waiting, g_remote_owner);
    s_out_waiting = EMBED_NULL;
    for (const CarcerMovableEntry *cell = mode_out_taken(); cell != EMBED_NULL; cell = mode_out_taken())
    {
        (void)g_platform_guard->movable_buf_release(cell, g_remote_owner);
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

// `size` bytes of `bytes` offered to the input of the way's program: the count that it took, 0 where its pipe is full,
// or -1 where it ended
static long long mode_piped_write(void *context, const unsigned char *bytes, unsigned long long size)
{
    (void)context;
    const long long put = platform_pipe_offered(s_mode.piped.in, bytes, size);
    s_mode.piped_ended = s_mode.piped_ended || (put < 0LL);
    return put;
}

// At most `capacity` bytes that wait in the output of the way's program read into `bytes`: their count, 0 where none
// waits, or -1 where it ended
static long long mode_piped_read(void *context, unsigned char *bytes, unsigned long long capacity)
{
    (void)context;
    int ended = 0;
    const unsigned long long got = platform_program_read_ready(s_mode.piped.out, bytes, capacity, &ended);
    if ((got == 0ULL) && ended)
    {
        s_mode.piped_ended = 1;
        return -1LL;
    }
    // a count of at most `capacity`, which the piece of a step keeps far below the top of a long long
    return (long long)got;
}

// The program of the way that carries the link ended and let go, where one runs. It gets a moment to end on its own as
// its input closes, and its tree ends after that
static void mode_piped_ended(void)
{
    if (s_mode.piped.process == 0ULL)
    {
        return;
    }
    platform_program_input_closed(&s_mode.piped);
    if (!platform_program_ended_within(&s_mode.piped, 100000ULL))
    {
        (void)platform_program_tree_stopped(&s_mode.piped, 100000ULL, 1u);
    }
    (void)platform_program_waited(&s_mode.piped);
    platform_program_closed(&s_mode.piped);
    memor.set(&(MemoriaCfg){.dst = &s_mode.piped, .val = 0, .bytes = EMBED_SIZEOF(s_mode.piped)});
}

// It begins the way of the mode at `now_ms`. That is an ssh to the far host, or the program of docker or wsl that runs
// the far imp. On this machine it is the far imp itself. The link then takes its stream. It gives 1, or 0 and why
// where it could not begin
static int mode_way_begun(unsigned long long now_ms, VerbaLinea *err_msg)
{
    CliRemoteTransport transport;
    if (s_mode.way == CLI_LINK_SSH)
    {
        if (!EMBED_CALL(cli_remote_ssh.begun, CliRemoteSshCfg, .ssh = &s_mode.ssh, .host = s_mode.host, .port = 22u,
                        .user = s_mode.user, .command = s_mode.command, .rekey_bytes = s_mode.rekey_bytes,
                        .key_path = s_mode.key_path, .known_hosts_path = s_mode.known_path, .now_ms = now_ms,
                        .err_msg = err_msg))
        {
            return 0;
        }
        EMBED_CALL(cli_remote_ssh.transport, CliRemoteSshCfg, .ssh = &s_mode.ssh, .transport_out = &transport);
    }
    else
    {
        // The words of the way's program take a cell of the call, and the call gives it back once the program starts.
        // Its errors go to nothing, as no reader drains them
        Words *const words = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*words), g_remote_owner);
        if (words == EMBED_NULL)
        {
            mmgr_line_put(err_msg, command_line_message("remote-mode.not-enough-memory-start"));
            return 0;
        }
        CliLinkAddress *const address = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*address), g_remote_owner);
        if (address == EMBED_NULL)
        {
            g_platform_guard->buf_release(words, g_remote_owner);
            mmgr_line_put(err_msg, command_line_message("remote-mode.not-enough-memory-start"));
            return 0;
        }
        memor.set(&(MemoriaCfg){.dst = address, .val = 0, .bytes = EMBED_SIZEOF(*address)});
        address->way = s_mode.way;
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = address->name, .src = s_mode.host, .cap = EMBED_SIZEOF(address->name)});
        if (s_mode.way == CLI_LINK_LOCAL)
        {
            // on this machine the far imp is the program itself, with no shell before it
            memor.set(&(MemoriaCfg){.dst = words, .val = 0, .bytes = EMBED_SIZEOF(*words)});
            const char *const serve[4] = {s_mode.program, "sessions", "remote-serve", s_mode.folder};
            for (unsigned int at = 0u; at < 4u; at += 1u)
            {
                EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
                           .word_text = serve[at]);
            }
        }
        else
        {
            EMBED_CALL(cli_link_address_table.runs, CliLinkAddressCfg, .address = address, .line = s_mode.command,
                       .terminal = 0, .words = words);
        }
        const PlatformStart start = {.words = words->word_text,
                                     .input_piped = 1,
                                     .output = PLATFORM_OUTPUT_ALONE,
                                     .detached = 1,
                                     .windowless = 1,
                                     .ends_with_starter = 1,
                                     .found_on_path = 1,
                                     .link = 1,
                                     .err_msg = err_msg};
        const int started = !words->full && platform_program_started(&start, &s_mode.piped);
        if (words->full)
        {
            mmgr_line_put(err_msg, command_line_message("remote-mode.command-remote-host-longer"));
        }
        g_platform_guard->buf_release(address, g_remote_owner);
        g_platform_guard->buf_release(words, g_remote_owner);
        if (!started)
        {
            return 0;
        }
        platform_pipe_unwaited(s_mode.piped.in);
        s_mode.piped_ended = 0;
        transport = (CliRemoteTransport){mode_piped_write, mode_piped_read, EMBED_NULL};
    }
    EMBED_CALL(cli_remote.attached, CliRemoteCfg, .link = &s_mode.link, .transport = &transport, .now_ms = now_ms);
    return 1;
}

// the way of the mode ended: its ssh, or its program
static void mode_way_ended(void)
{
    if (s_mode.way == CLI_LINK_SSH)
    {
        EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &s_mode.ssh);
    }
    else
    {
        mode_piped_ended();
    }
}

// whether the way of the mode ended or failed
static int mode_way_lost(void)
{
    const unsigned int ssh_state = s_mode.ssh.state;
    return (s_mode.way == CLI_LINK_SSH) ? ((ssh_state == CLI_SSH_FAILED) || (ssh_state == CLI_SSH_ENDED))
                                        : s_mode.piped_ended;
}

// a new way to the far host begun and its stream given to the link: 1, or 0 where it could not begin
static int mode_joined(unsigned long long now_ms)
{
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return mode_way_begun(now_ms, &err_msg);
}

// One turn of the mode's thread: a join where none holds the link, then the messages that wait, then a step of each
// part. 1 where it did work, and 0 where the mode ends
static int mode_turn(int *worked)
{
    const unsigned long long now_ms = clock_milliseconds();
    if (s_mode.joined && (mode_way_lost() || !s_mode.link.attached))
    {
        mode_way_ended();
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
    if (s_mode.joined && (s_mode.way == CLI_LINK_SSH))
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
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_mode_wake);
        going = mode_turn(&worked);
        if (going && !worked)
        {
            (void)EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &s_mode_wake, .seen = seen,
                             .milliseconds_u64 = CLI_REMOTE_MODE_REST_MS);
        }
    }
    // the last act of the thread: the mark that it ended, and the wake for the wait of cli_remote_mode_ended
    EMBED_ATOMIC_STORE(&s_mode.thread_live, 0u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_mode_wake);
}

// the wait until the mode's thread ended. The call reads the wake before the test. An end between the two thus ends
// the wait
static void mode_thread_waited(void)
{
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_mode_wake);
        if (EMBED_ATOMIC_LOAD(&s_mode.thread_live) == 0u)
        {
            return;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_mode_wake, .seen = seen);
    }
}

int cli_remote_mode_begun(const CliRemoteModeCfg *args)
{
    if (EMBED_ATOMIC_LOAD(&s_mode.running) != 0u)
    {
        mmgr_line_put(args->err_msg, command_line_message("remote-mode.remote-mode-runs-already"));
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = &s_mode, .val = 0, .bytes = EMBED_SIZEOF(s_mode)});
    // a message that a sender pushed as the mode before this one ended goes back unsent
    mode_out_dropped();
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_mode.host, .src = args->host, .cap = EMBED_SIZEOF(s_mode.host)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_mode.user, .src = args->user, .cap = EMBED_SIZEOF(s_mode.user)});
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_mode.command, .src = args->command, .cap = EMBED_SIZEOF(s_mode.command)});
    if (args->program != EMBED_NULL)
    {
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = s_mode.program, .src = args->program, .cap = EMBED_SIZEOF(s_mode.program)});
    }
    if (args->folder != EMBED_NULL)
    {
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = s_mode.folder, .src = args->folder, .cap = EMBED_SIZEOF(s_mode.folder)});
    }
    s_mode.rekey_bytes = args->rekey_bytes;
    s_mode.way = args->way;
    if ((s_mode.way == CLI_LINK_SSH) &&
        !EMBED_CALL(cli_remote_ssh.paths, CliRemoteSshCfg, .key_path_out = s_mode.key_path,
                    .known_hosts_path_out = s_mode.known_path))
    {
        mmgr_line_put(args->err_msg, command_line_message("remote-mode.system-no-home-folder"));
        return 0;
    }
    // the link's name: `user@host` over ssh, else the way and the container or the distribution
    static const char *const s_ways[4] = {"", "docker:", "wsl:", "local:"};
    char name[NAME_MAX_LEN];
    VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
    if (s_mode.way == CLI_LINK_SSH)
    {
        mmgr_line_put(&named, s_mode.user);
        mmgr_line_ch(&named, '@');
    }
    else
    {
        mmgr_line_put(&named, s_ways[(s_mode.way < 4u) ? s_mode.way : 0u]);
    }
    mmgr_line_put(&named, s_mode.host);
    (void)mmgr_line_finish(&named);
    if (!EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_mode.link, .name = name, .far = 0, .recv = mode_recv,
                    .context = EMBED_NULL, .err_msg = args->err_msg))
    {
        return 0;
    }
    char why[512];
    VerbaLinea first = {why, EMBED_SIZEOF(why), 0ULL};
    // the first join reports why it failed, and the thread tries again after it
    if (!mode_way_begun(clock_milliseconds(), &first))
    {
        (void)mmgr_line_finish(&first);
        mmgr_line_put(args->err_msg, why);
        EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_mode.link);
        return 0;
    }
    s_mode.joined = 1;
    EMBED_ATOMIC_STORE(&s_link_state, s_mode.link.state);
    EMBED_ATOMIC_STORE(&s_mode.running, 1u);
    // the ask for the far tree waits in the link until the far host takes it
    (void)cli_remote_tree_asked(&s_mode.link);
    EMBED_CALL(cli_remote_programs_linked, CliRemoteProgramsCfg, .link = &s_mode.link);
    s_mode.thread = (Thread){mode_thread, EMBED_NULL, PLATFORM_PRIORITY_WORK, {0}, 0u};
    EMBED_ATOMIC_STORE(&s_mode.thread_live, 1u);
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_mode.thread))
    {
        EMBED_ATOMIC_STORE(&s_mode.thread_live, 0u);
        EMBED_ATOMIC_STORE(&s_mode.running, 0u);
        EMBED_CALL(cli_remote_programs_linked, CliRemoteProgramsCfg, .link = EMBED_NULL);
        mode_way_ended();
        EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_mode.link);
        mmgr_line_put(args->err_msg, command_line_message("remote-mode.thread-remote-mode-did"));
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
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_mode_wake);
    mode_thread_waited();
    EMBED_CALL(cli_remote_programs_linked, CliRemoteProgramsCfg, .link = EMBED_NULL);
    mode_out_dropped();
    cli_remote_programs_fresh();
    cli_remote_tree_ended();
    cli_remote_views_ended();
    cli_remote_symbols_ended();
    mode_way_ended();
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_mode.link);
}

unsigned int cli_remote_mode_state(void)
{
    return (EMBED_ATOMIC_LOAD(&s_mode.running) != 0u) ? EMBED_ATOMIC_LOAD(&s_link_state) : CLI_REMOTE_NONE;
}
