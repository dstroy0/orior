// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_separate.c: Separate of Spine for the translate, scale or shear keys of a bone in a take. Separate on makes
// a key of X and a key of Y from each key that holds both. Each new key keeps its own curve.
//
// Separate off joins the two timelines into keys that hold both. A key stands at each time of a key of X or of Y. A
// timeline with no key at such a time gives its value there. Its step then has two parts, and each part keeps the shape
// of the curve. A timeline before its first key gives the setup pose.
//
// A key has one curve for its two values. Two different curves in one step give a bezier. A step that holds its value
// goes to a bezier near that shape
#include "dopesheet_internal.h"

#include "memoria_operor/memoria_operor.h"
#include "statement.h"

// the axes of a key: both, X, or Y
#define SEPARATE_BOTH 0u
#define SEPARATE_X 1u
#define SEPARATE_Y 2u
// the halvings of a search for the part of a bezier at a time, past the places of a time
#define SEPARATE_HALVINGS 48u
// the parts of a step where the handles of a line stand
#define SEPARATE_THIRD (1.0f / 3.0f)

// A key of X or of Y before the join: its axis, its place in the take, and its kept time. Then come its time, its value
// and its curve to the next key. The handles of a bezier follow, each a time and a value. Last come whether the
// statement gives the curve, and the states of the handles
typedef struct
{
    unsigned int axis;
    unsigned int at;
    long long tick;
    double time;
    double value;
    unsigned int curve;
    double times[2];
    double values[2];
    unsigned int owned;
    unsigned int automatic;
    unsigned int separate;
} SeparateKey;

// The keys of one axis, sorted by time, and their count. `passed` counts the keys up to the time of the join. `none` is
// the value before the first key
typedef struct
{
    const SeparateKey *keys;
    unsigned int count;
    unsigned int passed;
    double none;
} SeparateAxis;

// The part of a step from one time of the join to the next. It holds its value at each end, its curve, and its handles
// as an entry holds them. `flat` is 1 where the value stays. `whole` is 1 where the part is the whole step of a key
typedef struct
{
    double value;
    double end;
    unsigned int curve;
    float handles[4];
    int flat;
    int whole;
} SeparatePiece;

// The statement of the entry `entry` written again after the bytes of the take, for the axis `axis` of `args`, with the
// values `numbers`. The lines round it go with it, but where `alone` is 1. 1, or 0 where the text has no room
static int separate_lines_put(const Reddo2dDopesheetCfg *args, Reddo2dDopesheetEntry *entry, unsigned int axis,
                              const double *numbers, int alone)
{
    const unsigned int length = *args->length_out;
    VerbaLinea out = mmgr_line_over(args->text_out + length, args->text_room - length);
    const unsigned int end = entry->from + entry->bytes;
    unsigned int at = entry->from;
    for (unsigned int lead = 0u; lead < entry->lead; lead += 1u)
    {
        at = statement_line(args->text_out, end, at).next;
    }
    const StatementLine statement = statement_line(args->text_out, end, at);
    Reddo2dDopesheetCfg own = *args;
    own.axis = axis;
    if (!alone)
    {
        // the statement lies inside the key, after its first byte
        (void)mmgr_line_put_n(&out, args->text_out + entry->from,
                              (size_t)(statement.text - (args->text_out + entry->from)));
    }
    (void)dopesheet_bone_statement(&own, numbers, &out);
    if (!alone)
    {
        (void)mmgr_line_put_n(&out, args->text_out + statement.next, end - statement.next);
    }
    if (!mmgr_line_ok(&out))
    {
        return 0;
    }
    entry->from = length;
    // the text of the take is far below 4 GB, and so is the place after the key
    entry->bytes = (unsigned int)out.at;
    entry->lead = alone ? 0u : entry->lead;
    entry->lines = alone ? 1u : entry->lines;
    *args->length_out = length + (unsigned int)out.at;
    return 1;
}

// The timeline of the axis `axis` of the tool of `args`, and the group of its keys, put on `entry`
static void separate_timeline_put(const Reddo2dDopesheetCfg *args, Reddo2dDopesheetEntry *entry, unsigned int axis)
{
    Reddo2dDopesheetCfg own = *args;
    own.axis = axis;
    entry->timeline = dopesheet_bone_timeline(args->tool, axis);
    entry->group = dopesheet_bone_group(&own);
    entry->curves = (axis == SEPARATE_BOTH) ? 2u : 1u;
}

// the entry `entry` of a key of both made a key of the axis `axis` alone
static int separate_axis_made(const Reddo2dDopesheetCfg *args, Reddo2dDopesheetEntry *entry, unsigned int axis)
{
    const double numbers[2] = {(double)entry->values[0], (double)entry->values[1]};
    const unsigned int value = axis - 1u;
    separate_timeline_put(args, entry, axis);
    entry->values[0] = entry->values[value];
    entry->rise[0] = entry->rise[value];
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = entry->handles[0], .src = entry->handles[value],
               .bytes = sizeof(entry->handles[0]));
    return separate_lines_put(args, entry, axis, numbers, axis == SEPARATE_Y);
}

// Each key of both of the `count` entries made a key of X with a key of Y after it. One pass from the last entry back
// gives each entry its new place. 1, or 0 where the take has no room
static int separate_split(const Reddo2dDopesheetCfg *args, unsigned int *count)
{
    Reddo2dDopesheetCfg own = *args;
    own.axis = SEPARATE_BOTH;
    const unsigned int timeline = dopesheet_bone_timeline(args->tool, SEPARATE_BOTH);
    const unsigned int group = dopesheet_bone_group(&own);
    unsigned int left = 0u;
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        // a key of both adds 1, and each other key 0
        left += (unsigned int)((args->entries[at].timeline == timeline) && (args->entries[at].group == group));
    }
    const unsigned int whole = *count + left;
    if (whole > args->entries_room)
    {
        return 0;
    }
    int put = 1;
    for (unsigned int at = *count; put && (left != 0u); at -= 1u)
    {
        const Reddo2dDopesheetEntry entry = args->entries[at - 1u];
        const unsigned int place = (at - 1u) + left;
        args->entries[place] = entry;
        if ((entry.timeline == timeline) && (entry.group == group))
        {
            args->entries[place - 1u] = entry;
            put = separate_axis_made(args, &args->entries[place - 1u], SEPARATE_X) &&
                  separate_axis_made(args, &args->entries[place], SEPARATE_Y);
            left -= 1u;
        }
    }
    *count = whole;
    return put;
}

// the order of two keys before the join: by their axis, then by their time, then by their place in the take
static int separate_order(const void *left, const void *right)
{
    const SeparateKey *const one = (const SeparateKey *)left;
    const SeparateKey *const other = (const SeparateKey *)right;
    const int axes = (one->axis < other->axis) ? -1 : ((one->axis > other->axis) ? 1 : 0);
    const int ticks = (one->tick < other->tick) ? -1 : ((one->tick > other->tick) ? 1 : 0);
    const int places = (one->at < other->at) ? -1 : ((one->at > other->at) ? 1 : 0);
    return (axes != 0) ? axes : ((ticks != 0) ? ticks : places);
}

// The point of the bezier of the numbers `ends` at the parts `one`, `two` and `three` of its step, by halves of
// de Casteljau. Three equal parts give the curve at that part. Mixed parts give the handles of a part of the curve
static double separate_blossom(const double *ends, double one, double two, double three)
{
    const double first[3] = {ends[0] + ((ends[1] - ends[0]) * one), ends[1] + ((ends[2] - ends[1]) * one),
                             ends[2] + ((ends[3] - ends[2]) * one)};
    const double second[2] = {first[0] + ((first[1] - first[0]) * two), first[1] + ((first[2] - first[1]) * two)};
    return second[0] + ((second[1] - second[0]) * three);
}

// the part of the bezier of the times `times` at the time `time`. The times of a step only go on
static double separate_part(const double *times, double time)
{
    double low = 0.0;
    double high = 1.0;
    for (unsigned int at = 0u; at < SEPARATE_HALVINGS; at += 1u)
    {
        const double middle = (low + high) * 0.5;
        const int below = separate_blossom(times, middle, middle, middle) < time;
        low = below ? middle : low;
        high = below ? high : middle;
    }
    return (low + high) * 0.5;
}

// The part of the step of `axis` from the time `time` to the next time of the join, `next_time`. `next_tick` is the
// kept time of that next time, below 0 where the join has none
static SeparatePiece separate_piece(const SeparateAxis *axis, long long tick, double time, long long next_tick,
                                    double next_time)
{
    SeparatePiece piece = {.value = axis->none,
                           .end = axis->none,
                           .curve = REDDO2D_CURVE_LINEAR,
                           .handles = {SEPARATE_THIRD, 0.0f, 2.0f * SEPARATE_THIRD, 0.0f},
                           .flat = 1};
    if (axis->passed == 0u)
    {
        return piece;
    }
    const SeparateKey *const key = &axis->keys[axis->passed - 1u];
    const SeparateKey *const next = (axis->passed < axis->count) ? &axis->keys[axis->passed] : NULL;
    const int begins = key->tick == tick;
    piece.value = key->value;
    piece.end = key->value;
    piece.curve = key->curve;
    piece.whole = begins && (next == NULL) && (next_tick < 0LL);
    if (next == NULL)
    {
        return piece;
    }
    const int ends = next->tick == next_tick;
    piece.whole = begins && ends;
    if (key->curve == REDDO2D_CURVE_STEPPED)
    {
        // the value holds up to the next key, and jumps there
        piece.flat = !ends;
        piece.end = ends ? next->value : key->value;
        piece.handles[0] = 1.0f;
        piece.handles[2] = 1.0f;
        // a value of a bone lies far inside the range of a float
        piece.handles[3] = (float)(piece.value - piece.end);
        return piece;
    }
    piece.flat = 0;
    const double times[4] = {key->time, key->times[0], key->times[1], next->time};
    const double values[4] = {key->value, key->values[0], key->values[1], next->value};
    const double from = begins ? 0.0 : separate_part(times, time);
    const double to = ends ? 1.0 : separate_part(times, next_time);
    piece.value = separate_blossom(values, from, from, from);
    piece.end = separate_blossom(values, to, to, to);
    const double span = next_time - time;
    // a part of a step and an offset of a value lie far inside the range of a float
    piece.handles[0] = (float)((separate_blossom(times, from, from, to) - time) / span);
    piece.handles[1] = (float)(separate_blossom(values, from, from, to) - piece.value);
    piece.handles[2] = (float)((separate_blossom(times, from, to, to) - time) / span);
    piece.handles[3] = (float)(separate_blossom(values, from, to, to) - piece.end);
    return piece;
}

// The key of `entry` before the join into `key`, on the axis `axis`, at the place `at` of the take. A line has its
// handles at the thirds of its step, and its part of a step is thus a line too
static void separate_key_taken(const Reddo2dDopesheetEntry *entry, unsigned int axis, unsigned int at, SeparateKey *key)
{
    Reddo2dDopesheetEntry made = *entry;
    const unsigned int curve = (entry->owned != 0u) ? entry->own : entry->curve;
    if (curve == REDDO2D_CURVE_BEZIER)
    {
        dopesheet_curve_made(&made);
    }
    const float line[4] = {SEPARATE_THIRD, entry->rise[0] * SEPARATE_THIRD, 2.0f * SEPARATE_THIRD,
                           -entry->rise[0] * SEPARATE_THIRD};
    const float *const handles = (curve == REDDO2D_CURVE_BEZIER) ? made.handles[0] : line;
    const double value = (double)entry->values[0];
    const double end = value + (double)entry->rise[0];
    *key = (SeparateKey){
        .axis = axis,
        .at = at,
        .tick = dopesheet_tick(entry->time),
        .time = entry->time,
        .value = value,
        .curve = curve,
        .times = {entry->time + ((double)handles[0] * entry->span), entry->time + ((double)handles[2] * entry->span)},
        .values = {value + (double)handles[1], end + (double)handles[3]},
        .owned = entry->owned,
        .automatic = entry->automatic,
        .separate = entry->separate};
}

// The key of both at one time of the join from the parts `pieces` of the two axes. `held` has the key of each axis at
// that time, NULL where an axis has none. The key goes on the entry of the first of them, and the entry of the other
// loses its statement. `span` is the time up to the next key, 0 where none is. 1, or 0 where the text has no room
static int separate_joined(const Reddo2dDopesheetCfg *args, const SeparatePiece *pieces, const SeparateKey *const *held,
                           double span)
{
    const SeparateKey *const lead = (held[0] != NULL) ? held[0] : held[1];
    const int both = (held[0] != NULL) && (held[1] != NULL);
    Reddo2dDopesheetEntry *const entry = &args->entries[lead->at];
    const SeparatePiece *const moves = pieces[0].flat ? &pieces[1] : &pieces[0];
    const int flat = pieces[0].flat && pieces[1].flat;
    const int same = pieces[0].flat || pieces[1].flat || (pieces[0].curve == pieces[1].curve);
    const unsigned int curve = flat ? lead->curve : (same ? moves->curve : REDDO2D_CURVE_BEZIER);
    const unsigned int owned = lead->owned | (both ? held[1]->owned : 0u);
    // two whole steps with the curve of their time keep it
    const int timed = both && (owned == 0u) && pieces[0].whole && pieces[1].whole && same;
    const double numbers[2] = {pieces[0].value, pieces[1].value};
    separate_timeline_put(args, entry, SEPARATE_BOTH);
    for (unsigned int value = 0u; value < 2u; value += 1u)
    {
        // a value of a bone lies far inside the range of a float
        entry->values[value] = (float)pieces[value].value;
        entry->rise[value] = (float)(pieces[value].end - pieces[value].value);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->handles[value], .src = pieces[value].handles,
                   .bytes = sizeof(entry->handles[value]));
    }
    entry->span = (span > 0.0) ? span : 1.0;
    entry->owned = (!timed && ((owned != 0u) || (curve == REDDO2D_CURVE_BEZIER) || (curve != entry->curve))) ? 1u : 0u;
    entry->own = curve;
    // the handles stay automatic only where each key of the time has them so
    entry->automatic = lead->automatic & (both ? held[1]->automatic : 1u);
    entry->separate = lead->separate | (both ? held[1]->separate : 0u);
    if (both)
    {
        entry->selected |= args->entries[held[1]->at].selected;
        args->entries[held[1]->at].statement = REDDO2D_NONE;
    }
    return separate_lines_put(args, entry, SEPARATE_BOTH, numbers, 0);
}

// Each time of the two axes of `axes` walked once, with a key of both at each. 1, or 0 where the text has no room
static int separate_walked(const Reddo2dDopesheetCfg *args, SeparateAxis *axes)
{
    int put = 1;
    while (put && ((axes[0].passed < axes[0].count) || (axes[1].passed < axes[1].count)))
    {
        const SeparateKey *heads[2] = {NULL, NULL};
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            heads[axis] = (axes[axis].passed < axes[axis].count) ? &axes[axis].keys[axes[axis].passed] : NULL;
        }
        const int second = (heads[0] == NULL) || ((heads[1] != NULL) && (heads[1]->tick < heads[0]->tick));
        const SeparateKey *const lead = second ? heads[1] : heads[0];
        const SeparateKey *next = NULL;
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            const int here = (heads[axis] != NULL) && (heads[axis]->tick == lead->tick);
            heads[axis] = here ? heads[axis] : NULL;
            // a key at the time of the join passes, and it adds 1
            axes[axis].passed += (unsigned int)here;
            const SeparateKey *const after =
                (axes[axis].passed < axes[axis].count) ? &axes[axis].keys[axes[axis].passed] : NULL;
            next = ((after != NULL) && ((next == NULL) || (after->tick < next->tick))) ? after : next;
        }
        const long long next_tick = (next != NULL) ? next->tick : -1LL;
        const double next_time = (next != NULL) ? next->time : lead->time;
        const SeparatePiece pieces[2] = {separate_piece(&axes[0], lead->tick, lead->time, next_tick, next_time),
                                         separate_piece(&axes[1], lead->tick, lead->time, next_tick, next_time)};
        put = separate_joined(args, pieces, heads, next_time - lead->time);
    }
    return put;
}

// The keys of X and of Y of the `count` entries joined into keys of both, and the entries left kept in their order.
// 1, or 0 where the join has no cell or the text no room
static int separate_join(const Reddo2dDopesheetCfg *args, unsigned int *count)
{
    if (*count == 0u)
    {
        return 1;
    }
    SeparateKey *const keys = (SeparateKey *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)*count * sizeof(SeparateKey), args->owner);
    if (keys == NULL)
    {
        return 0;
    }
    unsigned int counts[2] = {0u, 0u};
    for (unsigned int axis = SEPARATE_X; axis <= SEPARATE_Y; axis += 1u)
    {
        Reddo2dDopesheetCfg own = *args;
        own.axis = axis;
        const unsigned int timeline = dopesheet_bone_timeline(args->tool, axis);
        const unsigned int group = dopesheet_bone_group(&own);
        for (unsigned int at = 0u; at < *count; at += 1u)
        {
            const Reddo2dDopesheetEntry *const entry = &args->entries[at];
            if ((entry->timeline == timeline) && (entry->group == group))
            {
                separate_key_taken(entry, axis, at, &keys[counts[0] + counts[1]]);
                counts[axis - 1u] += 1u;
            }
        }
    }
    const unsigned int sorted =
        statement_sorted(keys, counts[0] + counts[1], sizeof(SeparateKey), separate_order, args->owner);
    // the setup pose has no turn and no place of its own in a key, and a scale of 1
    const double none = (args->tool == REDDO2D_TOOL_SCALE) ? 1.0 : 0.0;
    SeparateAxis axes[2] = {{keys, counts[0], 0u, none}, {keys + counts[0], counts[1], 0u, none}};
    const int put = (sorted != REDDO2D_NONE) && separate_walked(args, axes);
    g_platform_guard->buf_release(keys, args->owner);
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        args->entries[kept] = args->entries[at];
        // a key that keeps its statement stays, and so it adds 1, and a key that goes adds 0
        kept += (unsigned int)(args->entries[at].statement != REDDO2D_NONE);
    }
    *count = kept;
    return put;
}

int reddo2d_dopesheet_separated(const Reddo2dDopesheetCfg *args)
{
    if ((args->bone >= args->skeleton_read->count.bones) || (args->tool >= REDDO2D_TOOLS) ||
        (args->tool == REDDO2D_TOOL_ROTATE) || (args->length > args->text_room))
    {
        return 0;
    }
    unsigned int count = args->entries_count;
    *args->length_out = args->length;
    // a take can hold keys of both beside keys of one axis, and thus the join begins with the split
    const int put = separate_split(args, &count) && ((args->separate != 0u) || separate_join(args, &count));
    *args->entries_count_out = count;
    return put;
}
