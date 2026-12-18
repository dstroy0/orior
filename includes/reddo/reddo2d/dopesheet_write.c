// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_write.c: the keys of the Dopesheet written into the text of their animation. The take splits the body of
// the animation into its head and its keys, each key with the lines under it. The write sorts the keys by their times
// once, and writes a `time` before each time with keys. The lines of each key go back as the text had them.
//
// A time keeps REDDO2D_DOPESHEET_TICKS places after the point, and two keys at the same kept time share one `time`.
// That `time` takes the curve of the first of them in the order of the text
#include "dopesheet.h"

#include "statement.h"

// A key in the order of a write: its kept time, its place in the keys, and 1 for the moved copy of a selected key
typedef struct
{
    long long tick;
    unsigned int at;
    unsigned int copy;
} DopesheetPlace;

// the time `time` kept at REDDO2D_DOPESHEET_TICKS places after the point, and 0 for a time before 0
static long long dopesheet_tick(double time)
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

// A key of a take: the line of its statement from 1, and its place in the keys of the skeleton
typedef struct
{
    unsigned int line;
    unsigned int key;
} DopesheetLine;

// the order of two keys of a take: by the line of their statement, then by their place
static int dopesheet_line_order(const void *left, const void *right)
{
    const DopesheetLine *const one = (const DopesheetLine *)left;
    const DopesheetLine *const other = (const DopesheetLine *)right;
    const int lines = (one->line < other->line) ? -1 : ((one->line > other->line) ? 1 : 0);
    return (lines != 0) ? lines : ((one->key < other->key) ? -1 : ((one->key > other->key) ? 1 : 0));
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
    const Reddo2dKey *const key = &walk->keys[walk->lines[walk->key].key];
    const unsigned int from = (walk->lead_from != REDDO2D_NONE) ? walk->lead_from : (line.at - body->from);
    Reddo2dDopesheetEntry *const entry = &args->entries_out[*args->entries_count_out];
    *entry = (Reddo2dDopesheetEntry){key->time,
                                     key->curve,
                                     {key->bezier[0], key->bezier[1], key->bezier[2], key->bezier[3]},
                                     from,
                                     line.next - body->from - from,
                                     walk->lead_lines + 1u,
                                     walk->lead_lines,
                                     number,
                                     0u,
                                     0u};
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
    for (unsigned int key = 0u; key < animation->keys; key += 1u)
    {
        const unsigned int place = animation->first_key + key;
        lines[key] = (DopesheetLine){skeleton->keys[place].line, place};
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

// the number `number` onto `out` at REDDO2D_DOPESHEET_TICKS places after the point, with no sign of a rounded 0
static void dopesheet_number_put(VerbaLinea *out, double number)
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
        const long long moved = dopesheet_tick(entry->time + args->shift);
        const int selected = entry->selected != 0u;
        const int kept = !selected || (args->write == REDDO2D_DOPESHEET_COPIED);
        const int copied = selected && (args->write != REDDO2D_DOPESHEET_DELETED) &&
                           ((args->write == REDDO2D_DOPESHEET_MOVED) || (moved != tick));
        places[count] = (DopesheetPlace){tick, at, 0u};
        // a key is kept or not, and so it adds 1 or 0
        count += (unsigned int)kept;
        places[count] = (DopesheetPlace){moved, at, 1u};
        count += (unsigned int)copied;
    }
    return count;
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
    (void)mmgr_line_put_n(out, args->text, body->head);
    unsigned int line = body->head_lines;
    long long last = -1LL;
    // a key that the write deletes has no line, and the moved copy of a key gives it its line
    for (unsigned int at = 0u; at < args->entries_count; at += 1u)
    {
        args->entries[at].line = REDDO2D_NONE;
    }
    for (unsigned int at = 0u; (sorted != REDDO2D_NONE) && (at < count); at += 1u)
    {
        Reddo2dDopesheetEntry *const entry = &args->entries[places[at].at];
        if (places[at].tick != last)
        {
            dopesheet_time_put(out, places[at].tick, entry);
            line += 1u;
            last = places[at].tick;
        }
        (void)mmgr_line_put_n(out, args->text + entry->from, entry->bytes);
        entry->line = ((places[at].copy != 0u) || (entry->line == REDDO2D_NONE)) ? (line + entry->lead) : entry->line;
        line += entry->lines;
    }
    if (places != NULL)
    {
        g_platform_guard->buf_release(places, args->owner);
    }
    *args->lines_out = line;
    return (sorted != REDDO2D_NONE) && mmgr_line_ok(out);
}
