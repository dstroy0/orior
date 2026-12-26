// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_edit_put.c: an edit of the keys put into a skeleton and taken out of it. The change of the text from one
// edit to the next is here too.
//
// The records of the segments go in whole. Each other record moves its line by the lines that the edit adds before it,
// in one pass of the tables. The place of a text of a record moves by the bytes that the edit adds before its line
#include "dopesheet_edit.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_line.h"

void reddo2d_dopesheet_edit_begun(const Reddo2dDopesheetEditCfg *args)
{
    Reddo2dDopesheetEdit *const edit = args->edit;
    const unsigned int place = platform_owner_place(args->owner);
    platform_array_begun(&edit->runs, sizeof(Reddo2dDopesheetRun), place, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&edit->segments, sizeof(Reddo2dDopesheetSegment), place, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&edit->keys, sizeof(Reddo2dKey), place, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&edit->turns, sizeof(Reddo2dDopesheetTurn), place, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&edit->text, REDDO2D_FILE_BYTES, place, PLATFORM_TIER_MOVABLE);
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
    return (low != 0u) ? shifts[low - 1u] : (DopesheetShift){0u, 0u, 0u};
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
    return ((low < count) && (turns[low].tick == tick)) ? &turns[low] : NULL;
}

void *dopesheet_array_copied(const PlatformArray *array, const CellOwner *owner)
{
    // one element more, so that an empty array has a cell too
    unsigned char *const copy =
        g_platform_guard->temporary_buf_alloc((size_t)((array->count + 1ULL) * array->element), owner);
    int whole = copy != NULL;
    for (unsigned long long at = 0ULL; whole && (at < array->count); at += 1ULL)
    {
        whole = platform_array_read(array, at, copy + (at * array->element));
    }
    if ((copy != NULL) && !whole)
    {
        g_platform_guard->buf_release(copy, owner);
    }
    return whole ? copy : NULL;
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
    unsigned int bytes = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dDopesheetRun *const run = &runs[at];
        const unsigned int first = run->line + lines;
        // the sums wrap below 0 as unsigned, and a line plus its sum wraps back
        lines += run->in - run->out;
        bytes += run->put - run->bytes;
        shifts[at] = back ? (DopesheetShift){first + run->in, 0u - lines, 0u - bytes}
                          : (DopesheetShift){run->line + run->out, lines, bytes};
    }
}

// the line `line` where the put leaves it
static unsigned int put_line(const EditPut *put, unsigned int line)
{
    return line + dopesheet_shift_found(put->shifts, put->runs, line).lines;
}

// the line of a record moved, and the `count` texts at `text` of that line, each a place and a length
static void put_record(const EditPut *put, unsigned int *line, unsigned int *text, unsigned int count)
{
    const DopesheetShift shift = dopesheet_shift_found(put->shifts, put->runs, *line);
    *line += shift.lines;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // a record with no text there has the length 0, and its place stays
        text[2u * at] += (text[(2u * at) + 1u] != 0u) ? shift.bytes : 0u;
    }
}

// the lines of each table but the keys moved
static void put_tables(const EditPut *put)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        put_record(put, &skeleton->bones[at].line, NULL, 0u);
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        put_record(put, &skeleton->slots[at].line, NULL, 0u);
    }
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        put_record(put, &skeleton->skins[at].line, NULL, 0u);
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        put_record(put, &skeleton->constraints[at].line, NULL, 0u);
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        put_record(put, &skeleton->attachments[at].line, skeleton->attachments[at].text, 2u);
    }
    for (unsigned int at = 0u; at < skeleton->count.shapes; at += 1u)
    {
        Reddo2dShape *const shape = &skeleton->shapes[at];
        unsigned int text[2] = {shape->data, shape->data_length};
        put_record(put, &shape->line, text, 1u);
        shape->data = text[0];
    }
    for (unsigned int at = 0u; at < skeleton->count.events; at += 1u)
    {
        put_record(put, &skeleton->events[at].line, skeleton->events[at].text, 2u);
    }
    for (unsigned int at = 0u; at < skeleton->count.tags; at += 1u)
    {
        put_record(put, &skeleton->tags[at].line, NULL, 0u);
    }
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        Reddo2dAnimation *const animation = &skeleton->animations[at];
        // the block begins after the line of its head, and it ends at the line of its `end`
        animation->from += dopesheet_shift_found(put->shifts, put->runs, animation->line).bytes;
        animation->to += dopesheet_shift_found(put->shifts, put->runs, animation->end_line).bytes;
        animation->line = put_line(put, animation->line);
        animation->end_line = put_line(put, animation->end_line);
    }
}

// the lines of the keys moved, and the curve of each key of the animation at a turn
static void put_keys(const EditPut *put)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    const Reddo2dAnimation *const animation = &skeleton->animations[put->edit->animation];
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        put_record(put, &skeleton->keys[at].line, skeleton->keys[at].text, 1u);
    }
    for (unsigned int at = 0u; (put->turns_count != 0u) && (at < animation->keys); at += 1u)
    {
        Reddo2dKey *const key = &skeleton->keys[animation->first_key + at];
        const Reddo2dDopesheetTurn *const turn =
            dopesheet_turn_found(put->turns, put->turns_count, dopesheet_tick(key->time));
        if (turn != NULL)
        {
            key->curve = turn->curve[put->way ^ 1u];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->bezier, .src = turn->bezier[put->way ^ 1u],
                       .bytes = sizeof(key->bezier));
        }
    }
}

// The runs of keys between the segments put at their places after the edit. An edit takes no key more than it gives.
// Thus the runs go down in their order as it goes in, and up from the last as it goes out
static void put_keys_moved(const EditPut *put)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    unsigned int gone = 0u;
    for (unsigned int at = 0u; at < put->segments_count; at += 1u)
    {
        gone += put->segments[at].out - put->segments[at].in;
    }
    if (gone == 0u)
    {
        return;
    }
    // the count of the table before the edit
    const unsigned int whole = skeleton->count.keys + ((put->way != 0u) ? gone : 0u);
    unsigned int away = (put->way != 0u) ? gone : 0u;
    for (unsigned int each = 0u; each < put->segments_count; each += 1u)
    {
        const unsigned int at = (put->way != 0u) ? (put->segments_count - 1u - each) : each;
        const Reddo2dDopesheetSegment *const segment = &put->segments[at];
        const unsigned int first = segment->place + segment->out;
        const unsigned int end = ((at + 1u) < put->segments_count) ? put->segments[at + 1u].place : whole;
        const size_t bytes = (size_t)(end - first) * sizeof(Reddo2dKey);
        away += (put->way != 0u) ? 0u : (segment->out - segment->in);
        Reddo2dKey *const before = &skeleton->keys[first];
        Reddo2dKey *const after = &skeleton->keys[first - away];
        if ((away != 0u) && (put->way != 0u))
        {
            EMBED_CALL(memor.move_up, MemoriaCfg, .dst = before, .src = after, .bytes = bytes);
        }
        if ((away != 0u) && (put->way == 0u))
        {
            EMBED_CALL(memor.move_down, MemoriaCfg, .dst = after, .src = before, .bytes = bytes);
        }
        away -= (put->way != 0u) ? (segment->out - segment->in) : 0u;
    }
    skeleton->count.keys = whole - ((put->way != 0u) ? 0u : gone);
    Reddo2dAnimation *const animation = &skeleton->animations[put->edit->animation];
    // the keys of the animations lie in the table in the order of the animations
    for (unsigned int at = put->edit->animation + 1u; at < skeleton->count.animations; at += 1u)
    {
        Reddo2dAnimation *const later = &skeleton->animations[at];
        // the place wraps below 0 as unsigned, and it wraps back with the sum
        later->first_key += (later->keys == 0u) ? 0u : ((put->way != 0u) ? gone : (0u - gone));
    }
    animation->keys += (put->way != 0u) ? gone : (0u - gone);
    // an animation with no key has its first key at 0, as the read leaves it
    animation->first_key = (animation->keys != 0u) ? put->edit->first_key : 0u;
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
        g_platform_guard->temporary_buf_alloc(((size_t)count + 1u) * sizeof(DopesheetShift), args->owner);
    int whole = (runs != NULL) && (segments != NULL) && (turns != NULL) && (shifts != NULL);
    if (whole)
    {
        put_shifts(runs, count, args->back, shifts);
        const EditPut put = {.skeleton = args->skeleton,
                             .edit = edit,
                             .shifts = shifts,
                             .runs = count,
                             .segments = segments,
                             .segments_count = (unsigned int)edit->segments.count,
                             .turns = turns,
                             .turns_count = (unsigned int)edit->turns.count,
                             .way = (args->back != 0) ? 1u : 0u};
        put_tables(&put);
        put_keys(&put);
        put_keys_moved(&put);
        whole = put_segments(&put);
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
        if (cells[at] != NULL)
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
        (void)mmgr_line_put_n(out, begun, (size_t)(ended - begun));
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
        texts[side] = g_platform_guard->temporary_buf_alloc((size_t)bytes + 1u, args->owner);
        sides[side].text = texts[side];
        whole = whole && (sides[side].runs != NULL) && (texts[side] != NULL) &&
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
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = was.cell, .other = now.cell, .bytes = (size_t)bytes) == 0);
        if (whole && !same)
        {
            // a text of an edit is below REDDO2D_FILE_BYTES, which an unsigned int holds
            const Reddo2dDopesheetRun run = {.line = from + added,
                                             .out = out,
                                             .in = in,
                                             .to = (unsigned int)platform_text_size(&net->text),
                                             .put = (unsigned int)bytes};
            (void)mmgr_line_put_n(&net->text.line, now.cell, (size_t)bytes);
            whole = mmgr_line_ok(&net->text.line) && platform_array_appended(&net->runs, &run);
        }
    }
    platform_text_ended(&now);
    platform_text_ended(&was);
    void *const cells[4] = {texts[1], sides[1].runs, texts[0], sides[0].runs};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cells[at] != NULL)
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
            char *const lines = g_platform_guard->temporary_buf_alloc((size_t)run.bytes + 1u, args->owner);
            if ((lines != NULL) && platform_text_read(&edit->text, run.from, lines, run.bytes))
            {
                const char *const end = lines + run.bytes;
                const char *const first = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg,
                                                     .text = lines, .end = end, .lines = args->line - run.line);
                const char *const stop =
                    EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = first, .end = end);
                (void)mmgr_line_put_n(args->out, first, (size_t)(stop - first));
            }
            if (lines != NULL)
            {
                g_platform_guard->buf_release(lines, args->owner);
            }
            return 0u;
        }
        added += run.in - run.out;
    }
    return args->line + added;
}
