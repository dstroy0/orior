// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_views.c: the files of the far tree that the window edits in the remote mode. The near end asks for a file's
// text and sends each input and save, and the far end opens, edits and saves the file (remote_views.h)
#include "remote_views.h"
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/messages/messages.h"
#include "remote_internal.h"
#include "remote_mode.h"
#include "remote_programs.h"

// The kinds of a message of the views: an open, a text, an input, a save, a save done, and a refusal. Last, a report of
// a far server's diagnostics of a file
#define VIEWS_OPEN 1u
#define VIEWS_TEXT 2u
#define VIEWS_INPUT 3u
#define VIEWS_SAVE 4u
#define VIEWS_SAVED 5u
#define VIEWS_REFUSED 6u
#define VIEWS_DIAGNOSTICS 7u
// the most reports that the far end holds for its step to send
#define VIEWS_QUEUED_MAX 64u
// the numbers of an input, eight bytes each
#define VIEWS_NUMBERS 18u

// The states of a file that the near end waits on. A caller that names a wait holds it in `VIEW_NAMING`. The mode's
// thread holds a wait that it fills in `VIEW_FILLING`. A caller that reads a wait out holds it in `VIEW_TAKING`. The
// thread that frees a wait holds it in `VIEW_FREEING`
#define VIEW_NONE 0u
#define VIEW_NAMING 1u
#define VIEW_ASKED 2u
#define VIEW_FILLING 3u
#define VIEW_CAME 4u
#define VIEW_REFUSED 5u
#define VIEW_TAKING 6u
#define VIEW_FREEING 7u

// One file that the near end waits on: the state of its wait and its path. Then its text in a movable cell, the
// text's bytes, and the reason of a refusal. The thread that moved the state into one of the four that a thread holds
// alone writes the rest of the wait
typedef struct
{
    embed_atomic_u32 state;
    char path[PATH_MAX_LEN];
    const CarcerMovableEntry *cell;
    unsigned long long size;
    char why[ERR_MSG_MAX_LEN];
} RemoteViewWait;

// The states of the reason of the last refused save: none, written by the mode's thread, there, and read by a caller
#define VIEW_REFUSAL_NONE 0u
#define VIEW_REFUSAL_WRITING 1u
#define VIEW_REFUSAL_THERE 2u
#define VIEW_REFUSAL_READING 3u

// The near end's files and the turnstiles of each read of a path. Then whether texts or answers came since the last
// ask, and the wake that each name of a wait wakes. Then the reason of the last refused save and its state, which one
// compare-and-swap moves. Last, the wake of the thread that waits for its read
static struct
{
    RemoteViewWait waits[CLI_REMOTE_VIEWS_MAX];
    EmbedTurnstiles turnstiles;
    embed_atomic_u32 changed;
    Wake named_wake;
    embed_atomic_u32 refusal_state;
    char refusal[ERR_MSG_MAX_LEN];
    Wake refusal_wake;
} s_views = {.named_wake = WAKE_INIT, .refusal_wake = WAKE_INIT};

// The far end's reports that wait for its step: the link of each, and its message in a movable cell with its bytes.
// The far host's loop alone reads and writes them, and their count
typedef struct
{
    CliRemoteLink *link;
    unsigned int channel;
    const CarcerMovableEntry *message;
    unsigned long long size;
} RemoteViewQueued;

static struct
{
    RemoteViewQueued queued[VIEWS_QUEUED_MAX];
    unsigned int count;
} s_far;

// the places of the ring of the far reports as a shift, also the max reports in flight
#define VIEWS_FAR_SHIFT 8u

// The far reports on their way to the far host's loop: a ticket ring of embedded_types over its places, behind its
// turnstiles. A thread of the servers pushes each report's cell under the next ticket, and the loop pops them in
// order. The wake moves at each pop. The loop alone reads and writes the next ticket that it pops
static EmbedTicketRingSlot s_far_slots[1u << VIEWS_FAR_SHIFT];
static EmbedTicketRing s_far_ring = {.mask = (1u << VIEWS_FAR_SHIFT) - 1u, .slots = s_far_slots};
static EmbedTurnstiles s_far_turnstiles;
static embed_atomic_u32 s_far_ticket;
static embed_u32 s_far_taken;
static Wake s_far_wake = WAKE_INIT;

// The head of a far report's cell: its link, its channel and the bytes of its message, which follow the head
typedef struct
{
    CliRemoteLink *link;
    unsigned long long channel;
    unsigned long long size;
} RemoteViewFarHead;

// a message of `kind` for the file `path` with `size` bytes of `field` after it, sent on `link` by the far host's loop:
// 1 where the link took it. The message lives in a temporary cell of the call
static int views_sent(CliRemoteLink *link, unsigned int kind, const char *path, const void *field,
                      unsigned long long size)
{
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}) + 1ULL;
    unsigned char *const message =
        g_platform_guard->temporary_buf_alloc(1ULL + path_bytes + size + 1ULL, g_remote_owner);
    if ((message == EMBED_NULL) || (link == EMBED_NULL))
    {
        g_platform_guard->buf_release(message, g_remote_owner);
        return 0;
    }
    // a kind is one byte
    message[0] = (unsigned char)kind;
    memor.cpy(&(MemoriaCfg){.dst = message + 1, .src = path, .bytes = path_bytes});
    memor.cpy(&(MemoriaCfg){.dst = message + 1ULL + path_bytes, .src = field, .bytes = size});
    char why[128];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int sent =
        EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = link, .channel = CLI_REMOTE_VIEWS, .bytes = message,
                   .size = 1ULL + path_bytes + size, .err_msg = &err_msg) == CLI_REMOTE_QUEUED;
    g_platform_guard->buf_release(message, g_remote_owner);
    return sent;
}

// A message of `kind` for the file `path` with `size` bytes of `field` after it, put on the outbound ring of the near
// end from any thread. 1 where the mode took it. The message lives in a temporary cell of the call
static int views_given(unsigned int kind, const char *path, const void *field, unsigned long long size)
{
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}) + 1ULL;
    unsigned char *const message =
        g_platform_guard->temporary_buf_alloc(1ULL + path_bytes + size + 1ULL, g_remote_owner);
    if (message == EMBED_NULL)
    {
        return 0;
    }
    // a kind is one byte
    message[0] = (unsigned char)kind;
    memor.cpy(&(MemoriaCfg){.dst = message + 1, .src = path, .bytes = path_bytes});
    memor.cpy(&(MemoriaCfg){.dst = message + 1ULL + path_bytes, .src = field, .bytes = size});
    char why[128];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int given =
        cli_remote_mode_sent(CLI_REMOTE_VIEWS, message, 1ULL + path_bytes + size, &err_msg) == CLI_REMOTE_QUEUED;
    g_platform_guard->buf_release(message, g_remote_owner);
    return given;
}

// the path of the file whose view is under `key`, EMBED_NULL where the key is no file's
static const char *views_path_of(const char *key)
{
    const embed_word head = EMBED_SIZEOF(VIEW_KEY_HEAD) - 1u;
    return EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = key, .cap = PATH_MAX_LEN + head, .other = VIEW_KEY_HEAD,
                      .other_cap = head)
               ? key + head
               : EMBED_NULL;
}

// The wait below `below` of the file `path` that holds it, asked, come or refused, or EMBED_NULL where none is. 1 into
// `naming_out` where a wait below `below` is in `VIEW_NAMING`. The caller is in a pass
static RemoteViewWait *views_wait_of(const char *path, unsigned int below, int *naming_out)
{
    *naming_out = 0;
    for (unsigned int at = 0u; at < below; at += 1u)
    {
        RemoteViewWait *const wait = &s_views.waits[at];
        const embed_u32 state = EMBED_ATOMIC_LOAD(&wait->state);
        *naming_out = *naming_out || (state == VIEW_NAMING);
        const int holds =
            (state == VIEW_ASKED) || (state == VIEW_FILLING) || (state == VIEW_CAME) || (state == VIEW_REFUSED);
        if (holds && cellul.eq(&(CatenaFinitaCfg){.src = wait->path, .other = path, .cap = PATH_MAX_LEN}))
        {
            return wait;
        }
    }
    return EMBED_NULL;
}

// the pass of this thread through the turnstiles of the waits begun, at the address of a local of its caller
static unsigned int views_entered(const void *address)
{
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    return EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_views.turnstiles,
                      (embed_atomic_uptr_value)(embed_word)address);
}

// The wait of the file `path` that holds it taken from `from` to `to` with one compare-and-swap. The swap runs inside
// the pass of its find. The wait, or EMBED_NULL where none holds the path in `from`
static RemoteViewWait *views_wait_moved(const char *path, embed_u32 from, embed_u32 to)
{
    int naming = 0;
    const unsigned int place = views_entered(&naming);
    RemoteViewWait *const found = views_wait_of(path, CLI_REMOTE_VIEWS_MAX, &naming);
    const int moved = (found != EMBED_NULL) && EMBED_ATOMIC_CAS_32(&found->state, &from, to);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_views.turnstiles, place);
    return moved ? found : EMBED_NULL;
}

// The caller's own wait `wait` of the file `path` taken from `from` to `to` with one compare-and-swap. The swap runs
// inside a pass, where the wait still holds the path. 1 where it landed
static int views_own_moved(RemoteViewWait *wait, const char *path, embed_u32 from, embed_u32 to)
{
    const unsigned int place = views_entered(&from);
    const int moved = cellul.eq(&(CatenaFinitaCfg){.src = wait->path, .other = path, .cap = PATH_MAX_LEN}) &&
                      EMBED_ATOMIC_CAS_32(&wait->state, &from, to);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_views.turnstiles, place);
    return moved;
}

// The wait `wait`, which the caller holds in `VIEW_TAKING` or `VIEW_FREEING`, let go. The passes that may read its path
// drain, its cell goes back, and the store of free gives it back last
static void views_wait_freed(RemoteViewWait *wait)
{
    EMBED_ATOMIC_STORE(&wait->state, VIEW_FREEING);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_views.turnstiles);
    if (wait->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(wait->cell, g_remote_owner);
    }
    wait->cell = EMBED_NULL;
    wait->size = 0ULL;
    EMBED_ATOMIC_STORE(&wait->state, VIEW_NONE);
}

// The free wait taken for the file `path` with one compare-and-swap from free, named, and its open given to the
// outbound ring. The wait keeps the path only where no lower wait holds it. CLI_REMOTE_VIEW_WAITS, or
// CLI_REMOTE_VIEW_REFUSED with why given
static int views_asked(const char *path, VerbaLinea *err_msg)
{
    unsigned int at = 0u;
    for (;;)
    {
        if (at == CLI_REMOTE_VIEWS_MAX)
        {
            mmgr_line_put(err_msg, command_line_message("remote-views.window-waits-too-many"));
            return CLI_REMOTE_VIEW_REFUSED;
        }
        embed_u32 free_state = VIEW_NONE;
        if (EMBED_ATOMIC_CAS_32(&s_views.waits[at].state, &free_state, VIEW_NAMING))
        {
            break;
        }
        at += 1u;
    }
    RemoteViewWait *const wait = &s_views.waits[at];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = wait->path, .src = path, .cap = EMBED_SIZEOF(wait->path)});
    EMBED_ATOMIC_STORE(&wait->state, VIEW_ASKED);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_views.named_wake);
    // A lower wait of the path keeps it, and this one goes back. The call reads a lower wait in `VIEW_NAMING` once it
    // has its name, and sleeps on the wake of the names until then
    int naming = 1;
    const RemoteViewWait *lower = EMBED_NULL;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_views.named_wake);
        const unsigned int place = views_entered(&naming);
        lower = views_wait_of(path, at, &naming);
        EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_views.turnstiles, place);
        if ((lower != EMBED_NULL) || !naming)
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_views.named_wake, .seen = seen);
    }
    if ((lower != EMBED_NULL) && views_own_moved(wait, path, VIEW_ASKED, VIEW_TAKING))
    {
        views_wait_freed(wait);
        return CLI_REMOTE_VIEW_WAITS;
    }
    if ((lower == EMBED_NULL) && !views_given(VIEWS_OPEN, path, EMBED_NULL, 0ULL) &&
        views_own_moved(wait, path, VIEW_ASKED, VIEW_TAKING))
    {
        views_wait_freed(wait);
        mmgr_line_put(err_msg, command_line_message("remote-views.link-remote-host-cannot"));
        return CLI_REMOTE_VIEW_REFUSED;
    }
    return CLI_REMOTE_VIEW_WAITS;
}

int cli_remote_view_text(const char *path, CliRemoteViewEach each, void *context, VerbaLinea *err_msg)
{
    // the wait of the path found inside a pass, and taken out of refused or come with one compare-and-swap in that pass
    int naming = 0;
    const unsigned int place = views_entered(&naming);
    const RemoteViewWait *const holder = views_wait_of(path, CLI_REMOTE_VIEWS_MAX, &naming);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_views.turnstiles, place);
    if ((holder == EMBED_NULL) && !naming)
    {
        return views_asked(path, err_msg);
    }
    RemoteViewWait *const refused = views_wait_moved(path, VIEW_REFUSED, VIEW_TAKING);
    if (refused != EMBED_NULL)
    {
        mmgr_line_put(err_msg, refused->why);
        views_wait_freed(refused);
        return CLI_REMOTE_VIEW_REFUSED;
    }
    RemoteViewWait *const wait = views_wait_moved(path, VIEW_CAME, VIEW_TAKING);
    if (wait == EMBED_NULL)
    {
        return CLI_REMOTE_VIEW_WAITS;
    }
    // the call reads the text into a copy of its own, on its own thread, and passes the copy on
    const unsigned long long size = wait->size;
    char *const copy = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_remote_owner);
    if (copy != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = wait->cell, .offset = 0ULL, .dst = copy, .bytes = size});
    }
    views_wait_freed(wait);
    if (copy == EMBED_NULL)
    {
        mmgr_line_put(err_msg, command_line_message("remote-views.not-enough-memory-text"));
        return CLI_REMOTE_VIEW_REFUSED;
    }
    each(context, copy, size);
    g_platform_guard->buf_release(copy, g_remote_owner);
    return CLI_REMOTE_VIEW_CAME;
}

void cli_remote_view_input(const char *key, const ViewInput *input)
{
    const char *const path = views_path_of(key);
    if (path == EMBED_NULL)
    {
        return;
    }
    const char *const name = (input->name != EMBED_NULL) ? input->name : "";
    const unsigned long long name_bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = NAME_MAX_LEN}) + 1ULL;
    const unsigned long long text_bytes = (input->text != EMBED_NULL) ? input->length : 0ULL;
    const unsigned long long size = (VIEWS_NUMBERS * 8ULL) + name_bytes + text_bytes;
    unsigned char *const field = g_platform_guard->temporary_buf_alloc(size, g_remote_owner);
    if (field == EMBED_NULL)
    {
        return;
    }
    // The numbers in the order of the input, a signed number as its two's complement
    const unsigned long long numbers[VIEWS_NUMBERS] = {input->type,
                                                       input->name != EMBED_NULL,
                                                       input->pointer,
                                                       input->row,
                                                       input->column,
                                                       input->clicks,
                                                       (unsigned long long)(long long)input->shift,
                                                       input->top,
                                                       input->rows,
                                                       input->columns,
                                                       (unsigned long long)(long long)input->gutter,
                                                       (unsigned long long)input->wheel_rows,
                                                       input->from.line,
                                                       input->from.col,
                                                       input->to.line,
                                                       input->to.col,
                                                       text_bytes,
                                                       (unsigned long long)(long long)input->alt};
    for (unsigned int at = 0u; at < VIEWS_NUMBERS; at += 1u)
    {
        remote_number_put(&field[at * 8u], numbers[at], 8u);
    }
    memor.cpy(&(MemoriaCfg){.dst = field + (VIEWS_NUMBERS * 8ULL), .src = name, .bytes = name_bytes});
    memor.cpy(
        &(MemoriaCfg){.dst = field + (VIEWS_NUMBERS * 8ULL) + name_bytes, .src = input->text, .bytes = text_bytes});
    (void)views_given(VIEWS_INPUT, path, field, size);
    g_platform_guard->buf_release(field, g_remote_owner);
}

int cli_remote_view_save(const char *key, VerbaLinea *err_msg)
{
    const char *const path = views_path_of(key);
    const int sent = (path != EMBED_NULL) && views_given(VIEWS_SAVE, path, EMBED_NULL, 0ULL);
    if (!sent)
    {
        mmgr_line_put(err_msg, command_line_message("remote-views.link-remote-host-cannot-2"));
    }
    return sent;
}

int cli_remote_views_changed(void)
{
    // whether a view changed since the last read, and the mark cleared, in one exchange
    return EMBED_CALL(embed_atomic_u32_table.exchange, EmbedAtomicU32ExchangeCfg, .word = &s_views.changed,
                      .value = 0u) != 0u;
}

int cli_remote_views_refused(char *why)
{
    // The reason of the last refused save read out where one is there. One compare-and-swap takes it, and the store of
    // none gives it back and wakes the mode's thread where it waits to write the next
    embed_u32 there = VIEW_REFUSAL_THERE;
    if (!EMBED_ATOMIC_CAS_32(&s_views.refusal_state, &there, VIEW_REFUSAL_READING))
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = why, .src = s_views.refusal, .cap = ERR_MSG_MAX_LEN});
    EMBED_ATOMIC_STORE(&s_views.refusal_state, VIEW_REFUSAL_NONE);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_views.refusal_wake);
    return 1;
}

// The reason `field` of the refused save of `path` written for the next read, on the mode's thread. One
// compare-and-swap takes the reason from none or from one there, which this one takes the place of. The thread waits
// on the wake while a caller reads one out
static void views_refusal_written(const char *path, const unsigned char *field, unsigned long long field_size)
{
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_views.refusal_wake);
        embed_u32 none = VIEW_REFUSAL_NONE;
        embed_u32 there = VIEW_REFUSAL_THERE;
        if (EMBED_ATOMIC_CAS_32(&s_views.refusal_state, &none, VIEW_REFUSAL_WRITING) ||
            EMBED_ATOMIC_CAS_32(&s_views.refusal_state, &there, VIEW_REFUSAL_WRITING))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_views.refusal_wake, .seen = seen);
    }
    VerbaLinea why = {s_views.refusal, EMBED_SIZEOF(s_views.refusal), 0ULL};
    mmgr_line_put(&why, path);
    mmgr_line_put(&why, ": ");
    mmgr_line_put_n(&why, (const char *)field, field_size);
    (void)mmgr_line_finish(&why);
    EMBED_ATOMIC_STORE(&s_views.refusal_state, VIEW_REFUSAL_THERE);
}

void cli_remote_views_taken(const unsigned char *bytes, unsigned long long size)
{
    if (size < 2ULL)
    {
        return;
    }
    // the path ends at its 0 inside the body
    const char *const path = (const char *)&bytes[1];
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = size - 1ULL}) + 1ULL;
    if ((1ULL + path_bytes) > size)
    {
        return;
    }
    const unsigned char *const field = bytes + 1ULL + path_bytes;
    const unsigned long long field_size = size - 1ULL - path_bytes;
    if (bytes[0] == VIEWS_DIAGNOSTICS)
    {
        // The far server's report goes to this window's problems as a report of its own servers would. Its cell is
        // the servers' own, and the problems give it back as the servers' report
        const CarcerMovableEntry *const report =
            (field_size != 0ULL) ? g_platform_guard->movable_buf_alloc(field_size, g_servers_owner) : EMBED_NULL;
        if (report != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = report, .offset = 0ULL, .src = field, .bytes = field_size});
        }
        const ServersSink sink = servers_problems_sink(&(ServersProblemsCfg){.root = command_line_root()});
        int taken = 0;
        EMBED_CALL(sink.diagnostics, ServerDiagnosticsCfg, .context = sink.context, .path = path, .item = EMBED_NULL,
                   .count = 0u, .report = report, .taken = &taken);
        if ((report != EMBED_NULL) && !taken)
        {
            servers_report_release(&(ServersReportCfg){.report = report});
        }
        return;
    }
    // the asked wait of the path found and taken into `VIEW_FILLING` with one compare-and-swap, in one pass
    RemoteViewWait *const wait = ((bytes[0] == VIEWS_TEXT) || (bytes[0] == VIEWS_REFUSED))
                                     ? views_wait_moved(path, VIEW_ASKED, VIEW_FILLING)
                                     : EMBED_NULL;
    if ((bytes[0] == VIEWS_TEXT) && (wait != EMBED_NULL))
    {
        wait->cell = g_platform_guard->movable_buf_alloc(field_size + 1ULL, g_remote_owner);
        wait->size = field_size;
        if (wait->cell != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = wait->cell, .offset = 0ULL, .src = field, .bytes = field_size});
        }
        else
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = wait->why,
                                                 .src = command_line_message("remote-views.no-memory"),
                                                 .cap = EMBED_SIZEOF(wait->why)});
        }
        EMBED_ATOMIC_STORE(&wait->state, (wait->cell != EMBED_NULL) ? VIEW_CAME : VIEW_REFUSED);
    }
    else if (wait != EMBED_NULL)
    {
        VerbaLinea why = {wait->why, EMBED_SIZEOF(wait->why), 0ULL};
        mmgr_line_put_n(&why, (const char *)field, field_size);
        (void)mmgr_line_finish(&why);
        EMBED_ATOMIC_STORE(&wait->state, VIEW_REFUSED);
    }
    else if (bytes[0] == VIEWS_REFUSED)
    {
        views_refusal_written(path, field, field_size);
    }
    EMBED_ATOMIC_STORE(&s_views.changed, 1u);
}

void cli_remote_views_ended(void)
{
    // each wait that no caller holds taken out of asked, come or refused with one compare-and-swap, and freed
    static const embed_u32 s_held_by_none[3] = {VIEW_ASKED, VIEW_CAME, VIEW_REFUSED};
    for (unsigned int at = 0u; at < CLI_REMOTE_VIEWS_MAX; at += 1u)
    {
        for (unsigned int state = 0u; state < 3u; state += 1u)
        {
            embed_u32 expected = s_held_by_none[state];
            if (EMBED_ATOMIC_CAS_32(&s_views.waits[at].state, &expected, VIEW_TAKING))
            {
                views_wait_freed(&s_views.waits[at]);
            }
        }
    }
    EMBED_ATOMIC_STORE(&s_views.changed, 0u);
    EMBED_ATOMIC_STORE(&s_views.refusal_state, VIEW_REFUSAL_NONE);
}

// The bytes of a report's cell, as its layout gives them. The cell ends past the last of its head, its diagnostics,
// its path and its messages
static unsigned long long views_report_size(const CarcerMovableEntry *report)
{
    ServerReportHead head = {0u, 0ULL};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = report, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    unsigned long long end = SERVER_REPORT_ITEM_AT(head.count);
    const unsigned long long path_length =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = report, .offset = head.path_at});
    const unsigned long long path_end = head.path_at + path_length + 1ULL;
    // The servers write a report's path after its diagnostics (ServerReportHead), and the path ends past them. The
    // coverage report drops the arm of a path that ends first
    end = (path_end > end) ? path_end : end; // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    for (unsigned int at = 0u; at < head.count; at += 1u)
    {
        ServerStoredDiagnostic item;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = report, .offset = SERVER_REPORT_ITEM_AT(at), .dst = &item, .bytes = EMBED_SIZEOF(item)});
        const unsigned long long message_end = item.message_at + item.message_length + 1ULL;
        end = (message_end > end) ? message_end : end;
    }
    return end;
}

void cli_remote_far_queued(CliRemoteLink *link, unsigned int channel, const unsigned char *bytes,
                           unsigned long long size)
{
    // The report in a movable cell of its own after its head, pushed under the next ticket from the server's thread.
    // The server waits while the place of its ticket holds the ticket of one lap before
    const RemoteViewFarHead head = {link, channel, size};
    const CarcerMovableEntry *const message =
        g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(head) + size, g_remote_owner);
    if (message == EMBED_NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = message, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(head)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = message, .offset = EMBED_SIZEOF(head), .src = bytes, .bytes = size});
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_far_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_far_wake);
        if (ticket_order_room(&s_far_ring, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_far_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the token of the cell as the place that the passes enter at, and as the job of the place
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)message;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_far_turnstiles, address, &s_far_ring,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_far_turnstiles, address, &s_far_ring,
                     stamp, (void *)(embed_word)message, &found);
}

// Each report on the ring popped in order into the far host's list, on its loop. A report past the list's room goes
// back unsent, as the list takes no more
static void views_far_moved(void)
{
    for (;;)
    {
        embed_word stamp = 0u;
        if (!ticket_order_pushed(&s_far_ring, s_far_taken, &stamp))
        {
            return;
        }
        // Explicit cast carries the address of a local of this thread as the place that the passes enter at
        const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
        void *popped = EMBED_NULL;
        embed_u64 found = 0u;
        (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_far_turnstiles, address, &s_far_ring,
                         stamp, &popped, &found);
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_far_turnstiles,
                         &s_far_ring, stamp, &found);
        s_far_taken += 1u;
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_far_wake);
        // Explicit cast reads the job of the place as the token of the cell that the server pushed
        const CarcerMovableEntry *const message = (const CarcerMovableEntry *)popped;
        RemoteViewFarHead head = {EMBED_NULL, 0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = message, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
        // A server pushes a cell only where it took one (cli_remote_far_queued), and the test of EMBED_NULL never
        // passes. The coverage report drops it
        if ((message == EMBED_NULL) || (s_far.count == VIEWS_QUEUED_MAX)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        {
            (void)g_platform_guard->movable_buf_release(message, g_remote_owner);
            continue;
        }
        // a channel of the link, below what an unsigned int counts
        s_far.queued[s_far.count] = (RemoteViewQueued){head.link, (unsigned int)head.channel, message, head.size};
        s_far.count += 1u;
    }
}

// A far server's report of a file's diagnostics, on the server's thread. A message of the report's bytes waits for the
// far end's step, and the report goes back to the server as the call returns
static void views_far_reported(const ServerDiagnosticsCfg *args)
{
    const unsigned long long report_size = (args->report != EMBED_NULL) ? views_report_size(args->report) : 0ULL;
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN}) + 1ULL;
    const unsigned long long size = 1ULL + path_bytes + report_size;
    unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(size, g_remote_owner);
    if (bytes == EMBED_NULL)
    {
        return;
    }
    bytes[0] = (unsigned char)VIEWS_DIAGNOSTICS;
    memor.cpy(&(MemoriaCfg){.dst = bytes + 1, .src = args->path, .bytes = path_bytes});
    if (report_size != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->report, .offset = 0ULL, .dst = bytes + 1ULL + path_bytes, .bytes = report_size});
    }
    cli_remote_far_queued(args->context, CLI_REMOTE_VIEWS, bytes, size);
    g_platform_guard->buf_release(bytes, g_remote_owner);
}

// What the far end gives a far server: the link that its reports go to, the far tree, and the file's whole path. Then
// its language, and whether the server opens the file or takes its new text
typedef struct
{
    CliRemoteLink *link;
    const char *root;
    const char *full;
    const char *language;
    int opening;
} RemoteViewServe;

// The text of a far view given to the server of its language: opened in it, or sent as its new text
static void views_serve_text(const EachTextLengthCfg *args)
{
    const RemoteViewServe *const serve = args->context;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, EMBED_SIZEOF(why), 0ULL};
    if (!serve->opening)
    {
        (void)EMBED_CALL(servers_root.change, ServersRootCfg, .path = serve->full, .text = args->text,
                         .size = args->length, .err_msg = &ignored);
        return;
    }
    ServersSink sink;
    memor.set(&(MemoriaCfg){.dst = &sink, .val = 0, .bytes = EMBED_SIZEOF(sink)});
    sink.diagnostics = views_far_reported;
    sink.context = serve->link;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = sink.tree, .src = serve->root, .cap = EMBED_SIZEOF(sink.tree)});
    int served = 0;
    (void)EMBED_CALL(servers_root.open, ServersRootCfg, .root = serve->root, .path = serve->full,
                     .language = serve->language, .text = args->text, .size = args->length, .sink = &sink,
                     .served = &served, .err_msg = &ignored);
}

// The far view under `key` of the file `path`, whole at `full`, given to the server of its language where the plugins
// know one. It opens in the server where `opening`, else the server takes its new text
static void views_served(CliRemoteLink *link, const char *root, const char *path, const char *full, const char *key,
                         int opening)
{
    char language[NAME_MAX_LEN];
    if (!EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = language))
    {
        return;
    }
    const RemoteViewServe serve = {link, root, full, language, opening};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = views_serve_text,
                     .context = (void *)(embed_word)&serve);
}

void cli_remote_views_far_step(void)
{
    // the reports on the ring join the list, and the list's reports go in their order until the link is busy
    views_far_moved();
    unsigned int sent = 0u;
    int busy = 0;
    while (!busy && (sent < s_far.count))
    {
        const RemoteViewQueued *const queued = &s_far.queued[sent];
        unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(queued->size, g_remote_owner);
        unsigned int answer = CLI_REMOTE_REFUSED;
        if ((bytes != EMBED_NULL) && (queued->link != EMBED_NULL))
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = queued->message,
                                                                         .offset = EMBED_SIZEOF(RemoteViewFarHead),
                                                                         .dst = bytes,
                                                                         .bytes = queued->size});
            char why[128];
            VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
            answer = EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = queued->link, .channel = queued->channel,
                                .bytes = bytes, .size = queued->size, .err_msg = &err_msg);
        }
        g_platform_guard->buf_release(bytes, g_remote_owner);
        busy = (answer == CLI_REMOTE_BUSY);
        if (!busy)
        {
            (void)g_platform_guard->movable_buf_release(queued->message, g_remote_owner);
            sent += 1u;
        }
    }
    // The reports that wait move to the front, in the order that they came
    for (unsigned int at = sent; at < s_far.count; at += 1u)
    {
        s_far.queued[at - sent] = s_far.queued[at];
    }
    s_far.count -= sent;
}

void cli_remote_views_far_ended(const CliRemoteLink *link)
{
    // the reports on the ring join the list first, and then each report of the ended link loses its link
    views_far_moved();
    for (unsigned int at = 0u; at < s_far.count; at += 1u)
    {
        s_far.queued[at].link = (s_far.queued[at].link == link) ? EMBED_NULL : s_far.queued[at].link;
    }
}

// The refusal of `path` sent on `link` with the reason in `why`
static void views_refused(CliRemoteLink *link, const char *path, const VerbaLinea *why)
{
    (void)views_sent(link, VIEWS_REFUSED, path, why->out, mmgr_line_ok(why) ? why->at : 0ULL);
}

// The input of `field_size` bytes at `field` read back and applied to the far view under `key`
static void views_input_applied(const char *key, const unsigned char *field, unsigned long long field_size)
{
    if (field_size < (VIEWS_NUMBERS * 8ULL))
    {
        return;
    }
    unsigned long long numbers[VIEWS_NUMBERS];
    for (unsigned int at = 0u; at < VIEWS_NUMBERS; at += 1u)
    {
        numbers[at] = remote_number_read(&field[at * 8u], 8u);
    }
    const char *const name = (const char *)field + (VIEWS_NUMBERS * 8ULL);
    const unsigned long long room = field_size - (VIEWS_NUMBERS * 8ULL);
    const unsigned long long name_bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = room}) + 1ULL;
    const unsigned long long text_bytes = numbers[16];
    if ((name_bytes + text_bytes) > room)
    {
        return;
    }
    // each number goes back to the width of its own field, as the near end sent it
    const ViewInput input = {.type = (unsigned int)numbers[0],
                             .name = (numbers[1] != 0ULL) ? name : EMBED_NULL,
                             .text = (text_bytes != 0ULL) ? (name + name_bytes) : EMBED_NULL,
                             .length = text_bytes,
                             .pointer = (unsigned int)numbers[2],
                             .row = numbers[3],
                             .column = numbers[4],
                             .clicks = (unsigned int)numbers[5],
                             .shift = (int)(long long)numbers[6],
                             .top = numbers[7],
                             .rows = (unsigned int)numbers[8],
                             .columns = (unsigned int)numbers[9],
                             .gutter = (int)(long long)numbers[10],
                             .wheel_rows = (long long)numbers[11],
                             .from = {numbers[12], numbers[13]},
                             .to = {numbers[14], numbers[15]},
                             .alt = (int)(long long)numbers[17]};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &input, .err_msg = &err_msg);
}

void cli_remote_views_far_taken(CliRemoteLink *link, const char *root, const unsigned char *bytes,
                                unsigned long long size)
{
    if ((size < 2ULL) || (root == EMBED_NULL))
    {
        return;
    }
    // the path ends at its 0 inside the body
    const char *const path = (const char *)&bytes[1];
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = size - 1ULL}) + 1ULL;
    if ((1ULL + path_bytes) > size)
    {
        return;
    }
    char key[PATH_MAX_LEN + EMBED_SIZEOF(VIEW_KEY_HEAD)];
    VerbaLinea keyed = {key, EMBED_SIZEOF(key), 0ULL};
    mmgr_line_put(&keyed, VIEW_KEY_HEAD);
    mmgr_line_put(&keyed, path);
    char full[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if ((mmgr_line_finish(&keyed) == 0ULL) || !EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = root,
                                                          .relative = path, .joined = full, .err_msg = &err_msg))
    {
        mmgr_line_put(&err_msg, command_line_message("remote-views.path-outside-remote-folder"));
        views_refused(link, path, &err_msg);
        return;
    }
    if (bytes[0] == VIEWS_OPEN)
    {
        // The far view opens on the file, and the near end gets the file's bytes as they are on the far disk
        unsigned long long text_size = 0ULL;
        const unsigned char *const text = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                                     .size_pointer = &text_size, .owner = g_remote_owner);
        if (text == EMBED_NULL)
        {
            mmgr_line_put(&err_msg, command_line_message("remote-views.far-file-could-not"));
        }
        if ((text == EMBED_NULL) ||
            (view_file_open(root, path, CLI_REMOTE_VIEW_ROWS, CLI_REMOTE_VIEW_COLUMNS, EMBED_NULL, &err_msg) < 0))
        {
            g_platform_guard->buf_release((void *)(embed_word)text, g_remote_owner);
            views_refused(link, path, &err_msg);
            return;
        }
        (void)views_sent(link, VIEWS_TEXT, path, text, text_size);
        g_platform_guard->buf_release((void *)(embed_word)text, g_remote_owner);
        views_served(link, root, path, full, key, 1);
    }
    else if (bytes[0] == VIEWS_INPUT)
    {
        // an input that changed the view's text goes to its server as the file's new text
        views_input_applied(key, bytes + 1ULL + path_bytes, size - 1ULL - path_bytes);
        if (view_changed_clear(&(ViewCfg){.key = key}))
        {
            views_served(link, root, path, full, key, 0);
        }
    }
    else if (bytes[0] == VIEWS_SAVE)
    {
        if (EMBED_CALL(view_save_table.save, ViewSaveCfg, .key = key, .full = full, .err_msg = &err_msg))
        {
            (void)views_sent(link, VIEWS_SAVED, path, EMBED_NULL, 0ULL);
        }
        else
        {
            views_refused(link, path, &err_msg);
        }
    }
}
