// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_panels_hints.c: the hints over the editor's text, on the lines about the view displayed. The panels ask for
// them once the view rests, and a worker reads them. The file's server gives the types and the names of the
// parameters. The tree gives the names of the parameters where the server gives none at a place.
//
// The ask covers the view's rows, and as many rows above them and below them. A view that rests inside those lines on
// the same text asks again for nothing
#include "servers_panels_internal.h"

// how long the view thread takes answers after the ask, before it stops
#define CLI_PANELS_HINTS_ANSWER_MS 5000ULL

// A hints ask on its way to a worker: the ask it answers and the hints asked for. Then the view's key, the file's tree
// path and its whole path as its server knows it, each empty for none. Last, the first and the last line
typedef struct
{
    unsigned long long ask;
    unsigned int wanted;
    char key[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char full[CLI_PATH_MAX_LEN];
    unsigned int first;
    unsigned int last;
} PanelsHintsJob;

// A hints answer for the view thread: the ask it answers, and the count of hints after this head
typedef struct
{
    unsigned long long ask;
    unsigned int count;
} PanelsHintsLanded;

// The hints that a worker finds: the ask, the hints and their count. Then whether the tree gives them now, which
// gives a name with no colon after it
typedef struct
{
    const PanelsHintsJob *job;
    CliHint *hint;
    unsigned int count;
    int tree;
} PanelsHintsFound;

// What the helpers of this file read: the hints found, and the first and the last line of an ask
typedef struct
{
    PanelsHintsFound *found;
    unsigned long long *range;
} PanelsHintsCtx;

// the hints shown, on the view thread only
static CliHintsShown s_hints_shown;

// The hints' answers on their way from the workers to the view thread, as the hover's answers go
// (servers_panels.c). There are the ring's turnstiles, its entries in the hints' part of the rings block, and the next
// ticket. Then the wake that a worker sleeps on while it finds no free entry. On the view thread only: the next ticket
// to pop, and whether the ring is in place
static EmbedTurnstiles s_hints_turnstiles;
static EmbedTicketRing s_hints_ring;
static embed_atomic_u32 s_hints_ticket;
static CliWake s_hints_wake = CLI_WAKE_INIT;
static embed_u32 s_hints_taken;
static int s_hints_ring_positioned;

void panels_hints_ring_positioned(void)
{
    if (s_hints_ring_positioned)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = &s_hints_turnstiles, .val = 0, .bytes = sizeof(s_hints_turnstiles)});
    EmbedTicketRingSlot *const slots =
        (EmbedTicketRingSlot *)(void *)EMBED_CALL(cli_rings.part, CliRingsPartCfg, .part = CLI_RINGS_HINTS_ANSWERS);
    memor.set(&(MemoriaCfg){.dst = slots, .val = 0, .bytes = CLI_PANELS_HINTS_RING_BYTES});
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &s_hints_ring, slots, CLI_PANELS_HINTS_RING_SHIFT);
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_hints_ticket, .value = 0u);
    s_hints_taken = 0u;
    s_hints_ring_positioned = 1;
}

// One hint found, kept where the ask wants its type and its line is among the lines asked for. A text past the bound
// of a hint's text is not kept. The tree's name of a parameter gets a colon and a space after it
static void panels_hint_put(const CliHintedCfg *args)
{
    PanelsHintsFound *const found = (PanelsHintsFound *)args->context;
    const PanelsHintsJob *const job = found->job;
    const unsigned int type = found->tree ? CLI_HINT_PARAMETER : args->type;
    const unsigned int asked = (type == CLI_HINT_PARAMETER) ? CLI_HINTS_PARAMETERS : CLI_HINTS_TYPES;
    if (((job->wanted & asked) == 0u) || (found->count >= CLI_HINTS_MAX) || (args->line < job->first) ||
        (args->line > job->last))
    {
        return;
    }
    CliHint *const hint = &found->hint[found->count];
    memor.set(&(MemoriaCfg){.dst = hint, .val = 0, .bytes = sizeof(*hint)});
    VerbaLinea text = {hint->text, sizeof(hint->text), 0ULL};
    mmgr_line_put_n(&text, args->name, args->length);
    if (found->tree)
    {
        mmgr_line_ch(&text, ':');
    }
    const unsigned long long length = mmgr_line_finish(&text);
    if (length == 0ULL)
    {
        return;
    }
    const int after = found->tree || args->after;
    hint->line = args->line;
    hint->col = args->col;
    hint->type = type;
    hint->before = args->before;
    // the text's length is below CLI_HINT_TEXT, and so are its units
    hint->length = (unsigned int)length;
    hint->cells =
        (unsigned int)EMBED_CALL(cli_text_size_byte.units, CliTextSizeByteCfg, .text = hint->text, .size = length) +
        (args->before ? 1u : 0u) + (after ? 1u : 0u);
    found->count += 1u;
}

// the tree's names of the parameters, read off the view's text that the document gives
static void panels_hints_tree_text(const CliEachTextLengthCfg *args)
{
    PanelsHintsFound *const found = (PanelsHintsFound *)args->context;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, sizeof(why), 0ULL};
    found->tree = 1;
    (void)EMBED_CALL(cli_symbols_path_text_size_context.hints, CliSymbolsPathTextSizeContextCfg,
                     .path = found->job->path, .text = args->text, .size = args->length, .context = found,
                     .err_msg = &ignored, .from = found->job->first, .to = found->job->last,
                     .each_hinted = panels_hint_put);
    found->tree = 0;
}

// the order of two hints: by line, and then by column
static int panels_hint_order(const void *left, const void *right)
{
    // Explicit cast reads each element of the sort as a hint
    const CliHint *const one = (const CliHint *)left;
    // Explicit cast reads each element of the sort as a hint
    const CliHint *const other = (const CliHint *)right;
    if (one->line != other->line)
    {
        return (one->line < other->line) ? -1 : 1;
    }
    return (one->col < other->col) ? -1 : ((one->col > other->col) ? 1 : 0);
}

// The hints found put in the order of their places. The sort keeps the server's hints before the tree's at one
// place, as the worker finds the server's first. A hint at the place and of the type of the hint before it goes.
// Returns the count kept
EMBED_INLINE unsigned int panels_hints_ordered(const PanelsHintsCtx *args)
{
    PanelsHintsFound *const found = args->found;
    if ((found->count < 2u) || !memor.sort(&(MemoriaCfg){.dst = found->hint,
                                                         .scratch = found->hint + CLI_HINTS_MAX,
                                                         .bytes = sizeof(CliHint),
                                                         .count = found->count,
                                                         .order = panels_hint_order}))
    {
        return found->count;
    }
    unsigned int kept = 1u;
    for (unsigned int at = 1u; at < found->count; at += 1u)
    {
        const CliHint *const before = &found->hint[kept - 1u];
        const CliHint *const hint = &found->hint[at];
        if ((hint->line == before->line) && (hint->col == before->col) && (hint->type == before->type))
        {
            continue;
        }
        if (kept != at)
        {
            found->hint[kept] = *hint;
        }
        kept += 1u;
    }
    return kept;
}

// A worker reads the hints that an ask wants. The server's come first, and then the tree's. The answer goes into a
// movable cell of its own. The worker pushes the cell's entry on the answers' ring under a ticket of its own, as the
// hover's worker does. The view thread takes it as it next steps
static void panels_hints_job(const CliServersJobCfg *args)
{
    if (args->size < sizeof(PanelsHintsJob))
    {
        return;
    }
    // the call reads the job's bytes where the jobs ring hands them, for as long as it runs
    const PanelsHintsJob *const job = (const PanelsHintsJob *)args->job;
    // the hints found, and the scratch of their sort after them, in a cell of this call
    CliHint *const hint =
        g_platform_guard->temporary_buf_alloc(2ULL * CLI_HINTS_MAX * sizeof(CliHint), g_cli_servers_owner);
    if (hint == NULL)
    {
        return;
    }
    PanelsHintsFound found = {job, hint, 0u, 0};
    if (job->full[0] != '\0')
    {
        (void)cli_servers_hints(&(CliServersHintsCfg){
            .path = job->full, .from = job->first, .to = job->last, .each_hinted = panels_hint_put, .context = &found});
    }
    if (((job->wanted & CLI_HINTS_PARAMETERS) != 0u) && (job->path[0] != '\0') && !cli_command_line_remote())
    {
        (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = job->key, .each = panels_hints_tree_text,
                         .context = &found);
    }
    found.count = EMBED_CALL(panels_hints_ordered, PanelsHintsCtx, .found = &found);
    const PanelsHintsLanded head = {job->ask, found.count};
    const unsigned long long bytes = (unsigned long long)found.count * sizeof(CliHint);
    const CarcerMovableEntry *const landed =
        g_platform_guard->movable_buf_alloc(sizeof(head) + bytes, g_cli_servers_owner);
    if (landed != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = landed, .src = &head, .bytes = sizeof(head)});
        if (bytes != 0ULL)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = landed, .offset = sizeof(head), .src = hint, .bytes = bytes});
        }
    }
    g_platform_guard->buf_release(hint, g_cli_servers_owner);
    if (landed == NULL)
    {
        return;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_hints_ticket, 1u);
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, cli_ticket_epoch(), ticket);
    // Explicit cast carries the cell's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)landed;
    // the entry of the ticket a lap back comes free first, as the hover's worker waits for it
    for (;;)
    {
        const unsigned int woken = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_hints_wake);
        if (cli_ticket_room(&s_hints_ring, ticket))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_hints_wake, .seen = woken);
    }
    embed_word seen = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_hints_turnstiles, address,
                     &s_hints_ring, stamp, &seen);
    // Explicit cast carries the entry, read only, as the ring's job
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_hints_turnstiles, address,
                     &s_hints_ring, stamp, (void *)(embed_word)landed, &seen);
}

// On the view thread: the call pops every answer on the ring in the order of its ticket. The answer to the last ask
// becomes the hints shown, and the takes stop. The call drops an answer to an earlier ask. Each cell goes back, and
// its ring entry comes free
void panels_hints_answers_taken(const PanelsCtx *args)
{
    (void)args;
    panels_hints_ring_positioned();
    // Explicit cast carries the ring's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&s_hints_ring;
    embed_word stamp = 0u;
    while (cli_ticket_pushed(&s_hints_ring, s_hints_taken, &stamp))
    {
        void *job = NULL;
        embed_u64 seen = 0u;
        if (!EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_hints_turnstiles, address,
                        &s_hints_ring, stamp, &job, &seen))
        {
            break;
        }
        const CarcerMovableEntry *const landed = job;
        PanelsHintsLanded head;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = landed, .dst = &head, .bytes = sizeof(head)});
        if ((head.ask == g_cli_servers_panels.hints_ask) && (head.count <= CLI_HINTS_MAX))
        {
            if (head.count != 0u)
            {
                (void)g_platform_guard->movable_buf_read(
                    &(CarcerMovableCfg){.cell = landed,
                                        .offset = sizeof(head),
                                        .dst = s_hints_shown.hint,
                                        .bytes = (unsigned long long)head.count * sizeof(CliHint)});
            }
            g_cli_servers_panels.hints_changed = (s_hints_shown.count != 0u) || (head.count != 0u);
            s_hints_shown.count = head.count;
            memor.cpy(&(MemoriaCfg){
                .dst = s_hints_shown.key, .src = g_cli_servers_panels.hints_key, .bytes = sizeof(s_hints_shown.key)});
            g_cli_servers_panels.hints_take_ms = 0ULL;
        }
        (void)g_platform_guard->movable_buf_release(landed, g_cli_servers_owner);
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_hints_turnstiles,
                         &s_hints_ring, stamp, &seen);
        s_hints_taken += 1u;
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_hints_wake);
    }
}

// The first and the last line that an ask for the view's hints covers. These are the view's rows, and as many rows
// above them and below them, inside the text
EMBED_INLINE void panels_hints_lines(const PanelsHintsCtx *args)
{
    const unsigned long long top = g_cli_servers_panels.view_top;
    const unsigned long long rows = (g_cli_servers_panels.rows != 0u) ? g_cli_servers_panels.rows : 1ULL;
    const unsigned long long lines = g_cli_servers_panels.view_lines;
    unsigned long long *const range = args->range;
    range[0] = (top > rows) ? (top - rows) : 0ULL;
    range[1] = top + (2ULL * rows);
    range[1] = ((lines != 0ULL) && (range[1] >= lines)) ? (lines - 1ULL) : range[1];
}

// A frame of the view displayed. The hints shown can be for another text, or the view's rows can pass the lines of
// the last ask. Then the panels ask again once the view rests
void panels_hints_follow(const PanelsCtx *args)
{
    if (g_cli_servers_panels.hints_wanted == 0u)
    {
        return;
    }
    CliDocumentMarks marks;
    (void)cli_document_marks(args->key, &marks);
    const unsigned long long rows = (g_cli_servers_panels.rows != 0u) ? g_cli_servers_panels.rows : 1ULL;
    const unsigned long long top = g_cli_servers_panels.view_top;
    const unsigned long long lines = g_cli_servers_panels.view_lines;
    const unsigned long long bottom = ((lines != 0ULL) && (top + rows > lines)) ? (lines - 1ULL) : (top + rows - 1ULL);
    const int covered =
        (marks.serial == g_cli_servers_panels.hints_serial) && (top >= g_cli_servers_panels.hints_first) &&
        (bottom <= g_cli_servers_panels.hints_last) &&
        cellul.eq(&(CatenaFinitaCfg){
            .src = args->key, .other = g_cli_servers_panels.hints_key, .cap = sizeof(g_cli_servers_panels.hints_key)});
    if (!covered)
    {
        g_cli_servers_panels.hints_due_ms = cli_clock_milliseconds() + CLI_PANELS_VIEW_REST_MS;
    }
}

// The hints asked for on the lines about the view displayed. The ask goes to a worker, and the view thread goes on.
// It takes the answer at its own deadlines, until CLI_PANELS_HINTS_ANSWER_MS after the ask
void panels_hints_ask(const PanelsCtx *args)
{
    (void)args;
    g_cli_servers_panels.hints_due_ms = 0ULL;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    if ((key == NULL) || (g_cli_servers_panels.hints_wanted == 0u))
    {
        return;
    }
    PanelsHintsJob job;
    memor.set(&(MemoriaCfg){.dst = &job, .val = 0, .bytes = sizeof(job)});
    job.wanted = g_cli_servers_panels.hints_wanted;
    VerbaLinea keyed = {job.key, sizeof(job.key), 0ULL};
    mmgr_line_put(&keyed, key);
    if (mmgr_line_finish(&keyed) == 0ULL)
    {
        return;
    }
    if (!EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = key, .path_out = job.path))
    {
        job.path[0] = '\0';
    }
    if (!EMBED_CALL(cli_view_full_type.serve, CliViewFullTypeCfg, .key = key, .full_out = job.full))
    {
        job.full[0] = '\0';
    }
    unsigned long long range[2] = {0ULL, 0ULL};
    EMBED_CALL(panels_hints_lines, PanelsHintsCtx, .range = range);
    // a line of a text a view shows is below 2^32
    job.first = (unsigned int)range[0];
    job.last = (unsigned int)range[1];
    CliDocumentMarks marks;
    (void)cli_document_marks(key, &marks);
    g_cli_servers_panels.hints_ask += 1ULL;
    job.ask = g_cli_servers_panels.hints_ask;
    g_cli_servers_panels.hints_serial = marks.serial;
    g_cli_servers_panels.hints_first = range[0];
    g_cli_servers_panels.hints_last = range[1];
    memor.cpy(&(MemoriaCfg){.dst = g_cli_servers_panels.hints_key, .src = job.key, .bytes = sizeof(job.key)});
    const unsigned long long now_ms = cli_clock_milliseconds();
    if (EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = panels_hints_job, .job = &job,
                   .size = sizeof(job)))
    {
        g_cli_servers_panels.hints_asked_ms = now_ms;
        g_cli_servers_panels.hints_take_ms = now_ms + CLI_PANELS_HOVER_TAKE_MS;
    }
    else
    {
        // the jobs ring is full, and the next frame asks again
        g_cli_servers_panels.hints_key[0] = '\0';
    }
}

// The view thread takes the hints' answers, and the takes still to come wait for their deadline. The hints asked
// for come at their deadline. 1 where the hints shown changed
int panels_hints_step(const PanelsCtx *args)
{
    (void)args;
    const unsigned long long now_ms = cli_clock_milliseconds();
    EMBED_CALL(panels_hints_answers_taken, PanelsCtx, .at = 0u);
    if ((g_cli_servers_panels.hints_take_ms != 0ULL) && (now_ms >= g_cli_servers_panels.hints_take_ms))
    {
        g_cli_servers_panels.hints_take_ms =
            ((now_ms - g_cli_servers_panels.hints_asked_ms) < CLI_PANELS_HINTS_ANSWER_MS)
                ? now_ms + CLI_PANELS_HOVER_TAKE_MS
                : 0ULL;
    }
    if ((g_cli_servers_panels.hints_due_ms != 0ULL) && (now_ms >= g_cli_servers_panels.hints_due_ms))
    {
        EMBED_CALL(panels_hints_ask, PanelsCtx, .at = 0u);
    }
    const int changed = g_cli_servers_panels.hints_changed;
    g_cli_servers_panels.hints_changed = 0;
    return changed;
}

void cli_servers_panels_hints_want(const CliServersPanelsCfg *args)
{
    if (args->hints == g_cli_servers_panels.hints_wanted)
    {
        return;
    }
    // the hints shown go, an answer still to come drops, and the next step asks for the hints wanted
    g_cli_servers_panels.hints_wanted = args->hints;
    g_cli_servers_panels.hints_ask += 1ULL;
    g_cli_servers_panels.hints_key[0] = '\0';
    g_cli_servers_panels.hints_take_ms = 0ULL;
    g_cli_servers_panels.hints_changed = (s_hints_shown.count != 0u) || g_cli_servers_panels.hints_changed;
    s_hints_shown.count = 0u;
    g_cli_servers_panels.hints_due_ms = (args->hints != 0u) ? cli_clock_milliseconds() : 0ULL;
}

// The hints as the panels end: every answer pushed and not taken goes back, and no hint shows
void panels_hints_ended(void)
{
    g_cli_servers_panels.hints_ask += 1ULL;
    EMBED_CALL(panels_hints_answers_taken, PanelsCtx, .at = 0u);
    g_cli_servers_panels.hints_key[0] = '\0';
    g_cli_servers_panels.hints_due_ms = 0ULL;
    g_cli_servers_panels.hints_take_ms = 0ULL;
    s_hints_shown.count = 0u;
}

const CliHintsShown *cli_servers_panels_hints(void)
{
    return &s_hints_shown;
}
