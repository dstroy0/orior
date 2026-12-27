// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_lines.c: the calls of document_branch_lines.h, with the steps that only they take
#include "document_branch_lines.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_branch_states.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

EMBED_INLINE unsigned int branch_line_runs(const DocumentBranchCtx *args);

// The work cell `work` made ready for `at_u64` bytes. The cell stays where it holds them. Else it goes back, and a new
// one takes its place with half the bytes again as room. Returns the cell, or EMBED_NULL where the cells cannot meet it
void *document_branch_work_room(const DocumentBranchCtx *args)
{
    BranchWork *const work = args->work;
    if ((work->cell == EMBED_NULL) || (work->room < args->at_u64))
    {
        g_platform_guard->buf_release(work->cell, g_editor_owner);
        const unsigned long long room = args->at_u64 + (args->at_u64 / 2ULL);
        work->cell = g_platform_guard->temporary_buf_alloc(room, g_editor_owner);
        work->room = (work->cell != EMBED_NULL) ? room : 0ULL;
    }
    return work->cell;
}

// The record of the runs saved at `place` read into a cell of the temporary tier. Where the caller gives the cell
// `work`, the record goes into it and the cell stays the caller's. Else the record goes into a cell sized to it that
// goes back with buf_release. Returns the cell, or EMBED_NULL where the cells cannot meet it
unsigned int *document_branch_record_alloc(const DocumentBranchCtx *args)
{
    unsigned int runs = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->one_read->run,
                            .offset = (unsigned long long)args->place * EMBED_SIZEOF(runs),
                            .dst = &runs,
                            .bytes = EMBED_SIZEOF(runs)});
    const unsigned long long words = CLI_DOC_RECORD_HEAD + (2ULL * runs);
    unsigned int *const record =
        (args->work != EMBED_NULL)
            ? EMBED_CALL(document_branch_work_room, DocumentBranchCtx, .work = args->work,
                         .at_u64 = words * EMBED_SIZEOF(unsigned int))
            : g_platform_guard->temporary_buf_alloc(words * EMBED_SIZEOF(unsigned int), g_editor_owner);
    if (record != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->one_read->run,
                                .offset = (unsigned long long)args->place * EMBED_SIZEOF(*record),
                                .dst = record,
                                .bytes = words * EMBED_SIZEOF(*record)});
    }
    return record;
}

// The line `line_number` of `one_read`'s record read out of the runs' cell into one of the temporary tier. It goes
// into `work` or a cell of its own, as document_branch_record_alloc reads it. The record's place goes into `place_out`
// and the line's length into `length_out`. Returns the cell, or EMBED_NULL where the line has no record or the cells
// cannot meet it
unsigned int *document_branch_line_record(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one_read->lines;
    unsigned int place = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->one_read->lines.words,
        .offset = (((unsigned long long)(CLI_DOC_WORD_RUNS)*args->one_read->lines.lines) + (args->line_number)) *
                  EMBED_SIZEOF(place),
        .dst = &place,
        .bytes = EMBED_SIZEOF(place)});
    *args->place_out = place;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = lines->lengths,
                            .offset = args->line_number * EMBED_SIZEOF(*args->length_out),
                            .dst = args->length_out,
                            .bytes = EMBED_SIZEOF(*args->length_out)});
    return (place != DOC_NO_RUNS) ? EMBED_CALL(document_branch_record_alloc, DocumentBranchCtx,
                                               .one_read = args->one_read, .place = place, .work = args->work)
                                  : EMBED_NULL;
}

// `bytes` of zeros written from `at` of the movable cell `cell`, a block at a time
void document_branch_cell_zeroed(const DocumentBranchCtx *args)
{
    static const unsigned char s_zeros[4096];
    for (unsigned long long done = 0ULL; done < args->bytes; done += EMBED_SIZEOF(s_zeros))
    {
        const unsigned long long step =
            ((args->bytes - done) < EMBED_SIZEOF(s_zeros)) ? (args->bytes - done) : EMBED_SIZEOF(s_zeros);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->entry, .offset = args->at_u64 + done, .src = s_zeros, .bytes = step});
    }
}

// the `count_u64` units at `units` written as UTF-8 into `out`, a surrogate pair read as the one character it makes
void document_branch_units_utf8(const DocumentBranchCtx *args)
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
        EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = args->out, .character = character);
        place += 1ULL;
    }
}

// The line `line` of `lines` written as UTF-8 into `out`, a surrogate pair read as the one character it makes. Its
// units go into the work cell `work` where the caller gives one, and the cell stays the caller's. Else they go into a
// cell of their own that goes back before the call returns
void document_branch_line_append(const DocumentBranchCtx *args)
{
    unsigned int line = args->line;
    unsigned long long count = 0ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->lines->lengths,
                                                                 .offset = line * EMBED_SIZEOF(count),
                                                                 .dst = &count,
                                                                 .bytes = EMBED_SIZEOF(count)});
    unsigned short *const unit =
        (count == 0ULL) ? EMBED_NULL
        : (args->work != EMBED_NULL)
            ? EMBED_CALL(document_branch_work_room, DocumentBranchCtx, .work = args->work,
                         .at_u64 = count * EMBED_SIZEOF(unsigned short))
            : g_platform_guard->temporary_buf_alloc(count * EMBED_SIZEOF(unsigned short), g_editor_owner);
    if (unit == EMBED_NULL)
    {
        return;
    }
    unsigned long long line_start = 0ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->lines->starts,
                                                                 .offset = line * EMBED_SIZEOF(line_start),
                                                                 .dst = &line_start,
                                                                 .bytes = EMBED_SIZEOF(line_start)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->lines->units,
                                                                 .offset = line_start * EMBED_SIZEOF(unsigned short),
                                                                 .dst = unit,
                                                                 .bytes = count * EMBED_SIZEOF(unsigned short)});
    EMBED_CALL(document_branch_units_utf8, DocumentBranchCtx, .units = unit, .count_u64 = count, .out = args->out);
    if (args->work == EMBED_NULL)
    {
        g_platform_guard->buf_release(unit, g_editor_owner);
    }
}

// the lines from `from` to `to` of `lines` written as UTF-8 into `text`, `capacity` bytes, each ended by a NUL and each
// line's start put into `line`
void document_branch_lines_write(const DocumentBranchCtx *args)
{
    VerbaLinea out = {args->text_out, args->capacity, 0ULL};
    // each line's units read into one work cell of the temporary tier, which goes back as the write ends
    BranchWork work = {EMBED_NULL, 0ULL};
    for (unsigned int at = args->from; at < args->to; at += 1u)
    {
        args->line_characters[at - args->from] = args->text_out + out.at;
        EMBED_CALL(document_branch_line_append, DocumentBranchCtx, .lines = args->lines, .line = at, .out = &out,
                   .work = &work);
        mmgr_line_ch(&out, '\0');
    }
    g_platform_guard->buf_release(work.cell, g_editor_owner);
}

// the lines from `first` to `end` of a text read whole, `lines`, measured. The call puts into `read` the line after
// the last that `bytes` of their units reach, one at the least. Then the bytes that they take as UTF-8, with each unit
// written as three bytes at max, and the NUL of each line. This runs as a job of the store
unsigned long long document_branch_lines_measure(const DocumentBranchCtx *args)
{
    unsigned int *read = args->read;
    unsigned long long capacity = 1ULL;
    unsigned long long spent = 0ULL;
    unsigned int to = args->first;
    while ((to < args->end) && ((to == args->first) || (args->bytes == CLI_DOC_ALL_BYTES) || (spent < args->bytes)))
    {
        unsigned long long length = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->lines->lengths,
                                                                     .offset = to * EMBED_SIZEOF(length),
                                                                     .dst = &length,
                                                                     .bytes = EMBED_SIZEOF(length)});
        capacity += (3ULL * length) + 1ULL;
        spent += length + 1ULL;
        to += 1u;
    }
    *read = to;
    return capacity;
}

// the runs of a line colored in the range: the range marked as the one that colored it, and the line that it reached
void document_branch_runs_append(const DocumentBranchCtx *args)
{
    *args->range->any = 1;
    args->range->next = args->line + 1u;
}

// the runs the line `line_number` of `one_read` holds in its record, the record's place in the runs' cell into
// `place_out`: 0 with DOC_NO_RUNS where it has none
EMBED_INLINE unsigned int branch_line_runs(const DocumentBranchCtx *args)
{
    unsigned int place = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->one_read->lines.words,
        .offset = (((unsigned long long)(CLI_DOC_WORD_RUNS)*args->one_read->lines.lines) + (args->line_number)) *
                  EMBED_SIZEOF(place),
        .dst = &place,
        .bytes = EMBED_SIZEOF(place)});
    *args->place_out = place;
    unsigned int line_runs = 0u;
    if (place != DOC_NO_RUNS)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->one_read->run,
                                .offset = (unsigned long long)place * EMBED_SIZEOF(line_runs),
                                .dst = &line_runs,
                                .bytes = EMBED_SIZEOF(line_runs)});
    }
    return line_runs;
}

// the words of the runs that the lines of `one` save, gathered in the order of their lines. They go into a cell with
// their size, and `more` words after them. The cell takes the place of the cell that they were in. The return is 1, or
// 0 where the cells cannot meet it, with the runs and their places as they were. The call takes both cells before the
// place of a line moves, thus a refusal changes nothing
int document_branch_runs_capacity(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one->lines;
    // the words the lines' records take, each read off its head
    unsigned long long saved = 0ULL;
    for (unsigned int line = 0u; line < lines->lines; line += 1u)
    {
        unsigned int at = 0u;
        const unsigned int line_runs = EMBED_CALL(branch_line_runs, DocumentBranchCtx, .one_read = args->one,
                                                  .line_number = line, .place_out = &at);
        if (at != DOC_NO_RUNS)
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
    unsigned int *const work = g_platform_guard->temporary_buf_alloc(capacity * EMBED_SIZEOF(*work), g_editor_owner);
    if (work == EMBED_NULL)
    {
        return 0;
    }
    const CarcerMovableEntry *const moved =
        (capacity != 0ULL) ? g_platform_guard->movable_buf_alloc(capacity * EMBED_SIZEOF(*work), g_editor_owner)
                           : EMBED_NULL;
    if ((moved == EMBED_NULL) && (capacity != 0ULL))
    {
        g_platform_guard->buf_release(work, g_editor_owner);
        return 0;
    }
    unsigned int used = 0u;
    for (unsigned int line = 0u; line < lines->lines; line += 1u)
    {
        unsigned int at = 0u;
        // a line's runs lie within the words saved, which an unsigned int counts
        const unsigned int line_runs = EMBED_CALL(branch_line_runs, DocumentBranchCtx, .one_read = args->one,
                                                  .line_number = line, .place_out = &at);
        if (at != DOC_NO_RUNS)
        {
            const unsigned int words = CLI_DOC_RECORD_HEAD + (2u * line_runs);
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->one->run,
                                    .offset = (unsigned long long)at * EMBED_SIZEOF(*work),
                                    .dst = work + used,
                                    .bytes = (unsigned long long)words * EMBED_SIZEOF(*work)});
            {
                const unsigned int stored_value = used;
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = lines->words,
                                        .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + line) *
                                                  EMBED_SIZEOF(stored_value),
                                        .src = &stored_value,
                                        .bytes = EMBED_SIZEOF(stored_value)});
            }
            used += words;
        }
    }
    if (used != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = moved, .src = work, .bytes = (unsigned long long)used * EMBED_SIZEOF(*work)});
    }
    g_platform_guard->buf_release(work, g_editor_owner);
    (void)g_platform_guard->movable_buf_release(args->one->run, g_editor_owner);
    args->one->run = moved;
    // a capacity checked above to be no more than an unsigned int counts
    args->one->run_capacity = (unsigned int)capacity;
    args->one->run_used = used;
    return 1;
}

// the runs of `leaves`, the line `line` of `one` as the walk named them, saved in place of those it saved, none where
// the cells cannot meet them
void document_branch_runs_save(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one->lines;
    {
        const unsigned int stored_value = DOC_NO_RUNS;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = lines->words,
                                .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + args->line) *
                                          EMBED_SIZEOF(stored_value),
                                .src = &stored_value,
                                .bytes = EMBED_SIZEOF(stored_value)});
    }
    const unsigned long long words = CLI_DOC_RECORD_HEAD + (2ULL * args->leaves->runs);
    if (((args->one->run_used + words) > args->one->run_capacity) &&
        !EMBED_CALL(document_branch_runs_capacity, DocumentBranchCtx, .one = args->one, .more = words))
    {
        return;
    }
    const unsigned long long at = (unsigned long long)args->one->run_used * EMBED_SIZEOF(unsigned int);
    const unsigned int head[CLI_DOC_RECORD_HEAD] = {args->leaves->runs, args->leaves->end};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->one->run, .offset = at, .src = head, .bytes = EMBED_SIZEOF(head)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->one->run,
                            .offset = at + EMBED_SIZEOF(head),
                            .src = args->leaves->col,
                            .bytes = args->leaves->runs * EMBED_SIZEOF(unsigned int)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->one->run,
                            .offset = at + EMBED_SIZEOF(head) + (args->leaves->runs * EMBED_SIZEOF(unsigned int)),
                            .src = args->leaves->name,
                            .bytes = args->leaves->runs * EMBED_SIZEOF(unsigned int)});
    {
        const unsigned int stored_value = args->one->run_used;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = lines->words,
                                .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + args->line) *
                                          EMBED_SIZEOF(stored_value),
                                .src = &stored_value,
                                .bytes = EMBED_SIZEOF(stored_value)});
    }
    // the words written lie within the capacity, which an unsigned int counts
    args->one->run_used += (unsigned int)words;
}

// whether the line `line` of `one` saves runs that it can hand on as they are. That is where the walk colored it, it
// saves runs, and the walk entered it in the state that the line above it ends in. Or the walk entered it from root,
// where the walk did not color that line
int document_branch_runs_existing(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one_read->lines;
    unsigned int word_1 = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = lines->words,
        .offset = (((unsigned long long)CLI_DOC_WORD_ENDED * lines->lines) + (args->line - 1u)) * EMBED_SIZEOF(word_1),
        .dst = &word_1,
        .bytes = EMBED_SIZEOF(word_1)});

    const unsigned int above = (args->line != 0u) ? word_1 : DOC_UNCOLORED;
    unsigned int begun = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = lines->words,
        .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + args->line) * EMBED_SIZEOF(begun),
        .dst = &begun,
        .bytes = EMBED_SIZEOF(begun)});
    unsigned int line_runs = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = lines->words,
        .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + args->line) * EMBED_SIZEOF(line_runs),
        .dst = &line_runs,
        .bytes = EMBED_SIZEOF(line_runs)});
    return (begun != DOC_UNCOLORED) && (line_runs != DOC_NO_RUNS) &&
           ((above == DOC_UNCOLORED) ? (begun == CLI_DOC_ROOT) : (begun == above));
}

// the lines that the view mirrors, moved to those from `from` to before `to`. The lines of a paged text that the view
// lets go let their runs go with them. The walk colors again a line that the view comes to mirror and that saves no
// runs that exist, as it comes to it. The return is the count of those lines
unsigned int document_branch_cache_moved(const DocumentBranchCtx *args)
{
    unsigned int uncolored = 0u;
    const CliStoredText *const one = args->one;
    const CliStoredLines *const lines = &one->lines;
    const unsigned int was_from = one->cached_from;
    const unsigned int was_to = (one->cached_to < lines->lines) ? one->cached_to : lines->lines;
    for (unsigned int line = was_from; one->paged && (line < was_to); line += 1u)
    {
        if ((line < args->from) || (line >= args->to))
        {
            {
                const unsigned int stored_value = DOC_NO_RUNS;
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = lines->words,
                                        .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + line) *
                                                  EMBED_SIZEOF(stored_value),
                                        .src = &stored_value,
                                        .bytes = EMBED_SIZEOF(stored_value)});
            }
        }
    }
    for (unsigned int line = args->from; line < args->to; line += 1u)
    {
        const int passed = (line >= was_from) && (line < was_to);
        if (!passed && !EMBED_CALL(document_branch_runs_existing, DocumentBranchCtx, .one_read = one, .line = line))
        {
            {
                const unsigned int stored_value = DOC_UNCOLORED;
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = lines->words,
                                        .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + line) *
                                                  EMBED_SIZEOF(stored_value),
                                        .src = &stored_value,
                                        .bytes = EMBED_SIZEOF(stored_value)});
            }
            uncolored += 1u;
        }
    }
    return uncolored;
}

// how many lines in order from `at` of the `count` at `number` follow one another
unsigned long long document_branch_lines_following(const DocumentBranchCtx *args)
{
    unsigned long long end = args->word_at;
    while (((end + 1ULL) < args->capacity) && (args->number[end + 1ULL] == (args->number[end] + 1ULL)))
    {
        end += 1ULL;
    }
    return end + 1ULL;
}

// the place of the record of runs the line `line` saves in the text's runs cell: DOC_NO_RUNS where it saves none
unsigned int document_branch_runs_place(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one_read->lines;
    unsigned int place = DOC_NO_RUNS;
    if (args->line < lines->lines)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + args->line) * EMBED_SIZEOF(place),
            .dst = &place,
            .bytes = EMBED_SIZEOF(place)});
    }
    return place;
}

// how many runs the record at `place` holds, those that start at or past `columns` left off where it is not 0
unsigned int document_branch_record_runs(const DocumentBranchCtx *args)
{
    const CliStoredText *const one = args->one_read;
    unsigned int recorded = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = one->run,
                            .offset = (unsigned long long)args->place * EMBED_SIZEOF(recorded),
                            .dst = &recorded,
                            .bytes = EMBED_SIZEOF(recorded)});
    const unsigned long long col_at = (unsigned long long)args->place + CLI_DOC_RECORD_HEAD;
    unsigned int runs = recorded;
    unsigned int last = 0u;
    while ((args->columns != 0ULL) && (runs > 1u))
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one->run,
                                .offset = (col_at + runs - 1u) * EMBED_SIZEOF(last),
                                .dst = &last,
                                .bytes = EMBED_SIZEOF(last)});
        if (last < args->columns)
        {
            break;
        }
        runs -= 1u;
    }
    return runs;
}

// the line asked of the text `one_read`, or the count of its lines where it is past them. A line of a text is among
// the lines that it counts, which an unsigned int counts
unsigned int document_branch_line_asked(const DocumentBranchCtx *args)
{
    const unsigned int lines = args->one_read->lines.lines;
    return (args->first_u64 < lines) ? (unsigned int)args->first_u64 : lines;
}

// the bars of the line that a record saves, arranged on the map. A run with a name gets a bar, and the empty name a
// gap. The gap that opens the line is `tab` cells for each unit
void document_branch_map_line(const DocumentBranchCtx *args)
{
    const unsigned int *const record = args->record;
    const unsigned int runs = record[0];
    const unsigned int *const col = record + CLI_DOC_RECORD_HEAD;
    const unsigned int *const name = col + runs;
    unsigned int cell = 0u;
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        const unsigned int to = ((run + 1u) < runs) ? col[run + 1u] : record[1];
        const unsigned int width = to - col[run];
        if (name[run] == 0u)
        {
            cell += width * ((col[run] == 0u) ? args->tab : 1u);
        }
        else if (width != 0u)
        {
            const DocumentMapBar bar = {cell, width, name[run]};
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = args->map_cell,
                                    .offset = DOCUMENT_MAP_BAR_AT(args->map_count, *args->bars_pointer),
                                    .src = &bar,
                                    .bytes = EMBED_SIZEOF(bar)});
            *args->bars_pointer += 1u;
            cell += width;
        }
    }
}

// the lines asked of a stored text, `first_u64` to `last_u64` cut to the text, into `first_pointer` and `end_pointer`,
// the last of them. The own state of the colorer that the walk enters the first in goes into `entered`, with the scope
// after its mark left out. The call writes the lines into `out`, with a newline between each two. For a paged text, it
// writes its key into `text_out`, NAME_MAX_LEN bytes. Then a reader reads its lines through the pages outside the
// jobs of the store
void document_branch_lines_stored(const DocumentBranchCtx *args)
{
    const CliStoredText *const one = args->one_read;
    const CliStoredLines *const lines = &one->lines;
    // the lines asked are below the text's last, which an unsigned int counts
    const unsigned int to = (args->last_u64 < lines->lines) ? (unsigned int)args->last_u64 : (lines->lines - 1u);
    const unsigned int from = (args->first_u64 <= to) ? (unsigned int)args->first_u64 : to;
    *args->first_pointer = from;
    *args->end_pointer = to;
    unsigned int word_7 = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = lines->words,
        .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + from) * EMBED_SIZEOF(word_7),
        .dst = &word_7,
        .bytes = EMBED_SIZEOF(word_7)});

    const unsigned int begun = (lines->lines != 0u) ? word_7 : DOC_UNCOLORED;
    // the state that the walk enters the first line in, read from the cell of the states
    char state[CLI_DOC_STATE];
    const unsigned long long state_length =
        (begun != DOC_UNCOLORED)
            ? EMBED_CALL(document_branch_state_text, DocumentBranchCtx, .one_read = one, .at = begun, .text_out = state)
            : 0ULL;
    const char *const begun_in = (state_length != 0ULL) ? state : "root";
    const char *const mark =
        cellul.chr(&(CatenaFinitaCfg){.src = begun_in, .cap = POOL_BYTES, .byte = CLI_DOC_SCOPE_MARK});
    mmgr_line_put_n(args->entered, begun_in,
                    (mark != EMBED_NULL) ? (unsigned long long)(mark - begun_in)
                                         : cellul.len(&(CatenaFinitaCfg){.src = begun_in, .cap = POOL_BYTES}));
    if (one->paged && (lines->lines != 0u))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->text_out, .src = one->key, .bytes = NAME_MAX_LEN});
    }
    for (unsigned int at = from; !one->paged && (lines->lines != 0u) && (at <= to); at += 1u)
    {
        EMBED_CALL(document_branch_line_append, DocumentBranchCtx, .lines = lines, .line = at, .out = args->out);
        mmgr_line_put(args->out, (at < to) ? "\n" : "");
    }
}

// the lines `from` to `to` of the paged text under the key `text` read through its pages and written into `out`, a
// newline between each two
void document_branch_lines_paged(const DocumentBranchCtx *args)
{
    const unsigned long long required = (unsigned long long)(args->to + 1u - args->from);
    const char **const starts =
        g_platform_guard->temporary_buf_alloc(required * EMBED_SIZEOF(const char *), g_editor_owner);
    unsigned long long count = 0ULL;
    char *const reserved =
        (starts != EMBED_NULL)
            ? EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = args->text, .from = args->from,
                         .to = args->to + 1u, .line = starts, .count = &count, .owner = g_editor_owner)
            : EMBED_NULL;
    for (unsigned long long at = 0ULL; (reserved != EMBED_NULL) && (at < count); at += 1ULL)
    {
        mmgr_line_put(args->out, starts[at]);
        mmgr_line_put(args->out, ((args->from + at) < args->to) ? "\n" : "");
    }
    g_platform_guard->buf_release(reserved, g_editor_owner);
    g_platform_guard->buf_release(starts, g_editor_owner);
}

// the lines of `line_characters` from `first` to before `to` that the bytes of the range reach, counted, one at the
// least. The call takes the bytes spent from those of the range, where it counts them. It puts their bytes, each with
// its newline, into `units_pointer`, and those of the longest into `max_pointer`
unsigned int document_branch_lines_spent(const DocumentBranchCtx *args)
{
    const char **const line = args->line_characters;
    CliBranchRange *const range = args->range;
    unsigned int spend = 0u;
    unsigned long long spent = 0ULL;
    while ((line != EMBED_NULL) && ((args->first + spend) < args->to) &&
           ((spend == 0u) || (range->bytes == CLI_DOC_ALL_BYTES) || (spent < range->bytes)))
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = line[spend], .cap = POOL_BYTES});
        spent += (range->bytes != CLI_DOC_ALL_BYTES) ? (length + 1ULL) : 0ULL;
        *args->units_pointer += length + 1ULL;
        *args->max_pointer = (length > *args->max_pointer) ? length : *args->max_pointer;
        spend += 1u;
    }
    if (range->bytes != CLI_DOC_ALL_BYTES)
    {
        range->bytes -= (spent < range->bytes) ? spent : range->bytes;
    }
    return spend;
}

// the run of lines of `one` to color about `at`, below the origin of the walk where `down` is 1. The call puts its
// first line, and the line after its last, into `first` and `end`. That is no more than CLI_DOC_STEP of them that reach
// from `at`, down or up. It is none outside the lines from `low` to before `high` that the walk colors. Where
// `yielding` is 1, it is none that a coloring under way claims. A run down whose line above ends in no known state
// reaches as far above as DOC_PREFIX lines to color reach
void document_branch_run_get(const DocumentBranchCtx *args)
{
    unsigned int *first = args->first_pointer;
    unsigned int *end = args->end_pointer;
    unsigned int start = args->at;
    unsigned int stop = args->at + 1u;
    while (args->down && (stop < args->high) &&
           EMBED_CALL(document_branch_uncolored, DocumentBranchCtx, .one_read = args->one_read, .line = stop,
                      .yielding = args->yielding) &&
           ((stop - args->at) < CLI_DOC_STEP))
    {
        stop += 1u;
    }
    while (!args->down && (start > args->low) &&
           EMBED_CALL(document_branch_uncolored, DocumentBranchCtx, .one_read = args->one_read, .line = start - 1u,
                      .yielding = args->yielding) &&
           ((args->at + 1u - start) < CLI_DOC_STEP))
    {
        start -= 1u;
    }
    for (unsigned int lead = 0u; args->down && (start > args->low) &&
                                 EMBED_CALL(document_branch_uncolored, DocumentBranchCtx, .one_read = args->one_read,
                                            .line = start - 1u, .yielding = args->yielding) &&
                                 (lead < DOC_PREFIX);
         lead += 1u)
    {
        start -= 1u;
    }
    *first = start;
    *end = stop;
}

// the lines of `one` that the walk colors, from `*low` to before `*high`. For a paged text, those are the lines that
// the view mirrors alone, with the first of them entered from root. For any other text, they are every line
void document_branch_bounds(const DocumentBranchCtx *args)
{
    unsigned int *low = args->low_pointer;
    unsigned int *high = args->high_pointer;
    const unsigned int lines = args->one_read->lines.lines;
    *high = (args->one_read->paged && (args->one_read->cached_to < lines)) ? args->one_read->cached_to : lines;
    if (args->one_read->paged)
    {
        if (args->one_read->cached_from < *high)
        {
            *low = args->one_read->cached_from;
        }
        else
        {
            *low = *high;
        }
    }
    else
    {
        *low = 0u;
    }
}
