// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_offset.c: Offset of Spine. The loop goes from the start of the loop range to its end. With no range it goes
// from the time 0 to the time of the last key. A timeline loops where it has a key at each end of the loop, and the
// two keys have the same values.
//
// A selected key of such a timeline inside the loop moves inside it. A key that passes an end of the loop comes back
// in at the other end. The key at the end stays. Where the key at the start moves away, a new key goes at the start.
// It and the key at the end take the value of the loop at its end, and thus the loop stays whole. A key of that
// timeline outside the loop stays.
//
// A selected key of another timeline moves as a move gives it, no earlier than 0
#include "dopesheet_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "pose.h"

// A word of the sort holds the timeline of a key above its tick, and its tick above its place in the take
#define OFFSET_PLACE_BITS 13u
#define OFFSET_TICK_BITS 26u
#define OFFSET_GROUP_BITS 25u
_Static_assert(OFFSET_PLACE_BITS + OFFSET_TICK_BITS + OFFSET_GROUP_BITS == 64u,
               "a word of the sort of Offset holds a timeline, a tick and a place in 64 bits");
_Static_assert(REDDO2D_KEY_GROUPS + (REDDO2D_BONES * REDDO2D_TOOLS) + (1u << OFFSET_PLACE_BITS) <
                   (1u << OFFSET_GROUP_BITS),
               "each timeline of a take fits the bits of its timeline in a word of the sort of Offset");

// the bits of the place of a key in a word of the sort
#define OFFSET_PLACE_MASK ((1ULL << OFFSET_PLACE_BITS) - 1ULL)

// the time `time`, at 0 or after it, in ticks of REDDO2D_DOPESHEET_TICKS
static unsigned long long offset_tick(double time)
{
    // a time of an animation is a few minutes at most, and a tick of it far inside an unsigned long long
    return (unsigned long long)((time * REDDO2D_DOPESHEET_TICKS) + 0.5);
}

// the order of two words of the sort: by timeline, then by tick, then by place
static int offset_word_order(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one > other) - (one < other);
}

// the place in the take of the key of the word `word`
static unsigned int offset_place(unsigned long long word)
{
    // the place takes the low bits of the word, far inside an unsigned int
    return (unsigned int)(word & OFFSET_PLACE_MASK);
}

// the tick of the key of the word `word`
static unsigned long long offset_word_tick(unsigned long long word)
{
    return (word >> OFFSET_PLACE_BITS) & ((1ULL << OFFSET_TICK_BITS) - 1ULL);
}

// The keys of one timeline inside the loop. First come the word of its first key there, and the place after its last
// key there in the sort. Then come the end of the loop and its tick, and the start of the loop and its tick
typedef struct
{
    const unsigned long long *words;
    unsigned int first;
    unsigned int end;
    double loop;
    unsigned long long loop_tick;
    double start;
    unsigned long long start_tick;
} OffsetRun;

// The keys of `run` inside the loop, among the words from `group_first` to `group_end` of one timeline. The words of
// a timeline are in the order of their ticks
static void offset_run_found(OffsetRun *run, unsigned int group_first, unsigned int group_end)
{
    unsigned int first = group_first;
    while ((first < group_end) && (offset_word_tick(run->words[first]) < run->start_tick))
    {
        first += 1u;
    }
    unsigned int end = first;
    while ((end < group_end) && (offset_word_tick(run->words[end]) <= run->loop_tick))
    {
        end += 1u;
    }
    run->first = first;
    run->end = end;
}

// 1 where the timeline of `run` loops: a key at the start of the loop and a key at its end, with the same values
static int offset_run_loops(Reddo2dDopesheetEntry *entries, const OffsetRun *run)
{
    if ((run->end - run->first) < 2u)
    {
        return 0;
    }
    const Reddo2dDopesheetEntry *const first = &entries[offset_place(run->words[run->first])];
    const Reddo2dDopesheetEntry *const last = &entries[offset_place(run->words[run->end - 1u])];
    return (first->curves > 0u) && (first->curves == last->curves) && (first->timeline != REDDO2D_TIMELINE_DEFORM) &&
           (offset_tick(first->time) == run->start_tick) && (offset_tick(last->time) == run->loop_tick) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = first->values, .other = last->values,
                       .bytes = first->curves * EMBED_SIZEOF(float)) == 0);
}

// the time `time` brought inside the loop of `run`. A time at the end of the loop comes to its start
static double offset_wrapped(double time, const OffsetRun *run)
{
    const double span = run->loop - run->start;
    const double turns = (time - run->start) / span;
    // a time of an animation is a few minutes at most, and its turns far inside a long long
    const double whole = (double)(long long)turns;
    const double floor = (whole > turns) ? (whole - 1.0) : whole;
    const double inside = time - (floor * span);
    return (offset_tick(inside) >= run->loop_tick) ? run->start : inside;
}

// The value of the curve `curve` of the loop of `run` at its end. The last key of the loop before the end goes to the
// first key after the start through its curve, across the end
static float offset_loop_value(Reddo2dDopesheetEntry *entries, const OffsetRun *run, unsigned int curve)
{
    unsigned int before = REDDO2D_NONE;
    unsigned int after = REDDO2D_NONE;
    for (unsigned int at = run->first; at < (run->end - 1u); at += 1u)
    {
        const unsigned int place = offset_place(run->words[at]);
        const double time = entries[place].time;
        before = ((before == REDDO2D_NONE) || (time > entries[before].time)) ? place : before;
        after = ((after == REDDO2D_NONE) || (time < entries[after].time)) ? place : after;
    }
    const Reddo2dDopesheetEntry *const from = &entries[before];
    const double stop = run->loop + (entries[after].time - run->start);
    const float start_value = from->values[curve];
    const float end_value = entries[after].values[curve];
    const unsigned int kind = (from->owned != 0u) ? from->own : from->curve;
    if ((kind == REDDO2D_CURVE_BEZIER) && (from->owned != 0u))
    {
        const double span = stop - from->time;
        const float *const handles = from->handles[curve];
        // a step of a loop and its handles lie far inside the range of a float
        const float placed[4] = {(float)(from->time + ((double)handles[0] * span)), start_value + handles[1],
                                 (float)(from->time + ((double)handles[2] * span)), end_value + handles[3]};
        return EMBED_CALL(reddo2d_pose.bezier, Reddo2dPoseCfg, .start = from->time, .stop = stop, .time = run->loop,
                          .from = start_value, .to = end_value, .handles_read = placed);
    }
    Reddo2dKey key = {0};
    key.curve = kind;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key.bezier, .src = from->bezier, .bytes = EMBED_SIZEOF(key.bezier));
    // the share of the step lies from 0 to 1, inside the range of a float
    const float percent = (float)((run->loop - from->time) / (stop - from->time));
    const float share = EMBED_CALL(reddo2d_pose.curved, Reddo2dPoseCfg, .key_read = &key, .percent = percent);
    return start_value + ((end_value - start_value) * share);
}

// The new key at the start of the loop of `run` is a copy of its first key. It and the key at the end take the value
// of the loop at its end. The new key goes after the keys of the take. 1, or 0 where the keys or the text have no room
static int offset_start_put(const Reddo2dDopesheetCfg *args, const OffsetRun *run, unsigned int *count,
                            unsigned int *length)
{
    Reddo2dDopesheetEntry *const entries = args->entries;
    float values[REDDO2D_CURVES];
    const Reddo2dDopesheetEntry first = entries[offset_place(run->words[run->first])];
    for (unsigned int curve = 0u; curve < first.curves; curve += 1u)
    {
        values[curve] = offset_loop_value(entries, run, curve);
    }
    int put = EMBED_CALL(reddo2d_dopesheet.pasted, Reddo2dDopesheetCfg, .entries = entries, .entries_count = *count,
                         .entries_room = args->entries_room, .entries_count_out = count, .text = args->text_out,
                         .text_out = args->text_out, .length = *length, .text_room = args->text_room,
                         .length_out = length, .pasted = &first, .entry = 0u, .seconds = run->start);
    const unsigned int start = *count - 1u;
    entries[start].selected = put ? 0u : entries[start].selected;
    const unsigned int last = offset_place(run->words[run->end - 1u]);
    for (unsigned int curve = 0u; put && (curve < first.curves); curve += 1u)
    {
        put = EMBED_CALL(reddo2d_dopesheet.valued, Reddo2dDopesheetCfg, .entries = entries, .entries_count = *count,
                         .entry = start, .value = curve, .number = (double)values[curve], .text_out = args->text_out,
                         .length = *length, .text_room = args->text_room, .length_out = length) &&
              EMBED_CALL(reddo2d_dopesheet.valued, Reddo2dDopesheetCfg, .entries = entries, .entries_count = *count,
                         .entry = last, .value = curve, .number = (double)values[curve], .text_out = args->text_out,
                         .length = *length, .text_room = args->text_room, .length_out = length);
    }
    return put;
}

// The selected keys of the timeline of `run` moved `shift` seconds inside its loop. The key at the end stays. 1 where
// the key at the start moved away and no key took its place
static int offset_run_moved(Reddo2dDopesheetEntry *entries, const OffsetRun *run, double shift)
{
    int start = 0;
    for (unsigned int at = run->first; at < (run->end - 1u); at += 1u)
    {
        Reddo2dDopesheetEntry *const entry = &entries[offset_place(run->words[at])];
        entry->time = (entry->selected != 0u) ? offset_wrapped(entry->time + shift, run) : entry->time;
    }
    for (unsigned int at = run->first; at < (run->end - 1u); at += 1u)
    {
        // a key at the start after the move fills the start
        start = start || (offset_tick(entries[offset_place(run->words[at])].time) == run->start_tick);
    }
    return !start;
}

// The place after the last word of the timeline of the word `first` of `run`, among the `count` words of the sort
static unsigned int offset_run_end(const OffsetRun *run, unsigned int first, unsigned int count)
{
    const unsigned long long group = run->words[first] >> (OFFSET_PLACE_BITS + OFFSET_TICK_BITS);
    unsigned int end = first + 1u;
    while ((end < count) && ((run->words[end] >> (OFFSET_PLACE_BITS + OFFSET_TICK_BITS)) == group))
    {
        end += 1u;
    }
    return end;
}

// The least time of a selected key of a timeline that does not loop, the end of the loop where none is
static double offset_plain_least(Reddo2dDopesheetEntry *entries, OffsetRun *run, unsigned int count)
{
    double least = run->loop;
    unsigned int group_end = 0u;
    for (unsigned int group = 0u; group < count; group = group_end)
    {
        group_end = offset_run_end(run, group, count);
        offset_run_found(run, group, group_end);
        const int loops = offset_run_loops(entries, run);
        for (unsigned int at = group; !loops && (at < group_end); at += 1u)
        {
            const Reddo2dDopesheetEntry *const entry = &entries[offset_place(run->words[at])];
            least = ((entry->selected != 0u) && (entry->time < least)) ? entry->time : least;
        }
    }
    return least;
}

int reddo2d_dopesheet_offset(const Reddo2dDopesheetCfg *args)
{
    const unsigned int count = args->entries_count;
    Reddo2dDopesheetEntry *const entries = args->entries;
    double last = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        last = (entries[at].time > last) ? entries[at].time : last;
    }
    const int ranged = (args->loop_from >= 0.0) && (args->loop_to > args->loop_from);
    const double start = ranged ? args->loop_from : 0.0;
    const double loop = ranged ? args->loop_to : last;
    const unsigned long long start_tick = offset_tick(start);
    const unsigned long long loop_tick = offset_tick(loop);
    if ((count > (1u << OFFSET_PLACE_BITS)) || (loop_tick <= start_tick) || (loop_tick >= (1ULL << OFFSET_TICK_BITS)))
    {
        return 0;
    }
    unsigned long long *const words = (unsigned long long *)g_platform_guard->temporary_buf_alloc(
        2ULL * count * EMBED_SIZEOF(unsigned long long), args->owner);
    if (words == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        words[at] = ((unsigned long long)entries[at].group << (OFFSET_PLACE_BITS + OFFSET_TICK_BITS)) |
                    (offset_tick(entries[at].time) << OFFSET_PLACE_BITS) | at;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = words, .bytes = EMBED_SIZEOF(unsigned long long),
                     .scratch = words + count, .count = count, .order = offset_word_order);
    OffsetRun run = {words, 0u, 0u, loop, loop_tick, start, start_tick};
    const double least = offset_plain_least(entries, &run, count);
    const double plain = ((least + args->shift) < 0.0) ? -least : args->shift;
    unsigned int total = count;
    unsigned int length = args->length;
    int put = 1;
    unsigned int group_end = 0u;
    for (unsigned int group = 0u; put && (group < count); group = group_end)
    {
        group_end = offset_run_end(&run, group, count);
        offset_run_found(&run, group, group_end);
        if (!offset_run_loops(entries, &run))
        {
            for (unsigned int at = group; at < group_end; at += 1u)
            {
                Reddo2dDopesheetEntry *const entry = &entries[offset_place(words[at])];
                entry->time += (entry->selected != 0u) ? plain : 0.0;
            }
            continue;
        }
        const int started = entries[offset_place(words[run.first])].selected != 0u;
        const int emptied = offset_run_moved(entries, &run, args->shift);
        put = !(started && emptied) || offset_start_put(args, &run, &total, &length);
    }
    g_platform_guard->buf_release(words, args->owner);
    *args->entries_count_out = total;
    *args->length_out = length;
    return put;
}
