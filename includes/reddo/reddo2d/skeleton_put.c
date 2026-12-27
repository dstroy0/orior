// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_put.c: a run of lines of a text put into the tables of its skeleton. The records of the lines that go out
// leave their tables. The read of a skeleton reads the lines that come in, into tables of their own, and their records
// go in at the same place. Each record after them moves, and so does each line after the run.
//
// A place in a table moves as a line does. The names of the run merge into the sorted names once. Then one walk of the
// records that hold a place gives each its new one. A record that goes out and comes in again under its name keeps each
// record that holds its place.
//
// A name that comes or goes can change the parent of the names below it. Those names lie next to each other in the
// sorted names, and they alone find their parent again.
//
// The links of the new records take the place of the old ones too. The strings of the new events go after those of the
// skeleton. The old ones stay in their table until the next whole read, and no record has their place
#include "cellularum_laboro/cellularum_laboro.h"
#include "draw_order.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// The records of one table that a run of lines has. First come the kind of its names, the bytes of a record, and the
// places of its name and of its line in it. Then come the table with its count and its room, and the records that come
// in with their count. Then come the first record that goes out and the
// count of those that go. Then comes the new place of each of them, REDDO2D_NONE for
// one that does not come in again. Last is a byte for each record that comes in, 1 where one goes out for it
typedef struct
{
    unsigned int kind;
    embed_word bytes;
    embed_word name;
    embed_word line;
    unsigned char *table;
    unsigned int *count;
    unsigned int room;
    unsigned char *made;
    unsigned int come;
    unsigned int first;
    unsigned int gone;
    unsigned int *turned;
    unsigned char *again;
} SkeletonPutTable;

#define SKELETON_PUT_TABLES 6u
// the tables whose names have a place, from the kind REDDO2D_SKELETON_BONE on. A tag and a PSD file have none
#define SKELETON_PUT_NAMED 4u
#define SKELETON_PUT_BONES 0u
#define SKELETON_PUT_CONSTRAINTS 2u
#define SKELETON_PUT_EVENTS 3u

_Static_assert((REDDO2D_SKELETON_BONE == 1u) && (REDDO2D_SKELETON_SLOT == 2u) && (REDDO2D_SKELETON_CONSTRAINT == 3u) &&
                   (REDDO2D_SKELETON_EVENT == 4u),
               "the tables of a run go in the order of the kinds of their names");

// A run on its way in: the skeleton, the records of the run with the names after it, and the tables. `moves` is 1 where
// a record gets another place, and `loses` is 1 where one goes and does not come in again. `reorders` is 1
// where the records that come in again have another order. `renames` is 1 where each record that comes in is the
// record of its line, under another name. `orders` is 1 where the run has its own lines alone, in another order
typedef struct
{
    Reddo2dSkeleton *skeleton;
    Reddo2dSkeleton *made;
    SkeletonPutTable tables[SKELETON_PUT_TABLES];
    int moves;
    int loses;
    int reorders;
    int renames;
    int orders;
} SkeletonPut;

// the line of the record `at` of the table
static unsigned int put_line_at(const SkeletonPutTable *table, unsigned int at)
{
    unsigned int line = 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &line, .src = table->table + (at * table->bytes) + table->line,
               .bytes = EMBED_SIZEOF(line));
    return line;
}

// The first record of the table at the line `line` or after it. The records of a table lie in the order of their lines
static unsigned int put_place_found(const SkeletonPutTable *table, unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = *table->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = put_line_at(table, middle) < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return low;
}

// the name of the record `at` of the `records` of the table
static const char *put_name_at(const SkeletonPutTable *table, const unsigned char *records, unsigned int at)
{
    return (const char *)(records + (at * table->bytes) + table->name);
}

// the place `place` of a name after the run, REDDO2D_NONE for a record that goes and does not come in again
static unsigned int put_place_moved(const SkeletonPut *put, unsigned int place)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(place);
    if ((place == REDDO2D_NONE) || (kind == 0u) || (kind > SKELETON_PUT_NAMED))
    {
        return place;
    }
    const SkeletonPutTable *const table = &put->tables[kind - 1u];
    const unsigned int index = REDDO2D_SKELETON_INDEX(place);
    if (index < table->first)
    {
        return place;
    }
    if (index >= (table->first + table->gone))
    {
        // the difference wraps below 0 as unsigned, and a place plus it wraps back
        return place + (table->come - table->gone);
    }
    const unsigned int turned = table->turned[index - table->first];
    return (turned == REDDO2D_NONE) ? REDDO2D_NONE : REDDO2D_SKELETON_PLACE(kind, turned);
}

// The names of the skeleton after the run into `names`, with their count. The names of the run are in order too, and
// one walk of the two merges them. A name of the skeleton that goes out does not go in. 1, or 0 where a name stands
// twice
static int put_names_merged(SkeletonPut *put, Reddo2dNameKey *names, unsigned int *count_out)
{
    const Reddo2dSkeleton *const skeleton = put->skeleton;
    const Reddo2dNameKey *const come = put->made->names;
    const unsigned int come_count = put->made->count.names;
    unsigned int next = 0u;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < skeleton->count.names; at += 1u)
    {
        const Reddo2dNameKey *const old = &skeleton->names[at];
        const unsigned int kind = REDDO2D_SKELETON_KIND(old->place);
        const unsigned int index = REDDO2D_SKELETON_INDEX(old->place);
        const SkeletonPutTable *const table = (kind <= SKELETON_PUT_NAMED) ? &put->tables[kind - 1u] : EMBED_NULL;
        while ((next < come_count) && (skeleton_name_order(&come[next], old) < 0))
        {
            names[count] = come[next];
            count += 1u;
            next += 1u;
        }
        const int same = (next < come_count) && (skeleton_name_order(&come[next], old) == 0);
        if ((table != EMBED_NULL) && (index >= table->first) && (index < (table->first + table->gone)))
        {
            // a name that comes in again under another kind is not the same record
            const int again = put->renames || (same && (REDDO2D_SKELETON_KIND(come[next].place) == kind));
            const unsigned int now = put->renames ? index : (again ? REDDO2D_SKELETON_INDEX(come[next].place) : 0u);
            table->turned[index - table->first] = again ? now : REDDO2D_NONE;
            if (again)
            {
                table->again[now - table->first] = 1u;
            }
            continue;
        }
        if (same)
        {
            return 0;
        }
        names[count] = *old;
        names[count].place = put_place_moved(put, old->place);
        count += 1u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &names[count], .src = &come[next],
               .bytes = (come_count - next) * EMBED_SIZEOF(Reddo2dNameKey));
    *count_out = count + (come_count - next);
    return 1;
}

// What the records that come in again do to the places. One can move, one can go, and their order can change. The
// answer is 1, or 0 for a constraint that comes in again with another kind, as its keys are those of its kind
static int put_turned_fits(SkeletonPut *put)
{
    int fits = 1;
    for (unsigned int each = 0u; each < SKELETON_PUT_NAMED; each += 1u)
    {
        const SkeletonPutTable *const table = &put->tables[each];
        unsigned int last = 0u;
        put->moves = put->moves || (table->come != table->gone);
        for (unsigned int at = 0u; at < table->gone; at += 1u)
        {
            const unsigned int turned = table->turned[at];
            put->loses = put->loses || (turned == REDDO2D_NONE);
            put->moves = put->moves || (turned != (table->first + at));
            if (turned == REDDO2D_NONE)
            {
                continue;
            }
            put->reorders = put->reorders || (turned < last);
            fits = fits && ((each != SKELETON_PUT_CONSTRAINTS) || (put->skeleton->constraints[table->first + at].kind ==
                                                                   put->made->constraints[turned - table->first].kind));
            last = turned;
        }
    }
    return fits;
}

// The place at `place` that a record holds, moved where `moves` is 1. 1, or 0 where the run loses the
// record of the place
static int put_place_turned(const SkeletonPut *put, unsigned int *place, int moves)
{
    const unsigned int turned = put_place_moved(put, *place);
    const int found = (*place == REDDO2D_NONE) || (turned != REDDO2D_NONE);
    *place = moves ? turned : *place;
    return found;
}

// the place at `index` in the table of the kind `kind`, as put_place_turned moves one. A lost one stays as it is
static int put_index_turned(const SkeletonPut *put, unsigned int *index, unsigned int kind, int moves)
{
    unsigned int place = (*index == REDDO2D_NONE) ? REDDO2D_NONE : REDDO2D_SKELETON_PLACE(kind, *index);
    const int found = put_place_turned(put, &place, moves);
    *index = (moves && (place != REDDO2D_NONE)) ? REDDO2D_SKELETON_INDEX(place) : *index;
    return found;
}

// Each place that a record of the skeleton holds, but those of the records that go out, moved where `moves` is 1.
// `links` has the ends of the links of the records that go out. The run can lose the parent of a bone
// and the bone of a `slot`, and put_below finds them again. 1, or 0 where another record holds a place that the run
// loses
static int put_places_turned(const SkeletonPut *put, const unsigned int *links, int moves)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    const SkeletonPutTable *const constraints = &put->tables[SKELETON_PUT_CONSTRAINTS];
    int found = 1;
    for (unsigned int at = 0u; moves && (at < skeleton->count.bones); at += 1u)
    {
        (void)put_index_turned(put, &skeleton->bones[at].parent, REDDO2D_SKELETON_BONE, moves);
    }
    for (unsigned int at = 0u; moves && (at < skeleton->count.slots); at += 1u)
    {
        (void)put_index_turned(put, &skeleton->slots[at].bone, REDDO2D_SKELETON_BONE, moves);
    }
    for (unsigned int at = 0u; at < skeleton->count.links; at += 1u)
    {
        const int goes = (at >= links[0]) && (at < links[1]);
        found = (goes || put_place_turned(put, &skeleton->links[at], moves)) && found;
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const int goes = (at >= constraints->first) && (at < (constraints->first + constraints->gone));
        found = (goes || put_place_turned(put, &skeleton->constraints[at].target, moves)) && found;
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        found = put_index_turned(put, &attachment->slot, REDDO2D_SKELETON_SLOT, moves) && found;
        found = put_index_turned(put, &attachment->end_slot, REDDO2D_SKELETON_SLOT, moves) && found;
    }
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        Reddo2dKey *const key = &skeleton->keys[at];
        found = put_place_turned(put, &key->target, moves) && found;
        // a key of a folder has a byte for each of its slots
        const unsigned int slots =
            (key->timeline == REDDO2D_TIMELINE_FOLDER) ? (unsigned int)key->value[REDDO2D_FOLDER_COUNT] : 0u;
        for (unsigned int each = 0u; each < slots; each += 1u)
        {
            unsigned int slot = (unsigned char)key->name[each];
            found = put_index_turned(put, &slot, REDDO2D_SKELETON_SLOT, moves) && found;
            // the place of a `slot` is below REDDO2D_SLOTS, which one byte holds
            key->name[each] = (char)(unsigned char)slot;
        }
        if (moves && (slots != 0u))
        {
            (void)draw_order_folder_made(key);
        }
    }
    return found;
}

// The bones and the `slot` records whose names lie below `name`, each with its parent found again among the names after
// the run. They go into the tables where `puts` is 1, which then have the run. 1, or 0 where a `slot` has no bone, or
// where a bone comes before its parent
static int put_below(const SkeletonPut *put, const char *name, int puts)
{
    const Reddo2dSkeleton *const made = put->made;
    char front[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = front, .src = name, .bytes = REDDO2D_CHAIN_BYTES);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = front, .cap = REDDO2D_CHAIN_BYTES);
    if ((length + 2u) > REDDO2D_CHAIN_BYTES)
    {
        // no name has room for a dot and a link after this one
        return 1;
    }
    front[length] = '.';
    unsigned int low = 0u;
    unsigned int high = made->count.names;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = EMBED_CALL(memor.cmp, MemoriaCfg, .src = made->names[middle].name, .other = front,
                                     .bytes = REDDO2D_CHAIN_BYTES) < 0;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    int fits = 1;
    for (unsigned int at = low;
         fits && (at < made->count.names) &&
         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = made->names[at].name, .other = front, .bytes = length + 1u) == 0);
         at += 1u)
    {
        const unsigned int kind = REDDO2D_SKELETON_KIND(made->names[at].place);
        const unsigned int index = REDDO2D_SKELETON_INDEX(made->names[at].place);
        if ((kind != REDDO2D_SKELETON_BONE) && (kind != REDDO2D_SKELETON_SLOT))
        {
            continue;
        }
        unsigned int cut = 0u;
        const unsigned int place = skeleton_front(made, made->names[at].name, REDDO2D_SKELETON_BONE, &cut);
        const unsigned int parent = (place == REDDO2D_NONE) ? REDDO2D_NONE : REDDO2D_SKELETON_INDEX(place);
        fits =
            (kind == REDDO2D_SKELETON_SLOT) ? (parent != REDDO2D_NONE) : ((parent == REDDO2D_NONE) || (parent < index));
        if (puts && (kind == REDDO2D_SKELETON_BONE))
        {
            put->skeleton->bones[index].parent = parent;
        }
        if (puts && (kind == REDDO2D_SKELETON_SLOT))
        {
            put->skeleton->slots[index].bone = parent;
        }
    }
    return fits;
}

// Whether no attachment and no key of the skeleton can read as a part of the new name `name`. Such a name ends with the
// word of a timeline, or it goes on from a `slot` with the name of an attachment there
static int put_name_apart(const Reddo2dSkeleton *skeleton, const char *name)
{
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    int apart = 1;
    for (unsigned int at = 0u; (dot != EMBED_NULL) && (at < REDDO2D_TIMELINE_EVENT); at += 1u)
    {
        const char *const word = EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = at);
        // the dot lies inside the name
        apart = apart && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = dot + 1, .other = word,
                                     .cap = REDDO2D_CHAIN_BYTES - 1u - (embed_word)(dot - name));
    }
    unsigned int cut = 0u;
    const unsigned int slot = skeleton_front(skeleton, name, REDDO2D_SKELETON_SLOT, &cut);
    if (!apart || (slot == REDDO2D_NONE))
    {
        return apart;
    }
    const char *const rest = name + cut + 1u;
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = rest, .cap = REDDO2D_CHAIN_BYTES - cut - 1u);
    for (unsigned int at = 0u; apart && (at < skeleton->count.attachments); at += 1u)
    {
        // `rest` ends inside its name, and thus `length` lies inside the name of an attachment
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        apart = (attachment->slot != REDDO2D_SKELETON_INDEX(slot)) ||
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = attachment->name, .other = rest, .bytes = length) != 0) ||
                ((attachment->name[length] != '\0') && (attachment->name[length] != '.'));
    }
    return apart;
}

// The names that come new and the names that the run loses, each with the names below it. `puts` is that of put_below.
// 1, or 0 where the run does not fit
static int put_changed_names(const SkeletonPut *put, const Reddo2dNameKey *lost, unsigned int lost_count, int puts)
{
    const Reddo2dSkeleton *const made = put->made;
    int fits = 1;
    for (unsigned int each = 0u; each < SKELETON_PUT_NAMED; each += 1u)
    {
        const SkeletonPutTable *const table = &put->tables[each];
        for (unsigned int at = 0u; fits && (at < table->come); at += 1u)
        {
            const char *const name = put_name_at(table, table->made, at);
            fits = (table->again[at] != 0u) ||
                   ((puts || put_name_apart(put->skeleton, name)) && put_below(put, name, puts));
        }
    }
    for (unsigned int at = 0u; fits && (at < lost_count); at += 1u)
    {
        fits = put_below(put, lost[at].name, puts);
    }
    // the parent of a bone of the run lies before it, as the read of a whole text has it
    for (unsigned int at = 0u; fits && (at < made->count.bones); at += 1u)
    {
        fits = (made->bones[at].parent == REDDO2D_NONE) ||
               (made->bones[at].parent < (put->tables[SKELETON_PUT_BONES].first + at));
    }
    return fits;
}

// the names of the records that go and do not come in again into `lost`, with their count as the answer
static unsigned int put_names_lost(const SkeletonPut *put, Reddo2dNameKey *lost)
{
    unsigned int count = 0u;
    for (unsigned int each = 0u; each < SKELETON_PUT_NAMED; each += 1u)
    {
        const SkeletonPutTable *const table = &put->tables[each];
        for (unsigned int at = 0u; at < table->gone; at += 1u)
        {
            if (table->turned[at] == REDDO2D_NONE)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lost[count].name,
                           .src = put_name_at(table, table->table, table->first + at), .bytes = REDDO2D_CHAIN_BYTES);
                count += 1u;
            }
        }
    }
    return count;
}

// The links of the constraints that go out into `ends_out`, from the first to past the last. The links of the
// constraints are in the order of their lines, and those of a run lie together. A slider with no bone has no links, and
// thus the find passes it. With no link that goes, the run is empty. It is then before the links of the
// next constraint, or after those of the last one
static void put_links_found(const SkeletonPut *put, unsigned int *ends_out)
{
    const Reddo2dConstraint *const constraints = put->skeleton->constraints;
    const SkeletonPutTable *const table = &put->tables[SKELETON_PUT_CONSTRAINTS];
    const unsigned int past = table->first + table->gone;
    unsigned int before = 0u;
    unsigned int from = REDDO2D_NONE;
    unsigned int to = REDDO2D_NONE;
    for (unsigned int at = 0u; at < *table->count; at += 1u)
    {
        const Reddo2dConstraint *const own = &constraints[at];
        const int linked = own->links != 0u;
        const unsigned int end = own->first_link + own->links;
        before = (linked && (at < table->first)) ? end : before;
        from = (linked && (at >= table->first) && (from == REDDO2D_NONE)) ? own->first_link : from;
        to = (linked && (at >= table->first) && (at < past)) ? end : to;
    }
    ends_out[0] = (from != REDDO2D_NONE) ? from : before;
    ends_out[1] = (to != REDDO2D_NONE) ? to : ends_out[0];
}

// the records of `bytes` bytes at `table` from the place `end` to before `count`, moved by `added` places
static void put_tail_moved(void *table, embed_word bytes, unsigned int count, unsigned int end, unsigned int added)
{
    unsigned char *const records = (unsigned char *)table;
    // the sum wraps back where `added` stands for a count below 0
    const unsigned int to = end + added;
    const MemoriaCfg tail = {
        .dst = records + (to * bytes), .src = records + (end * bytes), .bytes = (count - end) * bytes};
    if (to > end)
    {
        memor.move_up(&tail);
    }
    if (to < end)
    {
        memor.move_down(&tail);
    }
}

// the place `first` of a run of links after a change of the table, which adds `added` from the place `end` on. A record
// with no links has none to move
static void put_link_moved(unsigned int *first, unsigned int links, unsigned int end, unsigned int added)
{
    // the sum wraps below 0 as unsigned, and a place plus the sum wraps back
    *first += ((links != 0u) && (*first >= end)) ? added : 0u;
}

void skeleton_links_replaced(Reddo2dSkeleton *skeleton, Reddo2dSkeleton *made, const unsigned int *links)
{
    const unsigned int end = links[1];
    // the sum wraps below 0 as unsigned, and a count plus the sum wraps back
    const unsigned int added = made->count.links - (end - links[0]);
    put_tail_moved(skeleton->links, EMBED_SIZEOF(unsigned int), skeleton->count.links, end, added);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &skeleton->links[links[0]], .src = made->links,
               .bytes = made->count.links * EMBED_SIZEOF(unsigned int));
    skeleton->count.links += added;
    for (unsigned int at = 0u; at < made->count.constraints; at += 1u)
    {
        made->constraints[at].first_link += links[0];
    }
    // a constraint that goes out has its links before `end`, and they stay
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        put_link_moved(&skeleton->constraints[at].first_link, skeleton->constraints[at].links, end, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        put_link_moved(&skeleton->skins[at].first_link, skeleton->skins[at].links, end, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        put_link_moved(&attachment->first_link, attachment->links, end, added);
        put_link_moved(&attachment->first_bind_link, attachment->binds, end, added);
    }
}

// a line from the line `from` on moved by `added` lines
static void put_line_moved(unsigned int *line, unsigned int from, unsigned int added)
{
    // the sum wraps below 0 as unsigned, and a line plus the sum wraps back
    *line += (*line >= from) ? added : 0u;
}

void skeleton_lines_moved(Reddo2dSkeleton *skeleton, unsigned int from, unsigned int added)
{
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        put_line_moved(&skeleton->bones[at].line, from, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        put_line_moved(&skeleton->slots[at].line, from, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        put_line_moved(&skeleton->constraints[at].line, from, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.events; at += 1u)
    {
        put_line_moved(&skeleton->events[at].line, from, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.tags; at += 1u)
    {
        put_line_moved(&skeleton->tags[at].line, from, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.psds; at += 1u)
    {
        put_line_moved(&skeleton->psds[at].line, from, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.shapes; at += 1u)
    {
        put_line_moved(&skeleton->shapes[at].line, from, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        put_line_moved(&skeleton->keys[at].line, from, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        put_line_moved(&skeleton->skins[at].line, from, added);
        put_line_moved(&skeleton->skins[at].end_line, from, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        put_line_moved(&skeleton->attachments[at].line, from, added);
        put_line_moved(&skeleton->attachments[at].end_line, from, added);
    }
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        put_line_moved(&skeleton->animations[at].line, from, added);
        put_line_moved(&skeleton->animations[at].end_line, from, added);
    }
}

// the texts of each event of the run put after the strings of `skeleton`: 1, or 0 with no room
static int put_strings(Reddo2dSkeleton *skeleton, Reddo2dSkeleton *made, const char *text)
{
    int put = 1;
    for (unsigned int at = 0u; put && (at < made->count.events); at += 1u)
    {
        unsigned int *const own = made->events[at].text;
        put = skeleton_string_put(skeleton, text, &own[0], own[1]) &&
              skeleton_string_put(skeleton, text, &own[2], own[3]);
    }
    return put;
}

// The tables of the run found with the records that go out, and with the names of the run sorted through `spare`.
// `turned` has a place for each line that goes out, and `again` a byte for each line that comes in. 1, or 0 where a
// line of the run is no record of these tables, or where one has no room. A line with no record can open or close a
// block, and only the whole read knows it
static int put_tables_found(const Reddo2dSkeletonCfg *args, SkeletonPut *put, unsigned int lines_come,
                            unsigned int *turned, unsigned char *again, Reddo2dNameKey *spare)
{
    Reddo2dSkeleton *const made = put->made;
    unsigned int gone = 0u;
    unsigned int come = 0u;
    unsigned int names = 0u;
    int fits = 1;
    int beside = 0;
    for (unsigned int each = 0u; each < SKELETON_PUT_TABLES; each += 1u)
    {
        SkeletonPutTable *const table = &put->tables[each];
        table->first = put_place_found(table, args->line);
        table->gone = put_place_found(table, args->line + args->lines_count) - table->first;
        // no line has two records, and thus the places of the tables lie one after another in `turned`
        table->turned = turned + gone;
        table->again = again + come;
        gone += table->gone;
        come += table->come;
        fits = fits && ((*table->count - table->gone + table->come) <= table->room) &&
               (!put->renames || (table->gone == table->come));
        // a new line is in no block where the line before it or after it has a record of these tables
        beside = beside || ((table->first < *table->count) && (put_line_at(table, table->first) == args->line)) ||
                 ((table->first != 0u) && ((put_line_at(table, table->first - 1u) + 1u) == args->line));
        for (unsigned int at = 0u; (each < SKELETON_PUT_NAMED) && (at < table->come); at += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = made->names[names].name,
                       .src = put_name_at(table, table->made, at), .bytes = REDDO2D_CHAIN_BYTES);
            made->names[names].place = REDDO2D_SKELETON_PLACE(table->kind, table->first + at);
            // the records that come in stand at the start of the tables of the run
            made->names[names].scope = skeleton_scope(made, REDDO2D_SKELETON_PLACE(table->kind, at));
            names += 1u;
        }
    }
    made->count.names = names;
    // a run of the same lines in another order has its notes too, and those are no record
    const int whole = put->orders ? ((gone == come) && (args->lines_count == lines_come))
                                  : ((gone == args->lines_count) && (come == lines_come));
    return fits && whole && ((gone != 0u) || beside) &&
           (EMBED_CALL(reddo2d_chain.names_sorted, Reddo2dChainCfg, .keys = made->names, .names_count = names,
                       .scratch = spare) == 0u);
}

// Whether a record of the table that comes in again gives other values than the one that goes out. The `bytes` bytes of
// the values lie at the place `value` of a record
static int put_values_differ(const SkeletonPutTable *table, embed_word value, embed_word bytes)
{
    int differ = 0;
    for (unsigned int at = 0u; !differ && (at < table->gone); at += 1u)
    {
        const unsigned int turned = table->turned[at];
        differ = (turned != REDDO2D_NONE) &&
                 (EMBED_CALL(memor.cmp, MemoriaCfg,
                             .src = table->made + ((embed_word)(turned - table->first) * table->bytes) + value,
                             .other = table->table + ((embed_word)(table->first + at) * table->bytes) + value,
                             .bytes = bytes) != 0);
    }
    return differ;
}

// The records of the run put into the tables, which have room for them, and each place and line after them moved.
// `links` has the ends of the links that go out, and `lost` the names that the run loses
static void put_records(const Reddo2dSkeletonCfg *args, const SkeletonPut *put, unsigned int lines_come,
                        const unsigned int *links, const Reddo2dNameKey *lost, unsigned int lost_count)
{
    Reddo2dSkeleton *const skeleton = put->skeleton;
    const Reddo2dSkeleton *const made = put->made;
    const SkeletonPutTable *const constraints = &put->tables[SKELETON_PUT_CONSTRAINTS];
    const SkeletonPutTable *const events = &put->tables[SKELETON_PUT_EVENTS];
    // the keys take the values that they leave out from their event or their constraint
    const int mixes = put_values_differ(constraints, EMBED_OFFSETOF(Reddo2dConstraint, value),
                                        EMBED_SIZEOF(made->constraints->value));
    const int amounts =
        put_values_differ(events, EMBED_OFFSETOF(Reddo2dEvent, value), EMBED_SIZEOF(made->events->value));
    if (put->moves)
    {
        (void)put_places_turned(put, links, 1);
    }
    if (lines_come != args->lines_count)
    {
        // the difference wraps below 0 as unsigned, and a line plus it wraps back
        skeleton_lines_moved(skeleton, args->line + args->lines_count, lines_come - args->lines_count);
    }
    if ((constraints->gone + constraints->come) != 0u)
    {
        skeleton_links_replaced(skeleton, put->made, links);
    }
    for (unsigned int each = 0u; each < SKELETON_PUT_TABLES; each += 1u)
    {
        const SkeletonPutTable *const table = &put->tables[each];
        // the difference wraps below 0 as unsigned, and a count plus it wraps back
        const unsigned int added = table->come - table->gone;
        put_tail_moved(table->table, table->bytes, *table->count, table->first + table->gone, added);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = table->table + (table->first * table->bytes), .src = table->made,
                   .bytes = table->come * table->bytes);
        *table->count += added;
    }
    if (put->moves || put->renames)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = skeleton->names, .src = made->names,
                   .bytes = made->count.names * EMBED_SIZEOF(Reddo2dNameKey));
        skeleton->count.names = made->count.names;
        (void)put_changed_names(put, lost, lost_count, 1);
    }
    for (unsigned int at = 0u; mixes && (at < constraints->come); at += 1u)
    {
        skeleton_keys_filled(skeleton, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, constraints->first + at));
    }
    for (unsigned int at = 0u; amounts && (at < events->come); at += 1u)
    {
        skeleton_keys_filled(skeleton, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, events->first + at));
    }
}

// the six tables of `skeleton` that a run can change, with the records of `made` that come in
static void put_tables_begun(SkeletonPutTable *tables, Reddo2dSkeleton *skeleton, Reddo2dSkeleton *made)
{
    tables[SKELETON_PUT_BONES] = (SkeletonPutTable){.kind = REDDO2D_SKELETON_BONE,
                                                    .bytes = EMBED_SIZEOF(Reddo2dBone),
                                                    .name = EMBED_OFFSETOF(Reddo2dBone, name),
                                                    .line = EMBED_OFFSETOF(Reddo2dBone, line),
                                                    .table = (unsigned char *)skeleton->bones,
                                                    .count = &skeleton->count.bones,
                                                    .room = skeleton->room.bones,
                                                    .made = (unsigned char *)made->bones,
                                                    .come = made->count.bones};
    tables[1] = (SkeletonPutTable){.kind = REDDO2D_SKELETON_SLOT,
                                   .bytes = EMBED_SIZEOF(Reddo2dSlot),
                                   .name = EMBED_OFFSETOF(Reddo2dSlot, name),
                                   .line = EMBED_OFFSETOF(Reddo2dSlot, line),
                                   .table = (unsigned char *)skeleton->slots,
                                   .count = &skeleton->count.slots,
                                   .room = skeleton->room.slots,
                                   .made = (unsigned char *)made->slots,
                                   .come = made->count.slots};
    tables[SKELETON_PUT_CONSTRAINTS] = (SkeletonPutTable){.kind = REDDO2D_SKELETON_CONSTRAINT,
                                                          .bytes = EMBED_SIZEOF(Reddo2dConstraint),
                                                          .name = EMBED_OFFSETOF(Reddo2dConstraint, name),
                                                          .line = EMBED_OFFSETOF(Reddo2dConstraint, line),
                                                          .table = (unsigned char *)skeleton->constraints,
                                                          .count = &skeleton->count.constraints,
                                                          .room = skeleton->room.constraints,
                                                          .made = (unsigned char *)made->constraints,
                                                          .come = made->count.constraints};
    tables[SKELETON_PUT_EVENTS] = (SkeletonPutTable){.kind = REDDO2D_SKELETON_EVENT,
                                                     .bytes = EMBED_SIZEOF(Reddo2dEvent),
                                                     .name = EMBED_OFFSETOF(Reddo2dEvent, name),
                                                     .line = EMBED_OFFSETOF(Reddo2dEvent, line),
                                                     .table = (unsigned char *)skeleton->events,
                                                     .count = &skeleton->count.events,
                                                     .room = skeleton->room.events,
                                                     .made = (unsigned char *)made->events,
                                                     .come = made->count.events};
    tables[SKELETON_PUT_NAMED] = (SkeletonPutTable){.bytes = EMBED_SIZEOF(Reddo2dTag),
                                                    .name = EMBED_OFFSETOF(Reddo2dTag, name),
                                                    .line = EMBED_OFFSETOF(Reddo2dTag, line),
                                                    .table = (unsigned char *)skeleton->tags,
                                                    .count = &skeleton->count.tags,
                                                    .room = skeleton->room.tags,
                                                    .made = (unsigned char *)made->tags,
                                                    .come = made->count.tags};
    tables[SKELETON_PUT_NAMED + 1u] = (SkeletonPutTable){.bytes = EMBED_SIZEOF(Reddo2dPsd),
                                                         .name = EMBED_OFFSETOF(Reddo2dPsd, path),
                                                         .line = EMBED_OFFSETOF(Reddo2dPsd, line),
                                                         .table = (unsigned char *)skeleton->psds,
                                                         .count = &skeleton->count.psds,
                                                         .room = skeleton->room.psds,
                                                         .made = (unsigned char *)made->psds,
                                                         .come = made->count.psds};
}

// The run of `made` put into the skeleton of `args`, with `lines_come` lines. The answer is REDDO2D_READ, or a refusal
// that leaves the tables as they were
static unsigned int put_run(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made, unsigned int lines_come)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    SkeletonPut put = {.skeleton = skeleton,
                       .made = made,
                       .renames = args->way == REDDO2D_PIECES_RENAME,
                       .orders = args->way == REDDO2D_PIECES_ORDER};
    put_tables_begun(put.tables, skeleton, made);
    // The names after the run come first in the cell, and then the names that the run loses. Then come a place for each
    // line that goes out, and a byte for each line that comes in. The lines of a text under REDDO2D_FILE_BYTES are far
    // inside an embed_word
    const embed_word names_room = (embed_word)skeleton->count.names + lines_come + 1u;
    const embed_word names_bytes = (names_room + args->lines_count) * EMBED_SIZEOF(Reddo2dNameKey);
    Reddo2dNameKey *const names = g_platform_guard->temporary_buf_alloc(
        names_bytes + (((embed_word)args->lines_count + 1u) * EMBED_SIZEOF(unsigned int)) + lines_come + 1u,
        args->owner);
    if (names == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Reddo2dNameKey *const lost = names + names_room;
    unsigned int *const turned = (unsigned int *)(void *)(lost + args->lines_count);
    unsigned char *const again = (unsigned char *)(turned + args->lines_count + 1u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = again, .val = 0, .bytes = (embed_word)lines_come + 1u);
    unsigned int count = 0u;
    unsigned int lost_count = 0u;
    unsigned int links[2] = {0u, 0u};
    int fits = put_tables_found(args, &put, lines_come, turned, again, names) &&
               put_names_merged(&put, names, &count) && put_turned_fits(&put) && (count <= skeleton->room.names);
    if (fits)
    {
        // from here on the names of the run are those of the whole skeleton after it
        made->names = names;
        made->count.names = count;
        fits = skeleton_run_resolved(made, args->text) == REDDO2D_READ;
        // the parents of a rename wait for the last of its pieces, and each bone keeps its own until then
        for (unsigned int at = 0u; put.renames && (at < made->count.bones); at += 1u)
        {
            made->bones[at].parent = skeleton->bones[put.tables[SKELETON_PUT_BONES].first + at].parent;
        }
        lost_count = put_names_lost(&put, lost);
        put_links_found(&put, links);
    }
    fits = fits && put_changed_names(&put, lost, lost_count, 0) && (!put.loses || put_places_turned(&put, links, 0)) &&
           ((skeleton->count.links - (links[1] - links[0]) + made->count.links) <= skeleton->room.links) &&
           ((made->room.strings - 1u) <= (skeleton->room.strings - skeleton->count.strings)) &&
           put_strings(skeleton, made, args->text);
    if (fits)
    {
        put_records(args, &put, lines_come, links, lost, lost_count);
    }
    g_platform_guard->buf_release(names, args->owner);
    // the sort takes a cell of its own, and thus the names go back first
    return !fits ? REDDO2D_UNKNOWN : (put.reorders ? skeleton_places_sorted(skeleton, args->owner) : REDDO2D_READ);
}

// whether a skin placeholder has its statement in the `lines` lines from the line `line` on
static int skeleton_placeholder_at(const Reddo2dSkeleton *skeleton, unsigned int line, unsigned int lines)
{
    int found = 0;
    for (unsigned int at = 0u; !found && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        found = (one->type == REDDO2D_ATTACHMENT_PLACEHOLDER) && (one->line >= line) && (one->line < (line + lines));
    }
    return found;
}

unsigned int reddo2d_skeleton_put(const Reddo2dSkeletonCfg *args)
{
    const StatementLine first = statement_line(args->text, args->length, 0u);
    if ((args->lines_count == 0u) && statement_begins(first, "skin"))
    {
        return skeleton_put_skin_come(args);
    }
    if ((args->lines_count == 0u) && statement_begins(first, "animation"))
    {
        return skeleton_put_animation_come(args);
    }
    const unsigned int block =
        (args->length == 0u) ? skeleton_put_block_found(args->skeleton, args->line, args->lines_count) : REDDO2D_NONE;
    if (block != REDDO2D_NONE)
    {
        if (!skeleton_put_block_taken(args->skeleton, block))
        {
            return REDDO2D_NO_CELL;
        }
        // the sum wraps below 0 as unsigned, and a line plus the sum wraps back
        skeleton_lines_moved(args->skeleton, args->line + args->lines_count, 0u - args->lines_count);
        return REDDO2D_READ;
    }
    Reddo2dSkeletonCounts counts;
    unsigned int answer = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = args->text,
                                     .length = args->length, .counts_out = &counts);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the room that a count of these tables gives is at the most the lines of the run, far inside an embed_word
    void *const cell = g_platform_guard->temporary_buf_alloc(
        (embed_word)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts), args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Reddo2dSkeleton made;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &made);
    const unsigned int head =
        (args->lines_count == 1u) ? skeleton_put_head_found(args->skeleton, args->line) : REDDO2D_NONE;
    if (head != REDDO2D_NONE)
    {
        answer = skeleton_put_headed(args, &made, head);
        g_platform_guard->buf_release(cell, args->owner);
        return answer;
    }
    const unsigned int skin = skeleton_put_skin_found(args->skeleton, args->line, args->lines_count);
    static const char s_placeholder[] = "placeholder ";
    const int placed = ((args->length >= EMBED_SIZEOF(s_placeholder)) &&
                        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text, .other = s_placeholder,
                                    .bytes = EMBED_SIZEOF(s_placeholder) - 1u) == 0)) ||
                       skeleton_placeholder_at(args->skeleton, args->line, args->lines_count);
    if ((skin != REDDO2D_NONE) || placed)
    {
        answer = skeleton_put_skinned(args, &made, skin);
        g_platform_guard->buf_release(cell, args->owner);
        return answer;
    }
    SkeletonRead read = {
        .skeleton = &made, .text = args->text, .walk = 1u, .line = args->line - 1u, .headed = 1, .block = SKELETON_TOP};
    answer = skeleton_walked(&read, 0u, args->length);
    const int plain = (read.block == SKELETON_TOP) && (made.count.skins == 0u) && (made.count.animations == 0u) &&
                      (made.count.attachments == 0u);
    answer = ((answer == REDDO2D_READ) && !plain) ? REDDO2D_UNKNOWN : answer;
    answer = (answer == REDDO2D_READ) ? put_run(args, &made, read.line - (args->line - 1u)) : answer;
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
