// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_edit.c: a move, a scale or a delete of keys made into an edit of their skeleton and of their text.
//
// The keys of one timeline lie side by side in the skeleton, in the order of their times. Thus an edit reaches one
// short run of the keys of each timeline. The run goes from the keys that move to their new places, with two keys more
// at each end. The curve of a key can depend on the key before it and on the key after it. An automatic key also
// changes the curve of the key before it. The two keys more hold each of these.
//
// A key comes out from under its `time` in the text with the lines under it. It goes in under the `time` of its new
// time, after a walk of the lines from the nearest key that the edit knows. A key from an earlier time goes before the
// keys that stand there, and a key from a later time after them. A `time` with no key left goes, and a time with no
// `time` gets one. A `time` takes the curve of its first key
#include "dopesheet_edit.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// the keys on each side of a move whose curves the move can change
#define EDIT_BESIDE 2u

// what an edit does with a key: the key keeps its time, moves to a new one, or goes
#define EDIT_STAYS 0u
#define EDIT_MOVES 1u
#define EDIT_GOES 2u

// A key of a segment. First comes its entry, as a write of dopesheet.h has it, with its lines in the text of the walk.
// Then come its kept time after the edit and before it. The time and the curve that its record takes follow, and its
// place in the table of keys.
//
// Then come 1 for a key that the caller names, what the edit does with it, and 1 where its statement takes a new curve.
// Then come the run that puts its lines, and the place of its statement among the lines of that run. Last come the keys
// after it and before it in its timeline. Each of those is REDDO2D_NONE where none is
typedef struct
{
    Reddo2dDopesheetEntry entry;
    long long tick;
    long long home;
    double time;
    unsigned int curve;
    float bezier[4];
    unsigned int place;
    unsigned int held;
    unsigned int fate;
    unsigned int turned;
    unsigned int run;
    unsigned int row;
    unsigned int next;
    unsigned int previous;
} EditKey;

// a key by its time and its line, for the walks of the text in their order
typedef struct
{
    long long tick;
    unsigned int line;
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

// The state of the make of an edit: its parameters, the animation, the keys of the segments with their count, and the
// segments. `line` is the last line that the walk read, `taken` the lines that go out, and `put` those that come in.
// Then come the homes, the runs and the turns. `whole` is 1 until a step fails
typedef struct
{
    const Reddo2dDopesheetEditCfg *args;
    const Reddo2dAnimation *animation;
    EditKey *keys;
    unsigned int count;
    Reddo2dDopesheetSegment *segments;
    unsigned int segments_count;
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
    return dopesheet_tick((args->write == REDDO2D_DOPESHEET_DELETED) ? time : moved);
}

// The segments of the edit found, one for each timeline with a key that the caller names. A segment goes from the first
// of those keys and of their new places to the last, with the keys beside them. The answer is the count of the keys in
// the segments
static unsigned int edit_segments_found(EditWalk *walk)
{
    const Reddo2dDopesheetEditCfg *const args = walk->args;
    const Reddo2dKey *const keys = args->skeleton_read->keys;
    const unsigned int begun = walk->animation->first_key;
    const unsigned int ended = begun + walk->animation->keys;
    unsigned int total = 0u;
    unsigned int at = 0u;
    while (at < args->places_count)
    {
        const Reddo2dKey *const first = &keys[args->places_read[at]];
        unsigned int low = args->places_read[at];
        unsigned int high = low;
        long long least = dopesheet_tick(first->time);
        long long most = least;
        for (; (at < args->places_count) && edit_same_run(first, &keys[args->places_read[at]]); at += 1u)
        {
            const long long tick = edit_tick(args, keys[args->places_read[at]].time);
            least = (tick < least) ? tick : least;
            most = (tick > most) ? tick : most;
            high = args->places_read[at] + 1u;
        }
        while ((low > begun) && edit_same_run(first, &keys[low - 1u]) && (dopesheet_tick(keys[low - 1u].time) >= least))
        {
            low -= 1u;
        }
        while ((high < ended) && edit_same_run(first, &keys[high]) && (dopesheet_tick(keys[high].time) <= most))
        {
            high += 1u;
        }
        for (unsigned int beside = 0u; beside < EDIT_BESIDE; beside += 1u)
        {
            low -= ((low > begun) && edit_same_run(first, &keys[low - 1u])) ? 1u : 0u;
            high += ((high < ended) && edit_same_run(first, &keys[high])) ? 1u : 0u;
        }
        walk->segments[walk->segments_count] =
            (Reddo2dDopesheetSegment){.place = low, .out = high - low, .from = total};
        walk->segments_count += 1u;
        total += high - low;
    }
    return total;
}

// the keys of the segments read from the skeleton, each with its new time
static void edit_keys_filled(EditWalk *walk)
{
    const Reddo2dDopesheetEditCfg *const args = walk->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int ended = walk->animation->first_key + walk->animation->keys;
    unsigned int named = 0u;
    for (unsigned int each = 0u; each < walk->segments_count; each += 1u)
    {
        const Reddo2dDopesheetSegment *const segment = &walk->segments[each];
        for (unsigned int at = 0u; at < segment->out; at += 1u)
        {
            const unsigned int place = segment->place + at;
            const Reddo2dKey *const record = &skeleton->keys[place];
            const int joined = ((place + 1u) < ended) && dopesheet_same_timeline(record, &skeleton->keys[place + 1u]);
            const int held = (named < args->places_count) && (args->places_read[named] == place);
            const long long home = dopesheet_tick(record->time);
            const long long tick = held ? edit_tick(args, record->time) : home;
            const int goes = held && (args->write == REDDO2D_DOPESHEET_DELETED);
            EditKey *const key = &walk->keys[segment->from + at];
            *key = (EditKey){.tick = tick,
                             .home = home,
                             .time = record->time,
                             .curve = record->curve,
                             .place = place,
                             .held = (unsigned int)held,
                             .fate = goes ? EDIT_GOES : ((tick != home) ? EDIT_MOVES : EDIT_STAYS),
                             .next = REDDO2D_NONE,
                             .previous = REDDO2D_NONE};
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->bezier, .src = record->bezier, .bytes = sizeof(key->bezier));
            key->entry.time = record->time;
            key->entry.curve = record->curve;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->entry.bezier, .src = record->bezier,
                       .bytes = sizeof(key->entry.bezier));
            key->entry.statement = record->line;
            dopesheet_curve_taken(skeleton, record, joined ? &skeleton->keys[place + 1u] : NULL, &key->entry);
            named += (unsigned int)held;
            // the text of an event key is a place in the whole text, which the walk does not know at its new line
            const int texted = (record->text[1] != 0u) && (key->fate == EDIT_MOVES);
            walk->whole = walk->whole && !texted;
        }
    }
}

// The order of two keys of a segment after the edit: a key that goes is last, then by kept time, then by place. The
// table has the keys of one time of the draw order and of the events by target, and thus their places have that order
static int edit_key_order(const void *left, const void *right)
{
    const EditKey *const one = (const EditKey *)left;
    const EditKey *const other = (const EditKey *)right;
    const int gone = (int)(one->fate == EDIT_GOES) - (int)(other->fate == EDIT_GOES);
    const int ticks = (int)(one->tick > other->tick) - (int)(one->tick < other->tick);
    const int places = (int)(one->place > other->place) - (int)(one->place < other->place);
    return (gone != 0) ? gone : ((ticks != 0) ? ticks : places);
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
static void edit_segment_ordered(EditWalk *walk, Reddo2dDopesheetSegment *segment)
{
    const Reddo2dKey *const records = walk->args->skeleton_read->keys;
    EditKey *const keys = &walk->keys[segment->from];
    const unsigned int timeline = records[segment->place].timeline;
    const int event = timeline == REDDO2D_TIMELINE_EVENT;
    const int timed = event || (timeline == REDDO2D_TIMELINE_DRAWORDER);
    for (unsigned int at = 0u; timed && (at < segment->out); at += 1u)
    {
        keys[at].entry.group = records[keys[at].place].target;
    }
    int covered = 1;
    while (walk->whole && covered)
    {
        covered = 0;
        const unsigned int sorted = statement_sorted(keys, segment->out, sizeof(EditKey),
                                                     timed ? edit_timed_order : edit_key_order, walk->args->owner);
        walk->whole = sorted != REDDO2D_NONE;
        unsigned int last = 0u;
        for (unsigned int at = 1u; walk->whole && !event && (at < segment->out); at += 1u)
        {
            const int met = (keys[at].fate != EDIT_GOES) && (keys[last].tick == keys[at].tick) &&
                            dopesheet_same_timeline(&records[keys[last].place], &records[keys[at].place]) &&
                            ((keys[last].held | keys[at].held) != 0u);
            const unsigned int under = (keys[at].held != 0u) ? last : at;
            keys[under].fate = met ? EDIT_GOES : keys[under].fate;
            covered = covered || met;
            last = (met && (under == at)) ? last : at;
        }
    }
    segment->in = 0u;
    for (unsigned int at = 0u; at < segment->out; at += 1u)
    {
        segment->in += (keys[at].fate != EDIT_GOES) ? 1u : 0u;
    }
}

// The key beside the key `at` of the segment `segment`, the next one for `way` 1 and the one before it for `way` 0. Its
// place in the table goes into `place_out`, REDDO2D_NONE where the timeline has none. The answer is its place in the
// keys of the walk, REDDO2D_NONE where it lies outside of the segment
static unsigned int edit_beside(const EditWalk *walk, const Reddo2dDopesheetSegment *segment, unsigned int at,
                                unsigned int way, unsigned int *place_out)
{
    const Reddo2dKey *const records = walk->args->skeleton_read->keys;
    const unsigned int begun = walk->animation->first_key;
    const unsigned int ended = begun + walk->animation->keys;
    const Reddo2dKey *const record = &records[walk->keys[segment->from + at].place];
    const int inside = (way != 0u) ? ((at + 1u) < segment->in) : (at != 0u);
    // the place wraps below 0 as unsigned for no key before, and the bound then holds it out
    const unsigned int beside = (way != 0u) ? (at + 1u) : (at - 1u);
    const unsigned int outside = (way != 0u) ? (segment->place + segment->out) : (segment->place - 1u);
    const unsigned int place = inside ? walk->keys[segment->from + beside].place : outside;
    const int joined = (place >= begun) && (place < ended) && dopesheet_same_timeline(record, &records[place]);
    *place_out = joined ? place : REDDO2D_NONE;
    return (inside && joined) ? (segment->from + beside) : REDDO2D_NONE;
}

// Whether the key beside `key` is another one after the edit, or the same one at a new time. `now` is its place in the
// table after the edit and `at` its place in the keys of the walk, and `way` is that of edit_beside
static int edit_beside_changed(const EditWalk *walk, const EditKey *key, unsigned int now, unsigned int at,
                               unsigned int way)
{
    const Reddo2dKey *const records = walk->args->skeleton_read->keys;
    const unsigned int begun = walk->animation->first_key;
    const unsigned int ended = begun + walk->animation->keys;
    // the place wraps below 0 as unsigned for no key before, and the bound then holds it out
    const unsigned int beside = (way != 0u) ? (key->place + 1u) : (key->place - 1u);
    const int joined =
        (beside >= begun) && (beside < ended) && dopesheet_same_timeline(&records[key->place], &records[beside]);
    return ((joined ? beside : REDDO2D_NONE) != now) || ((at != REDDO2D_NONE) && (walk->keys[at].fate == EDIT_MOVES));
}

// the kept time of the key `at` of the walk in seconds, and 0 for no key
static double edit_seconds(const EditWalk *walk, unsigned int at)
{
    // a kept time is far inside the places of a double
    return (at != REDDO2D_NONE) ? ((double)walk->keys[at].tick / REDDO2D_DOPESHEET_TICKS) : 0.0;
}

// The curves of the keys of the segment `segment` that the edit changes. The handles go to the new steps in the handle
// mode of the edit, then the automatic keys place theirs
static void edit_segment_turned(EditWalk *walk, const Reddo2dDopesheetSegment *segment)
{
    const Reddo2dDopesheetEditCfg *const args = walk->args;
    const int shapes = (args->shape != 0u) && (args->write != REDDO2D_DOPESHEET_DELETED);
    for (unsigned int at = 0u; at < segment->in; at += 1u)
    {
        EditKey *const key = &walk->keys[segment->from + at];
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
                                ? (edit_seconds(walk, key->next) - edit_seconds(walk, segment->from + at))
                                : 0.0;
        const int shaped = shapes && after && dopesheet_shape_kept(&key->entry, step);
        const int bezier = (key->entry.owned != 0u) && (key->entry.own == REDDO2D_CURVE_BEZIER);
        const int placed = (key->entry.automatic != 0u) && (after || before);
        key->turned = (unsigned int)(shaped || (bezier && after) || placed);
        walk->whole = walk->whole && !(outside && (key->turned != 0u));
    }
    for (unsigned int at = 0u; walk->whole && (at < segment->in); at += 1u)
    {
        EditKey *const key = &walk->keys[segment->from + at];
        if ((key->entry.automatic == 0u) || (key->turned == 0u))
        {
            continue;
        }
        EditKey *const previous = (key->previous != REDDO2D_NONE) ? &walk->keys[key->previous] : NULL;
        const EditKey *const next = (key->next != REDDO2D_NONE) ? &walk->keys[key->next] : NULL;
        dopesheet_automatic_placed(&key->entry, edit_seconds(walk, segment->from + at),
                                   (previous != NULL) ? &previous->entry : NULL, edit_seconds(walk, key->previous),
                                   (next != NULL) ? &next->entry : NULL, edit_seconds(walk, key->next));
        // the handle into the key lies in the curve of the key before it, where that is a bezier
        if ((previous != NULL) && dopesheet_curve_bezier(&previous->entry))
        {
            previous->turned = 1u;
        }
    }
}

// the line `line` of the text, with its blanks off, and its bytes in `walk->line` until the next read
static StatementLine edit_line_read(EditWalk *walk, unsigned int line)
{
    platform_text_reset(&walk->line);
    const int read = EMBED_CALL(walk->args->lines, Reddo2dDopesheetLinesCfg, .context = walk->args->context,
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
    (void)mmgr_line_put_n(&walk->taken.line, walk->line.cell, (size_t)platform_text_size(&walk->line));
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
    walk->whole = walk->whole && stands;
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

// the order of two keys for a walk: by time, then by line
static int edit_at_order(const void *left, const void *right)
{
    const EditAt *const one = (const EditAt *)left;
    const EditAt *const other = (const EditAt *)right;
    const int ticks = (int)(one->tick > other->tick) - (int)(one->tick < other->tick);
    return (ticks != 0) ? ticks : ((int)(one->line > other->line) - (int)(one->line < other->line));
}

// The keys that leave their lines, or those that come to a new time for `comes` 1, into `list` in the order of a walk.
// The answer is their count
static unsigned int edit_listed(EditWalk *walk, int comes, EditAt *list)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < walk->count; at += 1u)
    {
        const EditKey *const key = &walk->keys[at];
        list[count] = (EditAt){comes ? key->tick : key->home, key->entry.statement, at};
        count += ((key->fate == EDIT_MOVES) || (!comes && (key->fate == EDIT_GOES))) ? 1u : 0u;
    }
    walk->whole = walk->whole &&
                  (statement_sorted(list, count, sizeof(EditAt), edit_at_order, walk->args->owner) != REDDO2D_NONE);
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
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->bezier, .src = bezier, .bytes = sizeof(key->bezier));
        dopesheet_key_put(&walk->put.line, walk->taken.cell, &key->entry, edit_seconds(walk, comes[at].at),
                          (key->next != REDDO2D_NONE) ? &walk->keys[key->next].entry : NULL,
                          edit_seconds(walk, key->next));
        lines += key->entry.lines;
    }
    return lines;
}

// The line that the walk to the new time of the key `at` starts from. It is the line of the nearest time. The times are
// those of the key, of the keys beside it that stay, and of the last `time` that the edit found
static unsigned int edit_near(const EditWalk *walk, unsigned int at)
{
    const EditKey *const key = &walk->keys[at];
    const unsigned int beside[2] = {key->previous, key->next};
    const Reddo2dDopesheetEdit *const edit = walk->args->edit;
    const long long known =
        (edit->near_tick > key->tick) ? (edit->near_tick - key->tick) : (key->tick - edit->near_tick);
    long long away = (key->home > key->tick) ? (key->home - key->tick) : (key->tick - key->home);
    unsigned int line = key->entry.statement;
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        const EditKey *const other = (beside[each] != REDDO2D_NONE) ? &walk->keys[beside[each]] : key;
        const long long apart = (other->home > key->tick) ? (other->home - key->tick) : (key->tick - other->home);
        const int nearer = (other->fate == EDIT_STAYS) && (apart < away);
        away = nearer ? apart : away;
        line = nearer ? other->entry.statement : line;
    }
    return ((edit->near_line != 0u) && (known < away)) ? edit->near_line : line;
}

// The runs of one time of the text. `home` has the keys that leave it, NULL where none does, with the `gone_count` keys
// at `gone`. The `count` keys at `comes` come to it. `time` is the `time` of the text, NULL where the text has none,
// and a new one then goes at the line `line`
static void edit_time_put(EditWalk *walk, const EditHome *home, const EditAt *gone, unsigned int gone_count,
                          const EditTime *time, unsigned int line, const EditAt *comes, unsigned int count)
{
    const unsigned int begun = (unsigned int)platform_text_size(&walk->put);
    if (time == NULL)
    {
        const EditKey *const leader = &walk->keys[comes[0].at];
        const double seconds = edit_seconds(walk, comes[0].at);
        dopesheet_time_put(&walk->put.line, leader->tick, &leader->entry);
        const unsigned int lines =
            edit_keys_put(walk, comes, count, seconds, leader->entry.curve, leader->entry.bezier, 1u);
        edit_run_put(walk, line, 0u, 0u, 0u, lines, begun);
        return;
    }
    const int left = (home != NULL) && (home->stays == 0u);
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
    const EditKey *const leader = ((front != 0u) || left) ? &walk->keys[comes[0].at] : NULL;
    const int bends = (leader != NULL) && (leader->entry.curve == REDDO2D_CURVE_BEZIER) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = leader->entry.bezier, .other = time->bezier,
                                  .bytes = sizeof(time->bezier)) != 0);
    const int turns = (leader != NULL) && ((leader->entry.curve != time->curve) || bends);
    Reddo2dDopesheetTurn turn = {.tick = time->tick, .curve = {time->curve, time->curve}};
    for (unsigned int way = 0u; way < 2u; way += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = turn.bezier[way], .src = time->bezier, .bytes = sizeof(time->bezier));
    }
    if (turns)
    {
        turn.curve[1] = leader->entry.curve;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = turn.bezier[1], .src = leader->entry.bezier,
                   .bytes = sizeof(turn.bezier[1]));
        const StatementLine read = edit_line_read(walk, time->line);
        const unsigned int from = (unsigned int)platform_text_size(&walk->taken);
        edit_line_taken(walk);
        // the `time` keeps the digits of its time
        StatementWord words[REDDO2D_WORDS] = {{NULL, 0u}};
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
            edit_time_put(walk, homed ? &home : NULL, &leaves[gone], leave - gone, stands ? &time : NULL, line,
                          &comes[first], come - first);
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
                          (key->next != REDDO2D_NONE) ? &walk->keys[key->next].entry : NULL,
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
    unsigned int bytes = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dDopesheetRun *const run = &runs[at].run;
        // the sums wrap below 0 as unsigned, and a line plus its sum wraps back
        lines_out[runs[at].order] = run->line + lines;
        lines += run->in - run->out;
        bytes += run->put - run->bytes;
        shifts[at] = (DopesheetShift){run->line + run->out, lines, bytes};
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
    record->own = key->entry.own;
    record->automatic = key->entry.automatic;
    record->separate = key->entry.separate;
    const int bezier = (key->entry.owned != 0u) && (key->entry.own == REDDO2D_CURVE_BEZIER);
    for (unsigned int curve = 0u; bezier && (curve < key->entry.curves); curve += 1u)
    {
        double numbers[4];
        dopesheet_curve_numbers(&key->entry, curve, edit_seconds(walk, at),
                                (key->next != REDDO2D_NONE) ? &walk->keys[key->next].entry : NULL,
                                edit_seconds(walk, key->next), numbers);
        for (unsigned int each = 0u; each < 4u; each += 1u)
        {
            // a handle is a time or a value of a key, far inside the range of a float
            record->handles[curve][each] = (float)dopesheet_number_kept(numbers[each]);
        }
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
    walk->whole = walk->whole && (turns != NULL);
    for (unsigned int each = 0u; walk->whole && (each < walk->segments_count); each += 1u)
    {
        const unsigned int first = walk->segments[each].from;
        Reddo2dDopesheetSegment segment = walk->segments[each];
        segment.from = (unsigned int)edit->keys.count;
        for (unsigned int at = 0u; walk->whole && (at < segment.out); at += 1u)
        {
            walk->whole = platform_array_appended(&edit->keys, &records[segment.place + at]);
        }
        for (unsigned int at = 0u; walk->whole && (at < segment.in); at += 1u)
        {
            const EditKey *const key = &walk->keys[first + at];
            Reddo2dKey record = records[key->place];
            const DopesheetShift shift = dopesheet_shift_found(shifts, count, record.line);
            const int moved = key->fate == EDIT_MOVES;
            record.time = key->time;
            record.curve = key->curve;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record.bezier, .src = key->bezier, .bytes = sizeof(record.bezier));
            record.text[0] += (record.text[1] != 0u) ? shift.bytes : 0u;
            record.line = moved ? (lines[key->run] + key->row) : (record.line + shift.lines);
            // the turns of an edit are below the lines of its text
            const Reddo2dDopesheetTurn *const turn =
                moved ? NULL : dopesheet_turn_found(turns, (unsigned int)walk->turns.count, key->home);
            if (turn != NULL)
            {
                record.curve = turn->curve[1];
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record.bezier, .src = turn->bezier[1],
                           .bytes = sizeof(record.bezier));
            }
            if (key->turned != 0u)
            {
                edit_curve_recorded(walk, first + at, &record);
            }
            walk->whole = platform_array_appended(&edit->keys, &record);
        }
        walk->whole = walk->whole && platform_array_appended(&edit->segments, &segment);
    }
    for (unsigned int at = 0u; walk->whole && (at < walk->turns.count); at += 1u)
    {
        walk->whole = platform_array_appended(&edit->turns, &turns[at]);
    }
    if (turns != NULL)
    {
        g_platform_guard->buf_release(turns, walk->args->owner);
    }
}

// the line of each key that the caller names after the edit, in the order of its places
static void edit_lines_given(const EditWalk *walk, const unsigned int *lines, const DopesheetShift *shifts,
                             unsigned int count)
{
    const unsigned int *const places = walk->args->places_read;
    for (unsigned int at = 0u; at < walk->count; at += 1u)
    {
        const EditKey *const key = &walk->keys[at];
        if (key->held == 0u)
        {
            continue;
        }
        unsigned int low = 0u;
        unsigned int high = walk->args->places_count;
        while (low < high)
        {
            const unsigned int middle = low + ((high - low) >> 1u);
            const int below = places[middle] < key->place;
            low = below ? (middle + 1u) : low;
            high = below ? high : middle;
        }
        const unsigned int stays =
            key->entry.statement + dopesheet_shift_found(shifts, count, key->entry.statement).lines;
        const unsigned int stands = (key->fate == EDIT_MOVES) ? (lines[key->run] + key->row) : stays;
        walk->args->lines_out[low] = (key->fate == EDIT_GOES) ? REDDO2D_NONE : stands;
    }
}

// the runs of the walk sorted and joined into the edit, then the records of the keys and the lines of the caller
static void edit_closed(EditWalk *walk)
{
    EditRun *const runs = dopesheet_array_copied(&walk->runs, walk->args->owner);
    // the runs of an edit are below the lines of its text
    const unsigned int count = (unsigned int)walk->runs.count;
    unsigned int *const lines =
        g_platform_guard->temporary_buf_alloc(((size_t)count + 1u) * sizeof(unsigned int), walk->args->owner);
    DopesheetShift *const shifts =
        g_platform_guard->temporary_buf_alloc(((size_t)count + 1u) * sizeof(DopesheetShift), walk->args->owner);
    walk->whole = walk->whole && (runs != NULL) && (lines != NULL) && (shifts != NULL) &&
                  (statement_sorted(runs, count, sizeof(EditRun), edit_run_order, walk->args->owner) != REDDO2D_NONE);
    if (walk->whole)
    {
        edit_runs_joined(walk, runs, count, lines, shifts);
        edit_segments_put(walk, lines, shifts, count);
        edit_lines_given(walk, lines, shifts, count);
    }
    void *const cells[3] = {shifts, lines, runs};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (cells[at] != NULL)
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

int reddo2d_dopesheet_edit_made(const Reddo2dDopesheetEditCfg *args)
{
    Reddo2dDopesheetEdit *const edit = args->edit;
    const unsigned int owner = platform_owner_place(args->owner);
    EditWalk walk = {.args = args, .animation = &args->skeleton_read->animations[args->animation], .whole = 1};
    edit->animation = args->animation;
    edit->first_key = walk.animation->first_key;
    edit->made = 0;
    platform_text_reset(&edit->text);
    walk.whole = platform_array_counted(&edit->runs, 0ULL) && platform_array_counted(&edit->segments, 0ULL) &&
                 platform_array_counted(&edit->keys, 0ULL) && platform_array_counted(&edit->turns, 0ULL);
    walk.segments = g_platform_guard->temporary_buf_alloc(
        ((size_t)args->places_count + 1u) * sizeof(Reddo2dDopesheetSegment), args->owner);
    walk.whole = walk.whole && (walk.segments != NULL);
    walk.count = walk.whole ? edit_segments_found(&walk) : 0u;
    walk.keys = g_platform_guard->temporary_buf_alloc(((size_t)walk.count + 1u) * sizeof(EditKey), args->owner);
    EditAt *const lists =
        g_platform_guard->temporary_buf_alloc(((2u * (size_t)walk.count) + 2u) * sizeof(EditAt), args->owner);
    platform_array_begun(&walk.homes, sizeof(EditHome), owner, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&walk.runs, sizeof(EditRun), owner, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&walk.turns, sizeof(Reddo2dDopesheetTurn), owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&walk.line, REDDO2D_FILE_BYTES, owner, PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&walk.taken, REDDO2D_FILE_BYTES, owner, PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&walk.put, REDDO2D_FILE_BYTES, owner, PLATFORM_TIER_TEMPORARY);
    walk.whole = walk.whole && (walk.keys != NULL) && (lists != NULL) && (walk.line.cell != NULL) &&
                 (walk.taken.cell != NULL) && (walk.put.cell != NULL);
    if (walk.whole)
    {
        edit_walked(&walk, lists, &lists[walk.count + 1u]);
    }
    platform_text_ended(&walk.put);
    platform_text_ended(&walk.taken);
    platform_text_ended(&walk.line);
    platform_array_ended(&walk.turns);
    platform_array_ended(&walk.runs);
    platform_array_ended(&walk.homes);
    void *const cells[3] = {lists, walk.keys, walk.segments};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (cells[at] != NULL)
        {
            g_platform_guard->buf_release(cells[at], args->owner);
        }
    }
    edit->made = walk.whole;
    return walk.whole;
}
