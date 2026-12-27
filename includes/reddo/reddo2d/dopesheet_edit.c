// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_edit.c: a move, a scale or a delete of keys, or new keys, made into an edit of their skeleton and of their
// text.
//
// The keys of one timeline lie side by side in the skeleton, in the order of their times. Thus an edit reaches one
// short run of the keys of each timeline. The run goes from the keys that move to their new places, with two keys more
// at each end. The curve of a key can depend on the key before it and on the key after it. An automatic key also
// changes the curve of the key before it. The two keys more hold each of these.
//
// A key comes out from under its `time` in the text with the lines under it. It goes in under the `time` of its new
// time, after a walk of the lines from the nearest key that the edit knows. A key from an earlier time goes before the
// keys that stand there, and a key from a later time after them. A `time` with no key left goes, and a time with no
// `time` gets one. A `time` takes the curve of its first key.
//
// A new key goes in as a key that comes to its time. Its record is that of its statement, which the read of a skeleton
// reads
#include "dopesheet_edit.h"

#include "../../base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// the keys on each side of a move whose curves the move can change
#define EDIT_BESIDE 2u

// the most difference of two values that the text gives as one
#define EDIT_SAME 0.00005f

// what an edit does with a key: the key keeps its time, moves to a new one, or goes
#define EDIT_STAYS 0u
#define EDIT_MOVES 1u
#define EDIT_GOES 2u

// the place of a new key, which the table of keys does not have yet
#define EDIT_NO_PLACE (REDDO2D_NONE - 1u)

// A key of a segment. First comes its entry, as a write of dopesheet.h has it, with its lines in the text of the walk.
// Then come its record, and its kept time after the edit and before it. The time and the curve that its record takes
// follow, and its place in the table of keys.
//
// Then come 1 for a key that the caller names or gives, 1 for a new key, and its place in the keys of the caller. What
// the edit does with it follows, and 1 where its statement takes a new curve. `split` is 1 where a new key split its
// curve, and `was` is the place in the table of the key that it stands for. Then come the run that puts its lines, and
// the place of its statement among the lines of that run. Last come the keys after it and before it in its timeline.
// Each of those is REDDO2D_NONE where none is
typedef struct
{
    Reddo2dDopesheetEntry entry;
    const Reddo2dKey *record;
    long long tick;
    long long home;
    double time;
    unsigned int curve;
    float bezier[4];
    unsigned int place;
    unsigned int held;
    unsigned int fresh;
    unsigned int named;
    unsigned int fate;
    unsigned int turned;
    unsigned int split;
    unsigned int was;
    unsigned int run;
    unsigned int row;
    unsigned int next;
    unsigned int previous;
} EditKey;

// A key by its time, its line and its place in the keys of the caller, for the walks of the text in their order. Last
// is its place in the keys of the walk
typedef struct
{
    long long tick;
    unsigned int line;
    unsigned int named;
    unsigned int at;
} EditAt;

// a `time` of the text: its line, the line after its last key, its time, its kept time, its curve and its bezier
typedef struct
{
    unsigned int line;
    unsigned int end;
    double time;
    long long tick;
    unsigned int curve;
    float bezier[4];
} EditTime;

// a `time` that keys leave: its lines, and the count of the keys that stay there. Then come the place of its lines in
// the text of the walk and their bytes, where no key stays
typedef struct
{
    EditTime time;
    unsigned int stays;
    unsigned int from;
    unsigned int bytes;
} EditHome;

// a run of the text with its place in the order of the make, for the sort. `run` has the place of its texts in the two
// texts of the walk
typedef struct
{
    Reddo2dDopesheetRun run;
    unsigned int order;
} EditRun;

// a new key: its record, and its place in the keys of the caller
typedef struct
{
    const Reddo2dKey *record;
    unsigned int at;
} EditFresh;

// A segment of the walk: its run of the table of keys, and the count of its keys with the new ones. Last is the place
// of its first new key
typedef struct
{
    Reddo2dDopesheetSegment run;
    unsigned int keys;
    unsigned int fresh;
} EditSegment;

// The state of the make of an edit: its parameters, the animation, and the first place of its keys with the place after
// the last. Then come the keys of the segments with their count, and the segments. The new keys follow, in the order of
// the table, with the skeleton that their statements gave and its cell.
//
// `line` is the last line that the walk read, `taken` the lines that go out, and `put` those that come in. Then come
// the homes, the runs and the turns. `whole` is 1 until a step fails
typedef struct
{
    const Reddo2dDopesheetEditCfg *args;
    const Reddo2dAnimation *animation;
    unsigned int begun;
    unsigned int ended;
    EditKey *keys;
    unsigned int count;
    EditSegment *segments;
    unsigned int segments_count;
    EditFresh *fresh;
    Reddo2dSkeleton read;
    void *fresh_cell;
    PlatformText line;
    PlatformText taken;
    PlatformText put;
    PlatformArray homes;
    PlatformArray runs;
    PlatformArray turns;
    int whole;
} EditWalk;

// whether two keys lie in one run of the table that the times order. The keys of the draw order and of the events go by
// time, then by target
static int edit_same_run(const Reddo2dKey *one, const Reddo2dKey *other)
{
    const int timed = (one->timeline == REDDO2D_TIMELINE_DRAWORDER) || (one->timeline == REDDO2D_TIMELINE_EVENT);
    return timed ? (one->timeline == other->timeline) : dopesheet_same_timeline(one, other);
}

// the kept time of a key at `time` after the edit
static long long edit_tick(const Reddo2dDopesheetEditCfg *args, double time)
{
    const double scaled = args->pivot + ((time - args->pivot) * args->factor);
    const double moved = (args->write == REDDO2D_DOPESHEET_SCALED) ? scaled : (time + args->shift);
    const int stays = (args->write == REDDO2D_DOPESHEET_DELETED) || (args->write == REDDO2D_DOPESHEET_COPIED) ||
                      (args->replaces != 0);
    return dopesheet_tick(stays ? time : moved);
}

// the kept time `tick` in seconds
static double edit_tick_seconds(long long tick)
{
    // a kept time is far inside the places of a double
    return (double)tick / REDDO2D_DOPESHEET_TICKS;
}

// the order of two new keys: that of the table of keys, then that of the caller
static int edit_fresh_order(const void *left, const void *right)
{
    const EditFresh *const one = (const EditFresh *)left;
    const EditFresh *const other = (const EditFresh *)right;
    const int order = skeleton_key_order(one->record, other->record);
    return (order != 0) ? order : ((int)(one->at > other->at) - (int)(one->at < other->at));
}

// The new keys of the caller read from their statements, each at its new time, and put in the order of the table. A
// text that has another count of keys than the caller fails the walk
static void edit_fresh_read(EditWalk *walk)
{
    const Reddo2dDopesheetEditCfg *const args = walk->args;
    Reddo2dSkeletonCounts counts = {.keys = 0u};
    walk->whole = walk->whole && (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = args->fresh_text,
                                             .length = args->fresh_length, .counts_out = &counts) == REDDO2D_READ);
    walk->fresh_cell =
        walk->whole
            ? g_platform_guard->temporary_buf_alloc(
                  (embed_word)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts), args->owner)
            : EMBED_NULL;
    walk->fresh = g_platform_guard->temporary_buf_alloc(((embed_word)args->fresh_count + 1u) * EMBED_SIZEOF(EditFresh),
                                                        args->owner);
    walk->whole = walk->whole && (walk->fresh_cell != EMBED_NULL) && (walk->fresh != EMBED_NULL);
    if (!walk->whole)
    {
        return;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = walk->fresh_cell,
               .skeleton = &walk->read);
    walk->whole =
        (EMBED_CALL(reddo2d_skeleton.keyed, Reddo2dSkeletonCfg, .text = args->fresh_text, .length = args->fresh_length,
                    .skeleton_read = args->skeleton_read, .skeleton = &walk->read) == REDDO2D_READ) &&
        (walk->read.count.keys == args->fresh_count);
    for (unsigned int at = 0u; walk->whole && (at < args->fresh_count); at += 1u)
    {
        walk->read.keys[at].time = edit_tick_seconds(dopesheet_tick(args->fresh_read[at].time + args->shift));
        walk->fresh[at] = (EditFresh){&walk->read.keys[at], at};
    }
    walk->whole = walk->whole && (statement_sorted(walk->fresh, args->fresh_count, EMBED_SIZEOF(EditFresh),
                                                   edit_fresh_order, args->owner) != REDDO2D_NONE);
}

// The place of the first key of the animation that is not before `record` in the order of the table
static unsigned int edit_place_found(const EditWalk *walk, const Reddo2dKey *record)
{
    const Reddo2dKey *const keys = walk->args->skeleton_read->keys;
    unsigned int low = walk->begun;
    unsigned int high = walk->ended;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = skeleton_key_order(&keys[middle], record) < 0;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return low;
}

// The segment of the timeline of `first`, from the key `at` of the caller and from the new key `fresh` on. Those two
// move on past the keys of that timeline
static EditSegment edit_segment_found(const EditWalk *walk, const Reddo2dKey *first, unsigned int *at,
                                      unsigned int *fresh)
{
    const Reddo2dDopesheetEditCfg *const args = walk->args;
    const Reddo2dKey *const keys = args->skeleton_read->keys;
    unsigned int low = walk->ended;
    unsigned int high = walk->begun;
    long long least = 0LL;
    long long most = -1LL;
    const unsigned int fresh_first = *fresh;
    for (; (*at < args->places_count) && edit_same_run(first, &keys[args->places_read[*at]]); *at += 1u)
    {
        const unsigned int place = args->places_read[*at];
        const long long tick = edit_tick(args, keys[place].time);
        least = ((most < 0LL) || (tick < least)) ? tick : least;
        most = (tick > most) ? tick : most;
        low = (place < low) ? place : low;
        high = place + 1u;
    }
    for (; (*fresh < args->fresh_count) && edit_same_run(first, walk->fresh[*fresh].record); *fresh += 1u)
    {
        const unsigned int place = edit_place_found(walk, walk->fresh[*fresh].record);
        const long long tick = dopesheet_tick(walk->fresh[*fresh].record->time);
        least = ((most < 0LL) || (tick < least)) ? tick : least;
        most = (tick > most) ? tick : most;
        low = (place < low) ? place : low;
        high = (place > high) ? place : high;
    }
    while ((low > walk->begun) && edit_same_run(first, &keys[low - 1u]) &&
           (dopesheet_tick(keys[low - 1u].time) >= least))
    {
        low -= 1u;
    }
    while ((high < walk->ended) && edit_same_run(first, &keys[high]) && (dopesheet_tick(keys[high].time) <= most))
    {
        high += 1u;
    }
    for (unsigned int beside = 0u; beside < EDIT_BESIDE; beside += 1u)
    {
        low -= ((low > walk->begun) && edit_same_run(first, &keys[low - 1u])) ? 1u : 0u;
        high += ((high < walk->ended) && edit_same_run(first, &keys[high])) ? 1u : 0u;
    }
    return (EditSegment){
        .run = {.place = low, .out = high - low}, .keys = (high - low) + (*fresh - fresh_first), .fresh = fresh_first};
}

// The segments of the edit found, one for each timeline with a key that the caller names or with a new key. A segment
// goes from the first of those keys and of their new places to the last, with the keys beside them. The answer is the
// count of the keys in the segments
static unsigned int edit_segments_found(EditWalk *walk)
{
    const Reddo2dDopesheetEditCfg *const args = walk->args;
    const Reddo2dKey *const keys = args->skeleton_read->keys;
    unsigned int total = 0u;
    unsigned int at = 0u;
    unsigned int fresh = 0u;
    while ((at < args->places_count) || (fresh < args->fresh_count))
    {
        const Reddo2dKey *const named = (at < args->places_count) ? &keys[args->places_read[at]] : EMBED_NULL;
        const Reddo2dKey *const added = (fresh < args->fresh_count) ? walk->fresh[fresh].record : EMBED_NULL;
        // the table has the timelines in their order, and so have the two lists
        const int names = (named != EMBED_NULL) && ((added == EMBED_NULL) || edit_same_run(named, added) ||
                                                    (skeleton_key_order(named, added) < 0));
        EditSegment *const segment = &walk->segments[walk->segments_count];
        *segment = edit_segment_found(walk, names ? named : added, &at, &fresh);
        segment->run.from = total;
        walk->segments_count += 1u;
        total += segment->keys;
    }
    return total;
}

// The key `at` of the skeleton as a key of the walk. `named` is its place in the keys of the caller, REDDO2D_NONE for a
// key that the caller does not name
static EditKey edit_key_held(const EditWalk *walk, unsigned int place, unsigned int named)
{
    const Reddo2dDopesheetEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dKey *const record = &skeleton->keys[place];
    const int joined = ((place + 1u) < walk->ended) && dopesheet_same_timeline(record, &skeleton->keys[place + 1u]);
    const int held = named != REDDO2D_NONE;
    const long long home = dopesheet_tick(record->time);
    const long long tick = held ? edit_tick(args, record->time) : home;
    const int goes = held && ((args->write == REDDO2D_DOPESHEET_DELETED) || (args->replaces != 0));
    EditKey key = {.record = record,
                   .tick = tick,
                   .home = home,
                   .time = record->time,
                   .curve = record->curve,
                   .place = place,
                   .held = (unsigned int)held,
                   .named = named,
                   .fate = goes ? EDIT_GOES : ((tick != home) ? EDIT_MOVES : EDIT_STAYS),
                   .next = REDDO2D_NONE,
                   .previous = REDDO2D_NONE};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key.bezier, .src = record->bezier, .bytes = EMBED_SIZEOF(key.bezier));
    key.entry.time = record->time;
    key.entry.curve = record->curve;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key.entry.bezier, .src = record->bezier,
               .bytes = EMBED_SIZEOF(key.entry.bezier));
    key.entry.statement = record->line;
    dopesheet_curve_taken(skeleton, record, joined ? &skeleton->keys[place + 1u] : EMBED_NULL, &key.entry);
    return key;
}

// the keys of the segments read from the skeleton, each with its new time, and the new keys after those of each segment
static void edit_keys_filled(EditWalk *walk)
{
    const Reddo2dDopesheetEditCfg *const args = walk->args;
    unsigned int named = 0u;
    for (unsigned int each = 0u; each < walk->segments_count; each += 1u)
    {
        const EditSegment *const segment = &walk->segments[each];
        EditKey *const keys = &walk->keys[segment->run.from];
        for (unsigned int at = 0u; at < segment->run.out; at += 1u)
        {
            const unsigned int place = segment->run.place + at;
            const int held = (named < args->places_count) && (args->places_read[named] == place);
            keys[at] = edit_key_held(walk, place, held ? named : REDDO2D_NONE);
            named += (unsigned int)held;
        }
        for (unsigned int at = segment->run.out; at < segment->keys; at += 1u)
        {
            const EditFresh *const fresh = &walk->fresh[segment->fresh + (at - segment->run.out)];
            const Reddo2dDopesheetEntry *const entry = &args->fresh_read[fresh->at];
            keys[at] = (EditKey){.entry = *entry,
                                 .record = fresh->record,
                                 .tick = dopesheet_tick(fresh->record->time),
                                 .home = dopesheet_tick(entry->time),
                                 .place = EDIT_NO_PLACE,
                                 .held = 1u,
                                 .fresh = 1u,
                                 .named = args->places_count + fresh->at,
                                 .fate = EDIT_MOVES,
                                 .next = REDDO2D_NONE,
                                 .previous = REDDO2D_NONE};
        }
    }
}

// The order of two keys of a segment after the edit. A key that goes is last. The others go by kept time, then by the
// line of their statement, then as the caller gave them
static int edit_key_order(const void *left, const void *right)
{
    const EditKey *const one = (const EditKey *)left;
    const EditKey *const other = (const EditKey *)right;
    const int gone = (int)(one->fate == EDIT_GOES) - (int)(other->fate == EDIT_GOES);
    const int ticks = (int)(one->tick > other->tick) - (int)(one->tick < other->tick);
    const int lines =
        (int)(one->entry.statement > other->entry.statement) - (int)(one->entry.statement < other->entry.statement);
    const int names = (int)(one->named > other->named) - (int)(one->named < other->named);
    const int places = (int)(one->place > other->place) - (int)(one->place < other->place);
    return (gone != 0)                           ? gone
           : (ticks != 0)                        ? ticks
           : (lines != 0)                        ? lines
           : ((one->fresh & other->fresh) != 0u) ? names
                                                 : places;
}

// the same for the draw order and the events, whose keys at one time go by target
static int edit_timed_order(const void *left, const void *right)
{
    const EditKey *const one = (const EditKey *)left;
    const EditKey *const other = (const EditKey *)right;
    const int gone = (int)(one->fate == EDIT_GOES) - (int)(other->fate == EDIT_GOES);
    const int ticks = (int)(one->tick > other->tick) - (int)(one->tick < other->tick);
    // the entry of such a key has no curve, and its group is the target
    const int targets = (int)(one->entry.group > other->entry.group) - (int)(one->entry.group < other->entry.group);
    const int rest = (targets != 0) ? targets : edit_key_order(left, right);
    return (gone != 0) ? gone : ((ticks != 0) ? ticks : rest);
}

// The keys of the segment `segment` put in their order after the edit. A named key that comes onto another key of its
// timeline takes its place, and the last of two named keys does. The keys that stay count into the segment
static void edit_segment_ordered(EditWalk *walk, EditSegment *segment)
{
    EditKey *const keys = &walk->keys[segment->run.from];
    const unsigned int timeline = keys[0].record->timeline;
    const int event = timeline == REDDO2D_TIMELINE_EVENT;
    const int timed = event || (timeline == REDDO2D_TIMELINE_DRAWORDER);
    for (unsigned int at = 0u; timed && (at < segment->keys); at += 1u)
    {
        keys[at].entry.group = keys[at].record->target;
    }
    int covered = 1;
    while (walk->whole && covered)
    {
        covered = 0;
        const unsigned int sorted = statement_sorted(keys, segment->keys, EMBED_SIZEOF(EditKey),
                                                     timed ? edit_timed_order : edit_key_order, walk->args->owner);
        walk->whole = sorted != REDDO2D_NONE;
        unsigned int last = 0u;
        for (unsigned int at = 1u; walk->whole && (!event || (walk->args->own != 0)) && (at < segment->keys); at += 1u)
        {
            const int met = (keys[at].fate != EDIT_GOES) && (keys[last].tick == keys[at].tick) &&
                            dopesheet_same_timeline(keys[last].record, keys[at].record) &&
                            ((keys[last].held | keys[at].held) != 0u);
            const unsigned int under = (keys[at].held != 0u) ? last : at;
            keys[under].fate = met ? EDIT_GOES : keys[under].fate;
            covered = covered || met;
            last = (met && (under == at)) ? last : at;
        }
    }
    segment->run.in = 0u;
    for (unsigned int at = 0u; at < segment->keys; at += 1u)
    {
        segment->run.in += (keys[at].fate != EDIT_GOES) ? 1u : 0u;
    }
}

// The key beside the key `at` of the segment `segment`, the next one for `way` 1 and the one before it for `way` 0. Its
// place in the table goes into `place_out`, REDDO2D_NONE where the timeline has none. The answer is its place in the
// keys of the walk, REDDO2D_NONE where it lies outside of the segment
static unsigned int edit_beside(const EditWalk *walk, const EditSegment *segment, unsigned int at, unsigned int way,
                                unsigned int *place_out)
{
    const Reddo2dKey *const record = walk->keys[segment->run.from + at].record;
    const int inside = (way != 0u) ? ((at + 1u) < segment->run.in) : (at != 0u);
    // the place wraps below 0 as unsigned for no key before, and the bound then holds it out
    const unsigned int beside = segment->run.from + ((way != 0u) ? (at + 1u) : (at - 1u));
    const unsigned int outside = (way != 0u) ? (segment->run.place + segment->run.out) : (segment->run.place - 1u);
    const int stands = (outside >= walk->begun) && (outside < walk->ended);
    const Reddo2dKey *const other =
        inside ? walk->keys[beside].record : (stands ? &walk->args->skeleton_read->keys[outside] : EMBED_NULL);
    const int joined = (other != EMBED_NULL) && dopesheet_same_timeline(record, other);
    *place_out = !joined ? REDDO2D_NONE : (inside ? walk->keys[beside].place : outside);
    return (inside && joined) ? beside : REDDO2D_NONE;
}

// Whether the key beside `key` is another one after the edit, or the same one at a new time. `now` is its place in the
// table after the edit and `at` its place in the keys of the walk, and `way` is that of edit_beside
static int edit_beside_changed(const EditWalk *walk, const EditKey *key, unsigned int now, unsigned int at,
                               unsigned int way)
{
    const Reddo2dKey *const records = walk->args->skeleton_read->keys;
    // the place wraps below 0 as unsigned for no key before, and the bound then holds it out
    const unsigned int beside = (way != 0u) ? (key->place + 1u) : (key->place - 1u);
    const int joined = (beside >= walk->begun) && (beside < walk->ended) &&
                       dopesheet_same_timeline(&records[key->place], &records[beside]);
    return ((joined ? beside : REDDO2D_NONE) != now) || ((at != REDDO2D_NONE) && (walk->keys[at].fate == EDIT_MOVES));
}

// the kept time of the key `at` of the walk in seconds, and 0 for no key
static double edit_seconds(const EditWalk *walk, unsigned int at)
{
    return (at != REDDO2D_NONE) ? edit_tick_seconds(walk->keys[at].tick) : 0.0;
}

// The curve of the new key `at` of the segment `segment`, which a put of its values gave. Between two keys with a
// stepped curve it takes a stepped curve too. Between two keys with a bezier it takes a part of that curve, as in
// Spine, and the curve stays as it is. Another new key keeps the curve that it came with
static void edit_key_joined(EditWalk *walk, const EditSegment *segment, unsigned int at)
{
    EditKey *const key = &walk->keys[segment->run.from + at];
    unsigned int places[2];
    const unsigned int previous = edit_beside(walk, segment, at, 0u, &places[0]);
    const unsigned int next = edit_beside(walk, segment, at, 1u, &places[1]);
    if (next == REDDO2D_NONE)
    {
        return;
    }
    EditKey *const after = &walk->keys[next];
    EditKey *const before = (previous != REDDO2D_NONE) ? &walk->keys[previous] : EMBED_NULL;
    const int stays = (before != EMBED_NULL) && (before->fate == EDIT_STAYS) && (after->fate == EDIT_STAYS) &&
                      (before->entry.curves == key->entry.curves);
    const unsigned int curve = !stays                        ? REDDO2D_CURVE_LINEAR
                               : (before->entry.owned != 0u) ? before->entry.own
                                                             : before->entry.curve;
    if (curve == REDDO2D_CURVE_BEZIER)
    {
        const double start = edit_seconds(walk, previous);
        const double step = edit_seconds(walk, next) - start;
        dopesheet_curve_split(&before->entry, &key->entry, (edit_seconds(walk, segment->run.from + at) - start) / step);
        // an automatic curve goes on through the new key
        key->entry.automatic = before->entry.automatic;
        before->split = 1u;
        return;
    }
    if (curve == REDDO2D_CURVE_STEPPED)
    {
        key->entry.owned = 1u;
        key->entry.own = REDDO2D_CURVE_STEPPED;
        return;
    }
    if ((key->entry.owned != 0u) && (key->entry.own == REDDO2D_CURVE_BEZIER))
    {
        dopesheet_curve_lined(&key->entry, &after->entry);
    }
}

// the place in the table of the key of the segment `segment` whose statement is at `line`, REDDO2D_NONE for none. The
// keys of a timeline go by time, and so do their lines
static unsigned int edit_place_lined(const EditWalk *walk, const EditSegment *segment, unsigned int line)
{
    const Reddo2dKey *const keys = walk->args->skeleton_read->keys;
    unsigned int low = segment->run.place;
    unsigned int high = segment->run.place + segment->run.out;
    const unsigned int end = high;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = keys[middle].line < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return ((low < end) && (keys[low].line == line)) ? low : REDDO2D_NONE;
}

// 1 where the key `key` has a bezier of its own to the next key
static int edit_bends(const EditKey *key)
{
    return (key != EMBED_NULL) && (key->entry.owned != 0u) && (key->entry.own == REDDO2D_CURVE_BEZIER);
}

// 1 where the two handles of the key `key` go in one line. Both of its curves are beziers then
static int edit_linked(const EditKey *previous, const EditKey *key)
{
    return edit_bends(previous) && edit_bends(key) && (key->entry.separate == 0u);
}

// 1 where the difference `one` is not 0 for the digits of a value
static int edit_differs(float one)
{
    return arith_abs_f32(one) > EDIT_SAME;
}

// The handles of the step from the key `at` of the walk to the key after it, scaled with its rise from the table to
// now. The handle of a key that keeps its value stays where its other handle is in line with it. `values` has the
// values of the two keys in the table
static void edit_step_scaled(EditWalk *walk, unsigned int at, const float (*values)[REDDO2D_CURVES])
{
    EditKey *const key = &walk->keys[at];
    const EditKey *const previous = (key->previous != REDDO2D_NONE) ? &walk->keys[key->previous] : EMBED_NULL;
    const EditKey *const next = &walk->keys[key->next];
    const EditKey *const after = (next->next != REDDO2D_NONE) ? next : EMBED_NULL;
    for (unsigned int curve = 0u; curve < key->entry.curves; curve += 1u)
    {
        const float before = values[1][curve] - values[0][curve];
        const float now = next->entry.values[curve] - key->entry.values[curve];
        if (!edit_differs(now - before) || !edit_differs(before))
        {
            continue;
        }
        const int out = edit_differs(key->entry.values[curve] - values[0][curve]) || !edit_linked(previous, key);
        const int in = edit_differs(next->entry.values[curve] - values[1][curve]) || !edit_linked(key, after);
        const float share = now / before;
        key->entry.handles[curve][1] *= out ? share : 1.0f;
        key->entry.handles[curve][3] *= in ? share : 1.0f;
    }
}

// The two handles of the key `at` of the walk put in one line, after its value changed from `values`. They take the
// slope of the handle out of the key. The handle into the key does not go past the value of the key before it. Where
// the two slopes go apart, the key passed a key beside it, and its handles go level
static void edit_key_lined(EditWalk *walk, unsigned int at, const float *values)
{
    EditKey *const key = &walk->keys[at];
    EditKey *const previous = (key->previous != REDDO2D_NONE) ? &walk->keys[key->previous] : EMBED_NULL;
    if ((key->next == REDDO2D_NONE) || (key->entry.automatic != 0u) || !edit_linked(previous, key))
    {
        return;
    }
    const double time = edit_seconds(walk, at);
    // a step of an animation is a few minutes at most, far inside a float
    const float span_in = (float)(time - edit_seconds(walk, key->previous));
    const float span_out = (float)(edit_seconds(walk, key->next) - time);
    for (unsigned int curve = 0u; curve < key->entry.curves; curve += 1u)
    {
        float *const out = key->entry.handles[curve];
        float *const in = previous->entry.handles[curve];
        const float across_out = out[0] * span_out;
        const float across_in = (1.0f - in[2]) * span_in;
        if (!edit_differs(key->entry.values[curve] - values[curve]) || (across_out <= 0.0f) || (across_in <= 0.0f))
        {
            continue;
        }
        const float slope_out = out[1] / across_out;
        const float slope_in = -in[3] / across_in;
        const float rise = arith_abs_f32(key->entry.values[curve] - previous->entry.values[curve]);
        const float most = arith_max_f32(rise, arith_abs_f32(in[3])) / across_in;
        const float slope = ((slope_out * slope_in) < 0.0f) ? 0.0f : arith_clamp_f32(slope_out, -most, most);
        out[1] = slope * across_out;
        in[3] = -slope * across_in;
    }
}

// The handles of the segment `segment` put to the new values of its keys. The caller asks for that with `follows`
static void edit_segment_followed(EditWalk *walk, const EditSegment *segment)
{
    const Reddo2dSkeleton *const skeleton = walk->args->skeleton_read;
    for (unsigned int at = 0u; at < segment->run.in; at += 1u)
    {
        EditKey *const key = &walk->keys[segment->run.from + at];
        unsigned int place = 0u;
        key->previous = edit_beside(walk, segment, at, 0u, &place);
        key->next = edit_beside(walk, segment, at, 1u, &place);
        key->was = (key->fresh != 0u) ? edit_place_lined(walk, segment, key->entry.statement) : key->place;
    }
    // each step scales first, and thus the handles of a key see both of its steps
    for (unsigned int lines = 0u; lines < 2u; lines += 1u)
    {
        for (unsigned int at = 0u; at < segment->run.in; at += 1u)
        {
            const unsigned int own = segment->run.from + at;
            const EditKey *const key = &walk->keys[own];
            const EditKey *const next = (key->next != REDDO2D_NONE) ? &walk->keys[key->next] : EMBED_NULL;
            float values[2][REDDO2D_CURVES] = {{0.0f}};
            // the two keys of a step stand for two keys that follow each other in the table
            const int steps = (next != EMBED_NULL) && (key->was != REDDO2D_NONE) && (next->was == (key->was + 1u)) &&
                              edit_bends(key) && (next->entry.curves == key->entry.curves);
            if ((lines == 0u) && steps && ((key->fresh | next->fresh) != 0u))
            {
                (void)EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                 .key_read = &skeleton->keys[key->was], .values_out = values[0]);
                (void)EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                 .key_read = &skeleton->keys[next->was], .values_out = values[1]);
                edit_step_scaled(walk, own, values);
            }
            if ((lines == 1u) && (key->fresh != 0u) && (key->was != REDDO2D_NONE))
            {
                (void)EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                 .key_read = &skeleton->keys[key->was], .values_out = values[0]);
                edit_key_lined(walk, own, values[0]);
            }
        }
    }
}

// The curves of the keys of the segment `segment` that the edit changes. The handles go to the new steps in the handle
// mode of the edit, then the automatic keys place theirs
static void edit_segment_turned(EditWalk *walk, const EditSegment *segment)
{
    const Reddo2dDopesheetEditCfg *const args = walk->args;
    const int moves = (args->write == REDDO2D_DOPESHEET_MOVED) || (args->write == REDDO2D_DOPESHEET_SCALED);
    const int shapes = (args->shape != 0u) && moves;
    for (unsigned int at = 0u; at < segment->run.in; at += 1u)
    {
        const EditKey *const key = &walk->keys[segment->run.from + at];
        if ((key->fresh != 0u) && (key->entry.placed != 0u) && (key->entry.curves != 0u))
        {
            edit_key_joined(walk, segment, at);
        }
    }
    if ((args->follows != 0) && (segment->run.in != 0u) &&
        (walk->keys[segment->run.from].record->timeline != REDDO2D_TIMELINE_DEFORM))
    {
        edit_segment_followed(walk, segment);
    }
    for (unsigned int at = 0u; at < segment->run.in; at += 1u)
    {
        EditKey *const key = &walk->keys[segment->run.from + at];
        unsigned int places[2];
        key->previous = edit_beside(walk, segment, at, 0u, &places[0]);
        key->next = edit_beside(walk, segment, at, 1u, &places[1]);
        const int moved = key->fate == EDIT_MOVES;
        const int after = moved || edit_beside_changed(walk, key, places[1], key->next, 1u);
        const int before = moved || edit_beside_changed(walk, key, places[0], key->previous, 0u);
        // the keys beside a move are in the segment, and a key at its end does not change
        const int outside = (after && (key->next == REDDO2D_NONE) && (places[1] != REDDO2D_NONE)) ||
                            (before && (key->previous == REDDO2D_NONE) && (places[0] != REDDO2D_NONE));
        const double step = (key->next != REDDO2D_NONE)
                                ? (edit_seconds(walk, key->next) - edit_seconds(walk, segment->run.from + at))
                                : 0.0;
        // the two parts of a split fit their steps
        const int whole = (key->split == 0u) && ((key->fresh == 0u) || (key->entry.placed == 0u));
        const int shaped = shapes && whole && after && dopesheet_shape_kept(&key->entry, step);
        const int bezier = (key->entry.owned != 0u) && (key->entry.own == REDDO2D_CURVE_BEZIER);
        const int placed = (key->entry.automatic != 0u) && (after || before);
        key->turned = (unsigned int)(shaped || (bezier && after) || placed) | key->fresh;
        walk->whole = walk->whole && !(outside && (key->turned != 0u));
    }
    for (unsigned int at = 0u; walk->whole && (at < segment->run.in); at += 1u)
    {
        EditKey *const key = &walk->keys[segment->run.from + at];
        if ((key->entry.automatic == 0u) || (key->turned == 0u))
        {
            continue;
        }
        EditKey *const previous = (key->previous != REDDO2D_NONE) ? &walk->keys[key->previous] : EMBED_NULL;
        const EditKey *const next = (key->next != REDDO2D_NONE) ? &walk->keys[key->next] : EMBED_NULL;
        dopesheet_automatic_placed(&key->entry, edit_seconds(walk, segment->run.from + at),
                                   (previous != EMBED_NULL) ? &previous->entry : EMBED_NULL,
                                   edit_seconds(walk, key->previous), (next != EMBED_NULL) ? &next->entry : EMBED_NULL,
                                   edit_seconds(walk, key->next));
        // the handle into the key lies in the curve of the key before it, where that is a bezier
        if ((previous != EMBED_NULL) && dopesheet_curve_bezier(&previous->entry))
        {
            previous->turned = 1u;
        }
    }
}

// the line `line` of the text, with its blanks off, and its bytes in `walk->line` until the next read
static StatementLine edit_line_read(EditWalk *walk, unsigned int line)
{
    platform_text_reset(&walk->line);
    const int read = EMBED_CALL(walk->args->lines, Reddo2dSkeletonLinesCfg, .context = walk->args->context,
                                .first = line, .last = line, .out = &walk->line.line) &&
                     mmgr_line_ok(&walk->line.line);
    walk->whole = walk->whole && read;
    // a line of a skeleton is below REDDO2D_FILE_BYTES, which an unsigned int holds
    return read ? statement_line(walk->line.cell, (unsigned int)platform_text_size(&walk->line), 0u)
                : (StatementLine){.text = "", .length = 0u};
}

// the last line that the walk read put onto the lines that go out, with its line end
static void edit_line_taken(EditWalk *walk)
{
    (void)mmgr_line_put_n(&walk->taken.line, walk->line.cell, (embed_word)platform_text_size(&walk->line));
    mmgr_line_ch(&walk->taken.line, '\n');
}

// the time and the curve of the `time` at `line` into `time`: 1, or 0 where they do not read
static int edit_time_read(StatementLine line, EditTime *time)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    int read = (statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ) && (count > 1u) &&
               (statement_number(words[1], &time->time) == REDDO2D_READ);
    time->curve = REDDO2D_CURVE_LINEAR;
    read = read && ((count < 4u) ||
                    (statement_code(words[3], &skeleton_words()[SKELETON_WORDS_CURVE], &time->curve) == REDDO2D_READ));
    time->bezier[0] = 0.0f;
    time->bezier[1] = 0.0f;
    time->bezier[2] = 1.0f;
    time->bezier[3] = 1.0f;
    for (unsigned int at = 0u; read && (count == 8u) && (at < 4u); at += 1u)
    {
        double number = 0.0;
        read = statement_number(words[at + 4u], &number) == REDDO2D_READ;
        // a handle of a `time` lies in the range of a float, as the read of the skeleton has it
        time->bezier[at] = (float)number;
    }
    time->tick = dopesheet_tick(time->time);
    return read;
}

// The `time` that the line `line` lies under, or is, into `time`. 1, or 0 where the line lies before the first `time`
// of the animation or a read fails
static int edit_time_at(EditWalk *walk, unsigned int line, EditTime *time)
{
    unsigned int at = line;
    int found = 0;
    // the walk goes up to the `time`, over the lines of the keys under it
    while (walk->whole && !found && (at > walk->animation->line))
    {
        const StatementLine read = edit_line_read(walk, at);
        found = statement_begins(read, "time");
        if (found)
        {
            walk->whole = walk->whole && edit_time_read(read, time);
            time->line = at;
        }
        at -= 1u;
    }
    if (!found || !walk->whole)
    {
        return 0;
    }
    time->end = line + ((line == time->line) ? 1u : 0u);
    while (walk->whole && (time->end < walk->animation->end_line) &&
           !statement_begins(edit_line_read(walk, time->end), "time"))
    {
        time->end += 1u;
    }
    return walk->whole;
}

// The `time` with the kept time `tick` found from the line `line` on, by steps from one `time` to the next. 1 with it
// in `time`. Where the text has none, 0 with the line that it would stand at in `line_out`
static int edit_time_found(EditWalk *walk, long long tick, unsigned int line, EditTime *time, unsigned int *line_out)
{
    int stands = edit_time_at(walk, line, time);
    if (!stands)
    {
        // an animation with no key has no `time` either, and the first one goes before its `end`
        walk->whole = walk->whole && (walk->begun == walk->ended);
        *line_out = walk->animation->end_line;
        return 0;
    }
    while (walk->whole && (time->tick < tick) && (time->end < walk->animation->end_line))
    {
        stands = edit_time_at(walk, time->end, time);
    }
    *line_out = (time->tick < tick) ? time->end : time->line;
    while (walk->whole && stands && (time->tick > tick))
    {
        EditTime earlier;
        *line_out = time->line;
        stands = edit_time_at(walk, time->line - 1u, &earlier);
        *time = stands ? earlier : *time;
    }
    return walk->whole && stands && (time->tick == tick);
}

// the order of two keys for a walk: by time, then by line, then as the caller gave them
static int edit_at_order(const void *left, const void *right)
{
    const EditAt *const one = (const EditAt *)left;
    const EditAt *const other = (const EditAt *)right;
    const int ticks = (int)(one->tick > other->tick) - (int)(one->tick < other->tick);
    const int lines = (int)(one->line > other->line) - (int)(one->line < other->line);
    const int names = (int)(one->named > other->named) - (int)(one->named < other->named);
    return (ticks != 0) ? ticks : ((lines != 0) ? lines : names);
}

// The keys that leave their lines, or those that come to a new time for `comes` 1, into `list` in the order of a walk.
// The answer is their count
static unsigned int edit_listed(EditWalk *walk, int comes, EditAt *list)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < walk->count; at += 1u)
    {
        const EditKey *const key = &walk->keys[at];
        list[count] = (EditAt){comes ? key->tick : key->home, key->entry.statement, key->named, at};
        const int leaves = !comes && (key->fresh == 0u) && (key->fate != EDIT_STAYS);
        count += (leaves || (comes && (key->fate == EDIT_MOVES))) ? 1u : 0u;
    }
    walk->whole = walk->whole && (statement_sorted(list, count, EMBED_SIZEOF(EditAt), edit_at_order,
                                                   walk->args->owner) != REDDO2D_NONE);
    return count;
}

// The lines under the `time` of `home` split into its keys. Each key of the `count` keys at `leaves` from `at` on that
// stands there takes its lines, and the lines of each other key stay. The answer is the place after the last of them
static unsigned int edit_home_split(EditWalk *walk, EditHome *home, const EditAt *leaves, unsigned int at,
                                    unsigned int count)
{
    unsigned int leaving = at;
    // a text of the walk is below REDDO2D_FILE_BYTES, which an unsigned int holds
    unsigned int from = (unsigned int)platform_text_size(&walk->taken);
    unsigned int first = home->time.line + 1u;
    unsigned int statement = 0u;
    for (unsigned int line = first; walk->whole && (line <= home->time.end); line += 1u)
    {
        const int ends = line == home->time.end;
        const StatementLine read = ends ? (StatementLine){.text = "", .length = 0u} : edit_line_read(walk, line);
        const int under = (read.length == 0u) || (read.text[0] == ';') || statement_begins(read, "vertices");
        if ((ends || !under) && (statement != 0u))
        {
            const unsigned int size = (unsigned int)platform_text_size(&walk->taken);
            const int leaver = (leaving < count) && (leaves[leaving].line == statement);
            if (leaver)
            {
                Reddo2dDopesheetEntry *const entry = &walk->keys[leaves[leaving].at].entry;
                entry->from = from;
                entry->bytes = size - from;
                entry->lines = line - first;
                entry->lead = statement - first;
                leaving += 1u;
            }
            else
            {
                platform_text_cut(&walk->taken, from);
                home->stays += 1u;
            }
            from = (unsigned int)platform_text_size(&walk->taken);
            first = line;
            statement = 0u;
        }
        if (!ends)
        {
            statement = !under ? line : statement;
            edit_line_taken(walk);
        }
    }
    walk->whole = walk->whole && (leaving > at) && mmgr_line_ok(&walk->taken.line);
    return leaving;
}

// each `time` that the `count` keys at `leaves` leave, with the lines of those keys
static void edit_homes_read(EditWalk *walk, const EditAt *leaves, unsigned int count)
{
    unsigned int at = 0u;
    long long last = -1LL;
    while (walk->whole && (at < count))
    {
        EditHome home = {.stays = 0u};
        walk->whole = edit_time_at(walk, leaves[at].line, &home.time);
        // the times of a text go up, and two of them that a write keeps as one are no text for this edit
        walk->whole = walk->whole && (home.time.tick > last);
        last = home.time.tick;
        (void)edit_line_read(walk, home.time.line);
        home.from = (unsigned int)platform_text_size(&walk->taken);
        edit_line_taken(walk);
        at = walk->whole ? edit_home_split(walk, &home, leaves, at, count) : at;
        home.bytes = (unsigned int)platform_text_size(&walk->taken) - home.from;
        walk->whole = walk->whole && platform_array_appended(&walk->homes, &home);
    }
}

// A run at the line `line` with `out` lines out, `bytes` bytes at `from` of the lines that go out. The bytes of the
// lines that come in go from `to` to the end of theirs, `in` lines
static void edit_run_put(EditWalk *walk, unsigned int line, unsigned int out, unsigned int from, unsigned int bytes,
                         unsigned int in, unsigned int to)
{
    const EditRun made = {.run = {.line = line,
                                  .out = out,
                                  .in = in,
                                  .from = from,
                                  .bytes = bytes,
                                  .to = to,
                                  .put = (unsigned int)platform_text_size(&walk->put) - to},
                          // the runs of an edit are below the lines of its text
                          .order = (unsigned int)walk->runs.count};
    walk->whole = walk->whole && platform_array_appended(&walk->runs, &made);
}

// The curve of the new key `key` made its own where the caller asks for that, and where `curve` with `bezier` of its
// `time` is another one
static void edit_curve_kept(const EditWalk *walk, EditKey *key, unsigned int curve, const float *bezier)
{
    Reddo2dDopesheetEntry *const entry = &key->entry;
    const int bends =
        (curve == REDDO2D_CURVE_BEZIER) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = entry->bezier, .other = bezier,
                                                       .bytes = EMBED_SIZEOF(entry->bezier)) != 0);
    const int other = (entry->curve != curve) || bends;
    if ((walk->args->own == 0) || (key->fresh == 0u) || !other || (entry->curves == 0u) || (entry->owned != 0u))
    {
        return;
    }
    if (entry->curve == REDDO2D_CURVE_BEZIER)
    {
        dopesheet_curve_made(entry);
    }
    entry->owned = 1u;
    entry->own = entry->curve;
}

// The lines of the `count` keys at `comes` put onto the lines that come in, each at its new time. `time` is the time
// that their records take, and `curve` with `bezier` its curve. `row` lines of the run come before them. The answer is
// the count of the lines of the run
static unsigned int edit_keys_put(EditWalk *walk, const EditAt *comes, unsigned int count, double time,
                                  unsigned int curve, const float *bezier, unsigned int row)
{
    unsigned int lines = row;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EditKey *const key = &walk->keys[comes[at].at];
        key->run = (unsigned int)walk->runs.count;
        key->row = lines + key->entry.lead;
        key->time = time;
        key->curve = curve;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->bezier, .src = bezier, .bytes = EMBED_SIZEOF(key->bezier));
        edit_curve_kept(walk, key, curve, bezier);
        dopesheet_key_put(&walk->put.line, (key->fresh != 0u) ? walk->args->fresh_text : walk->taken.cell, &key->entry,
                          edit_seconds(walk, comes[at].at),
                          (key->next != REDDO2D_NONE) ? &walk->keys[key->next].entry : EMBED_NULL,
                          edit_seconds(walk, key->next));
        lines += key->entry.lines;
    }
    return lines;
}

// The line of the key of the animation whose time is the nearest to the kept time `tick`, 0 for an animation with no
// key. The keys of a timeline lie in the order of their times, and thus each timeline takes two short searches
static unsigned int edit_near_any(const EditWalk *walk, long long tick)
{
    const Reddo2dKey *const keys = walk->args->skeleton_read->keys;
    unsigned int line = 0u;
    long long away = 0LL;
    for (unsigned int first = walk->begun; first < walk->ended;)
    {
        unsigned int end = walk->ended;
        for (unsigned int low = first + 1u; low < end;)
        {
            const unsigned int middle = low + ((end - low) >> 1u);
            const int same = edit_same_run(&keys[first], &keys[middle]);
            low = same ? (middle + 1u) : low;
            end = same ? end : middle;
        }
        unsigned int place = first;
        for (unsigned int high = end; place < high;)
        {
            const unsigned int middle = place + ((high - place) >> 1u);
            const int below = dopesheet_tick(keys[middle].time) < tick;
            place = below ? (middle + 1u) : place;
            high = below ? high : middle;
        }
        // the key at the time or after it, and the key before it
        for (unsigned int at = (place > first) ? (place - 1u) : place; (at <= place) && (at < end); at += 1u)
        {
            const long long home = dopesheet_tick(keys[at].time);
            const long long apart = (home > tick) ? (home - tick) : (tick - home);
            const int nearer = (line == 0u) || (apart < away);
            away = nearer ? apart : away;
            line = nearer ? keys[at].line : line;
        }
        first = end;
    }
    return line;
}

// The line that the walk to the new time of the key `at` starts from. It is the line of the nearest time. The times are
// those of the key, of the keys beside it that stay, and of the last `time` that the edit found. A new key whose
// timeline has no other key takes the nearest key of the animation, and the line before the `end` where none is
static unsigned int edit_near(const EditWalk *walk, unsigned int at)
{
    const EditKey *const key = &walk->keys[at];
    const Reddo2dDopesheetEdit *const edit = walk->args->edit;
    const unsigned int beside[3] = {at, key->previous, key->next};
    long long away = (edit->near_tick > key->tick) ? (edit->near_tick - key->tick) : (key->tick - edit->near_tick);
    unsigned int line = edit->near_line;
    for (unsigned int each = 0u; each < 3u; each += 1u)
    {
        const EditKey *const other = (beside[each] != REDDO2D_NONE) ? &walk->keys[beside[each]] : key;
        const long long apart = (other->home > key->tick) ? (other->home - key->tick) : (key->tick - other->home);
        // the statement of the key stands at the time that it leaves
        const int stands = ((other == key) || (other->fate == EDIT_STAYS)) && (other->entry.statement != REDDO2D_NONE);
        const int nearer = stands && ((line == 0u) || (apart < away));
        away = nearer ? apart : away;
        line = nearer ? other->entry.statement : line;
    }
    line = (line != 0u) ? line : edit_near_any(walk, key->tick);
    return (line != 0u) ? line : (walk->animation->end_line - 1u);
}

// The runs of the new keys at `comes` that take the place of a key which leaves this time. Each goes at the first line
// of that key among the `gone_count` keys at `gone`. The two lists go by line, and the walk ends at the first new key
// that has no line of this time. The answer is the count of the keys that it put
static unsigned int edit_inside_put(EditWalk *walk, const EditAt *gone, unsigned int gone_count, const EditTime *time,
                                    const Reddo2dDopesheetTurn *turn, const EditAt *comes, unsigned int count)
{
    unsigned int at = 0u;
    unsigned int leave = 0u;
    for (; walk->whole && (at < count) && (comes[at].line < time->end); at += 1u)
    {
        while ((leave < gone_count) && (gone[leave].line < comes[at].line))
        {
            leave += 1u;
        }
        // a key with a line of this time has that line from the key that it replaces
        walk->whole = (leave < gone_count) && (gone[leave].line == comes[at].line);
        if (walk->whole)
        {
            const unsigned int first = comes[at].line - walk->keys[gone[leave].at].entry.lead;
            const unsigned int to = (unsigned int)platform_text_size(&walk->put);
            const unsigned int lines =
                edit_keys_put(walk, &comes[at], 1u, time->time, turn->curve[1], turn->bezier[1], 0u);
            edit_run_put(walk, first, 0u, 0u, 0u, lines, to);
        }
    }
    return at;
}

// The runs of one time of the text. `home` has the keys that leave it, EMBED_NULL where none does, with the
// `gone_count` keys at `gone`. The `count` keys at `comes` come to it. `time` is the `time` of the text, EMBED_NULL
// where the text has none, and a new one then goes at the line `line`
static void edit_time_put(EditWalk *walk, const EditHome *home, const EditAt *gone, unsigned int gone_count,
                          const EditTime *time, unsigned int line, const EditAt *comes, unsigned int count)
{
    const unsigned int begun = (unsigned int)platform_text_size(&walk->put);
    if (time == EMBED_NULL)
    {
        const EditKey *const leader = &walk->keys[comes[0].at];
        const double seconds = edit_seconds(walk, comes[0].at);
        dopesheet_time_put(&walk->put.line, leader->tick, &leader->entry);
        const unsigned int lines =
            edit_keys_put(walk, comes, count, seconds, leader->entry.curve, leader->entry.bezier, 1u);
        edit_run_put(walk, line, 0u, 0u, 0u, lines, begun);
        return;
    }
    const int left = (home != EMBED_NULL) && (home->stays == 0u);
    if (left && (count == 0u))
    {
        edit_run_put(walk, time->line, time->end - time->line, home->from, home->bytes, 0u, begun);
        return;
    }
    unsigned int front = 0u;
    while ((front < count) && (comes[front].line < time->line))
    {
        front += 1u;
    }
    // the first key of the time gives the `time` its curve. A key that stays has that curve
    const EditKey *const leader = ((front != 0u) || left) ? &walk->keys[comes[0].at] : EMBED_NULL;
    const int bends = (leader != EMBED_NULL) && (leader->entry.curve == REDDO2D_CURVE_BEZIER) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = leader->entry.bezier, .other = time->bezier,
                                  .bytes = EMBED_SIZEOF(time->bezier)) != 0);
    const int turns = (leader != EMBED_NULL) && ((leader->entry.curve != time->curve) || bends);
    Reddo2dDopesheetTurn turn = {.tick = time->tick, .curve = {time->curve, time->curve}};
    for (unsigned int way = 0u; way < 2u; way += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = turn.bezier[way], .src = time->bezier,
                   .bytes = EMBED_SIZEOF(time->bezier));
    }
    if (turns)
    {
        turn.curve[1] = leader->entry.curve;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = turn.bezier[1], .src = leader->entry.bezier,
                   .bytes = EMBED_SIZEOF(turn.bezier[1]));
        const StatementLine read = edit_line_read(walk, time->line);
        const unsigned int from = (unsigned int)platform_text_size(&walk->taken);
        edit_line_taken(walk);
        // the `time` keeps the digits of its time
        StatementWord words[REDDO2D_WORDS] = {{EMBED_NULL, 0u}};
        unsigned int count_read = 0u;
        (void)statement_words_split(read.text, read.length, words, &count_read);
        mmgr_line_put(&walk->put.line, "time ");
        (void)mmgr_line_put_n(&walk->put.line, words[1].text, words[1].length);
        dopesheet_time_curve_put(&walk->put.line, &leader->entry);
        edit_run_put(walk, time->line, 1u, from, (unsigned int)platform_text_size(&walk->taken) - from, 1u, begun);
        walk->whole = walk->whole && platform_array_appended(&walk->turns, &turn);
    }
    if (front != 0u)
    {
        const unsigned int to = (unsigned int)platform_text_size(&walk->put);
        const unsigned int lines = edit_keys_put(walk, comes, front, time->time, turn.curve[1], turn.bezier[1], 0u);
        edit_run_put(walk, time->line + 1u, 0u, 0u, 0u, lines, to);
    }
    front += edit_inside_put(walk, gone, gone_count, time, &turn, &comes[front], count - front);
    for (unsigned int at = 0u; at < gone_count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &walk->keys[gone[at].at].entry;
        edit_run_put(walk, entry->statement - entry->lead, entry->lines, entry->from, entry->bytes, 0u,
                     (unsigned int)platform_text_size(&walk->put));
    }
    if (front < count)
    {
        const unsigned int to = (unsigned int)platform_text_size(&walk->put);
        const unsigned int lines =
            edit_keys_put(walk, &comes[front], count - front, time->time, turn.curve[1], turn.bezier[1], 0u);
        edit_run_put(walk, time->end, 0u, 0u, 0u, lines, to);
    }
}

// The runs of each time that a key leaves or comes to, in the order of the times. `leaves` and `comes` hold those keys
static void edit_times_put(EditWalk *walk, const EditAt *leaves, unsigned int leaves_count, const EditAt *comes,
                           unsigned int comes_count)
{
    unsigned int home_at = 0u;
    unsigned int leave = 0u;
    unsigned int come = 0u;
    Reddo2dDopesheetEdit *const edit = walk->args->edit;
    while (walk->whole && ((home_at < walk->homes.count) || (come < comes_count)))
    {
        EditHome home;
        const int homes = platform_array_read(&walk->homes, home_at, &home);
        const int homed = homes && ((come >= comes_count) || (home.time.tick <= comes[come].tick));
        const long long tick = homed ? home.time.tick : comes[come].tick;
        const unsigned int first = come;
        while ((come < comes_count) && (comes[come].tick == tick))
        {
            come += 1u;
        }
        EditTime time = homed ? home.time : (EditTime){.line = 0u};
        unsigned int line = 0u;
        int stands = homed;
        if (!homed)
        {
            stands = edit_time_found(walk, tick, edit_near(walk, comes[first].at), &time, &line);
            edit->near_line = walk->whole ? time.line : 0u;
            edit->near_tick = time.tick;
        }
        const unsigned int gone = leave;
        while (homed && (leave < leaves_count) && (leaves[leave].tick == tick))
        {
            leave += 1u;
        }
        if (walk->whole)
        {
            edit_time_put(walk, homed ? &home : EMBED_NULL, &leaves[gone], leave - gone, stands ? &time : EMBED_NULL,
                          line, &comes[first], come - first);
        }
        home_at += homed ? 1u : 0u;
    }
}

// The statement of each key that stays and takes a new curve, put on its line. A statement that stays the same has no
// run
static void edit_turned_put(EditWalk *walk)
{
    for (unsigned int at = 0u; walk->whole && (at < walk->count); at += 1u)
    {
        EditKey *const key = &walk->keys[at];
        const unsigned int said = key->entry.owned | key->entry.automatic | key->entry.separate | key->entry.said;
        if ((key->fate != EDIT_STAYS) || (key->turned == 0u) || (said == 0u))
        {
            continue;
        }
        (void)edit_line_read(walk, key->entry.statement);
        const unsigned int from = (unsigned int)platform_text_size(&walk->taken);
        const unsigned int to = (unsigned int)platform_text_size(&walk->put);
        edit_line_taken(walk);
        key->entry.from = from;
        key->entry.bytes = (unsigned int)platform_text_size(&walk->taken) - from;
        key->entry.lines = 1u;
        key->entry.lead = 0u;
        dopesheet_key_put(&walk->put.line, walk->taken.cell, &key->entry, edit_seconds(walk, at),
                          (key->next != REDDO2D_NONE) ? &walk->keys[key->next].entry : EMBED_NULL,
                          edit_seconds(walk, key->next));
        walk->whole = walk->whole && mmgr_line_ok(&walk->taken.line) && mmgr_line_ok(&walk->put.line);
        const unsigned int bytes = (unsigned int)platform_text_size(&walk->put) - to;
        const int same = walk->whole && (bytes == key->entry.bytes) &&
                         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = walk->taken.cell + from,
                                     .other = walk->put.cell + to, .bytes = bytes) == 0);
        if (!same)
        {
            edit_run_put(walk, key->entry.statement, 1u, from, key->entry.bytes, 1u, to);
        }
    }
}

// The order of two runs: by line, then a run that takes no line out first, then as the walk made them
static int edit_run_order(const void *left, const void *right)
{
    const EditRun *const one = (const EditRun *)left;
    const EditRun *const other = (const EditRun *)right;
    const int lines = (int)(one->run.line > other->run.line) - (int)(one->run.line < other->run.line);
    const int takes = (int)(one->run.out != 0u) - (int)(other->run.out != 0u);
    const int orders = (int)(one->order > other->order) - (int)(one->order < other->order);
    return (lines != 0) ? lines : ((takes != 0) ? takes : orders);
}

// The sorted runs at `runs` put into the edit, and runs that meet put as one. The first line of each run in the new
// text goes into `lines_out` by the order of its make, and the shifts of the runs into `shifts`
static void edit_runs_joined(EditWalk *walk, const EditRun *runs, unsigned int count, unsigned int *lines_out,
                             DopesheetShift *shifts)
{
    Reddo2dDopesheetEdit *const edit = walk->args->edit;
    unsigned int lines = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dDopesheetRun *const run = &runs[at].run;
        // the sums wrap below 0 as unsigned, and a line plus its sum wraps back
        lines_out[runs[at].order] = run->line + lines;
        lines += run->in - run->out;
        shifts[at] = (DopesheetShift){.at = run->line + run->out, .lines = lines};
    }
    unsigned int first = 0u;
    while (walk->whole && (first < count))
    {
        unsigned int end = first;
        Reddo2dDopesheetRun joined = {.line = runs[first].run.line,
                                      .from = (unsigned int)platform_text_size(&edit->text)};
        while ((end < count) && (runs[end].run.line == (joined.line + joined.out)))
        {
            const Reddo2dDopesheetRun *const run = &runs[end].run;
            joined.out += run->out;
            joined.in += run->in;
            (void)mmgr_line_put_n(&edit->text.line, walk->taken.cell + run->from, run->bytes);
            end += 1u;
        }
        joined.to = (unsigned int)platform_text_size(&edit->text);
        joined.bytes = joined.to - joined.from;
        for (unsigned int at = first; at < end; at += 1u)
        {
            (void)mmgr_line_put_n(&edit->text.line, walk->put.cell + runs[at].run.to, runs[at].run.put);
        }
        joined.put = (unsigned int)platform_text_size(&edit->text) - joined.to;
        walk->whole = mmgr_line_ok(&edit->text.line) && platform_array_appended(&edit->runs, &joined);
        first = end;
    }
}

// the curve of its own of the key `at` put into its record `record`, with the numbers that its statement now has
static void edit_curve_recorded(const EditWalk *walk, unsigned int at, Reddo2dKey *record)
{
    const EditKey *const key = &walk->keys[at];
    record->owned = key->entry.owned;
    record->own = (key->entry.owned != 0u) ? key->entry.own : REDDO2D_CURVE_LINEAR;
    record->automatic = key->entry.automatic;
    record->separate = key->entry.separate;
    // a key that loses its curve has none of its numbers, as the read leaves it
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record->handles, .val = 0, .bytes = EMBED_SIZEOF(record->handles));
    const int bezier = (key->entry.owned != 0u) && (key->entry.own == REDDO2D_CURVE_BEZIER);
    for (unsigned int curve = 0u; bezier && (curve < key->entry.curves); curve += 1u)
    {
        double numbers[4];
        dopesheet_curve_numbers(&key->entry, curve, edit_seconds(walk, at),
                                (key->next != REDDO2D_NONE) ? &walk->keys[key->next].entry : EMBED_NULL,
                                edit_seconds(walk, key->next), numbers);
        for (unsigned int each = 0u; each < 4u; each += 1u)
        {
            // a handle is a time or a value of a key, far inside the range of a float
            record->handles[curve][each] = (float)dopesheet_number_kept(numbers[each]);
        }
    }
}

// The places of the offsets and of the string of a new key in the tables of the skeleton. The numbers and the strings
// of the new keys go after those that the skeleton has
static void edit_places_recorded(const EditWalk *walk, Reddo2dKey *record)
{
    const Reddo2dSkeletonCounts *const count = &walk->args->skeleton_read->count;
    // the count of the numbers is far inside the places of a double
    record->value[REDDO2D_DEFORM_FIRST] += (record->timeline == REDDO2D_TIMELINE_DEFORM) ? (double)count->numbers : 0.0;
    // the place 0 is no text, and the strings of the new keys begin at 1
    record->text[0] += (record->text[0] != 0u) ? (count->strings - 1u) : 0u;
}

// The numbers and the strings of the new keys put into the edit
static void edit_tables_put(EditWalk *walk)
{
    Reddo2dDopesheetEdit *const edit = walk->args->edit;
    const Reddo2dSkeleton *const read = &walk->read;
    for (unsigned int at = 0u; walk->whole && (at < read->count.numbers); at += 1u)
    {
        walk->whole = platform_array_appended(&edit->numbers, &read->numbers[at]);
    }
    if (walk->whole && (read->count.strings > 1u))
    {
        (void)mmgr_line_put_n(&edit->strings.line, read->strings + 1u, (embed_word)read->count.strings - 1u);
        walk->whole = mmgr_line_ok(&edit->strings.line);
    }
}

// The segments put into the edit, with the records of their keys before the edit and after it. `lines` has the first
// line of each run in the new text, and `shifts` the shifts of the `count` runs
static void edit_segments_put(EditWalk *walk, const unsigned int *lines, const DopesheetShift *shifts,
                              unsigned int count)
{
    const Reddo2dKey *const records = walk->args->skeleton_read->keys;
    Reddo2dDopesheetEdit *const edit = walk->args->edit;
    Reddo2dDopesheetTurn *const turns = dopesheet_array_copied(&walk->turns, walk->args->owner);
    walk->whole = walk->whole && (turns != EMBED_NULL);
    for (unsigned int each = 0u; walk->whole && (each < walk->segments_count); each += 1u)
    {
        const unsigned int first = walk->segments[each].run.from;
        Reddo2dDopesheetSegment segment = walk->segments[each].run;
        segment.from = (unsigned int)edit->keys.count;
        for (unsigned int at = 0u; walk->whole && (at < segment.out); at += 1u)
        {
            walk->whole = platform_array_appended(&edit->keys, &records[segment.place + at]);
        }
        for (unsigned int at = 0u; walk->whole && (at < segment.in); at += 1u)
        {
            const EditKey *const key = &walk->keys[first + at];
            Reddo2dKey record = *key->record;
            const DopesheetShift shift = dopesheet_shift_found(shifts, count, record.line);
            const int moved = key->fate == EDIT_MOVES;
            record.time = key->time;
            record.curve = key->curve;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record.bezier, .src = key->bezier,
                       .bytes = EMBED_SIZEOF(record.bezier));
            record.line = moved ? (lines[key->run] + key->row) : (record.line + shift.lines);
            // the turns of an edit are below the lines of its text
            const Reddo2dDopesheetTurn *const turn =
                moved ? EMBED_NULL : dopesheet_turn_found(turns, (unsigned int)walk->turns.count, key->home);
            if (turn != EMBED_NULL)
            {
                record.curve = turn->curve[1];
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record.bezier, .src = turn->bezier[1],
                           .bytes = EMBED_SIZEOF(record.bezier));
            }
            if (key->turned != 0u)
            {
                edit_curve_recorded(walk, first + at, &record);
            }
            if (key->fresh != 0u)
            {
                edit_places_recorded(walk, &record);
            }
            walk->whole = platform_array_appended(&edit->keys, &record);
        }
        walk->whole = walk->whole && platform_array_appended(&edit->segments, &segment);
    }
    for (unsigned int at = 0u; walk->whole && (at < walk->turns.count); at += 1u)
    {
        walk->whole = platform_array_appended(&edit->turns, &turns[at]);
    }
    if (turns != EMBED_NULL)
    {
        g_platform_guard->buf_release(turns, walk->args->owner);
    }
}

// the line of each key that the caller names or gives after the edit, at its place in the keys of the caller
static void edit_lines_given(const EditWalk *walk, const unsigned int *lines, const DopesheetShift *shifts,
                             unsigned int count)
{
    for (unsigned int at = 0u; at < walk->count; at += 1u)
    {
        const EditKey *const key = &walk->keys[at];
        if (key->held == 0u)
        {
            continue;
        }
        const unsigned int stays =
            key->entry.statement + dopesheet_shift_found(shifts, count, key->entry.statement).lines;
        const unsigned int stands = (key->fate == EDIT_MOVES) ? (lines[key->run] + key->row) : stays;
        walk->args->lines_out[key->named] = (key->fate == EDIT_GOES) ? REDDO2D_NONE : stands;
    }
}

// the runs of the walk sorted and joined into the edit, then the records of the keys and the lines of the caller
static void edit_closed(EditWalk *walk)
{
    EditRun *const runs = dopesheet_array_copied(&walk->runs, walk->args->owner);
    // the runs of an edit are below the lines of its text
    const unsigned int count = (unsigned int)walk->runs.count;
    unsigned int *const lines =
        g_platform_guard->temporary_buf_alloc(((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int), walk->args->owner);
    DopesheetShift *const shifts = g_platform_guard->temporary_buf_alloc(
        ((embed_word)count + 1u) * EMBED_SIZEOF(DopesheetShift), walk->args->owner);
    walk->whole =
        walk->whole && (runs != EMBED_NULL) && (lines != EMBED_NULL) && (shifts != EMBED_NULL) &&
        (statement_sorted(runs, count, EMBED_SIZEOF(EditRun), edit_run_order, walk->args->owner) != REDDO2D_NONE);
    if (walk->whole)
    {
        edit_runs_joined(walk, runs, count, lines, shifts);
        edit_segments_put(walk, lines, shifts, count);
        edit_tables_put(walk);
        edit_lines_given(walk, lines, shifts, count);
    }
    void *const cells[3] = {shifts, lines, runs};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (cells[at] != EMBED_NULL)
        {
            g_platform_guard->buf_release(cells[at], walk->args->owner);
        }
    }
}

// the edit of the walk made from its segments, with the lists of its keys in the cells `leaves` and `comes`
static void edit_walked(EditWalk *walk, EditAt *leaves, EditAt *comes)
{
    edit_keys_filled(walk);
    for (unsigned int at = 0u; walk->whole && (at < walk->segments_count); at += 1u)
    {
        edit_segment_ordered(walk, &walk->segments[at]);
        edit_segment_turned(walk, &walk->segments[at]);
    }
    const unsigned int leaves_count = edit_listed(walk, 0, leaves);
    const unsigned int comes_count = edit_listed(walk, 1, comes);
    edit_homes_read(walk, leaves, leaves_count);
    edit_times_put(walk, leaves, leaves_count, comes, comes_count);
    edit_turned_put(walk);
    walk->whole = walk->whole && mmgr_line_ok(&walk->taken.line) && mmgr_line_ok(&walk->put.line);
    edit_closed(walk);
}

// The state of a walk of `args` begun, with its texts and its tables, and with no key yet
static void edit_walk_begun(EditWalk *walk, const Reddo2dDopesheetEditCfg *args)
{
    const unsigned int owner = platform_owner_place(args->owner);
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    *walk = (EditWalk){.args = args, .animation = &skeleton->animations[args->animation], .whole = 1};
    walk->begun = walk->animation->first_key;
    // an animation with no key has its first key at 0, and its keys would go after those of the animations before it
    for (unsigned int at = 0u; (walk->animation->keys == 0u) && (at < args->animation); at += 1u)
    {
        const Reddo2dAnimation *const before = &skeleton->animations[at];
        walk->begun = (before->keys != 0u) ? (before->first_key + before->keys) : walk->begun;
    }
    walk->ended = walk->begun + walk->animation->keys;
    platform_array_begun(&walk->homes, EMBED_SIZEOF(EditHome), owner, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&walk->runs, EMBED_SIZEOF(EditRun), owner, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&walk->turns, EMBED_SIZEOF(Reddo2dDopesheetTurn), owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&walk->line, REDDO2D_FILE_BYTES, owner, PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&walk->taken, REDDO2D_FILE_BYTES, owner, PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&walk->put, REDDO2D_FILE_BYTES, owner, PLATFORM_TIER_TEMPORARY);
    walk->whole = (walk->line.cell != EMBED_NULL) && (walk->taken.cell != EMBED_NULL) && (walk->put.cell != EMBED_NULL);
}

// the texts, the tables and the cells of the walk given back
static void edit_walk_ended(EditWalk *walk)
{
    platform_text_ended(&walk->put);
    platform_text_ended(&walk->taken);
    platform_text_ended(&walk->line);
    platform_array_ended(&walk->turns);
    platform_array_ended(&walk->runs);
    platform_array_ended(&walk->homes);
    void *const cells[4] = {walk->keys, walk->segments, walk->fresh, walk->fresh_cell};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cells[at] != EMBED_NULL)
        {
            g_platform_guard->buf_release(cells[at], walk->args->owner);
        }
    }
}

int reddo2d_dopesheet_edit_made(const Reddo2dDopesheetEditCfg *args)
{
    Reddo2dDopesheetEdit *const edit = args->edit;
    EditWalk walk;
    edit_walk_begun(&walk, args);
    edit->animation = args->animation;
    edit->first_key = walk.begun;
    edit->made = 0;
    platform_text_reset(&edit->text);
    platform_text_reset(&edit->strings);
    walk.whole = walk.whole && platform_array_counted(&edit->runs, 0ULL) &&
                 platform_array_counted(&edit->segments, 0ULL) && platform_array_counted(&edit->keys, 0ULL) &&
                 platform_array_counted(&edit->turns, 0ULL) && platform_array_counted(&edit->numbers, 0ULL);
    if (args->fresh_count != 0u)
    {
        edit_fresh_read(&walk);
    }
    const embed_word room = (embed_word)args->places_count + args->fresh_count + 1u;
    walk.segments = g_platform_guard->temporary_buf_alloc(room * EMBED_SIZEOF(EditSegment), args->owner);
    walk.whole = walk.whole && (walk.segments != EMBED_NULL);
    walk.count = walk.whole ? edit_segments_found(&walk) : 0u;
    walk.keys =
        g_platform_guard->temporary_buf_alloc(((embed_word)walk.count + 1u) * EMBED_SIZEOF(EditKey), args->owner);
    EditAt *const lists =
        g_platform_guard->temporary_buf_alloc(((2u * (embed_word)walk.count) + 2u) * EMBED_SIZEOF(EditAt), args->owner);
    walk.whole = walk.whole && (walk.keys != EMBED_NULL) && (lists != EMBED_NULL);
    if (walk.whole)
    {
        edit_walked(&walk, lists, &lists[walk.count + 1u]);
    }
    if (lists != EMBED_NULL)
    {
        g_platform_guard->buf_release(lists, args->owner);
    }
    edit_walk_ended(&walk);
    edit->made = walk.whole;
    return walk.whole;
}

// The run of the table with the key at `place`: its first place, and the place after its last key in `end_out`. A run
// has the keys of one timeline, and the draw order and the events are a run each
static unsigned int edit_run_found(const EditWalk *walk, unsigned int place, unsigned int *end_out)
{
    const Reddo2dKey *const keys = walk->args->skeleton_read->keys;
    unsigned int low = walk->begun;
    unsigned int high = place;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int same = edit_same_run(&keys[middle], &keys[place]);
        low = same ? low : (middle + 1u);
        high = same ? middle : high;
    }
    const unsigned int first = low;
    low = place + 1u;
    high = walk->ended;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int same = edit_same_run(&keys[middle], &keys[place]);
        low = same ? (middle + 1u) : low;
        high = same ? high : middle;
    }
    *end_out = low;
    return first;
}

// The group of the last key of `listed`, which has the `count` keys of its run up to it. That is the place of the first
// key of its timeline. A key of the draw order or of an event takes it from the last key of its target before it
static unsigned int edit_group_found(const EditKey *listed, unsigned int count)
{
    const EditKey *const key = &listed[count - 1u];
    unsigned int at = count - 1u;
    while ((at > 0u) && !dopesheet_same_timeline(listed[at - 1u].record, key->record))
    {
        at -= 1u;
    }
    return (at > 0u) ? listed[at - 1u].entry.group : key->place;
}

// The keys that a take gives, into `keys` where it is not EMBED_NULL. That is each named key, and with `timelines` 1
// each key of its run. The answer is their count
static unsigned int edit_taken_listed(const EditWalk *walk, EditKey *keys)
{
    const Reddo2dDopesheetEditCfg *const args = walk->args;
    unsigned int count = 0u;
    unsigned int named = 0u;
    while (named < args->places_count)
    {
        const unsigned int place = args->places_read[named];
        unsigned int end = place + 1u;
        const unsigned int first = (args->timelines != 0) ? edit_run_found(walk, place, &end) : place;
        for (unsigned int at = first; at < end; at += 1u)
        {
            const int held = (named < args->places_count) && (args->places_read[named] == at);
            if (keys != EMBED_NULL)
            {
                keys[count] = edit_key_held(walk, at, REDDO2D_NONE);
                keys[count].entry.selected = (unsigned int)held;
                keys[count].entry.group = edit_group_found(&keys[count - (at - first)], (at - first) + 1u);
                // the walk takes the lines of a key that goes
                keys[count].fate = EDIT_GOES;
            }
            count += 1u;
            named += (unsigned int)held;
        }
    }
    return count;
}

int reddo2d_dopesheet_edit_taken(const Reddo2dDopesheetEditCfg *args)
{
    EditWalk walk;
    edit_walk_begun(&walk, args);
    walk.count = edit_taken_listed(&walk, EMBED_NULL);
    walk.keys =
        g_platform_guard->temporary_buf_alloc(((embed_word)walk.count + 1u) * EMBED_SIZEOF(EditKey), args->owner);
    EditAt *const leaves =
        g_platform_guard->temporary_buf_alloc(((embed_word)walk.count + 1u) * EMBED_SIZEOF(EditAt), args->owner);
    walk.whole = walk.whole && (walk.keys != EMBED_NULL) && (leaves != EMBED_NULL);
    if (walk.whole)
    {
        (void)edit_taken_listed(&walk, walk.keys);
    }
    const unsigned int count = walk.whole ? edit_listed(&walk, 0, leaves) : 0u;
    edit_homes_read(&walk, leaves, count);
    walk.whole = walk.whole && mmgr_line_ok(&walk.taken.line);
    for (unsigned int at = 0u; walk.whole && (at < count); at += 1u)
    {
        Reddo2dDopesheetEntry entry = walk.keys[leaves[at].at].entry;
        const char *const lines = walk.taken.cell + entry.from;
        // a text of keys is below REDDO2D_FILE_BYTES, which an unsigned int holds
        entry.from = (unsigned int)platform_text_size(args->text_out);
        (void)mmgr_line_put_n(&args->text_out->line, lines, entry.bytes);
        walk.whole = mmgr_line_ok(&args->text_out->line) && platform_array_appended(args->fresh_out, &entry) &&
                     ((args->places_out == EMBED_NULL) ||
                      platform_array_appended(args->places_out, &walk.keys[leaves[at].at].place));
    }
    if (leaves != EMBED_NULL)
    {
        g_platform_guard->buf_release(leaves, args->owner);
    }
    edit_walk_ended(&walk);
    return walk.whole;
}
