// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch.c: the walk of a stored text that the tree colors as a branch. The walk applies its grammar a line at
// a time. It passes on the runs of each line that it colors. It saves with the line the state that the walk colored it
// from, and the state that it ends in.
//
// The walk works out from a line, the first of the view, the nearest lines first, below before above at each
// distance. A run of lines below enters in the state that the line above it ends in. A run above starts from root, as
// far above as it reaches. The walk colors the lines after a run again until one enters in the same state as before.
//
// Once it colored every line, the walk colors again a line that enters in a state that the line above does not end
// in. It does so until each line enters in the state that the line above ends in, root for the first. Only the lines
// colored go on.
//
// The walk goes over a paged text in the same way, once the view mirrors some of its lines. It reads the lines through
// the pages, as far as their index read. It colors every line, and only the runs of the lines that the view mirrors go
// on.
//
// As the walk colors each line, it saves with it the regions that the roles of its grammar open and close on it. Once
// it colored every line of a text, and its regions moved since, its folds go on. A fold is a region from the line that
// it opens on to the last line that the fold hides. For a paged text, they are those that meet the lines that the view
// mirrors.
//
// Each step of the walk runs as a job of the store. It claims each batch of lines, and copies out its lines and the
// state that the first enters in. Then it colors the copies in an own work of the coloring, inside the same job. It
// puts what the coloring found in where the text did not move in that time.
//
// Thus the walk, the views and the reads color at once, each on its own thread. No call that reads a text waits on
// them. The walk runs on as many threads as the machine has processors to spare, each on one text at a time. Every
// coloring passes its colors on in the order that they went in
//
// This file holds the states, the lines and the runs of the walk. The file document_branch_color.c colors the lines.
// The file document_branch_reads.c holds the reads of what the walk colored.
#include "document_branch_internal.h"

CliDocColored g_document_colored;
int g_document_threaded;
unsigned int g_document_walkers_max;
CliBranchWalker g_document_walkers[CLI_DOC_WALKERS + 1u];

// the cell of the state at the place `at` among the text's states, NULL past them
EMBED_INLINE const CarcerMovableEntry *branch_state_cell(const DocumentBranchCtx *args)
{
    const CarcerMovableEntry *cell = NULL;
    if ((args->one_read->state_cells != NULL) && (args->at < args->one_read->state_count))
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->one_read->state_cells,
                                .offset = (unsigned long long)args->at * sizeof(const CarcerMovableEntry *),
                                .dst = &cell,
                                .bytes = sizeof(const CarcerMovableEntry *)});
    }
    return cell;
}

// the state at the place `at` among the states of the text, copied into `text_out`, CLI_DOC_STATE bytes, ended by a
// NUL. The return is its length, 0 with an empty text where no state is there
unsigned long long branch_state_text(const DocumentBranchCtx *args)
{
    args->text_out[0] = '\0';
    const CarcerMovableEntry *const cell =
        EMBED_CALL(branch_state_cell, DocumentBranchCtx, .one_read = args->one_read, .at = args->at);
    if (cell == NULL)
    {
        return 0ULL;
    }
    const embed_word measured = g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = cell});
    const unsigned long long length = (measured < CLI_DOC_STATE) ? measured : (CLI_DOC_STATE - 1ULL);
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = cell, .dst = args->text_out, .bytes = length});
    args->text_out[length] = '\0';
    return length;
}

// The work cell `work` made ready for `at_u64` bytes. The cell stays where it holds them. Else it goes back, and a new
// one takes its place with half the bytes again as room. Returns the cell, or NULL where the cells cannot meet it
void *branch_work_room(const DocumentBranchCtx *args)
{
    BranchWork *const work = args->work;
    if ((work->cell == NULL) || (work->room < args->at_u64))
    {
        g_platform_guard->persistent_buf_release(work->cell, g_cli_editor_owner);
        const unsigned long long room = args->at_u64 + (args->at_u64 / 2ULL);
        work->cell = g_platform_guard->temporary_buf_alloc(room, g_cli_editor_owner);
        work->room = (work->cell != NULL) ? room : 0ULL;
    }
    return work->cell;
}

// The record of the runs saved at `place` read into a cell of the temporary tier. Where the caller gives the cell
// `work`, the record goes into it and the cell stays the caller's. Else the record goes into a cell sized to it that
// goes back with persistent_buf_release. Returns the cell, or NULL where the cells cannot meet it
unsigned int *branch_record_alloc(const DocumentBranchCtx *args)
{
    unsigned int runs = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->one_read->run,
                                                            .offset = (unsigned long long)args->place * sizeof(runs),
                                                            .dst = &runs,
                                                            .bytes = sizeof(runs)});
    const unsigned long long words = CLI_DOC_RECORD_HEAD + (2ULL * runs);
    unsigned int *const record =
        (args->work != NULL) ? EMBED_CALL(branch_work_room, DocumentBranchCtx, .work = args->work,
                                          .at_u64 = words * sizeof(unsigned int))
                             : g_platform_guard->temporary_buf_alloc(words * sizeof(unsigned int), g_cli_editor_owner);
    if (record != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->one_read->run,
                                .offset = (unsigned long long)args->place * sizeof(*record),
                                .dst = record,
                                .bytes = words * sizeof(*record)});
    }
    return record;
}

// The line `line_number` of `one_read`'s record read out of the runs' cell into one of the temporary tier. It goes
// into `work` or a cell of its own, as branch_record_alloc reads it. The record's place goes into `place_out` and the
// line's length into `length_out`. Returns the cell, or NULL where the line has no record or the cells cannot meet it
unsigned int *branch_line_record(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one_read->lines;
    unsigned int place = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->one_read->lines.words,
        .offset = (((unsigned long long)(CLI_DOC_WORD_RUNS)*args->one_read->lines.lines) + (args->line_number)) *
                  sizeof(place),
        .dst = &place,
        .bytes = sizeof(place)});
    *args->place_out = place;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = lines->lengths,
                                                            .offset = args->line_number * sizeof(*args->length_out),
                                                            .dst = args->length_out,
                                                            .bytes = sizeof(*args->length_out)});
    return (place != CLI_DOC_NO_RUNS) ? EMBED_CALL(branch_record_alloc, DocumentBranchCtx, .one_read = args->one_read,
                                                   .place = place, .work = args->work)
                                      : NULL;
}

// `bytes` of zeros written from `at` of the movable cell `cell`, a block at a time
EMBED_INLINE void branch_cell_zeroed(const DocumentBranchCtx *args)
{
    static const unsigned char s_zeros[4096];
    for (unsigned long long done = 0ULL; done < args->bytes; done += sizeof(s_zeros))
    {
        const unsigned long long step =
            ((args->bytes - done) < sizeof(s_zeros)) ? (args->bytes - done) : sizeof(s_zeros);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->entry, .offset = args->at_u64 + done, .src = s_zeros, .bytes = step});
    }
}
// the hash of `length` bytes of `text`, FNV-1a over its bytes
unsigned int branch_state_hash(const DocumentBranchCtx *args)
{
    unsigned int hash = 2166136261u;
    for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
    {
        hash = (hash ^ (unsigned char)args->text[at]) * 16777619u;
    }
    return hash;
}

// whether the state at the place `at` among the text's states is `length` bytes of `text`
EMBED_INLINE int branch_state_is(const DocumentBranchCtx *args)
{
    const CarcerMovableEntry *const cell =
        EMBED_CALL(branch_state_cell, DocumentBranchCtx, .one_read = args->one_read, .at = args->at);
    // the call compares the length of the state first, so that a state that the text only starts differs from it
    return (cell != NULL) && (g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = cell}) == args->length) &&
           (g_platform_guard->movable_buf_compare(
                &(CarcerMovableCfg){.cell = cell, .src = args->text, .bytes = args->length + 1ULL}) == 0);
}

// the order of two places, by their hash: below 0, 0 or above 0
static int branch_place_order(const void *left, const void *right)
{
    const BranchStatePlace *const one = (const BranchStatePlace *)left;
    const BranchStatePlace *const other = (const BranchStatePlace *)right;
    return (one->hash < other->hash) ? -1 : ((one->hash > other->hash) ? 1 : 0);
}

// the place `at` of the index's order read
static BranchStatePlace branch_index_place(const CliStoredText *one, unsigned int at)
{
    BranchStatePlace place = {0u, 0u};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one->state_index,
                                                            .offset = (unsigned long long)at * sizeof(BranchStatePlace),
                                                            .dst = &place,
                                                            .bytes = sizeof(place)});
    return place;
}

// the number of the state of `length` bytes of `text`, of the hash `hash`, CLI_DOC_NONE where the text has none. The
// call looks in the run first, then in the order from the first place of the hash, which a binary search finds
static unsigned int branch_index_found(const DocumentBranchCtx *args, unsigned int hash, unsigned long long length)
{
    const CliStoredText *const one = args->one;
    BranchStatePlace run[CLI_DOC_STATE_RUN];
    if (one->state_run != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one->state_index,
                                .offset = (unsigned long long)CLI_DOC_STATES_MAX * sizeof(BranchStatePlace),
                                .dst = run,
                                .bytes = (unsigned long long)one->state_run * sizeof(BranchStatePlace)});
    }
    for (unsigned int each = 0u; each < one->state_run; each += 1u)
    {
        if ((run[each].hash == hash) && EMBED_CALL(branch_state_is, DocumentBranchCtx, .one_read = one,
                                                   .at = run[each].place, .text = args->text, .length = length))
        {
            return run[each].place;
        }
    }
    unsigned int low = 0u;
    unsigned int high = one->state_ordered;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (branch_index_place(one, middle).hash < hash)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    for (unsigned int each = low; each < one->state_ordered; each += 1u)
    {
        const BranchStatePlace place = branch_index_place(one, each);
        if (place.hash != hash)
        {
            break;
        }
        if (EMBED_CALL(branch_state_is, DocumentBranchCtx, .one_read = one, .at = place.place, .text = args->text,
                       .length = length))
        {
            return place.place;
        }
    }
    return CLI_DOC_NONE;
}

// the run of the index, where it is full, sorted once and merged into the order from its end. The call does that
// through a cell of the temporary tier that holds the order and the run. The return is 1, or 0 where the cells cannot
// meet it
static int branch_index_merged(CliStoredText *one)
{
    if (one->state_run < CLI_DOC_STATE_RUN)
    {
        return 1;
    }
    const unsigned int count = one->state_ordered + one->state_run;
    BranchStatePlace *const order =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(BranchStatePlace), g_cli_editor_owner);
    if (order == NULL)
    {
        return 0;
    }
    BranchStatePlace run[CLI_DOC_STATE_RUN];
    BranchStatePlace room[CLI_DOC_STATE_RUN];
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = one->state_index, .dst = order, .bytes = (unsigned long long)count * sizeof(BranchStatePlace)});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = one->state_index,
                            .offset = (unsigned long long)CLI_DOC_STATES_MAX * sizeof(BranchStatePlace),
                            .dst = run,
                            .bytes = sizeof(run)});
    (void)memor.sort(&(MemoriaCfg){.dst = run,
                                   .scratch = room,
                                   .count = CLI_DOC_STATE_RUN,
                                   .bytes = sizeof(BranchStatePlace),
                                   .order = branch_place_order});
    unsigned int from_order = one->state_ordered;
    unsigned int from_run = CLI_DOC_STATE_RUN;
    unsigned int to = count;
    while (from_run != 0u)
    {
        const int order_first = (from_order != 0u) && (order[from_order - 1u].hash > run[from_run - 1u].hash);
        to -= 1u;
        if (order_first)
        {
            from_order -= 1u;
            order[to] = order[from_order];
        }
        else
        {
            from_run -= 1u;
            order[to] = run[from_run];
        }
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = one->state_index, .src = order, .bytes = (unsigned long long)count * sizeof(BranchStatePlace)});
    g_platform_guard->persistent_buf_release(order, g_cli_editor_owner);
    one->state_ordered = count;
    one->state_run = 0u;
    return 1;
}

// the state at the place `at`, of the hash `hash`, put at the end of the index's run, which has room for it
EMBED_INLINE void branch_index_append(const DocumentBranchCtx *args)
{
    const BranchStatePlace place = {args->hash_u32, args->at};
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = args->one->state_index,
        .offset = ((unsigned long long)CLI_DOC_STATES_MAX + args->one->state_run) * sizeof(BranchStatePlace),
        .src = &place,
        .bytes = sizeof(place)});
    args->one->state_run += 1u;
}

// the index and the cells of the states, taken at their max where they are untaken. The return is 1, or 0 where the
// cells cannot meet them or the text holds CLI_DOC_STATES_MAX states
EMBED_INLINE int branch_index_init(const DocumentBranchCtx *args)
{
    if (args->one->state_indexed == 0u)
    {
        const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(
            (CLI_DOC_STATES_MAX + CLI_DOC_STATE_RUN) * sizeof(BranchStatePlace), g_cli_editor_owner);
        if (cell == NULL)
        {
            return 0;
        }
        const CarcerMovableEntry *const cells =
            g_platform_guard->movable_buf_alloc(CLI_DOC_STATES_MAX * sizeof(const CarcerMovableEntry *), g_cli_editor_owner);
        if (cells == NULL)
        {
            (void)g_platform_guard->movable_buf_release(cell, g_cli_editor_owner);
            return 0;
        }
        args->one->state_index = cell;
        args->one->state_cells = cells;
        args->one->state_indexed = 1u;
        args->one->state_ordered = 0u;
        args->one->state_run = 0u;
    }
    return (args->one->state_count + 1u) <= CLI_DOC_STATES_MAX;
}

// the place of the state `text` among the states of the text, found by its hash, with the place found last tried
// first. The call writes it after them where it is not there. The return is the place of root where the cells cannot
// meet it, with the colors of the text refused
unsigned int branch_state(const DocumentBranchCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES});
    if ((args->one->state_count != 0u) && EMBED_CALL(branch_state_is, DocumentBranchCtx, .one_read = args->one,
                                                     .at = args->one->state_last, .text = args->text, .length = length))
    {
        return args->one->state_last;
    }
    if (!branch_index_init(args))
    {
        args->one->refused = 1;
        return CLI_DOC_ROOT;
    }
    const unsigned int hash = EMBED_CALL(branch_state_hash, DocumentBranchCtx, .text = args->text, .length = length);
    const unsigned int found = branch_index_found(args, hash, length);
    if (found != CLI_DOC_NONE)
    {
        args->one->state_last = found;
        return found;
    }
    if ((args->one->state_count >= CLI_DOC_STATES_MAX) || !branch_index_merged(args->one))
    {
        args->one->refused = 1;
        return CLI_DOC_ROOT;
    }
    // the state in a cell of its own, with the size of its text. Its identity goes after those of the states before
    // it, and its place is the number of states before it
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(length + 1ULL, g_cli_editor_owner);
    if (cell == NULL)
    {
        args->one->refused = 1;
        return CLI_DOC_ROOT;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell, .src = args->text, .bytes = length + 1ULL});
    const unsigned int at = args->one->state_count;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->one->state_cells,
                            .offset = (unsigned long long)at * sizeof(const CarcerMovableEntry *),
                            .src = &cell,
                            .bytes = sizeof(const CarcerMovableEntry *)});
    args->one->state_count += 1u;
    EMBED_CALL(branch_index_append, DocumentBranchCtx, .one = args->one, .at = at, .hash_u32 = hash);
    args->one->state_last = at;
    return at;
}

void cli_document_states_released(const CliDocumentCtx *args)
{
    CliStoredText *const one = args->one;
    for (unsigned int at = 0u; at < one->state_count; at += 1u)
    {
        const CarcerMovableEntry *const cell =
            EMBED_CALL(branch_state_cell, DocumentBranchCtx, .one_read = one, .at = at);
        (void)g_platform_guard->movable_buf_release(cell, g_cli_editor_owner);
    }
    one->state_count = 0u;
    one->state_ordered = 0u;
    one->state_run = 0u;
}

// the `count_u64` units at `units` written as UTF-8 into `out`, a surrogate pair read as the one character it makes
void branch_units_utf8(const DocumentBranchCtx *args)
{
    const unsigned short *const unit = args->units;
    const unsigned long long count = args->count_u64;
    unsigned long long place = 0ULL;
    while (place < count)
    {
        unsigned int character = unit[place];
        const int paired = (character >= 0xd800u) && (character < 0xdc00u) && ((place + 1ULL) < count) &&
                           (unit[place + 1ULL] >= 0xdc00u) && (unit[place + 1ULL] < 0xe000u);
        if (paired)
        {
            character = 0x10000u + ((character - 0xd800u) << 10u) + (unit[place + 1ULL] - 0xdc00u);
            place += 1ULL;
        }
        EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = args->out,
                   .character = character);
        place += 1ULL;
    }
}

// The line `line` of `lines` written as UTF-8 into `out`, a surrogate pair read as the one character it makes. Its
// units go into the work cell `work` where the caller gives one, and the cell stays the caller's. Else they go into a
// cell of their own that goes back before the call returns
void branch_line_append(const DocumentBranchCtx *args)
{
    unsigned int line = args->line;
    unsigned long long count = 0ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->lines->lengths, .offset = line * sizeof(count), .dst = &count, .bytes = sizeof(count)});
    unsigned short *const unit =
        (count == 0ULL)        ? NULL
        : (args->work != NULL) ? EMBED_CALL(branch_work_room, DocumentBranchCtx, .work = args->work,
                                            .at_u64 = count * sizeof(unsigned short))
                               : g_platform_guard->temporary_buf_alloc(count * sizeof(unsigned short), g_cli_editor_owner);
    if (unit == NULL)
    {
        return;
    }
    unsigned long long line_start = 0ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->lines->starts,
                                                            .offset = line * sizeof(line_start),
                                                            .dst = &line_start,
                                                            .bytes = sizeof(line_start)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->lines->units,
                                                            .offset = line_start * sizeof(unsigned short),
                                                            .dst = unit,
                                                            .bytes = count * sizeof(unsigned short)});
    EMBED_CALL(branch_units_utf8, DocumentBranchCtx, .units = unit, .count_u64 = count, .out = args->out);
    if (args->work == NULL)
    {
        g_platform_guard->persistent_buf_release(unit, g_cli_editor_owner);
    }
}

// the lines from `from` to `to` of `lines` written as UTF-8 into `text`, `capacity` bytes, each ended by a NUL and each
// line's start put into `line`
void branch_lines_write(const DocumentBranchCtx *args)
{
    VerbaLinea out = {args->text_out, args->capacity, 0ULL};
    // each line's units read into one work cell of the temporary tier, which goes back as the write ends
    BranchWork work = {NULL, 0ULL};
    for (unsigned int at = args->from; at < args->to; at += 1u)
    {
        args->line_characters[at - args->from] = args->text_out + out.at;
        EMBED_CALL(branch_line_append, DocumentBranchCtx, .lines = args->lines, .line = at, .out = &out, .work = &work);
        mmgr_line_ch(&out, '\0');
    }
    g_platform_guard->persistent_buf_release(work.cell, g_cli_editor_owner);
}

// the lines from `first` to `end` of a text read whole, `lines`, measured. The call puts into `read` the line after
// the last that `bytes` of their units reach, one at the least. Then the bytes that they take as UTF-8, with each unit
// written as three bytes at max, and the NUL of each line. This runs as a job of the store
unsigned long long branch_lines_measure(const DocumentBranchCtx *args)
{
    unsigned int *read = args->read;
    unsigned long long capacity = 1ULL;
    unsigned long long spent = 0ULL;
    unsigned int to = args->first;
    while ((to < args->end) && ((to == args->first) || (args->bytes == CLI_DOC_ALL_BYTES) || (spent < args->bytes)))
    {
        unsigned long long length = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->lines->lengths, .offset = to * sizeof(length), .dst = &length, .bytes = sizeof(length)});
        capacity += (3ULL * length) + 1ULL;
        spent += length + 1ULL;
        to += 1u;
    }
    *read = to;
    return capacity;
}

// the runs of a line colored in the range: the range marked as the one that colored it, and the line that it reached
void branch_runs_append(const DocumentBranchCtx *args)
{
    *args->range->any = 1;
    args->range->next = args->line + 1u;
}

// the runs the line `line_number` of `one_read` holds in its record, the record's place in the runs' cell into
// `place_out`: 0 with CLI_DOC_NO_RUNS where it has none
EMBED_INLINE unsigned int branch_line_runs(const DocumentBranchCtx *args)
{
    unsigned int place = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->one_read->lines.words,
        .offset = (((unsigned long long)(CLI_DOC_WORD_RUNS)*args->one_read->lines.lines) + (args->line_number)) *
                  sizeof(place),
        .dst = &place,
        .bytes = sizeof(place)});
    *args->place_out = place;
    unsigned int line_runs = 0u;
    if (place != CLI_DOC_NO_RUNS)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->one_read->run,
                                                                .offset = (unsigned long long)place * sizeof(line_runs),
                                                                .dst = &line_runs,
                                                                .bytes = sizeof(line_runs)});
    }
    return line_runs;
}

// the words of the runs that the lines of `one` save, gathered in the order of their lines. They go into a cell with
// their size, and `more` words after them. The cell takes the place of the cell that they were in. The return is 1, or
// 0 where the cells cannot meet it, with the runs and their places as they were. The call takes both cells before the
// place of a line moves, thus a refusal changes nothing
int branch_runs_capacity(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one->lines;
    // the words the lines' records take, each read off its head
    unsigned long long saved = 0ULL;
    for (unsigned int line = 0u; line < lines->lines; line += 1u)
    {
        unsigned int at = 0u;
        const unsigned int line_runs = EMBED_CALL(branch_line_runs, DocumentBranchCtx, .one_read = args->one,
                                                  .line_number = line, .place_out = &at);
        if (at != CLI_DOC_NO_RUNS)
        {
            saved += CLI_DOC_RECORD_HEAD + (2ULL * line_runs);
        }
    }
    // the cell holds the runs and the words added twice over. Thus the next saves fill the room before the call
    // gathers the runs again
    const unsigned long long capacity = 2ULL * (saved + args->more);
    if (capacity > 0xffffffffULL)
    {
        return 0;
    }
    // the records gathered in their lines' order in a work cell, then a cell sized to them and the words added
    unsigned int *const work = g_platform_guard->temporary_buf_alloc(capacity * sizeof(*work), g_cli_editor_owner);
    if (work == NULL)
    {
        return 0;
    }
    const CarcerMovableEntry *const moved =
        (capacity != 0ULL) ? g_platform_guard->movable_buf_alloc(capacity * sizeof(*work), g_cli_editor_owner) : NULL;
    if ((moved == NULL) && (capacity != 0ULL))
    {
        g_platform_guard->persistent_buf_release(work, g_cli_editor_owner);
        return 0;
    }
    unsigned int used = 0u;
    for (unsigned int line = 0u; line < lines->lines; line += 1u)
    {
        unsigned int at = 0u;
        // a line's runs lie within the words saved, which an unsigned int counts
        const unsigned int line_runs = EMBED_CALL(branch_line_runs, DocumentBranchCtx, .one_read = args->one,
                                                  .line_number = line, .place_out = &at);
        if (at != CLI_DOC_NO_RUNS)
        {
            const unsigned int words = CLI_DOC_RECORD_HEAD + (2u * line_runs);
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->one->run,
                                    .offset = (unsigned long long)at * sizeof(*work),
                                    .dst = work + used,
                                    .bytes = (unsigned long long)words * sizeof(*work)});
            {
                const unsigned int stored_value = used;
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = lines->words,
                    .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + line) * sizeof(stored_value),
                    .src = &stored_value,
                    .bytes = sizeof(stored_value)});
            }
            used += words;
        }
    }
    if (used != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = moved, .src = work, .bytes = (unsigned long long)used * sizeof(*work)});
    }
    g_platform_guard->persistent_buf_release(work, g_cli_editor_owner);
    (void)g_platform_guard->movable_buf_release(args->one->run, g_cli_editor_owner);
    args->one->run = moved;
    // a capacity checked above to be no more than an unsigned int counts
    args->one->run_capacity = (unsigned int)capacity;
    args->one->run_used = used;
    return 1;
}

// the runs of `leaves`, the line `line` of `one` as the walk named them, saved in place of those it saved, none where
// the cells cannot meet them
void branch_runs_save(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one->lines;
    {
        const unsigned int stored_value = CLI_DOC_NO_RUNS;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + args->line) * sizeof(stored_value),
            .src = &stored_value,
            .bytes = sizeof(stored_value)});
    }
    const unsigned long long words = CLI_DOC_RECORD_HEAD + (2ULL * args->leaves->runs);
    if (((args->one->run_used + words) > args->one->run_capacity) &&
        !EMBED_CALL(branch_runs_capacity, DocumentBranchCtx, .one = args->one, .more = words))
    {
        return;
    }
    const unsigned long long at = (unsigned long long)args->one->run_used * sizeof(unsigned int);
    const unsigned int head[CLI_DOC_RECORD_HEAD] = {args->leaves->runs, args->leaves->end};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->one->run, .offset = at, .src = head, .bytes = sizeof(head)});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->one->run,
                                                             .offset = at + sizeof(head),
                                                             .src = args->leaves->col,
                                                             .bytes = args->leaves->runs * sizeof(unsigned int)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->one->run,
                            .offset = at + sizeof(head) + (args->leaves->runs * sizeof(unsigned int)),
                            .src = args->leaves->name,
                            .bytes = args->leaves->runs * sizeof(unsigned int)});
    {
        const unsigned int stored_value = args->one->run_used;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + args->line) * sizeof(stored_value),
            .src = &stored_value,
            .bytes = sizeof(stored_value)});
    }
    // the words written lie within the capacity, which an unsigned int counts
    args->one->run_used += (unsigned int)words;
}

// whether the line `line` of `one` saves runs that it can hand on as they are. That is where the walk colored it, it
// saves runs, and the walk entered it in the state that the line above it ends in. Or the walk entered it from root,
// where the walk did not color that line
int branch_runs_existing(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one_read->lines;
    unsigned int word_1 = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = lines->words,
        .offset = (((unsigned long long)CLI_DOC_WORD_ENDED * lines->lines) + (args->line - 1u)) * sizeof(word_1),
        .dst = &word_1,
        .bytes = sizeof(word_1)});

    const unsigned int above = (args->line != 0u) ? word_1 : CLI_DOC_UNCOLORED;
    unsigned int begun = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = lines->words,
        .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + args->line) * sizeof(begun),
        .dst = &begun,
        .bytes = sizeof(begun)});
    unsigned int line_runs = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = lines->words,
        .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + args->line) * sizeof(line_runs),
        .dst = &line_runs,
        .bytes = sizeof(line_runs)});
    return (begun != CLI_DOC_UNCOLORED) && (line_runs != CLI_DOC_NO_RUNS) &&
           ((above == CLI_DOC_UNCOLORED) ? (begun == CLI_DOC_ROOT) : (begun == above));
}

// one name of the grammar of the text at `context` its roles read and saved among the text's roles at its place
static void branch_role_read(const CliNameEachCfg *args)
{
    const char *name = args->name;
    CliStoredText *const one = (CliStoredText *)args->context;
    if (args->place < one->roles_capacity)
    {
        const unsigned int roles =
            CLI_DOC_ROLES_KNOWN | EMBED_CALL(cli_symbols_query.name_roles, CliSymbolsQueryCfg, .name = name);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = one->roles,
                                .offset = (unsigned long long)args->place * sizeof(roles),
                                .src = &roles,
                                .bytes = sizeof(roles)});
    }
}

// every name of the grammar of `one`, with its roles read from its segments and saved among the roles of the text by
// its place. Above them goes one more than how many names before it count the depth of a pair, once for the grammar.
// A coloring copies them as it claims its lines. This runs as a job of the store
void branch_roles_read(const DocumentBranchCtx *args)
{
    const unsigned int names = (args->one->names != 0u) ? args->one->names : 1u;
    if (args->one->roles_complete || (names >= CLI_DOC_NONE))
    {
        return;
    }
    if (names != args->one->roles_capacity)
    {
        // the call reads the roles again over a cell with the size of the names counted
        (void)g_platform_guard->movable_buf_release(args->one->roles, g_cli_editor_owner);
        args->one->roles =
            g_platform_guard->movable_buf_alloc((unsigned long long)names * sizeof(unsigned int), g_cli_editor_owner);
        if (args->one->roles == NULL)
        {
            args->one->roles_capacity = 0u;
            return;
        }
        args->one->roles_capacity = names;
    }
    EMBED_CALL(branch_cell_zeroed, DocumentBranchCtx, .entry = args->one->roles, .at_u64 = 0ULL,
               .bytes = (unsigned long long)args->one->roles_capacity * sizeof(unsigned int));
    (void)EMBED_CALL(cli_highlight_key_context.names_each, CliHighlightKeyContextCfg, .key = args->one->grammar,
                     .each_name_each = branch_role_read, .context = args->one);
    unsigned int rank = 0u;
    for (unsigned int place = 0u; place < args->one->roles_capacity; place += 1u)
    {
        // the rank saved plus 1, a name's place among no more than CLI_DOC_RANKS
        unsigned int roles = 0u;
        if (place < args->one->roles_capacity)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->one->roles,
                                    .offset = (unsigned long long)(place) * sizeof(roles),
                                    .dst = &roles,
                                    .bytes = sizeof(roles)});
        }
        roles |= (rank < CLI_DOC_RANKS) ? ((rank + 1u) << CLI_DOC_RANK_AT) : 0u;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->one->roles,
                                                                 .offset = (unsigned long long)place * sizeof(roles),
                                                                 .src = &roles,
                                                                 .bytes = sizeof(roles)});
        rank += ((roles & CLI_ROLE_PAIR) != 0u) ? 1u : 0u;
    }
    args->one->roles_complete = 1;
}

// the roles that the name at `name` among the names of `leaves` gives a run. They are those that the text saved as the
// walk claimed the lines of the bundle, else read from its segments
unsigned int branch_roles(const DocumentBranchCtx *args)
{
    unsigned int name = args->name;
    return ((name < args->finding->roles_count) && ((args->finding->roles[name] & CLI_DOC_ROLES_KNOWN) != 0u))
               ? (args->finding->roles[name] & (CLI_DOC_ROLES_KNOWN - 1u))
               : EMBED_CALL(cli_symbols_query.name_roles, CliSymbolsQueryCfg,
                            .name = args->leaves->text + args->leaves->name_at[name]);
}

// how many of the names of `leaves` before the name at `name` count the depth of a pair. It is as the text saved it as
// the walk claimed the lines of the bundle, else counted
unsigned int branch_depth_rank(const DocumentBranchCtx *args)
{
    const unsigned int saved =
        (args->name < args->finding->roles_count) ? (args->finding->roles[args->name] >> CLI_DOC_RANK_AT) : 0u;
    if (saved != 0u)
    {
        return saved - 1u;
    }
    unsigned int rank = 0u;
    for (unsigned int before = 0u; before < args->name; before += 1u)
    {
        rank += ((EMBED_CALL(branch_roles, DocumentBranchCtx, .finding = args->finding, .leaves = args->leaves,
                             .name = before) &
                  CLI_ROLE_PAIR) != 0u)
                    ? 1u
                    : 0u;
    }
    return rank;
}

// a region that a run closes while none is open on its line. The first, where it is a `mark`, marks the line in
// `found_bits`. It counts among those that the line closes. While no leaf fills the line before it, it also counts
// among the `unled` closes
EMBED_INLINE void branch_region_unopened(const DocumentBranchCtx *args)
{
    unsigned int *const found = args->found_bits;
    unsigned int *const closes = args->closes_pointer;
    unsigned int *const unled = args->unled_pointer;
    *found |= ((*closes == 0u) && args->mark) ? CLI_DOC_REGION_MARK : 0u;
    *unled += (((*found & CLI_DOC_REGION_FILLED) == 0u) && (*unled < CLI_DOC_REGION_COUNT)) ? 1u : 0u;
    *closes += (*closes < CLI_DOC_REGION_COUNT) ? 1u : 0u;
}

// the regions of the leaves of one line, recorded as the regions of a line are. The call takes each run in turn. A
// region that it opens stays open until a run after it on the line closes it. One that it closes, which no run before
// it on the line opened, counts among those opened above
unsigned int branch_regions_get(const DocumentBranchCtx *args)
{
    unsigned int opens = 0u;
    unsigned int closes = 0u;
    unsigned int unled = 0u;
    unsigned int found = CLI_DOC_REGION_CLOSERS;
    for (unsigned int run = 0u; run < args->leaves->runs; run += 1u)
    {
        const unsigned int name = args->leaves->name[run];
        const unsigned int end = ((run + 1u) < args->leaves->runs) ? args->leaves->col[run + 1u] : args->leaves->end;
        const int mark = end <= args->leaves->col[run];
        const unsigned int roles =
            EMBED_CALL(branch_roles, DocumentBranchCtx, .finding = args->finding, .leaves = args->leaves, .name = name);
        if ((roles & CLI_ROLE_REGION_OPENS) != 0u)
        {
            opens += (opens < CLI_DOC_REGION_COUNT) ? 1u : 0u;
        }
        else if (((roles & CLI_ROLE_REGION_CLOSES) != 0u) && (opens > 0u))
        {
            opens -= 1u;
        }
        else if ((roles & CLI_ROLE_REGION_CLOSES) != 0u)
        {
            EMBED_CALL(branch_region_unopened, DocumentBranchCtx, .found_bits = &found, .closes_pointer = &closes,
                       .unled_pointer = &unled, .mark = mark);
        }
        // a leaf is a run its grammar names of a character or more, the empty name the first
        const int leaf = (name != 0u) && !mark;
        found &= (leaf && ((roles & CLI_ROLE_CLOSING) == 0u)) ? ~CLI_DOC_REGION_CLOSERS : ~0u;
        found |= leaf ? CLI_DOC_REGION_FILLED : 0u;
    }
    found &= (closes != 0u) ? ~0u : ~CLI_DOC_REGION_CLOSERS;
    return found | opens | (closes << CLI_DOC_REGION_CLOSES_AT) | (unled << CLI_DOC_REGION_UNLED_AT);
}
