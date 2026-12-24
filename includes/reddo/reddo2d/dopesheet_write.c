// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_write.c: the keys of the Dopesheet written into the text of their animation. The take splits the body of
// the animation into its head and its keys, each key with the lines under it. The write sorts the keys by their times
// once, and writes a `time` before each time with keys. The lines of each key go back as the text had them.
//
// A time keeps REDDO2D_DOPESHEET_TICKS places after the point, and two keys at the same kept time share one `time`.
// That `time` takes the curve of the first of them in the order of the text. A key with a curve of its own takes its
// curve again after the write. The curve goes against its new time and the next key of its timeline
// (dopesheet_curve.c)
#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"

// A key in the order of a write: its kept time, its place in the keys, and 1 for the moved copy of a selected key.
// Last come the places in the order of the next key and of the key before it in its timeline. Each is REDDO2D_NONE
// where none is
typedef struct
{
    long long tick;
    unsigned int at;
    unsigned int copy;
    unsigned int next;
    unsigned int previous;
} DopesheetPlace;

// A key of a write by its timeline: the group of its timeline, and its place in the order of the write
typedef struct
{
    unsigned int group;
    unsigned int order;
} DopesheetLink;

// the order of two keys of a write by timeline: by the group of their timeline, then by their place in the write
static int dopesheet_link_order(const void *left, const void *right)
{
    const DopesheetLink *const one = (const DopesheetLink *)left;
    const DopesheetLink *const other = (const DopesheetLink *)right;
    const int groups = (one->group < other->group) ? -1 : ((one->group > other->group) ? 1 : 0);
    return (groups != 0) ? groups : ((one->order < other->order) ? -1 : ((one->order > other->order) ? 1 : 0));
}

// the time `time` kept at REDDO2D_DOPESHEET_TICKS places after the point, and 0 for a time before 0
long long dopesheet_tick(double time)
{
    // a time of an animation is a few minutes at most, far inside a long long at its places
    return (time > 0.0) ? (long long)((time * REDDO2D_DOPESHEET_TICKS) + 0.5) : 0LL;
}

// the order of two keys of a write: by kept time, then by place in the text, then the moved copy last
static int dopesheet_place_order(const void *left, const void *right)
{
    const DopesheetPlace *const one = (const DopesheetPlace *)left;
    const DopesheetPlace *const other = (const DopesheetPlace *)right;
    const int ticks = (one->tick < other->tick) ? -1 : ((one->tick > other->tick) ? 1 : 0);
    const int places = (one->at < other->at) ? -1 : ((one->at > other->at) ? 1 : 0);
    const int copies = (one->copy < other->copy) ? -1 : ((one->copy > other->copy) ? 1 : 0);
    return (ticks != 0) ? ticks : ((places != 0) ? places : copies);
}

// whether the line `line` is a `time`
static int dopesheet_time_line(StatementLine line)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    return (statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ) && (count > 0u) &&
           statement_word_is(words[0], "time");
}

// A key of a take: the line of its statement from 1, and its place in the keys of the skeleton. Then come the place of
// the first key of its timeline, and the place of the next key of its timeline, REDDO2D_NONE where none is
typedef struct
{
    unsigned int line;
    unsigned int key;
    unsigned int group;
    unsigned int next;
} DopesheetLine;

// the order of two keys of a take: by the line of their statement, then by their place
static int dopesheet_line_order(const void *left, const void *right)
{
    const DopesheetLine *const one = (const DopesheetLine *)left;
    const DopesheetLine *const other = (const DopesheetLine *)right;
    const int lines = (one->line < other->line) ? -1 : ((one->line > other->line) ? 1 : 0);
    return (lines != 0) ? lines : ((one->key < other->key) ? -1 : ((one->key > other->key) ? 1 : 0));
}

// Whether two keys lie on one timeline, as the pose finds one: one timeline of one target. A deform and a sequence
// also have one attachment
static int dopesheet_same_timeline(const Reddo2dKey *one, const Reddo2dKey *other)
{
    const int attached = REDDO2D_TIMELINE_ATTACHED(one->timeline);
    return (one->timeline == other->timeline) && (one->target == other->target) &&
           (!attached || ((one->skin == other->skin) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one->name,
                                                                   .other = other->name, .cap = REDDO2D_CHAIN_BYTES)));
}

// The walk of the body of a take. It holds the keys of the skeleton, and the keys of the animation in the order of
// their lines. Then come the next of them and their count, and the key that takes the lines under it. Last come the
// place and the count of the lines that a `time` leads to, and whether a `time` came yet
typedef struct
{
    const Reddo2dKey *keys;
    const DopesheetLine *lines;
    unsigned int key;
    unsigned int last;
    unsigned int open;
    unsigned int lead_from;
    unsigned int lead_lines;
    int timed;
} DopesheetWalk;

// A new key at the line `line`, whose number from 1 is `number`, with the lines that a `time` led to before it. Each
// key of the animation at that line goes into it. 1, or 0 where the keys pass their room
static int dopesheet_entry_put(const Reddo2dDopesheetCfg *args, DopesheetWalk *walk, StatementLine line,
                               unsigned int number)
{
    const Reddo2dDopesheetBody *const body = args->body_out;
    if (*args->entries_count_out >= args->entries_room)
    {
        return 0;
    }
    const DopesheetLine *const held = &walk->lines[walk->key];
    const Reddo2dKey *const key = &walk->keys[held->key];
    const unsigned int from = (walk->lead_from != REDDO2D_NONE) ? walk->lead_from : (line.at - body->from);
    Reddo2dDopesheetEntry *const entry = &args->entries_out[*args->entries_count_out];
    *entry = (Reddo2dDopesheetEntry){.time = key->time,
                                     .curve = key->curve,
                                     .bezier = {key->bezier[0], key->bezier[1], key->bezier[2], key->bezier[3]},
                                     .from = from,
                                     .bytes = line.next - body->from - from,
                                     .lines = walk->lead_lines + 1u,
                                     .lead = walk->lead_lines,
                                     .statement = number,
                                     .group = held->group};
    dopesheet_curve_taken(args->skeleton_read, key, (held->next != REDDO2D_NONE) ? &walk->keys[held->next] : NULL,
                          entry);
    walk->open = *args->entries_count_out;
    *args->entries_count_out += 1u;
    walk->lead_from = REDDO2D_NONE;
    walk->lead_lines = 0u;
    while ((walk->key < walk->last) && (walk->lines[walk->key].line == number))
    {
        walk->key += 1u;
    }
    return 1;
}

// The line `line` of the body put in the walk, with its number from 1 in `number`. It is a key, a `time`, or a line
// under a key, a `time` or the head. 1, or 0 where the keys pass their room
static int dopesheet_line_put(const Reddo2dDopesheetCfg *args, DopesheetWalk *walk, StatementLine line,
                              unsigned int number)
{
    Reddo2dDopesheetBody *const body = args->body_out;
    if ((walk->key < walk->last) && (walk->lines[walk->key].line == number))
    {
        return dopesheet_entry_put(args, walk, line, number);
    }
    if (dopesheet_time_line(line))
    {
        walk->open = REDDO2D_NONE;
        walk->lead_from = REDDO2D_NONE;
        walk->lead_lines = 0u;
        walk->timed = 1;
        return 1;
    }
    if (walk->open != REDDO2D_NONE)
    {
        Reddo2dDopesheetEntry *const entry = &args->entries_out[walk->open];
        entry->bytes = line.next - body->from - entry->from;
        entry->lines += 1u;
        return 1;
    }
    if (!walk->timed)
    {
        body->head = line.next - body->from;
        body->head_lines += 1u;
        return 1;
    }
    walk->lead_from = (walk->lead_from != REDDO2D_NONE) ? walk->lead_from : (line.at - body->from);
    walk->lead_lines += 1u;
    return 1;
}

unsigned int reddo2d_dopesheet_taken(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    Reddo2dDopesheetBody *const body = args->body_out;
    unsigned int at = 0u;
    // the walk jumps from each line end to the next, up to the first line of the body
    for (unsigned int number = 1u; (number <= animation->line) && (at < args->length); number += 1u)
    {
        at = statement_line(args->text, args->length, at).next;
    }
    *body = (Reddo2dDopesheetBody){at, 0u, 0u, 0u, 0u, animation->line + 1u};
    *args->entries_count_out = 0u;
    DopesheetLine *const lines = (animation->keys != 0u)
                                     ? (DopesheetLine *)g_platform_guard->temporary_buf_alloc(
                                           (unsigned long long)animation->keys * sizeof(DopesheetLine), args->owner)
                                     : NULL;
    if ((animation->keys != 0u) && (lines == NULL))
    {
        return REDDO2D_NO_CELL;
    }
    // the keys of one timeline lie together in the order of their time, as the read sorts them
    unsigned int group = animation->first_key;
    for (unsigned int key = 0u; key < animation->keys; key += 1u)
    {
        const unsigned int place = animation->first_key + key;
        const int joined = (key + 1u < animation->keys) &&
                           dopesheet_same_timeline(&skeleton->keys[place], &skeleton->keys[place + 1u]);
        lines[key] = (DopesheetLine){skeleton->keys[place].line, place, group, joined ? (place + 1u) : REDDO2D_NONE};
        group = joined ? group : (place + 1u);
    }
    const unsigned int sorted =
        statement_sorted(lines, animation->keys, sizeof(DopesheetLine), dopesheet_line_order, args->owner);
    DopesheetWalk walk = {&skeleton->keys[0], lines, 0u, animation->keys, REDDO2D_NONE, REDDO2D_NONE, 0u, 0};
    unsigned int answer = (sorted != REDDO2D_NONE) ? REDDO2D_READ : REDDO2D_NO_CELL;
    for (unsigned int number = body->line;
         (answer == REDDO2D_READ) && (number < animation->end_line) && (at < args->length); number += 1u)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        answer = dopesheet_line_put(args, &walk, line, number) ? REDDO2D_READ : REDDO2D_TABLE_FULL;
        // the last line of a body ends before the `end` of the animation, and so inside the text
        at = (line.next < args->length) ? line.next : args->length;
        body->lines += 1u;
    }
    body->bytes = at - body->from;
    if (lines != NULL)
    {
        g_platform_guard->buf_release(lines, args->owner);
    }
    return answer;
}

void dopesheet_number_put(VerbaLinea *out, double number)
{
    const double away = (number < 0.0) ? -0.5 : 0.5;
    // a handle of a curve and a time are far inside a long long at their places
    const double kept =
        ((double)(long long)((number * REDDO2D_DOPESHEET_TICKS) + away) / REDDO2D_DOPESHEET_TICKS) + 0.0;
    mmgr_line_general(out, kept, 15u, 0u, EMBED_FALSE);
}

// the `time` of the kept time `tick` onto `out`, with the curve of the key `entry` where it is not linear
static void dopesheet_time_put(VerbaLinea *out, long long tick, const Reddo2dDopesheetEntry *entry)
{
    mmgr_line_put(out, "time ");
    // a kept time is far inside the places of a double
    dopesheet_number_put(out, (double)tick / REDDO2D_DOPESHEET_TICKS);
    if (entry->curve == REDDO2D_CURVE_STEPPED)
    {
        mmgr_line_put(out, " curve stepped");
    }
    if (entry->curve == REDDO2D_CURVE_BEZIER)
    {
        mmgr_line_put(out, " curve bezier");
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            mmgr_line_ch(out, ' ');
            dopesheet_number_put(out, (double)entry->bezier[at]);
        }
    }
    mmgr_line_ch(out, '\n');
}

// The places of the keys of a write into `places`, in the order of the text. The answer is their count
static unsigned int dopesheet_places_put(const Reddo2dDopesheetCfg *args, DopesheetPlace *places)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->entries_count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &args->entries[at];
        const long long tick = dopesheet_tick(entry->time);
        const double scaled = args->pivot + ((entry->time - args->pivot) * args->factor);
        const long long moved =
            dopesheet_tick((args->write == REDDO2D_DOPESHEET_SCALED) ? scaled : (entry->time + args->shift));
        const int selected = entry->selected != 0u;
        const int kept = !selected || (args->write == REDDO2D_DOPESHEET_COPIED);
        // a move and a scale put each selected key at its new time, and a copy puts one only where the time changes
        const int copied = selected && (args->write != REDDO2D_DOPESHEET_DELETED) &&
                           ((args->write != REDDO2D_DOPESHEET_COPIED) || (moved != tick));
        places[count] = (DopesheetPlace){tick, at, 0u, REDDO2D_NONE, REDDO2D_NONE};
        // a key is kept or not, and so it adds 1 or 0
        count += (unsigned int)kept;
        places[count] = (DopesheetPlace){moved, at, 1u, REDDO2D_NONE, REDDO2D_NONE};
        count += (unsigned int)copied;
    }
    return count;
}

// The next key and the key before it of each timeline in the `count` places of a write, sorted, into their `next` and
// `previous`. One sort by timeline puts the keys of each timeline together in their order. 1, or 0 where the sort has
// no cell
static int dopesheet_nexts_found(const Reddo2dDopesheetCfg *args, DopesheetPlace *places, unsigned int count)
{
    if (count == 0u)
    {
        return 1;
    }
    DopesheetLink *const links = (DopesheetLink *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)count * sizeof(DopesheetLink), args->owner);
    if (links == NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        links[at] = (DopesheetLink){args->entries[places[at].at].group, at};
    }
    const unsigned int sorted =
        statement_sorted(links, count, sizeof(DopesheetLink), dopesheet_link_order, args->owner);
    for (unsigned int at = 0u; (sorted != REDDO2D_NONE) && (at + 1u < count); at += 1u)
    {
        const int joined = links[at + 1u].group == links[at].group;
        places[links[at].order].next = joined ? links[at + 1u].order : REDDO2D_NONE;
        places[links[at + 1u].order].previous = joined ? links[at].order : REDDO2D_NONE;
    }
    g_platform_guard->buf_release(links, args->owner);
    return sorted != REDDO2D_NONE;
}

// The `count` places of a move or a scale, with each handle of a bezier key kept at its seconds from its key. The
// handle mode Shape of Spine keeps them so. A handle stays inside the new step of its key. A key whose step
// stays, and a key with no next key, keep their handles
static void dopesheet_shapes_kept(const Reddo2dDopesheetCfg *args, const DopesheetPlace *places, unsigned int count)
{
    const int moves = (args->write == REDDO2D_DOPESHEET_MOVED) || (args->write == REDDO2D_DOPESHEET_SCALED);
    for (unsigned int at = 0u; (args->shape != 0u) && moves && (at < count); at += 1u)
    {
        const DopesheetPlace *const place = &places[at];
        Reddo2dDopesheetEntry *const entry = &args->entries[place->at];
        // kept times are far inside the places of a double
        const double step = (place->next != REDDO2D_NONE)
                                ? ((double)(places[place->next].tick - place->tick) / REDDO2D_DOPESHEET_TICKS)
                                : 0.0;
        const double change = step - entry->span;
        const int changed = (change > 1e-9) || (change < -1e-9);
        if (!changed || !(step > 0.0) || !(entry->span > 0.0) || !dopesheet_curve_bezier(entry) ||
            (entry->timeline == REDDO2D_TIMELINE_DEFORM))
        {
            continue;
        }
        dopesheet_curve_made(entry);
        // the old step over the new one, far inside a float for steps of a frame or more
        const float ratio = (float)(entry->span / step);
        for (unsigned int curve = 0u; curve < entry->curves; curve += 1u)
        {
            float *const handles = entry->handles[curve];
            const float out = handles[0] * ratio;
            const float in = (1.0f - handles[2]) * ratio;
            handles[0] = (out < 1.0f) ? out : 1.0f;
            handles[2] = 1.0f - ((in < 1.0f) ? in : 1.0f);
        }
    }
}

// The handles of each automatic key of the `count` places of a write placed against the keys before and after it in
// the write. A key and its moved copy share one record, and the copy places it last
static void dopesheet_automatics_placed(const Reddo2dDopesheetCfg *args, const DopesheetPlace *places,
                                        unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const DopesheetPlace *const place = &places[at];
        Reddo2dDopesheetEntry *const entry = &args->entries[place->at];
        if (entry->automatic == 0u)
        {
            continue;
        }
        const DopesheetPlace *const previous = (place->previous != REDDO2D_NONE) ? &places[place->previous] : NULL;
        const DopesheetPlace *const next = (place->next != REDDO2D_NONE) ? &places[place->next] : NULL;
        // a kept time is far inside the places of a double
        dopesheet_automatic_placed(entry, (double)place->tick / REDDO2D_DOPESHEET_TICKS,
                                   (previous != NULL) ? &args->entries[previous->at] : NULL,
                                   (previous != NULL) ? ((double)previous->tick / REDDO2D_DOPESHEET_TICKS) : 0.0,
                                   (next != NULL) ? &args->entries[next->at] : NULL,
                                   (next != NULL) ? ((double)next->tick / REDDO2D_DOPESHEET_TICKS) : 0.0);
    }
}

// The lines of the key at the place `at` of the write onto `out`. A key with no curve of its own and no state, in the
// text or now, goes as the text had it. Another key puts its statement with its curve and its states again, and the
// other lines as the text had them
static void dopesheet_key_put(const Reddo2dDopesheetCfg *args, const DopesheetPlace *places, unsigned int at)
{
    const DopesheetPlace *const place = &places[at];
    const Reddo2dDopesheetEntry *const entry = &args->entries[place->at];
    VerbaLinea *const out = args->out;
    if ((entry->owned | entry->automatic | entry->separate | entry->said) == 0u)
    {
        (void)mmgr_line_put_n(out, args->text + entry->from, entry->bytes);
        return;
    }
    const unsigned int end = entry->from + entry->bytes;
    unsigned int walk = entry->from;
    for (unsigned int lead = 0u; lead < entry->lead; lead += 1u)
    {
        walk = statement_line(args->text, end, walk).next;
    }
    const StatementLine statement = statement_line(args->text, end, walk);
    // the lines before the statement and its blanks lie inside the key, after its first byte
    (void)mmgr_line_put_n(out, args->text + entry->from, (unsigned int)(statement.text - (args->text + entry->from)));
    const DopesheetPlace *const next = (place->next != REDDO2D_NONE) ? &places[place->next] : NULL;
    // a kept time is far inside the places of a double
    dopesheet_curve_put(out, statement, entry, (double)place->tick / REDDO2D_DOPESHEET_TICKS,
                        (next != NULL) ? &args->entries[next->at] : NULL,
                        (next != NULL) ? ((double)next->tick / REDDO2D_DOPESHEET_TICKS) : 0.0);
    (void)mmgr_line_put_n(out, args->text + statement.next, end - statement.next);
}

int reddo2d_dopesheet_written(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dDopesheetBody *const body = args->body;
    VerbaLinea *const out = args->out;
    // a key gives two places at most: itself and its moved copy
    DopesheetPlace *const places =
        (args->entries_count != 0u)
            ? (DopesheetPlace *)g_platform_guard->temporary_buf_alloc(
                  2ULL * (unsigned long long)args->entries_count * sizeof(DopesheetPlace), args->owner)
            : NULL;
    if ((args->entries_count != 0u) && (places == NULL))
    {
        return 0;
    }
    const unsigned int count = (places != NULL) ? dopesheet_places_put(args, places) : 0u;
    const unsigned int sorted =
        statement_sorted(places, count, sizeof(DopesheetPlace), dopesheet_place_order, args->owner);
    const int linked = (sorted != REDDO2D_NONE) && dopesheet_nexts_found(args, places, count);
    if (linked)
    {
        dopesheet_shapes_kept(args, places, count);
        dopesheet_automatics_placed(args, places, count);
    }
    (void)mmgr_line_put_n(out, args->text, body->head);
    unsigned int line = body->head_lines;
    long long last = -1LL;
    // a key that the write deletes has no line, and the moved copy of a key gives it its line
    for (unsigned int at = 0u; at < args->entries_count; at += 1u)
    {
        args->entries[at].line = REDDO2D_NONE;
    }
    for (unsigned int at = 0u; linked && (at < count); at += 1u)
    {
        Reddo2dDopesheetEntry *const entry = &args->entries[places[at].at];
        if (places[at].tick != last)
        {
            dopesheet_time_put(out, places[at].tick, entry);
            line += 1u;
            last = places[at].tick;
        }
        dopesheet_key_put(args, places, at);
        entry->line = ((places[at].copy != 0u) || (entry->line == REDDO2D_NONE)) ? (line + entry->lead) : entry->line;
        line += entry->lines;
    }
    if (places != NULL)
    {
        g_platform_guard->buf_release(places, args->owner);
    }
    *args->lines_out = line;
    return linked && mmgr_line_ok(out);
}
