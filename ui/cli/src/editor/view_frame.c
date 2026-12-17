// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_frame.c: the bracket pairs that the view reads, and the frame that the view builds of its rows. Also the
// view's map of changes, and its input.
#include "../../../../includes/messages/messages.h"
#include "view_internal.h"

// A bracket pair read for a view: the text's key, the file's path, and the text's serial and state count. Then the
// cursor of the read. The answer is the pair and whether one is there. `asked` numbers the request in the queue
struct ViewPairRead
{
    unsigned int asked;
    char key[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    unsigned long long serial;
    unsigned int states;
    CliPosition cursor;
    CliPosition pair[2];
    int found;
};

// The number of the last pair request lined up. A worker skips a request with a smaller number
static embed_atomic_u32 s_pair_asked;
// The answers on their way from the workers to the view thread: a ticket ring of movable cells, each an answer. The
// workers take tickets and push, and the view thread pops in order. Then its turnstiles, and its entries, the pairs'
// part of the rings block
static EmbedTurnstiles s_pair_turnstiles;
static EmbedTicketRing s_pair_ring;
static embed_atomic_u32 s_pair_ticket;
// On the view thread only: the next ticket popped, whether the ring is ready, the last answer taken, and the request it
// waits on
static embed_u32 s_pair_taken;
// the wake a worker sleeps on while every entry of the ring is in flight, raised as the view thread releases one
static CliWake s_pair_room = CLI_WAKE_INIT;
static int s_pair_ring_positioned;
static ViewPairRead s_pair_answer;
static ViewPairRead s_pair_request;

// The pair read over the lines about a cursor: the request, the state of the first line, and the first line and the
// cursor's line. Last, the pair and bracket the read finds
typedef struct
{
    ViewPairRead *read;
    const char *state;
    unsigned long long first;
    unsigned long long line;
    CliSymbolPosition found[2];
    int bracket;
} ViewPairLines;

// the bracket pair at the cursor read off the lines the document gives
static void view_pair_lines(const CliEachTextLengthCfg *args)
{
    ViewPairLines *const lines = (ViewPairLines *)args->context;
    // a place in a text a view shows is below 2^32 lines and columns
    lines->read->found =
        EMBED_CALL(cli_symbols_path_text_size_state.pair, CliSymbolsPathTextSizeStateCfg, .path = lines->read->path,
                   .state = (lines->state[0] != '\0') ? lines->state : "root", .text = args->text, .size = args->length,
                   .at_symbol_position = (CliSymbolPosition){(unsigned int)(lines->line - lines->first),
                                                             (unsigned int)lines->read->cursor.col},
                   .pair = lines->found, .bracket_pointer = &lines->bracket);
}

// The bracket pair at the cursor of `read` within `reach` lines of it, into its `pair` and `found`. The bracket that
// ends at the cursor comes first, else the one that starts at it, and the one it pairs with second. The lines read
// start from the state the tree keeps for the first of them. Returns whether a bracket of a pair stands at the cursor
// at all, which a wider reach may still pair
static int view_pair_within(const ViewCtx *args)
{
    args->read->found = 0;
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    (void)EMBED_CALL(cli_document_key_low.bounds, CliDocumentKeyLowCfg, .key = args->read->key, .low = &low,
                     .high = &high);
    const unsigned long long line = args->read->cursor.line;
    const unsigned long long reach = (line > args->reach) ? (line - args->reach) : 0ULL;
    const unsigned long long start = (reach > low) ? reach : low;
    const unsigned long long end =
        ((high != 0ULL) && ((line + args->reach) >= high)) ? (high - 1ULL) : (line + args->reach);
    const unsigned long long first = (start < line) ? start : line;
    const unsigned long long last = (end > line) ? end : line;
    char state[CLI_VIEW_STATE];
    state[0] = '\0';
    ViewPairLines lines = {args->read, state, first, line, {{0u, 0u}, {0u, 0u}}, 0};
    if (!EMBED_CALL(cli_document_key.lines_each, CliDocumentKeyCfg, .key = args->read->key, .first = first,
                    .last = last, .state = state, .capacity = sizeof(state), .each = view_pair_lines,
                    .context = &lines))
    {
        return 0;
    }
    for (unsigned int at = 0u; args->read->found && (at < 2u); at += 1u)
    {
        args->read->pair[at].line = first + lines.found[at].line;
        args->read->pair[at].col = lines.found[at].col;
    }
    return lines.bracket;
}

// The bracket pair at the cursor of `read`, into its `pair` and `found`. The read takes the cursor's line alone first,
// and a cursor on no bracket ends there, which is most cursor moves. A bracket at the cursor widens the reach a step at
// a time, to CLI_VIEW_PAIR_LINES above and below. It stops once its peer is in the lines read. `found` is 0 where no
// bracket of a pair is at the cursor, its peer lies past the reach, or the lines do not read
static void view_pair_read(const ViewCtx *args)
{
    static const unsigned long long s_reaches[] = {0ULL, 64ULL, 512ULL, CLI_VIEW_PAIR_LINES};
    int bracket = 1;
    for (unsigned int at = 0u; bracket && !args->read->found && (at < (sizeof(s_reaches) / sizeof(s_reaches[0])));
         at += 1u)
    {
        bracket = EMBED_CALL(view_pair_within, ViewCtx, .read = args->read, .reach = s_reaches[at]);
    }
}

// the request of `view` at its cursor, with the text's serial and its state count, into `read`
static void view_pair_request(const ViewCtx *args)
{
    memor.set(&(MemoriaCfg){.dst = args->read, .val = 0, .bytes = sizeof(*args->read)});
    memor.cpy(&(MemoriaCfg){.dst = args->read->key, .src = args->view_read->key, .bytes = sizeof(args->read->key)});
    memor.cpy(&(MemoriaCfg){.dst = args->read->path, .src = args->view_read->path, .bytes = sizeof(args->read->path)});
    args->read->serial = args->serial;
    args->read->states = args->states;
    args->read->cursor = args->view_read->cursor;
}

// whether `one` and `other` ask for the same pair: the same text, serial, state count and cursor
static int view_pair_same(const ViewCtx *args)
{
    return (args->pair_one->serial == args->pair_other->serial) &&
           (args->pair_one->states == args->pair_other->states) &&
           (args->pair_one->cursor.line == args->pair_other->cursor.line) &&
           (args->pair_one->cursor.col == args->pair_other->cursor.col) &&
           cellul.eq(
               &(CatenaFinitaCfg){.src = args->pair_one->key, .other = args->pair_other->key, .cap = CLI_NAME_MAX_LEN});
}

// the bracket pair at the cursor, into `pair`, as view_pair_read reads it on the caller's thread: 1, or 0 where none
int view_pair(const ViewCtx *args)
{
    ViewPairRead read;
    EMBED_CALL(view_pair_request, ViewCtx, .view_read = args->view_read, .serial = 0ULL, .states = 0u, .read = &read);
    EMBED_CALL(view_pair_read, ViewCtx, .read = &read);
    args->pair[0] = read.pair[0];
    args->pair[1] = read.pair[1];
    return read.found;
}

// A worker reads the pair a request asks for. It skips a request that a later one replaces. The answer goes into a
// movable cell of its own. The worker pushes the cell's entry on the answers' ring under a ticket of its own. A cell
// the ring has no entry for goes back. The view thread wakes as when the walk colors lines
static void view_pair_job(const CliServersJobCfg *args)
{
    if (args->size < sizeof(ViewPairRead))
    {
        return;
    }
    ViewPairRead *const read = g_platform_guard->temporary_buf_alloc(sizeof(ViewPairRead), g_cli_views_owner);
    if (read == NULL)
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = read, .src = args->job, .bytes = sizeof(*read)});
    if (read->asked != EMBED_ATOMIC_LOAD(&s_pair_asked))
    {
        g_platform_guard->buf_release(read, g_cli_views_owner);
        return;
    }
    EMBED_CALL(view_pair_read, ViewCtx, .read = read);
    // the answer written to a movable cell of its own, whose entry the view thread takes
    const CarcerMovableEntry *const landed = g_platform_guard->movable_buf_alloc(sizeof(*read), g_cli_views_owner);
    if (landed != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = landed, .src = read, .bytes = sizeof(*read)});
    }
    g_platform_guard->buf_release(read, g_cli_views_owner);
    if (landed == NULL)
    {
        return;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_pair_ticket, 1u);
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the cell's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)landed;
    embed_word seen = 0u;
    // The entry comes free once the view thread takes and releases the answer a lap before it. This worker sleeps on
    // the room's wake until then, and the view thread's pops stay in the order of the tickets
    for (;;)
    {
        const unsigned int room = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_pair_room);
        if (ticket_order_room(&s_pair_ring, ticket) &&
            EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_pair_turnstiles, address,
                       &s_pair_ring, stamp, &seen))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_pair_room, .seen = room);
    }
    // Explicit cast carries the entry, read only, as the ring's job
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_pair_turnstiles, address, &s_pair_ring,
                     stamp, (void *)(embed_word)landed, &seen);
    cli_document_colored_wake();
}

// On the view thread: every answer pushed, popped in the order of its ticket, and the newest ask kept as the answer.
// Each cell goes back, and its entry comes free
void view_pair_answers_taken(void)
{
    if (!s_pair_ring_positioned)
    {
        EMBED_CALL(
            embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &s_pair_ring,
            (EmbedTicketRingSlot *)(void *)EMBED_CALL(cli_rings.part, CliRingsPartCfg, .part = CLI_RINGS_VIEW_PAIRS),
            CLI_VIEW_PAIR_SHIFT);
        s_pair_ring_positioned = 1;
    }
    // Explicit cast carries the ring's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&s_pair_ring;
    embed_word stamp = 0u;
    while (ticket_order_pushed(&s_pair_ring, s_pair_taken, &stamp))
    {
        void *job = NULL;
        embed_u64 seen = 0u;
        if (!EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_pair_turnstiles, address,
                        &s_pair_ring, stamp, &job, &seen))
        {
            break;
        }
        const CarcerMovableEntry *const landed = job;
        ViewPairRead answer;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = landed, .dst = &answer, .bytes = sizeof(answer)});
        (void)g_platform_guard->movable_buf_release(landed, g_cli_views_owner);
        if (answer.asked >= s_pair_answer.asked)
        {
            s_pair_answer = answer;
        }
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_pair_turnstiles,
                         &s_pair_ring, stamp, &seen);
        s_pair_taken += 1u;
        // a worker asleep for the entry's room wakes to it
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_pair_room);
    }
}

// The bracket pair at the cursor, into `pair`. The view keeps the last answer. It asks again only where the cursor,
// the text's serial or the count of the text's states moved since then. The view thread lines the read up
// for a worker and goes on with no pair displayed. The worker's answer shows in the frame the view thread takes next
EMBED_INLINE int view_pair_retained(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliDocumentMarks marks;
    (void)cli_document_marks(view->key, &marks);
    const unsigned long long serial = marks.serial;
    const unsigned int states = marks.states;
    const int same = view->pair_known && (view->pair_serial == serial) && (view->pair_states == states) &&
                     (view->pair_cursor.line == view->cursor.line) && (view->pair_cursor.col == view->cursor.col);
    if (!same)
    {
        ViewPairRead wanted;
        EMBED_CALL(view_pair_request, ViewCtx, .view_read = view, .serial = serial, .states = states, .read = &wanted);
        view_pair_answers_taken();
        view->pair_found = 0;
        if (EMBED_CALL(view_pair_same, ViewCtx, .pair_one = &s_pair_answer, .pair_other = &wanted))
        {
            view->pair_found = s_pair_answer.found;
            view->pair[0] = s_pair_answer.pair[0];
            view->pair[1] = s_pair_answer.pair[1];
            view->pair_known = 1;
            view->pair_serial = serial;
            view->pair_states = states;
            view->pair_cursor = view->cursor;
        }
        else if (!EMBED_CALL(view_pair_same, ViewCtx, .pair_one = &s_pair_request, .pair_other = &wanted))
        {
            // the add returns the count before it, and this request takes the count after it
            wanted.asked = (unsigned int)EMBED_ATOMIC_ADD_32(&s_pair_asked, 1u) + 1u;
            if (EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = view_pair_job, .job = &wanted,
                           .size = sizeof(wanted)))
            {
                s_pair_request = wanted;
            }
        }
    }
    args->pair[0] = view->pair[0];
    args->pair[1] = view->pair[1];
    return view->pair_found;
}

// the place among the frame's rows `displayed` of the first row at or past the line `line`, by a binary search
EMBED_INLINE unsigned long long view_rows_find(const ViewCtx *args)
{
    unsigned long long low = 0ULL;
    unsigned long long high = args->displayed->count;
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        if (args->displayed->number[middle] < args->line)
        {
            low = middle + 1ULL;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// A fold of the text kept among those seen where it opens on one of the frame's rows. The call comes here in a job of
// the documents, and reads no line there
static void view_fold_visit(const CliFoldEachCfg *args)
{
    CliViewFoldsSeen *const folds = args->context;
    const unsigned long long low =
        EMBED_CALL(view_rows_find, ViewCtx, .displayed = folds->displayed, .line = args->first);
    if ((low < folds->displayed->count) && (folds->displayed->number[low] == args->first) &&
        (folds->count < folds->displayed->count))
    {
        folds->seen[folds->count] = (CliViewFoldSeen){args->first, args->last, args->displayed};
        folds->count += 1ULL;
    }
}

// The frame's rows from the line `line` filled into `rows_out`: each line on display from it, past a closed fold's
// lines. Where the view wraps its lines, each line is a row for each part of it. There are `count` rows at max, and
// none past the text's `max` lines
EMBED_INLINE void view_rows_fill(const ViewCtx *args)
{
    CliViewRows *const displayed = args->rows_out;
    ViewWrapRow wrapped[CLI_VIEW_WRAP_ROWS];
    for (unsigned long long line = args->line; (displayed->count < args->count) && (line < args->max);)
    {
        const unsigned int parts = (displayed->from != NULL) ? EMBED_CALL(view_wrap, ViewCtx, .view = args->view,
                                                                          .line = line, .wrap_out = wrapped)
                                                             : 1u;
        for (unsigned int part = 0u; (part < parts) && (displayed->count < args->count); part += 1u)
        {
            if (displayed->from != NULL)
            {
                displayed->from[displayed->count] = wrapped[part].from;
                displayed->skip[displayed->count] = wrapped[part].skip;
                displayed->to[displayed->count] = wrapped[part].to;
            }
            displayed->number[displayed->count] = line;
            displayed->count += 1ULL;
        }
        const unsigned long long next =
            EMBED_CALL(view_down, ViewCtx, .view_read = args->view_read, .line = line, .count = 1ULL);
        if (next <= line)
        {
            break;
        }
        line = next;
    }
}

// The rows' texts of a paged text put in the frame after the bytes `out` holds, each cut at `width` columns. The lines
// read a run of consecutive rows at a time
EMBED_INLINE void view_frame_paged(const ViewCtx *args)
{
    const CliViewRows *const displayed = args->displayed;
    CliViewFrame *const frame = args->frame;
    VerbaLinea *const bytes = args->out;
    for (unsigned long long at = 0ULL; at < displayed->count;)
    {
        unsigned long long end = at;
        while ((end + 1ULL < displayed->count) && (displayed->number[end + 1ULL] == displayed->number[end] + 1ULL))
        {
            end += 1ULL;
        }
        unsigned long long count = 0ULL;
        char *const cell = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = args->key,
                                      .from = displayed->number[at], .to = displayed->number[end] + 1ULL,
                                      .line = displayed->text + at, .count = &count, .owner = g_cli_views_owner);
        for (unsigned long long each = at; each <= end; each += 1ULL)
        {
            const char *const row_text = ((cell != NULL) && ((each - at) < count)) ? displayed->text[each] : "";
            const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = row_text, .cap = CLI_POOL_BYTES});
            // the columns a view shows are below 2^32
            const unsigned long long cut = EMBED_CALL(cli_edits_line.text_byte_get, CliEditsLineCfg, .line = row_text,
                                                      .size = whole, .col = (unsigned int)args->width);
            frame->row[each] = (CliViewFrameRow){displayed->number[each], bytes->at, cut};
            memor.cpy(&(MemoriaCfg){.dst = frame->bytes + bytes->at, .src = row_text, .bytes = cut});
            bytes->at += cut;
        }
        g_platform_guard->buf_release(cell, g_cli_views_owner);
        at = end + 1ULL;
    }
}

// The rows' texts of a text the store holds put in the frame after the bytes `out` holds, each cut at `width` units.
// The read runs as a job of the store
EMBED_INLINE void view_frame_stored_read(const ViewCtx *args)
{
    const CliViewRows *const displayed = args->displayed;
    CliViewFrame *const frame = args->frame;
    VerbaLinea *const bytes = args->out;
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    for (unsigned long long at = 0ULL; at < displayed->count; at += 1ULL)
    {
        const unsigned long long line = displayed->number[at];
        unsigned long long whole = 0ULL;
        if ((one != NULL) && (line < one->lines.lines))
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = one->lines.lengths, .offset = line * sizeof(whole), .dst = &whole, .bytes = sizeof(whole)});
        }
        // a wrapped row holds its line through its own last unit
        const unsigned long long reach = (displayed->to != NULL) ? displayed->to[at] : args->width;
        const unsigned long long units = (whole < reach) ? whole : reach;
        // the rows go in from the frame's row `at`, the rows displayed or the sticky rows after them
        CliViewFrameRow *const row = &frame->row[args->at + at];
        *row = (CliViewFrameRow){line, bytes->at, 0ULL, (displayed->from != NULL) ? displayed->from[at] : 0ULL,
                                 (displayed->skip != NULL) ? displayed->skip[at] : 0ULL};
        // the row's units copied out into a cell of the temporary tier and written as UTF-8
        unsigned short *const copied =
            (units != 0ULL) ? g_platform_guard->temporary_buf_alloc(units * sizeof(*copied), g_cli_views_owner) : NULL;
        if (copied != NULL)
        {
            const unsigned long long began = bytes->at;
            {
                unsigned long long line_start = 0ULL;
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = (&one->lines)->starts,
                                                                             .offset = line * sizeof(line_start),
                                                                             .dst = &line_start,
                                                                             .bytes = sizeof(line_start)});
                (void)g_platform_guard->movable_buf_read(
                    &(CarcerMovableCfg){.cell = (&one->lines)->units,
                                        .offset = line_start * sizeof(unsigned short),
                                        .dst = copied,
                                        .bytes = units * sizeof(unsigned short)});
            }
            EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = bytes, .units = copied,
                       .count = units);
            row->length = bytes->at - began;
            g_platform_guard->buf_release(copied, g_cli_views_owner);
        }
    }
}

// the rows' text, as a job of the store
static void view_frame_stored_job(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    const ViewStoreCall *const call = (const ViewStoreCall *)context;
    view_frame_stored_read(call->args);
}

EMBED_INLINE void view_frame_stored(const ViewCtx *args)
{
    ViewStoreCall call = {args, 0};
    cli_document_run(view_frame_stored_job, &call);
}

// The folds that open on the frame's rows put in it, each with whether the view has it closed. Where it shows the line
// it closes on, that line's text goes after the bytes `out` holds. It has no blanks at either end, and the rest stops
// at `width` units
EMBED_INLINE void view_frame_folds(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliViewFrame *const frame = args->frame;
    VerbaLinea *const bytes = args->out;
    for (unsigned long long at = 0ULL; at < args->folds->count; at += 1ULL)
    {
        const CliViewFoldSeen *const one_fold = &args->folds->seen[at];
        int closed = 0;
        for (unsigned int each = 0u; each < view->folds; each += 1u)
        {
            CliViewFold each_fold = {0ULL, 0ULL};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = view->fold,
                                    .offset = (unsigned long long)each * sizeof(each_fold),
                                    .dst = &each_fold,
                                    .bytes = sizeof(each_fold)});
            closed = closed || (each_fold.first == one_fold->first);
        }
        frame->fold[at] = (CliViewFrameFold){
            one_fold->first, one_fold->last, one_fold->displayed, closed, bytes->at - frame->closers, 0ULL};
        if (!one_fold->displayed)
        {
            continue;
        }
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = one_fold->last);
        unsigned short *const units = EMBED_CALL(view_units_copy, ViewCtx, .view_read = view);
        if (units == NULL)
        {
            continue;
        }
        unsigned long long start = 0ULL;
        unsigned long long end = length;
        while ((start < end) && EMBED_CALL(view_blank_unit, ViewCtx, .unit = units[start]))
        {
            start += 1ULL;
        }
        while ((end > start) && EMBED_CALL(view_blank_unit, ViewCtx, .unit = units[end - 1ULL]))
        {
            end -= 1ULL;
        }
        const unsigned long long displayed = ((end - start) < args->width) ? (end - start) : args->width;
        const unsigned long long began = bytes->at;
        EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = bytes, .units = units + start,
                   .count = displayed);
        g_platform_guard->buf_release(units, g_cli_views_owner);
        frame->fold[at].closer_length = bytes->at - began;
    }
}

// find's state put in the frame: its query as UTF-8, `count` bytes at max, and its replace text, `bytes` bytes at
// max. Then its choices, and its matches on the frame's rows
EMBED_INLINE void view_frame_find(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    CliViewFrame *const frame = args->frame;
    VerbaLinea query_line = {frame->find.query, args->count, 0ULL};
    unsigned short *const units = EMBED_CALL(view_query_copy, ViewCtx, .view_read = view);
    if (units != NULL)
    {
        EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &query_line, .units = units,
                   .count = view->find_length);
        g_platform_guard->buf_release(units, g_cli_views_owner);
    }
    frame->find.query_length = query_line.at;
    // the replace text as UTF-8, `replace_bytes` bytes at max, where its field shows
    VerbaLinea replace_line = {frame->find.replace, args->bytes, 0ULL};
    unsigned short *const replace_units =
        view->replace_open ? EMBED_CALL(view_query_copy, ViewCtx, .view_read = view, .replace = 1) : NULL;
    if (replace_units != NULL)
    {
        EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &replace_line,
                   .units = replace_units, .count = view->replace_length);
        g_platform_guard->buf_release(replace_units, g_cli_views_owner);
    }
    frame->find.replace_open = view->replace_open;
    frame->find.replace_length = replace_line.at;
    frame->find.replace_at = view->replace_at;
    frame->find.focus = view->find_focus;
    frame->find.at = view->find_at;
    frame->find.regex = view->find_regex;
    frame->find.match_case = view->find_case;
    frame->find.word_text = view->find_word;
    frame->find.count = view->matches;
    frame->find.current = view->current;
    unsigned long long (*const match)[3] = EMBED_CALL(view_matches_copy, ViewCtx, .view_read = view);
    for (unsigned long long at = 0ULL; (match != NULL) && (at < view->matches); at += 1ULL)
    {
        const unsigned long long low =
            EMBED_CALL(view_rows_find, ViewCtx, .displayed = args->displayed, .line = match[at][0]);
        if ((low < args->displayed->count) && (args->displayed->number[low] == match[at][0]))
        {
            frame->match[frame->matches][0] = match[at][0];
            frame->match[frame->matches][1] = match[at][1];
            frame->match[frame->matches][2] = match[at][2];
            frame->matches += 1ULL;
        }
    }
    g_platform_guard->buf_release(match, g_cli_views_owner);
}

// whether the line's text is its brace alone, blanks either side left off
EMBED_INLINE int view_brace_line(const ViewCtx *args)
{
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = args->line);
    unsigned int braces = 0u;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        unsigned short unit = 0u;
        if (at < args->view->line_length)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = args->view->line_units, .offset = at * sizeof(unit), .dst = &unit, .bytes = sizeof(unit)});
        }
        if (unit == '{')
        {
            braces += 1u;
        }
        else if (!EMBED_CALL(view_blank_unit, ViewCtx, .unit = unit))
        {
            return 0;
        }
    }
    return braces == 1u;
}

// The sticky rows' lines into `sticky`, CLI_VIEW_STICKY_MAX at max. They are the head lines of the regions the first
// row under the sticky rows is inside, outermost first. A region that opens on a line of its brace alone takes the line
// before it as its head. The rows pinned hide as many rows, and the first row under them moves down as the search
// finds them, until the count rests. A paged text carries none. Returns how many
EMBED_INLINE unsigned int view_stickies(const ViewCtx *args)
{
    const CliViewRows *const displayed = args->displayed;
    unsigned int count = 0u;
    if (args->view->paged || !g_view_sticky)
    {
        return 0u;
    }
    for (unsigned int pass = 0u; pass < CLI_VIEW_STICKY_MAX; pass += 1u)
    {
        if (count >= displayed->count)
        {
            break;
        }
        const unsigned long long under = displayed->number[count];
        unsigned int opener[CLI_VIEW_STICKY_MAX];
        // a line number the window shows is far inside what an unsigned int holds
        const unsigned int opened =
            EMBED_CALL(cli_document_key_line.openers, CliDocumentKeyLineCfg, .key = args->view->key,
                       .line = (unsigned int)under, .opener = opener, .max_u32 = CLI_VIEW_STICKY_MAX);
        unsigned int found = 0u;
        for (unsigned int at = 0u; at < opened; at += 1u)
        {
            unsigned long long head = opener[at];
            if ((head != 0ULL) && EMBED_CALL(view_brace_line, ViewCtx, .view = args->view, .line = head))
            {
                head -= 1ULL;
            }
            // a head the rows on display already hold, or one in the list already, gets no pin
            if ((head >= under) || ((found != 0u) && (args->sticky[found - 1u] == head)))
            {
                continue;
            }
            args->sticky[found] = head;
            found += 1u;
        }
        if (found == count)
        {
            break;
        }
        count = found;
    }
    return count;
}

static int cli_view_input_run(const CliViewInputCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("view-frame.no-view-open-under"));
        return 0;
    }
    const int reserved = EMBED_CALL(view_input_taken, ViewCtx, .view = view, .key = args->key, .input = args->input,
                                    .err_msg = args->err_msg);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    // In the remote mode the far imp applies the same input to its own view of the file
    if (cli_command_line_remote())
    {
        cli_remote_view_input(args->key, args->input);
    }
    return reserved;
}

// One call of cli_view_input as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewInputCfg *args;
    int result;
} CliViewsJobViewInput;

// the job of cli_view_input, run by the thread that holds the claim of the views
static void cli_view_input_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewInput *const call = (CliViewsJobViewInput *)context;
    call->result = cli_view_input_run(call->args);
}

int cli_view_input(const CliViewInputCfg *args)
{
    CliViewsJobViewInput call = {args, 0};
    cli_view_run(cli_view_input_job, &call);
    return call.result;
}

// The frame `frame_read` of `bytes` bytes, built in a cell of this call, kept in the movable cell of the view `view`.
// The view reuses its cell where the frame fits, and takes one of the frame's size where it does not. The places of
// the frame's lists go into the view's layout. Returns 1, or 0 where no cell is there to take
EMBED_INLINE int view_frame_cell_written(const ViewCtx *args)
{
    CliView *const view = args->view;
    const CliViewFrame *const frame = args->frame_read;
    if ((view->frame == NULL) || (view->frame_capacity < args->bytes))
    {
        (void)g_platform_guard->movable_buf_release(view->frame, g_cli_views_owner);
        view->frame = g_platform_guard->movable_buf_alloc(args->bytes, g_cli_views_owner);
        view->frame_capacity = (view->frame != NULL) ? args->bytes : 0ULL;
    }
    view->frame_bytes = (view->frame != NULL) ? args->bytes : 0ULL;
    if (view->frame == NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = view->frame, .offset = 0ULL, .src = frame, .bytes = args->bytes});
    const unsigned char *const base = (const unsigned char *)(const void *)frame;
    view->frame_layout =
        (ViewFrameLayout){(unsigned long long)((const unsigned char *)(const void *)frame->row - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->fold - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->match - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->column_offset - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->find.query - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->find.replace - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->bytes - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->other - base)};
    return 1;
}

// The frame of the view `view`, a copy of the record, which the caller writes back. The view builds it in a cell of
// this call, and keeps it in its movable cell. Returns the frame's bytes, or 0 where no cell is there to take
EMBED_INLINE unsigned long long view_frame_made(const ViewCtx *args)
{
    CliView *const view = args->view;
    view->seq += 1ULL;
    EMBED_CALL(view_folds_refresh, ViewCtx, .view = view);
    const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
    const unsigned long long last_line = (lines != 0ULL) ? lines - 1ULL : 0ULL;
    view->top =
        EMBED_CALL(view_displayed_up, ViewCtx, .view_read = view, .line = (view->top < lines) ? view->top : last_line);
    const unsigned long long from = view->top;
    // the rows the view shows whole, and the rows a scroll part of a line down shows past them
    const unsigned long long rows = ((view->rows != 0u) ? view->rows : 1u) + CLI_VIEW_ROWS_PAST;
    if (view->find_open)
    {
        EMBED_CALL(view_search, ViewCtx, .view = view);
    }
    // The row numbers and texts that the folds and a paged text's lines read through, and the folds seen, while the
    // frame takes its layout. They lie in a cell of the temporary tier, given back before the frame goes out. There
    // are the rows, and the sticky rows after them.
    // Where the view wraps its lines, each row's start, the cells before it and its end come after those
    const unsigned long long capacity = rows + CLI_VIEW_STICKY_MAX;
    const int wrapping = EMBED_CALL(view_wrapping, ViewCtx, .view_read = view);
    const unsigned long long wrap_bytes = wrapping ? capacity * 3ULL * sizeof(unsigned long long) : 0ULL;
    unsigned long long *const number = g_platform_guard->temporary_buf_alloc(
        (capacity * (sizeof(unsigned long long) + sizeof(const char *) + sizeof(CliViewFoldSeen))) + wrap_bytes,
        g_cli_views_owner);
    if (number == NULL)
    {
        return 0ULL;
    }
    const char **const text = (const char **)(void *)(number + capacity);
    CliViewFoldSeen *const seen = (CliViewFoldSeen *)(void *)(text + capacity);
    unsigned long long *const wrap_from = wrapping ? (unsigned long long *)(void *)(seen + capacity) : NULL;
    CliViewRows displayed = {number,
                             text,
                             0ULL,
                             wrap_from,
                             wrapping ? wrap_from + capacity : NULL,
                             wrapping ? wrap_from + (2ULL * capacity) : NULL};
    EMBED_CALL(view_rows_fill, ViewCtx, .view = view, .view_read = view, .rows_out = &displayed, .line = from,
               .count = rows, .max = lines);
    const unsigned long long to = (displayed.count != 0ULL) ? displayed.number[displayed.count - 1ULL] + 1ULL : from;
    unsigned long long sticky[CLI_VIEW_STICKY_MAX];
    const unsigned int stickies =
        EMBED_CALL(view_stickies, ViewCtx, .view = view, .displayed = &displayed, .sticky = sticky);
    // the text's colors serial, read before the rows' runs are, as the pair reads the text's serial
    CliDocumentMarks marks;
    (void)cli_document_marks(view->key, &marks);
    const unsigned int colors_serial = marks.colors;
    // the folds that open on the rows
    CliViewFoldsSeen folds = {&displayed, seen, 0ULL};
    (void)EMBED_CALL(cli_document_context.folds_each, CliDocumentContextCfg, .key = view->key,
                     .each_fold_each = view_fold_visit, .context = &folds);
    // The frame in one cell: the rows, the folds, the matches among the rows, find's query, and the rows' text and the
    // closers. A row holds its line from its start to the view's last column: the first column and the view's columns
    // after it. A closer holds the view's columns. Each is three bytes a unit at max. A unit is never narrower than a
    // cell. Thus a row cut at that many units holds every cell the view shows
    const unsigned long long columns = (view->columns != 0u) ? view->columns : CLI_VIEW_UNSIZED_COLUMNS;
    view->left = wrapping ? 0ULL : view->left;
    const unsigned long long reach = view->left + columns;
    const unsigned long long matches_max = view->find_open ? view->matches : 0ULL;
    const unsigned long long query_bytes = view->find_open ? ((3ULL * view->find_length) + 1ULL) : 1ULL;
    const unsigned long long replace_bytes =
        (view->find_open && view->replace_open) ? ((3ULL * view->replace_length) + 1ULL) : 1ULL;
    // a wrapped row holds its line through its own last unit, and the rows on display hold the sum of their units
    unsigned long long held = displayed.count * reach;
    if (wrapping)
    {
        held = 0ULL;
        for (unsigned long long at = 0ULL; at < displayed.count; at += 1ULL)
        {
            held += displayed.to[at];
        }
    }
    const unsigned long long text_bytes = (held + (stickies * reach) + (folds.count * columns)) * 3ULL;
    // the column widths updated from the rows before the view computes any cell index; one column offset per column
    EMBED_CALL(view_column_width_update, ViewCtx, .view = view, .displayed = &displayed);
    const unsigned long long column_count = (view->table != 0u) ? view->column_count + 1ULL : 0ULL;
    // the cursors beside the view's own that have a place or a selection on the rows' lines
    const unsigned int others =
        EMBED_CALL(view_cursors_frame, ViewCtx, .view_read = view, .first = from, .last = to, .frame = NULL);
    // The view builds the frame in a cell of this call, and then keeps it in its movable cell. It reuses that cell
    // where the frame fits, and takes a larger one where it does not
    const unsigned long long frame_bytes =
        sizeof(CliViewFrame) + ((displayed.count + stickies) * sizeof(CliViewFrameRow)) +
        (folds.count * sizeof(CliViewFrameFold)) + (matches_max * 3ULL * sizeof(unsigned long long)) +
        (column_count * sizeof(unsigned long long)) + (others * sizeof(CliViewFrameCursor)) + query_bytes +
        replace_bytes + text_bytes;
    CliViewFrame *const frame = g_platform_guard->temporary_buf_alloc(frame_bytes, g_cli_views_owner);
    if (frame == NULL)
    {
        g_platform_guard->buf_release(number, g_cli_views_owner);
        return 0ULL;
    }
    memor.set(&(MemoriaCfg){.dst = frame, .val = 0, .bytes = sizeof(*frame)});
    frame->row = (CliViewFrameRow *)(void *)(frame + 1);
    frame->fold = (CliViewFrameFold *)(void *)(frame->row + displayed.count + stickies);
    frame->match = (unsigned long long (*)[3])(void *)(frame->fold + folds.count);
    frame->column_offset = (unsigned long long *)(void *)(frame->match + matches_max);
    frame->other = (CliViewFrameCursor *)(void *)(frame->column_offset + column_count);
    frame->others =
        EMBED_CALL(view_cursors_frame, ViewCtx, .view_read = view, .first = from, .last = to, .frame = frame);
    frame->find.query = (char *)(void *)(frame->other + others);
    frame->find.replace = frame->find.query + query_bytes;
    frame->bytes = frame->find.replace + replace_bytes;
    // The table's characters and column offsets. The field at column index `k` begins at the cell offset
    // `column_offset[k]`. That is the sum of the previous offset, the previous column's width and one cell for the
    // delimiter. The offset at the column count is the cell after the last column. A column count is far inside what an
    // unsigned int represents
    frame->table = view->table;
    frame->table_quote = view->table_quote;
    frame->column_count = (column_count != 0ULL) ? (unsigned int)(column_count - 1ULL) : 0u;
    for (unsigned int at = 0u; at < (unsigned int)column_count; at += 1u)
    {
        frame->column_offset[at] =
            (at == 0u) ? 0ULL
                       : frame->column_offset[at - 1u] + 1ULL +
                             EMBED_CALL(view_column_width, ViewCtx, .view_read = view, .count_u32 = at - 1u);
    }
    frame->colors_serial = colors_serial;
    frame->seq = view->seq;
    frame->top = view->top;
    frame->lines = lines;
    frame->from = (displayed.count != 0ULL) ? displayed.number[0] : from;
    // a count of rows a window shows is far inside what an unsigned int represents
    frame->count = (unsigned int)displayed.count;
    frame->stickies = stickies;
    VerbaLinea bytes = {frame->bytes, text_bytes, 0ULL};
    if (view->paged)
    {
        EMBED_CALL(view_frame_paged, ViewCtx, .key = view->key, .displayed = &displayed, .frame = frame, .out = &bytes,
                   .width = reach);
    }
    else
    {
        EMBED_CALL(view_frame_stored, ViewCtx, .key = view->key, .displayed = &displayed, .frame = frame, .out = &bytes,
                   .width = reach);
    }
    // the grid's width as the view knows it: the max cells of any line it showed, each row's line measured whole
    for (unsigned long long at = 0ULL; at < displayed.count; at += 1ULL)
    {
        const unsigned long long line = displayed.number[at];
        const unsigned long long cells =
            EMBED_CALL(view_cell_get, ViewCtx, .view = view, .line = line,
                       .col = EMBED_CALL(view_length, ViewCtx, .view = view, .line = line));
        view->widest = (cells > view->widest) ? cells : view->widest;
    }
    frame->left = view->left;
    frame->widest = view->widest;
    // the closers after the rows' text; a count of folds among the rows is far inside what an unsigned int represents
    frame->folds = (unsigned int)folds.count;
    frame->closers = bytes.at;
    EMBED_CALL(view_frame_folds, ViewCtx, .view = view, .folds = &folds, .frame = frame, .out = &bytes,
               .width = columns);
    frame->cursor = view->cursor;
    frame->cursor_past = view->past;
    frame->anchor = view->anchor;
    frame->has_pair = EMBED_CALL(view_pair_retained, ViewCtx, .view = view, .pair = frame->pair);
    // a tab's use the settings give is 1 or 0, and -1 where they give none
    frame->indent_tabs = ((view->indent.tabs == 0) || (view->indent.tabs == 1)) ? view->indent.tabs : -1;
    frame->indent_size = EMBED_CALL(view_tab, ViewCtx, .view_read = view);
    frame->find.open = view->find_open;
    frame->find.current = -1LL;
    if (view->find_open)
    {
        EMBED_CALL(view_frame_find, ViewCtx, .view_read = view, .displayed = &displayed, .frame = frame,
                   .count = query_bytes, .bytes = replace_bytes);
    }
    // the sticky rows after the rows on display, their lines listed after the rows', and the read of runs takes them
    // too
    if (stickies != 0u)
    {
        CliViewRows pinned = {displayed.number + displayed.count, displayed.text + displayed.count, stickies};
        for (unsigned int at = 0u; at < stickies; at += 1u)
        {
            pinned.number[at] = sticky[at];
            pinned.text[at] = "";
        }
        EMBED_CALL(view_frame_stored, ViewCtx, .key = view->key, .displayed = &pinned, .frame = frame, .out = &bytes,
                   .width = reach, .at = displayed.count);
        displayed.count += stickies;
    }
    // The lines from the top to the last row's are the lines the walk passes runs on for. The rows' runs read a run of
    // rows at a time
    if (view->paged)
    {
        (void)EMBED_CALL(cli_document_key_from.page, CliDocumentKeyFromCfg, .key = view->key, .from = from, .to = to);
    }
    else
    {
        (void)EMBED_CALL(cli_document_key_from.cache, CliDocumentKeyFromCfg, .key = view->key, .from = from, .to = to);
    }
    // the rows' lines walked where they save no runs yet; the window reads each row's runs from the document by its
    // line
    const int walked = EMBED_CALL(cli_document_runs.runs_walk, CliDocumentRunsCfg, .key = view->key,
                                  .number = displayed.number, .count = displayed.count, .mirrored = 1);
    g_platform_guard->buf_release(number, g_cli_views_owner);
    memor.cpy(
        &(MemoriaCfg){.dst = frame->key,
                      .src = view->key,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = view->key, .cap = CLI_NAME_MAX_LEN - 1u}) + 1u});
    const int retained =
        walked && EMBED_CALL(view_frame_cell_written, ViewCtx, .view = view, .frame_read = frame, .bytes = frame_bytes);
    g_platform_guard->buf_release(frame, g_cli_views_owner);
    if (!retained)
    {
        return 0ULL;
    }
    if ((g_view_watcher != NULL) && (g_view_watcher->drawn != NULL))
    {
        const CliViewDrawn drawn = {view->key, view->cursor, view->top, lines, view->rows};
        g_view_watcher->drawn(&drawn);
    }
    return frame_bytes;
}

static unsigned long long cli_view_frame_build_run(const CliViewAtCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        return 0ULL;
    }
    const unsigned long long bytes = EMBED_CALL(view_frame_made, ViewCtx, .view = view);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    return bytes;
}

// One call of cli_view_frame_build as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    unsigned long long result;
} CliViewsJobViewFrameBuild;

// the job of cli_view_frame_build, run by the thread that holds the claim of the views
static void cli_view_frame_build_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewFrameBuild *const call = (CliViewsJobViewFrameBuild *)context;
    call->result = cli_view_frame_build_run(call->args);
}

unsigned long long cli_view_frame_build(const CliViewAtCfg *args)
{
    CliViewsJobViewFrameBuild call = {args, 0};
    cli_view_run(cli_view_frame_build_job, &call);
    return call.result;
}

static unsigned long long cli_view_frame_bytes_run(const CliViewAtCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    return ((view != NULL) && (view->frame != NULL)) ? view->frame_bytes : 0ULL;
}

// One call of cli_view_frame_bytes as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    unsigned long long result;
} CliViewsJobViewFrameBytes;

// the job of cli_view_frame_bytes, run by the thread that holds the claim of the views
static void cli_view_frame_bytes_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewFrameBytes *const call = (CliViewsJobViewFrameBytes *)context;
    call->result = cli_view_frame_bytes_run(call->args);
}

unsigned long long cli_view_frame_bytes(const CliViewAtCfg *args)
{
    CliViewsJobViewFrameBytes call = {args, 0};
    cli_view_run(cli_view_frame_bytes_job, &call);
    return call.result;
}

static const CliViewFrame *cli_view_frame_read_run(const CliViewAtCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if ((view == NULL) || (view->frame == NULL) || (args->frame_out == NULL) || (args->capacity < view->frame_bytes))
    {
        return NULL;
    }
    unsigned char *const base = args->frame_out;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = view->frame, .offset = 0ULL, .dst = base, .bytes = view->frame_bytes});
    // the frame's lists point into the caller's buffer at the places the view kept
    CliViewFrame *const frame = (CliViewFrame *)(void *)base;
    const ViewFrameLayout *const layout = &view->frame_layout;
    frame->row = (CliViewFrameRow *)(void *)(base + layout->row);
    frame->fold = (CliViewFrameFold *)(void *)(base + layout->fold);
    frame->match = (unsigned long long (*)[3])(void *)(base + layout->match);
    frame->column_offset = (unsigned long long *)(void *)(base + layout->column_offset);
    frame->find.query = (char *)(base + layout->query);
    frame->find.replace = (char *)(base + layout->replace);
    frame->bytes = (char *)(base + layout->bytes);
    frame->other = (CliViewFrameCursor *)(void *)(base + layout->other);
    return frame;
}

// One call of cli_view_frame_read as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    const CliViewFrame *result;
} CliViewsJobViewFrameRead;

// the job of cli_view_frame_read, run by the thread that holds the claim of the views
static void cli_view_frame_read_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewFrameRead *const call = (CliViewsJobViewFrameRead *)context;
    call->result = cli_view_frame_read_run(call->args);
}

const CliViewFrame *cli_view_frame_read(const CliViewAtCfg *args)
{
    CliViewsJobViewFrameRead call = {args, NULL};
    cli_view_run(cli_view_frame_read_job, &call);
    return call.result;
}

static unsigned long long cli_view_top_run(const CliViewAtCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    return (view != NULL) ? view->top : 0ULL;
}

// One call of cli_view_top as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    unsigned long long result;
} CliViewsJobViewTop;

// the job of cli_view_top, run by the thread that holds the claim of the views
static void cli_view_top_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewTop *const call = (CliViewsJobViewTop *)context;
    call->result = cli_view_top_run(call->args);
}

unsigned long long cli_view_top(const CliViewAtCfg *args)
{
    CliViewsJobViewTop call = {args, 0};
    cli_view_run(cli_view_top_job, &call);
    return call.result;
}

static int cli_view_cursor_run(const CliViewCursorCfg *args)
{
    CliPosition *cursor = args->cursor;
    CliPosition *anchor = args->anchor;
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        return 0;
    }
    if (cursor != NULL)
    {
        *cursor = view->cursor;
    }
    if (anchor != NULL)
    {
        *anchor = view->anchor;
    }
    return 1;
}

// One call of cli_view_cursor as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewCursorCfg *args;
    int result;
} CliViewsJobViewCursor;

// the job of cli_view_cursor, run by the thread that holds the claim of the views
static void cli_view_cursor_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewCursor *const call = (CliViewsJobViewCursor *)context;
    call->result = cli_view_cursor_run(call->args);
}

int cli_view_cursor(const CliViewCursorCfg *args)
{
    CliViewsJobViewCursor call = {args, 0};
    cli_view_run(cli_view_cursor_job, &call);
    return call.result;
}

// The minimap's map the views keep: its movable cell, NULL for none, the cell's bytes, and the head written at the
// cell's start. A map built again goes into the same cell while the lines fit it
static const CarcerMovableEntry *s_view_map;
static unsigned long long s_view_map_capacity;
static CliDocumentMapHead s_view_map_head;

void cli_view_map_release(const CliViewMapCfg *args)
{
    (void)args;
    (void)g_platform_guard->movable_buf_release(s_view_map, g_cli_views_owner);
    s_view_map = NULL;
    s_view_map_capacity = 0ULL;
    s_view_map_head = (CliDocumentMapHead){0ULL, 0u, 0u};
}

static int cli_view_map_place_run(const CliViewMapCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        cli_view_map_release(args);
        return 0;
    }
    const unsigned int tab = (view->indent.tabs == 1) ? EMBED_CALL(view_tab, ViewCtx, .view_read = view) : 1u;
    s_view_map = (view->table != 0u)
                     ? EMBED_CALL(view_table_map_alloc, ViewCtx, .view = view, .first = args->first, .last = args->last,
                                  .entry = s_view_map, .capacity_pointer = &s_view_map_capacity)
                     : EMBED_CALL(cli_document_map.map_alloc, CliDocumentMapCfg, .key = args->key, .first = args->first,
                                  .last = args->last, .tab = tab, .owner = g_cli_views_owner, .map = s_view_map,
                                  .capacity = &s_view_map_capacity);
    s_view_map_head = (CliDocumentMapHead){0ULL, 0u, 0u};
    if (s_view_map != NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_view_map, .offset = 0ULL, .dst = &s_view_map_head, .bytes = sizeof(s_view_map_head)});
    }
    return s_view_map != NULL;
}

// One call of cli_view_map_place as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewMapCfg *args;
    int result;
} CliViewsJobViewMapPlace;

// the job of cli_view_map_place, run by the thread that holds the claim of the views
static void cli_view_map_place_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewMapPlace *const call = (CliViewsJobViewMapPlace *)context;
    call->result = cli_view_map_place_run(call->args);
}

int cli_view_map_place(const CliViewMapCfg *args)
{
    CliViewsJobViewMapPlace call = {args, 0};
    cli_view_run(cli_view_map_place_job, &call);
    return call.result;
}

// the places of the first bar of the map's line `line` and of the line after it into `pair`: 1, or 0 where the map
// holds no line `line`
static int view_map_line_places(unsigned long long line, unsigned int pair[2])
{
    if ((s_view_map == NULL) || (line < s_view_map_head.from) ||
        (line >= (s_view_map_head.from + (unsigned long long)s_view_map_head.count)))
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_view_map,
                            .offset = CLI_DOCUMENT_MAP_LINE_AT(line - s_view_map_head.from),
                            .dst = pair,
                            .bytes = 2u * sizeof(unsigned int)});
    return 1;
}

unsigned int cli_view_map_line_bars(const CliViewMapCfg *args)
{
    unsigned int pair[2] = {0u, 0u};
    if (!view_map_line_places(args->line, pair))
    {
        return 0u;
    }
    const unsigned int bars = pair[1] - pair[0];
    const unsigned int count = (bars < args->capacity) ? bars : args->capacity;
    // the line's bars lie together in the map, and one read takes them all
    const int read = (count != 0u) && g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                                          .cell = s_view_map,
                                          .offset = CLI_DOCUMENT_MAP_BAR_AT(s_view_map_head.count, pair[0]),
                                          .dst = args->bars_out,
                                          .bytes = (unsigned long long)count * sizeof(CliDocumentMapBar)});
    return read ? count : 0u;
}

int cli_view_map_lines(const CliViewMapCfg *args)
{
    *args->from_out = s_view_map_head.from;
    *args->count_out = s_view_map_head.count;
    return s_view_map != NULL;
}
