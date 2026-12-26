// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_put.c: a run of lines of a text put into the tables of its skeleton. The read of a skeleton reads the lines
// that come in, into tables of their own, against the names that the skeleton has. Each record then takes the place of
// the one whose line it comes in for. The places of a name do not change, and thus each other record stays right.
//
// The links of the new records take the place of the old ones too, and the later links move. The strings of the new
// events go after those of the skeleton. The old ones stay in their table until the next whole read, and no record has
// their place
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// The records of one table that a run of lines has. First come the bytes of a record, and the places of its name and of
// its line in it. Then come the table and its count, and the records that come in with their count
typedef struct
{
    size_t bytes;
    size_t name;
    size_t line;
    unsigned char *table;
    unsigned int count;
    const unsigned char *made;
    unsigned int come;
} SkeletonPutTable;

#define SKELETON_PUT_TABLES 5u

// the line of the record `at` of the table
static unsigned int put_line_at(const SkeletonPutTable *table, unsigned int at)
{
    unsigned int line = 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &line, .src = table->table + (at * table->bytes) + table->line,
               .bytes = sizeof(line));
    return line;
}

// The first record of the table at the line `line` or after it. The records of a table lie in the order of their lines
static unsigned int put_place_found(const SkeletonPutTable *table, unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = table->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = put_line_at(table, middle) < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return low;
}

// Whether the records that come in take the places of those from `first` on, one for one with the same lines and names
static int put_fits(const SkeletonPutTable *table, unsigned int first, unsigned int end)
{
    int fits = (end - first) == table->come;
    for (unsigned int at = 0u; fits && (at < table->come); at += 1u)
    {
        const unsigned char *const old = table->table + ((first + at) * table->bytes);
        const unsigned char *const come = table->made + (at * table->bytes);
        fits = (EMBED_CALL(memor.cmp, MemoriaCfg, .src = old + table->line, .other = come + table->line,
                           .bytes = sizeof(unsigned int)) == 0) &&
               (EMBED_CALL(memor.cmp, MemoriaCfg, .src = old + table->name, .other = come + table->name,
                           .bytes = REDDO2D_CHAIN_BYTES) == 0);
    }
    return fits;
}

// the place `first` of a run of links after a change of the table, which adds `added` from the place `end` on. A record
// with no links has none to move
static void put_link_moved(unsigned int *first, unsigned int links, unsigned int end, unsigned int added)
{
    // the sum wraps below 0 as unsigned, and a place plus the sum wraps back
    *first += ((links != 0u) && (*first >= end)) ? added : 0u;
}

// The links of the constraints of the run put in the place of those of the `made->count.constraints` constraints from
// `first` on. The links of a text lie in the order of its lines, and thus the two runs are one each. Each later link
// moves by the links that the run adds
static void put_links(Reddo2dSkeleton *skeleton, Reddo2dSkeleton *made, unsigned int first)
{
    const unsigned int count = made->count.constraints;
    if (count == 0u)
    {
        return;
    }
    const Reddo2dConstraint *const last = &skeleton->constraints[first + count - 1u];
    const unsigned int from = skeleton->constraints[first].first_link;
    const unsigned int end = last->first_link + last->links;
    // the sum wraps below 0 as unsigned, and a count plus the sum wraps back
    const unsigned int added = made->count.links - (end - from);
    const MemoriaCfg rest = {.dst = &skeleton->links[end + added],
                             .src = &skeleton->links[end],
                             .bytes = (skeleton->count.links - end) * sizeof(unsigned int)};
    if (made->count.links > (end - from))
    {
        memor.move_up(&rest);
    }
    else
    {
        memor.move_down(&rest);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &skeleton->links[from], .src = made->links,
               .bytes = made->count.links * sizeof(unsigned int));
    skeleton->count.links += added;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        made->constraints[at].first_link += from;
    }
    for (unsigned int at = first + count; at < skeleton->count.constraints; at += 1u)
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

// The records of `made` put into the tables of the skeleton of `args`. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN
// where the run is not one for one with the lines that go out
static unsigned int put_records(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    SkeletonPutTable tables[SKELETON_PUT_TABLES] = {
        {sizeof(Reddo2dBone), offsetof(Reddo2dBone, name), offsetof(Reddo2dBone, line),
         (unsigned char *)skeleton->bones, skeleton->count.bones, (unsigned char *)made->bones, made->count.bones},
        {sizeof(Reddo2dSlot), offsetof(Reddo2dSlot, name), offsetof(Reddo2dSlot, line),
         (unsigned char *)skeleton->slots, skeleton->count.slots, (unsigned char *)made->slots, made->count.slots},
        {sizeof(Reddo2dConstraint), offsetof(Reddo2dConstraint, name), offsetof(Reddo2dConstraint, line),
         (unsigned char *)skeleton->constraints, skeleton->count.constraints, (unsigned char *)made->constraints,
         made->count.constraints},
        {sizeof(Reddo2dEvent), offsetof(Reddo2dEvent, name), offsetof(Reddo2dEvent, line),
         (unsigned char *)skeleton->events, skeleton->count.events, (unsigned char *)made->events, made->count.events},
        {sizeof(Reddo2dTag), offsetof(Reddo2dTag, name), offsetof(Reddo2dTag, line), (unsigned char *)skeleton->tags,
         skeleton->count.tags, (unsigned char *)made->tags, made->count.tags}};
    unsigned int places[SKELETON_PUT_TABLES];
    unsigned int lines = 0u;
    int fits = 1;
    for (unsigned int each = 0u; fits && (each < SKELETON_PUT_TABLES); each += 1u)
    {
        places[each] = put_place_found(&tables[each], args->line);
        fits = put_fits(&tables[each], places[each], put_place_found(&tables[each], args->line + args->lines_count));
        lines += tables[each].come;
    }
    // a line with no record of these tables can open or close a block, and only the whole read knows it
    fits = fits && (lines == args->lines_count) &&
           (made->count.links <= (skeleton->room.links - skeleton->count.links)) &&
           ((made->room.strings - 1u) <= (skeleton->room.strings - skeleton->count.strings));
    for (unsigned int at = 0u; fits && (at < made->count.constraints); at += 1u)
    {
        // the keys of a constraint are those of its kind
        fits = made->constraints[at].kind == skeleton->constraints[places[2] + at].kind;
    }
    if (!fits || !put_strings(skeleton, made, args->text))
    {
        return REDDO2D_UNKNOWN;
    }
    put_links(skeleton, made, places[2]);
    // the keys take the values that they leave out from their event or their constraint
    int mixes = 0;
    int amounts = 0;
    for (unsigned int at = 0u; at < made->count.constraints; at += 1u)
    {
        mixes = mixes || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = made->constraints[at].value,
                                     .other = skeleton->constraints[places[2] + at].value,
                                     .bytes = sizeof(made->constraints[at].value)) != 0);
    }
    for (unsigned int at = 0u; at < made->count.events; at += 1u)
    {
        amounts = amounts || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = made->events[at].value,
                                         .other = skeleton->events[places[3] + at].value,
                                         .bytes = sizeof(made->events[at].value)) != 0);
    }
    for (unsigned int each = 0u; each < SKELETON_PUT_TABLES; each += 1u)
    {
        const SkeletonPutTable *const table = &tables[each];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = table->table + (places[each] * table->bytes), .src = table->made,
                   .bytes = table->come * table->bytes);
    }
    for (unsigned int at = 0u; mixes && (at < made->count.constraints); at += 1u)
    {
        skeleton_keys_filled(skeleton, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, places[2] + at));
    }
    for (unsigned int at = 0u; amounts && (at < made->count.events); at += 1u)
    {
        skeleton_keys_filled(skeleton, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, places[3] + at));
    }
    return REDDO2D_READ;
}

unsigned int reddo2d_skeleton_put(const Reddo2dSkeletonCfg *args)
{
    Reddo2dSkeletonCounts counts;
    unsigned int answer = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = args->text,
                                     .length = args->length, .counts_out = &counts);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the room that a count of these tables gives is at the most the lines of the run, far inside a size_t
    void *const cell = g_platform_guard->temporary_buf_alloc(
        (size_t)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts), args->owner);
    if (cell == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Reddo2dSkeleton made;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &made);
    // the names of the run are those of the skeleton
    made.names = args->skeleton->names;
    made.count.names = args->skeleton->count.names;
    SkeletonRead read = {
        .skeleton = &made, .text = args->text, .walk = 1u, .line = args->line - 1u, .headed = 1, .block = SKELETON_TOP};
    answer = skeleton_walked(&read, 0u, args->length);
    // the walk ends at the last line of the run, and a run of other lines would move each line after it
    const int plain = (read.line == ((args->line - 1u) + args->lines_count)) && (read.block == SKELETON_TOP) &&
                      (made.count.skins == 0u) && (made.count.animations == 0u) && (made.count.attachments == 0u);
    answer = ((answer == REDDO2D_READ) && !plain) ? REDDO2D_UNKNOWN : answer;
    answer = (answer == REDDO2D_READ) ? skeleton_run_resolved(&made, args->text) : answer;
    answer = (answer == REDDO2D_READ) ? put_records(args, &made) : answer;
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
