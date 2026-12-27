// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_separate.c: Separate of Spine for the keys of a take. The translate, scale and shear keys of a bone have
// the parts X and Y. The color keys of a `slot` have the parts color and alpha, and a dark color goes with the color.
// Separate on makes a key of each part from each key of both. Each new key keeps its own curve.
//
// Separate off joins the two timelines into keys that hold both. A key stands at each time of a key of one part. A
// timeline with no key at such a time gives its value there. Its step then has two pieces, and each piece keeps the
// shape of the curve. A timeline before its first key gives the setup pose, and holds it
// up to that key.
//
// A key has one kind of curve for its values. Two different kinds in one step give a bezier. A step that holds its
// value goes to a bezier near that shape
#include "dopesheet_internal.h"

#include "memoria_operor/memoria_operor.h"
#include "statement.h"

// the halvings of a search for the part of a bezier at a time, past the places of a time
#define SEPARATE_HALVINGS 48u
// the parts of a step where the handles of a line stand
#define SEPARATE_THIRD (1.0f / 3.0f)

// The timelines of a separation: that of both parts, then that of each part. Then the count of the curves of each part,
// and the place of each of them among the curves of both
typedef struct
{
    unsigned int both;
    unsigned int parts[2];
    unsigned int counts[2];
    unsigned int places[2][REDDO2D_CURVES];
} SeparateTimelines;

// the separations of a color: with no dark color, and with one
static const SeparateTimelines s_separate_colors[2] = {{.both = REDDO2D_TIMELINE_RGBA,
                                                        .parts = {REDDO2D_TIMELINE_RGB, REDDO2D_TIMELINE_ALPHA},
                                                        .counts = {3u, 1u},
                                                        .places = {{0u, 1u, 2u}, {3u}}},
                                                       {.both = REDDO2D_TIMELINE_RGBA2,
                                                        .parts = {REDDO2D_TIMELINE_RGB2, REDDO2D_TIMELINE_ALPHA},
                                                        .counts = {6u, 1u},
                                                        .places = {{0u, 1u, 2u, 4u, 5u, 6u}, {3u}}}};

// A key of one part before the join: its part, its place in the take, and its kept time. Then come its time, its values
// and its curve to the next key. The handles of a bezier follow for each value, each a time and a value. Last come
// whether the statement gives the curve, and the states of the handles
typedef struct
{
    unsigned int part;
    unsigned int at;
    long long tick;
    double time;
    double value[REDDO2D_CURVES];
    unsigned int curve;
    double times[REDDO2D_CURVES][2];
    double values[REDDO2D_CURVES][2];
    unsigned int owned;
    unsigned int automatic;
    unsigned int separate;
} SeparateKey;

// The keys of one part, sorted by time, and their count. `passed` counts the keys up to the time of the join. `rest`
// has the values before the first key, and `curves` is the count of the values
typedef struct
{
    const SeparateKey *keys;
    unsigned int count;
    unsigned int passed;
    unsigned int curves;
    float rest[REDDO2D_CURVES];
} SeparateAxis;

// The piece of a step from one time of the join to the next. It holds its values at each end, its curve, and its
// handles as an entry holds them. `flat` is 1 where the values stay. `whole` is 1 where the piece is the whole step of
// a key
typedef struct
{
    double value[REDDO2D_CURVES];
    double end[REDDO2D_CURVES];
    unsigned int curve;
    float handles[REDDO2D_CURVES][4];
    int flat;
    int whole;
} SeparatePiece;

// The timelines of the separation of the tool `tool` of a bone
static SeparateTimelines separate_axes(unsigned int tool)
{
    return (SeparateTimelines){.both = dopesheet_bone_timeline(tool, 0u),
                               .parts = {dopesheet_bone_timeline(tool, 1u), dopesheet_bone_timeline(tool, 2u)},
                               .counts = {1u, 1u},
                               .places = {{0u}, {1u}}};
}

// the axis of the bone timeline `timeline`: 0 for both, 1 for X and 2 for Y
static unsigned int separate_axis(unsigned int timeline)
{
    return (timeline - REDDO2D_TIMELINE_TRANSLATE) % 3u;
}

// the group of the keys of the timeline `timeline` of the bone or of the `slot` of `args`
static unsigned int separate_group(const Reddo2dDopesheetCfg *args, unsigned int timeline)
{
    Reddo2dDopesheetCfg own = *args;
    const int color = timeline >= REDDO2D_TIMELINE_RGBA;
    own.axis = color ? 0u : separate_axis(timeline);
    return color ? dopesheet_color_group(args, timeline) : dopesheet_bone_group(&own);
}

// whether the entry `entry` is a key of the timeline `timeline` with the group `group`
static int separate_taken(const Reddo2dDopesheetEntry *entry, unsigned int timeline, unsigned int group)
{
    return (entry->timeline == timeline) && (entry->group == group);
}

// The statement of the entry `entry` written again after the bytes of the take, from its timeline and its values. The
// lines round it go with it, but where `alone` is 1. 1, or 0 where the text has no room
static int separate_lines_put(const Reddo2dDopesheetCfg *args, Reddo2dDopesheetEntry *entry, int alone)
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
    if (!alone)
    {
        // the statement lies inside the key, after its first byte
        (void)mmgr_line_put_n(&out, args->text_out + entry->from,
                              (embed_word)(statement.text - (args->text_out + entry->from)));
    }
    if (entry->timeline >= REDDO2D_TIMELINE_RGBA)
    {
        (void)dopesheet_color_statement(args, entry->timeline, entry->values, &out);
    }
    else
    {
        Reddo2dDopesheetCfg own = *args;
        own.axis = separate_axis(entry->timeline);
        // a key of Y alone holds it as its one value
        const double numbers[2] = {(double)entry->values[0], (double)entry->values[(own.axis == 2u) ? 0u : 1u]};
        (void)dopesheet_bone_statement(&own, numbers, &out);
    }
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

// The entry `entry` of a key of both made a key of the part `part` alone, from the entry `from` as it was. The second
// part leaves the lines round the statement to the first
static int separate_part_made(const Reddo2dDopesheetCfg *args, const SeparateTimelines *lines,
                              const Reddo2dDopesheetEntry *from, Reddo2dDopesheetEntry *entry, unsigned int part)
{
    *entry = *from;
    entry->timeline = lines->parts[part];
    entry->group = separate_group(args, entry->timeline);
    entry->curves = lines->counts[part];
    for (unsigned int curve = 0u; curve < entry->curves; curve += 1u)
    {
        const unsigned int place = lines->places[part][curve];
        entry->values[curve] = from->values[place];
        entry->rise[curve] = from->rise[place];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->handles[curve], .src = from->handles[place],
                   .bytes = EMBED_SIZEOF(entry->handles[curve]));
    }
    return separate_lines_put(args, entry, part == 1u);
}

// Each key of both of the `count` entries made a key of each part, the first before the second. One pass from the last
// entry back gives each entry its new place. 1, or 0 where the take has no room
static int separate_split(const Reddo2dDopesheetCfg *args, const SeparateTimelines *lines, unsigned int *count)
{
    const unsigned int group = separate_group(args, lines->both);
    unsigned int left = 0u;
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        // a key of both adds 1, and each other key 0
        left += (unsigned int)separate_taken(&args->entries[at], lines->both, group);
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
        if (separate_taken(&entry, lines->both, group))
        {
            put = separate_part_made(args, lines, &entry, &args->entries[place - 1u], 0u) &&
                  separate_part_made(args, lines, &entry, &args->entries[place], 1u);
            left -= 1u;
        }
    }
    *count = whole;
    return put;
}

// the order of two keys before the join: by their part, then by their time, then by their place in the take
static int separate_order(const void *left, const void *right)
{
    const SeparateKey *const one = (const SeparateKey *)left;
    const SeparateKey *const other = (const SeparateKey *)right;
    const int parts = (one->part < other->part) ? -1 : ((one->part > other->part) ? 1 : 0);
    const int ticks = (one->tick < other->tick) ? -1 : ((one->tick > other->tick) ? 1 : 0);
    const int places = (one->at < other->at) ? -1 : ((one->at > other->at) ? 1 : 0);
    return (parts != 0) ? parts : ((ticks != 0) ? ticks : places);
}

// The point of the bezier of the numbers `ends` at the parts `one`, `two` and `three` of its step, by the halves of
// de Casteljau. Three equal parts give the curve at that part. Mixed parts give the handles of a piece of the curve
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

// A span of the join: its kept time and its time, then those of the next time. The next kept time is below 0 where the
// join has no next time
typedef struct
{
    long long tick;
    double time;
    long long next_tick;
    double next_time;
} SeparateSpan;

// the piece of the curve `curve` of a moving step from `key` to `next` over the span `span`, put into `piece`
static void separate_piece_cut(const SeparateKey *key, const SeparateKey *next, const SeparateSpan *span,
                               unsigned int curve, SeparatePiece *piece)
{
    const double times[4] = {key->time, key->times[curve][0], key->times[curve][1], next->time};
    const double values[4] = {key->value[curve], key->values[curve][0], key->values[curve][1], next->value[curve]};
    const double from = (key->tick == span->tick) ? 0.0 : separate_part(times, span->time);
    const double to = (next->tick == span->next_tick) ? 1.0 : separate_part(times, span->next_time);
    const double value = separate_blossom(values, from, from, from);
    const double end = separate_blossom(values, to, to, to);
    const double step = span->next_time - span->time;
    piece->value[curve] = value;
    piece->end[curve] = end;
    // a part of a step and an offset of a value lie far inside the range of a float
    piece->handles[curve][0] = (float)((separate_blossom(times, from, from, to) - span->time) / step);
    piece->handles[curve][1] = (float)(separate_blossom(values, from, from, to) - value);
    piece->handles[curve][2] = (float)((separate_blossom(times, from, to, to) - span->time) / step);
    piece->handles[curve][3] = (float)(separate_blossom(values, from, to, to) - end);
}

// the piece of the step of `axis` over the span `span`
static SeparatePiece separate_piece(const SeparateAxis *axis, const SeparateSpan *span)
{
    const SeparateKey *const key = (axis->passed != 0u) ? &axis->keys[axis->passed - 1u] : EMBED_NULL;
    const SeparateKey *const next = (axis->passed < axis->count) ? &axis->keys[axis->passed] : EMBED_NULL;
    const int begins = (key != EMBED_NULL) && (key->tick == span->tick);
    const int ends = (next != EMBED_NULL) ? (next->tick == span->next_tick) : (span->next_tick < 0LL);
    const int moves = (key != EMBED_NULL) && (next != EMBED_NULL);
    // the setup pose holds up to the first key, as a stepped key does
    const int holds = (next != EMBED_NULL) && ((key == EMBED_NULL) || (key->curve == REDDO2D_CURVE_STEPPED));
    // a step that holds its value moves only where it jumps to another value at the next key
    int jumps = 0;
    for (unsigned int curve = 0u; curve < axis->curves; curve += 1u)
    {
        const double value = (key != EMBED_NULL) ? key->value[curve] : (double)axis->rest[curve];
        jumps = jumps || (holds && ends && (next->value[curve] != value));
    }
    const unsigned int rested = holds ? REDDO2D_CURVE_STEPPED : REDDO2D_CURVE_LINEAR;
    SeparatePiece piece = {
        .curve = (key != EMBED_NULL) ? key->curve : rested, .flat = holds ? !jumps : !moves, .whole = begins && ends};
    for (unsigned int curve = 0u; curve < axis->curves; curve += 1u)
    {
        const double value = (key != EMBED_NULL) ? key->value[curve] : (double)axis->rest[curve];
        const double end = (holds && ends) ? next->value[curve] : value;
        const float across = holds ? 1.0f : SEPARATE_THIRD;
        piece.value[curve] = value;
        piece.end[curve] = end;
        piece.handles[curve][0] = across;
        piece.handles[curve][2] = holds ? 1.0f : (2.0f * SEPARATE_THIRD);
        // a value of a key lies far inside the range of a float
        piece.handles[curve][3] = (float)(value - end);
        if (moves && !holds)
        {
            separate_piece_cut(key, next, span, curve, &piece);
        }
    }
    return piece;
}

// The key of `entry` before the join into `key`, on the part `part`, at the place `at` of the take. A line has its
// handles at the thirds of its step, and its piece of a step is thus a line too
static void separate_key_taken(const Reddo2dDopesheetEntry *entry, unsigned int part, unsigned int at, SeparateKey *key)
{
    Reddo2dDopesheetEntry made = *entry;
    const unsigned int kind = (entry->owned != 0u) ? entry->own : entry->curve;
    if (kind == REDDO2D_CURVE_BEZIER)
    {
        dopesheet_curve_made(&made);
    }
    *key = (SeparateKey){.part = part,
                         .at = at,
                         .tick = dopesheet_tick(entry->time),
                         .time = entry->time,
                         .curve = kind,
                         .owned = entry->owned,
                         .automatic = entry->automatic,
                         .separate = entry->separate};
    for (unsigned int curve = 0u; curve < entry->curves; curve += 1u)
    {
        const float line[4] = {SEPARATE_THIRD, entry->rise[curve] * SEPARATE_THIRD, 2.0f * SEPARATE_THIRD,
                               -entry->rise[curve] * SEPARATE_THIRD};
        const float *const handles = (kind == REDDO2D_CURVE_BEZIER) ? made.handles[curve] : line;
        const double value = (double)entry->values[curve];
        const double end = value + (double)entry->rise[curve];
        key->value[curve] = value;
        key->times[curve][0] = entry->time + ((double)handles[0] * entry->span);
        key->times[curve][1] = entry->time + ((double)handles[2] * entry->span);
        key->values[curve][0] = value + (double)handles[1];
        key->values[curve][1] = end + (double)handles[3];
    }
}

// The key of both at one time of the join from the pieces `pieces` of the two parts. `held` has the key of each part at
// that time, EMBED_NULL where a part has none. The key goes on the entry of the first of them, and the entry of the
// other loses its statement. `span` is the time up to the next key, 0 where none is. 1, or 0 where the text has no room
static int separate_joined(const Reddo2dDopesheetCfg *args, const SeparateTimelines *lines, const SeparatePiece *pieces,
                           const SeparateKey *const *held, double span)
{
    const SeparateKey *const lead = (held[0] != EMBED_NULL) ? held[0] : held[1];
    const int both = (held[0] != EMBED_NULL) && (held[1] != EMBED_NULL);
    Reddo2dDopesheetEntry *const entry = &args->entries[lead->at];
    const SeparatePiece *const moves = pieces[0].flat ? &pieces[1] : &pieces[0];
    const int flat = pieces[0].flat && pieces[1].flat;
    const int same = pieces[0].flat || pieces[1].flat || (pieces[0].curve == pieces[1].curve);
    const unsigned int curve = flat ? lead->curve : (same ? moves->curve : REDDO2D_CURVE_BEZIER);
    const unsigned int owned = lead->owned | (both ? held[1]->owned : 0u);
    // two whole steps with the curve of their time keep it
    const int timed = both && (owned == 0u) && pieces[0].whole && pieces[1].whole && same;
    entry->timeline = lines->both;
    entry->group = separate_group(args, lines->both);
    entry->curves = lines->counts[0] + lines->counts[1];
    for (unsigned int part = 0u; part < 2u; part += 1u)
    {
        for (unsigned int own = 0u; own < lines->counts[part]; own += 1u)
        {
            const unsigned int place = lines->places[part][own];
            // a value of a key lies far inside the range of a float
            entry->values[place] = (float)pieces[part].value[own];
            entry->rise[place] = (float)(pieces[part].end[own] - pieces[part].value[own]);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->handles[place], .src = pieces[part].handles[own],
                       .bytes = EMBED_SIZEOF(entry->handles[place]));
        }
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
    return separate_lines_put(args, entry, 0);
}

// Each time of the two parts of `axes` walked once, with a key of both at each. 1, or 0 where the text has no room
static int separate_walked(const Reddo2dDopesheetCfg *args, const SeparateTimelines *lines, SeparateAxis *axes)
{
    int put = 1;
    while (put && ((axes[0].passed < axes[0].count) || (axes[1].passed < axes[1].count)))
    {
        const SeparateKey *heads[2] = {EMBED_NULL, EMBED_NULL};
        for (unsigned int part = 0u; part < 2u; part += 1u)
        {
            heads[part] = (axes[part].passed < axes[part].count) ? &axes[part].keys[axes[part].passed] : EMBED_NULL;
        }
        const int second = (heads[0] == EMBED_NULL) || ((heads[1] != EMBED_NULL) && (heads[1]->tick < heads[0]->tick));
        const SeparateKey *const lead = second ? heads[1] : heads[0];
        const SeparateKey *next = EMBED_NULL;
        for (unsigned int part = 0u; part < 2u; part += 1u)
        {
            const int here = (heads[part] != EMBED_NULL) && (heads[part]->tick == lead->tick);
            heads[part] = here ? heads[part] : EMBED_NULL;
            // a key at the time of the join passes, and it adds 1
            axes[part].passed += (unsigned int)here;
            const SeparateKey *const after =
                (axes[part].passed < axes[part].count) ? &axes[part].keys[axes[part].passed] : EMBED_NULL;
            next = ((after != EMBED_NULL) && ((next == EMBED_NULL) || (after->tick < next->tick))) ? after : next;
        }
        const SeparateSpan span = {lead->tick, lead->time, (next != EMBED_NULL) ? next->tick : -1LL,
                                   (next != EMBED_NULL) ? next->time : lead->time};
        const SeparatePiece pieces[2] = {separate_piece(&axes[0], &span), separate_piece(&axes[1], &span)};
        put = separate_joined(args, lines, pieces, heads, span.next_time - span.time);
    }
    return put;
}

// The keys of each part of the `count` entries joined into keys of both, and the entries left kept in their order. The
// records of the join lie on the target `target`. 1, or 0 where the join has no cell or the text no room
static int separate_join(const Reddo2dDopesheetCfg *args, const SeparateTimelines *lines, unsigned int target,
                         unsigned int *count)
{
    SeparateAxis axes[2] = {{.curves = lines->counts[0]}, {.curves = lines->counts[1]}};
    unsigned int groups[2] = {0u, 0u};
    for (unsigned int part = 0u; part < 2u; part += 1u)
    {
        groups[part] = separate_group(args, lines->parts[part]);
        for (unsigned int at = 0u; at < *count; at += 1u)
        {
            // a key of the part adds 1, and each other key 0
            axes[part].count += (unsigned int)separate_taken(&args->entries[at], lines->parts[part], groups[part]);
        }
        const Reddo2dKey rested = {.target = target, .timeline = lines->parts[part]};
        EMBED_CALL(reddo2d_skeleton.rested, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton_read,
                   .key_read = &rested, .setup = 1, .values_out = axes[part].rest);
    }
    const unsigned int records = axes[0].count + axes[1].count;
    if (records == 0u)
    {
        return 1;
    }
    SeparateKey *const keys = (SeparateKey *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)records * EMBED_SIZEOF(SeparateKey), args->owner);
    if (keys == EMBED_NULL)
    {
        return 0;
    }
    unsigned int taken = 0u;
    for (unsigned int part = 0u; part < 2u; part += 1u)
    {
        for (unsigned int at = 0u; at < *count; at += 1u)
        {
            if (separate_taken(&args->entries[at], lines->parts[part], groups[part]))
            {
                separate_key_taken(&args->entries[at], part, at, &keys[taken]);
                taken += 1u;
            }
        }
    }
    const unsigned int sorted = statement_sorted(keys, records, EMBED_SIZEOF(SeparateKey), separate_order, args->owner);
    axes[0].keys = keys;
    axes[1].keys = keys + axes[0].count;
    const int put = (sorted != REDDO2D_NONE) && separate_walked(args, lines, axes);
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
    const SeparateTimelines lines = separate_axes(args->tool);
    const unsigned int target = (REDDO2D_SKELETON_BONE << 24u) | args->bone;
    unsigned int count = args->entries_count;
    *args->length_out = args->length;
    // a take can hold keys of both beside keys of one part, and thus the join begins with the split
    const int put =
        separate_split(args, &lines, &count) && ((args->separate != 0u) || separate_join(args, &lines, target, &count));
    *args->entries_count_out = count;
    return put;
}

int reddo2d_dopesheet_faded(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->slot >= skeleton->count.slots) || (args->length > args->text_room))
    {
        return 0;
    }
    const unsigned int target = (REDDO2D_SKELETON_SLOT << 24u) | args->slot;
    unsigned int count = args->entries_count;
    *args->length_out = args->length;
    int put =
        separate_split(args, &s_separate_colors[0], &count) && separate_split(args, &s_separate_colors[1], &count);
    // The alpha joins the color that has keys. With keys of the alpha alone, the setup pose says whether a dark color
    // is
    unsigned int found[2] = {0u, 0u};
    for (unsigned int dark = 0u; dark < 2u; dark += 1u)
    {
        const unsigned int timeline = s_separate_colors[dark].parts[0];
        const unsigned int group = separate_group(args, timeline);
        for (unsigned int at = 0u; put && (at < count); at += 1u)
        {
            found[dark] |= (unsigned int)separate_taken(&args->entries[at], timeline, group);
        }
    }
    const int given = (skeleton->slots[args->slot].given & (1u << REDDO2D_SLOT_DARK)) != 0u;
    const int dark = (found[1] != 0u) || ((found[0] == 0u) && given);
    put = put && ((args->separate != 0u) || separate_join(args, &s_separate_colors[dark ? 1u : 0u], target, &count));
    *args->entries_count_out = count;
    return put;
}
