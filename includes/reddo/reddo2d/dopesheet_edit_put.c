// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_edit_put.c: an edit of the keys put into a skeleton and taken out of it. The change of the text from one
// edit to the next is here too.
//
// The records of the segments go in whole. Each other record moves its line by the lines that the edit adds before it,
// in one pass of the tables
#include "dopesheet_edit.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_line.h"

void reddo2d_dopesheet_edit_begun(const Reddo2dDopesheetEditCfg *args)
{
    Reddo2dDopesheetEdit *const edit = args->edit;
    const unsigned int place = platform_owner_place(args->owner);
    platform_array_begun(&edit->runs, EMBED_SIZEOF(Reddo2dDopesheetRun), place, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&edit->segments, EMBED_SIZEOF(Reddo2dDopesheetSegment), place, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&edit->keys, EMBED_SIZEOF(Reddo2dKey), place, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&edit->turns, EMBED_SIZEOF(Reddo2dDopesheetTurn), place, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&edit->text, REDDO2D_FILE_BYTES, place, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&edit->numbers, EMBED_SIZEOF(float), place, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&edit->strings, REDDO2D_FILE_BYTES, place, PLATFORM_TIER_MOVABLE);
    edit->animation = 0u;
    edit->first_key = 0u;
    edit->made = 0;
    edit->near_line = 0u;
    edit->near_tick = 0LL;
}

void reddo2d_dopesheet_edit_ended(const Reddo2dDopesheetEditCfg *args)
{
    Reddo2dDopesheetEdit *const edit = args->edit;
    platform_array_ended(&edit->runs);
    platform_array_ended(&edit->segments);
    platform_array_ended(&edit->keys);
    platform_array_ended(&edit->turns);
    platform_text_ended(&edit->text);
    platform_array_ended(&edit->numbers);
    platform_text_ended(&edit->strings);
    edit->made = 0;
}

DopesheetShift dopesheet_shift_found(const DopesheetShift *shifts, unsigned int count, unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int reached = shifts[middle].at <= line;
        low = reached ? (middle + 1u) : low;
        high = reached ? high : middle;
    }
    return (low != 0u) ? shifts[low - 1u] : (DopesheetShift){0u, 0u};
}

const Reddo2dDopesheetTurn *dopesheet_turn_found(const Reddo2dDopesheetTurn *turns, unsigned int count, long long tick)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = turns[middle].tick < tick;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return ((low < count) && (turns[low].tick == tick)) ? &turns[low] : EMBED_NULL;
}

void *dopesheet_array_copied(const PlatformArray *array, const CellOwner *owner)
{
    // one element more, so that an empty array has a cell too
    unsigned char *const copy =
        g_platform_guard->temporary_buf_alloc((embed_word)((array->count + 1ULL) * array->element), owner);
    int whole = copy != EMBED_NULL;
    for (unsigned long long at = 0ULL; whole && (at < array->count); at += 1ULL)
    {
        whole = platform_array_read(array, at, copy + (at * array->element));
    }
    if ((copy != EMBED_NULL) && !whole)
    {
        g_platform_guard->buf_release(copy, owner);
    }
    return whole ? copy : EMBED_NULL;
}

// The state of one put: its skeleton, the runs with their shifts, the segments and the turns, each with its count.
// `way` is 0 for an edit that goes in and 1 for one that goes out
typedef struct
{
    Reddo2dSkeleton *skeleton;
    const Reddo2dDopesheetEdit *edit;
    DopesheetShift *shifts;
    unsigned int runs;
    const Reddo2dDopesheetSegment *segments;
    unsigned int segments_count;
    const Reddo2dDopesheetTurn *turns;
    unsigned int turns_count;
    unsigned int way;
} EditPut;

// The shifts of the `count` runs at `runs` into `shifts`. With `back` 1 they lead from the text after the edit to the
// text before it
static void put_shifts(const Reddo2dDopesheetRun *runs, unsigned int count, int back, DopesheetShift *shifts)
{
    unsigned int lines = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dDopesheetRun *const run = &runs[at];
        const unsigned int first = run->line + lines;
        // the sums wrap below 0 as unsigned, and a line plus its sum wraps back
        lines += run->in - run->out;
        shifts[at] =
            back ? (DopesheetShift){first + run->in, 0u - lines} : (DopesheetShift){run->line + run->out, lines};
    }
}

// the line `line` after the `count` shifts at `shifts`
static unsigned int shifted_line(const DopesheetShift *shifts, unsigned int count, unsigned int line)
{
    return line + dopesheet_shift_found(shifts, count, line).lines;
}

// the line `line` where the put leaves it
static unsigned int put_line(const EditPut *put, unsigned int line)
{
    return line + dopesheet_shift_found(put->shifts, put->runs, line).lines;
}

void dopesheet_lines_shifted(Reddo2dSkeleton *skeleton, const DopesheetShift *shifts, unsigned int count)
{
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        skeleton->bones[at].line = shifted_line(shifts, count, skeleton->bones[at].line);
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        skeleton->slots[at].line = shifted_line(shifts, count, skeleton->slots[at].line);
    }
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        skeleton->skins[at].line = shifted_line(shifts, count, skeleton->skins[at].line);
        skeleton->skins[at].end_line = shifted_line(shifts, count, skeleton->skins[at].end_line);
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        skeleton->constraints[at].line = shifted_line(shifts, count, skeleton->constraints[at].line);
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        skeleton->attachments[at].line = shifted_line(shifts, count, skeleton->attachments[at].line);
        skeleton->attachments[at].end_line = shifted_line(shifts, count, skeleton->attachments[at].end_line);
    }
    for (unsigned int at = 0u; at < skeleton->count.shapes; at += 1u)
    {
        skeleton->shapes[at].line = shifted_line(shifts, count, skeleton->shapes[at].line);
    }
    for (unsigned int at = 0u; at < skeleton->count.events; at += 1u)
    {
        skeleton->events[at].line = shifted_line(shifts, count, skeleton->events[at].line);
    }
    for (unsigned int at = 0u; at < skeleton->count.tags; at += 1u)
    {
        skeleton->tags[at].line = shifted_line(shifts, count, skeleton->tags[at].line);
    }
    for (unsigned int at = 0u; at < skeleton->count.psds; at += 1u)
    {
        skeleton->psds[at].line = shifted_line(shifts, count, skeleton->psds[at].line);
    }
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        Reddo2dAnimation *const animation = &skeleton->animations[at];
        animation->line = shifted_line(shifts, count, animation->line);
        animation->end_line = shifted_line(shifts, count, animation->end_line);
    }
}

// the lines of the keys moved, and the curve of each key of the animation at a turn
static void put_keys(const EditPut *put)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    const Reddo2dAnimation *const animation = &skeleton->animations[put->edit->animation];
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        skeleton->keys[at].line = put_line(put, skeleton->keys[at].line);
    }
    for (unsigned int at = 0u; (put->turns_count != 0u) && (at < animation->keys); at += 1u)
    {
        Reddo2dKey *const key = &skeleton->keys[animation->first_key + at];
        const Reddo2dDopesheetTurn *const turn =
            dopesheet_turn_found(put->turns, put->turns_count, dopesheet_tick(key->time));
        if (turn != EMBED_NULL)
        {
            key->curve = turn->curve[put->way ^ 1u];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->bezier, .src = turn->bezier[put->way ^ 1u],
                       .bytes = EMBED_SIZEOF(key->bezier));
        }
    }
}

// The run of keys after the segment `at`, up to the next segment, put at its place after the put. `added` is the sum
// of the keys that the segments up to `at` add. The run lies in the table before the edit up to `whole`. `up` is 1
// where its new place is after its place now
static void put_run_moved(const EditPut *put, unsigned int at, unsigned int added, unsigned int whole, int up)
{
    const Reddo2dDopesheetSegment *const segment = &put->segments[at];
    const unsigned int first = segment->place + segment->out;
    const unsigned int end = ((at + 1u) < put->segments_count) ? put->segments[at + 1u].place : whole;
    // the sum wraps below 0 as unsigned, and a place plus the sum wraps back
    Reddo2dKey *const before = &put->skeleton->keys[first];
    Reddo2dKey *const after = &put->skeleton->keys[first + added];
    const MemoriaCfg run = {.dst = (put->way != 0u) ? before : after,
                            .src = (put->way != 0u) ? after : before,
                            .bytes = (embed_word)(end - first) * EMBED_SIZEOF(Reddo2dKey)};
    if (up)
    {
        memor.move_up(&run);
    }
    else
    {
        memor.move_down(&run);
    }
}

// The runs of keys between the segments put at their places after the put. The runs that go down go first, from the
// first run on, and then those that go up, from the last run back. Thus no run goes over another one that waits
static void put_keys_moved(const EditPut *put)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    unsigned int added = 0u;
    for (unsigned int at = 0u; at < put->segments_count; at += 1u)
    {
        // the sums wrap below 0 as unsigned, and a count plus a sum wraps back
        added += put->segments[at].in - put->segments[at].out;
    }
    // the count of the table before the edit
    const unsigned int whole = skeleton->count.keys - ((put->way != 0u) ? added : 0u);
    unsigned int sum = 0u;
    for (unsigned int at = 0u; at < put->segments_count; at += 1u)
    {
        sum += put->segments[at].in - put->segments[at].out;
        const int grows = (sum != 0u) && (sum < REDDO2D_KEY_GROUPS);
        if ((sum != 0u) && (grows == (put->way != 0u)))
        {
            put_run_moved(put, at, sum, whole, 0);
        }
    }
    for (unsigned int left = put->segments_count; left > 0u; left -= 1u)
    {
        const unsigned int at = left - 1u;
        const int grows = (sum != 0u) && (sum < REDDO2D_KEY_GROUPS);
        if ((sum != 0u) && (grows != (put->way != 0u)))
        {
            put_run_moved(put, at, sum, whole, 1);
        }
        sum -= put->segments[at].in - put->segments[at].out;
    }
    const unsigned int more = (put->way != 0u) ? (0u - added) : added;
    skeleton->count.keys += more;
    // the keys of the animations lie in the table in the order of the animations
    for (unsigned int at = put->edit->animation + 1u; at < skeleton->count.animations; at += 1u)
    {
        Reddo2dAnimation *const later = &skeleton->animations[at];
        later->first_key += (later->keys == 0u) ? 0u : more;
    }
    Reddo2dAnimation *const animation = &skeleton->animations[put->edit->animation];
    animation->keys += more;
    // an animation with no key has its first key at 0, as the read leaves it
    animation->first_key = (animation->keys != 0u) ? put->edit->first_key : 0u;
}

// Whether the tables of the skeleton have room for the edit: 1, or 0
static int put_fits(const Reddo2dSkeleton *skeleton, const Reddo2dDopesheetEdit *edit, const EditPut *put)
{
    unsigned int added = 0u;
    for (unsigned int at = 0u; at < put->segments_count; at += 1u)
    {
        // the sums wrap below 0 as unsigned, and a count plus a sum wraps back
        added += put->segments[at].in - put->segments[at].out;
    }
    return ((skeleton->count.keys + added) <= skeleton->room.keys) &&
           (edit->numbers.count <= (skeleton->room.numbers - skeleton->count.numbers)) &&
           (platform_text_size(&edit->strings) <= (skeleton->room.strings - skeleton->count.strings));
}

// The numbers and the strings of the new keys put after those of the skeleton, or taken off its end. 1, or 0 where the
// pool cannot read them
static int put_ends(const EditPut *put)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    // the room of each table is an unsigned int, and the edit fits it
    const unsigned int numbers = (unsigned int)put->edit->numbers.count;
    const unsigned int strings = (unsigned int)platform_text_size(&put->edit->strings);
    if (put->way != 0u)
    {
        skeleton->count.numbers -= numbers;
        skeleton->count.strings -= strings;
        return 1;
    }
    int whole = (strings == 0u) ||
                platform_text_read(&put->edit->strings, 0ULL, skeleton->strings + skeleton->count.strings, strings);
    for (unsigned int at = 0u; whole && (at < numbers); at += 1u)
    {
        whole = platform_array_read(&put->edit->numbers, at, &skeleton->numbers[skeleton->count.numbers + at]);
    }
    skeleton->count.numbers += numbers;
    skeleton->count.strings += strings;
    return whole;
}

// The records of the segments put into the table: 1, or 0 where the pool cannot read them
static int put_segments(const EditPut *put)
{
    unsigned int gone = 0u;
    int whole = 1;
    for (unsigned int at = 0u; at < put->segments_count; at += 1u)
    {
        const Reddo2dDopesheetSegment *const segment = &put->segments[at];
        const unsigned int count = (put->way != 0u) ? segment->out : segment->in;
        const unsigned int from = segment->from + ((put->way != 0u) ? 0u : segment->out);
        Reddo2dKey *const to = &put->skeleton->keys[segment->place - ((put->way != 0u) ? 0u : gone)];
        for (unsigned int key = 0u; key < count; key += 1u)
        {
            whole = platform_array_read(&put->edit->keys, (unsigned long long)from + key, &to[key]) && whole;
        }
        gone += segment->out - segment->in;
    }
    return whole;
}

int reddo2d_dopesheet_edit_applied(const Reddo2dDopesheetEditCfg *args)
{
    const Reddo2dDopesheetEdit *const edit = args->edit_read;
    if (!edit->made)
    {
        return 1;
    }
    Reddo2dDopesheetRun *const runs = dopesheet_array_copied(&edit->runs, args->owner);
    Reddo2dDopesheetSegment *const segments = dopesheet_array_copied(&edit->segments, args->owner);
    Reddo2dDopesheetTurn *const turns = dopesheet_array_copied(&edit->turns, args->owner);
    // the tables of an edit have at most a line of the text for each element, which an unsigned int counts
    const unsigned int count = (unsigned int)edit->runs.count;
    DopesheetShift *const shifts =
        g_platform_guard->temporary_buf_alloc(((embed_word)count + 1u) * EMBED_SIZEOF(DopesheetShift), args->owner);
    const EditPut put = {.skeleton = args->skeleton,
                         .edit = edit,
                         .shifts = shifts,
                         .runs = count,
                         .segments = segments,
                         .segments_count = (unsigned int)edit->segments.count,
                         .turns = turns,
                         .turns_count = (unsigned int)edit->turns.count,
                         .way = (args->back != 0) ? 1u : 0u};
    int whole = (runs != EMBED_NULL) && (segments != EMBED_NULL) && (turns != EMBED_NULL) && (shifts != EMBED_NULL) &&
                ((args->back != 0) || put_fits(args->skeleton, edit, &put));
    if (whole)
    {
        put_shifts(runs, count, args->back, shifts);
        dopesheet_lines_shifted(put.skeleton, put.shifts, put.runs);
        put_keys(&put);
        put_keys_moved(&put);
        whole = put_segments(&put) && put_ends(&put);
        Reddo2dAnimation *const animation = &args->skeleton->animations[edit->animation];
        double last = 0.0;
        for (unsigned int at = 0u; at < animation->keys; at += 1u)
        {
            const double time = args->skeleton->keys[animation->first_key + at].time;
            last = (time > last) ? time : last;
        }
        animation->duration = last;
    }
    void *const cells[4] = {shifts, turns, segments, runs};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cells[at] != EMBED_NULL)
        {
            g_platform_guard->buf_release(cells[at], args->owner);
        }
    }
    return whole;
}

// One of the two edits of a net: its runs and their count, its text, and the next of its runs. Last is the sum of the
// lines that the runs before that one add
typedef struct
{
    Reddo2dDopesheetRun *runs;
    unsigned int count;
    const char *text;
    unsigned int at;
    unsigned int added;
} EditSide;

// The lines from `from` to before `to` of the text before both edits put onto `out`. Each of them is in a run of
// `side` from its run `at` on, among the lines that go out
static void net_lines_put(const EditSide *side, unsigned int at, unsigned int from, unsigned int to, VerbaLinea *out)
{
    unsigned int line = from;
    for (unsigned int each = at; (line < to) && (each < side->count); each += 1u)
    {
        const Reddo2dDopesheetRun *const run = &side->runs[each];
        const unsigned int end = run->line + run->out;
        const unsigned int stop = (to < end) ? to : end;
        if ((line < run->line) || (line >= stop))
        {
            continue;
        }
        const char *const first = side->text + run->from;
        const char *const last = first + run->bytes;
        const char *const begun = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = first,
                                             .end = last, .lines = line - run->line);
        const char *const ended = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = begun,
                                             .end = last, .lines = stop - line);
        (void)mmgr_line_put_n(out, begun, (embed_word)(ended - begun));
        line = stop;
    }
}

// The lines from `from` to before `to` with the runs of `side` in them put onto `out`. The lines between its runs come
// from `other`, whose runs from `begun` on hold them. The answer is the count of the lines
static unsigned int net_side_put(EditSide *side, const EditSide *other, unsigned int begun, unsigned int from,
                                 unsigned int to, VerbaLinea *out)
{
    unsigned int line = from;
    unsigned int lines = to - from;
    while ((side->at < side->count) && (side->runs[side->at].line <= to) &&
           ((side->runs[side->at].line + side->runs[side->at].out) <= to))
    {
        const Reddo2dDopesheetRun *const run = &side->runs[side->at];
        net_lines_put(other, begun, line, run->line, out);
        (void)mmgr_line_put_n(out, side->text + run->to, run->put);
        line = run->line + run->out;
        // the sums wrap below 0 as unsigned, and a line plus its sum wraps back
        lines += run->in - run->out;
        side->added += run->in - run->out;
        side->at += 1u;
    }
    net_lines_put(other, begun, line, to, out);
    return lines;
}

// The next lines that a run of one of the two sides changes, from `from` to before `to`. Runs that meet go as one. 1,
// or 0 after the last run
static int net_next(const EditSide *sides, unsigned int *from, unsigned int *to)
{
    unsigned int at[2] = {sides[0].at, sides[1].at};
    *from = REDDO2D_NONE;
    *to = 0u;
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const int left = at[side] < sides[side].count;
        *from = (left && (sides[side].runs[at[side]].line < *from)) ? sides[side].runs[at[side]].line : *from;
    }
    *to = *from;
    int grows = *from != REDDO2D_NONE;
    while (grows)
    {
        grows = 0;
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            const Reddo2dDopesheetRun *const run = &sides[side].runs[at[side]];
            const int met = (at[side] < sides[side].count) && (run->line <= *to);
            const unsigned int end = met ? (run->line + run->out) : *to;
            *to = (end > *to) ? end : *to;
            at[side] += (unsigned int)met;
            grows = grows || met;
        }
    }
    return *from != REDDO2D_NONE;
}

int reddo2d_dopesheet_edit_netted(const Reddo2dDopesheetEditCfg *args)
{
    const Reddo2dDopesheetEdit *const edits[2] = {args->edit_before, args->edit_read};
    Reddo2dDopesheetEdit *const net = args->net;
    platform_text_reset(&net->text);
    int whole = platform_array_counted(&net->runs, 0ULL);
    EditSide sides[2];
    char *texts[2];
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const unsigned long long bytes = platform_text_size(&edits[side]->text);
        sides[side] = (EditSide){.runs = dopesheet_array_copied(&edits[side]->runs, args->owner)};
        // an edit before its make has no runs, and each count of runs is below the count of the lines
        sides[side].count = edits[side]->made ? (unsigned int)edits[side]->runs.count : 0u;
        texts[side] = g_platform_guard->temporary_buf_alloc((embed_word)bytes + 1u, args->owner);
        sides[side].text = texts[side];
        whole = whole && (sides[side].runs != EMBED_NULL) && (texts[side] != EMBED_NULL) &&
                ((bytes == 0ULL) || platform_text_read(&edits[side]->text, 0ULL, texts[side], bytes));
    }
    PlatformText was;
    PlatformText now;
    platform_text_begun(&was, REDDO2D_FILE_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&now, REDDO2D_FILE_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_TEMPORARY);
    unsigned int from = 0u;
    unsigned int to = 0u;
    while (whole && net_next(sides, &from, &to))
    {
        const unsigned int begun[2] = {sides[0].at, sides[1].at};
        const unsigned int added = sides[0].added;
        platform_text_reset(&was);
        platform_text_reset(&now);
        const unsigned int out = net_side_put(&sides[0], &sides[1], begun[1], from, to, &was.line);
        const unsigned int in = net_side_put(&sides[1], &sides[0], begun[0], from, to, &now.line);
        whole = mmgr_line_ok(&was.line) && mmgr_line_ok(&now.line);
        const unsigned long long bytes = platform_text_size(&now);
        const int same =
            whole && (platform_text_size(&was) == bytes) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = was.cell, .other = now.cell, .bytes = (embed_word)bytes) == 0);
        if (whole && !same)
        {
            // a text of an edit is below REDDO2D_FILE_BYTES, which an unsigned int holds
            const Reddo2dDopesheetRun run = {.line = from + added,
                                             .out = out,
                                             .in = in,
                                             .to = (unsigned int)platform_text_size(&net->text),
                                             .put = (unsigned int)bytes};
            (void)mmgr_line_put_n(&net->text.line, now.cell, (embed_word)bytes);
            whole = mmgr_line_ok(&net->text.line) && platform_array_appended(&net->runs, &run);
        }
    }
    platform_text_ended(&now);
    platform_text_ended(&was);
    void *const cells[4] = {texts[1], sides[1].runs, texts[0], sides[0].runs};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cells[at] != EMBED_NULL)
        {
            g_platform_guard->buf_release(cells[at], args->owner);
        }
    }
    net->made = whole;
    return whole;
}

unsigned int reddo2d_dopesheet_edit_before(const Reddo2dDopesheetEditCfg *args)
{
    const Reddo2dDopesheetEdit *const edit = args->edit_read;
    const unsigned long long count = edit->made ? edit->runs.count : 0ULL;
    // the sum wraps below 0 as unsigned, and a line plus its sum wraps back
    unsigned int added = 0u;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        Reddo2dDopesheetRun run;
        if (!platform_array_read(&edit->runs, at, &run) || (run.line > args->line))
        {
            break;
        }
        if (args->line < (run.line + run.out))
        {
            char *const lines = g_platform_guard->temporary_buf_alloc((embed_word)run.bytes + 1u, args->owner);
            if ((lines != EMBED_NULL) && platform_text_read(&edit->text, run.from, lines, run.bytes))
            {
                const char *const end = lines + run.bytes;
                const char *const first = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg,
                                                     .text = lines, .end = end, .lines = args->line - run.line);
                const char *const stop =
                    EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = first, .end = end);
                (void)mmgr_line_put_n(args->out, first, (embed_word)(stop - first));
            }
            if (lines != EMBED_NULL)
            {
                g_platform_guard->buf_release(lines, args->owner);
            }
            return 0u;
        }
        added += run.in - run.out;
    }
    return args->line + added;
}
