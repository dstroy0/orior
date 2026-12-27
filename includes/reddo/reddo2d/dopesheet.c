// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet.c: the rows of the Dopesheet of an animation. One sort puts the keys of each record in the order of their
// places, to find the keys that share one. The next sort puts them in the order of the rows. One walk then puts the row
// of each record, and the row of each timeline of an expanded record
#include "dopesheet_row.h"

#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"

// A key in the order of the sort. It holds the record that has its row, and the place of that record in the order of
// the rows. Then come its item, the number of its attachment from 1, or 0, and its timeline. Then come its place in
// parts, and its place in the table of keys. Last is 1 where another timeline of the record has a key at the same place
typedef struct
{
    unsigned int owner;
    unsigned int rank;
    unsigned int target;
    unsigned int attachment;
    unsigned int timeline;
    unsigned int place;
    unsigned int key;
    unsigned int shared;
} DopesheetOrder;

// The rows as the walk puts them: the skeleton, the sorted keys, and the rows and the keys with their room and count.
// The table is full where a row or a key passes its room
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    const DopesheetOrder *orders;
    Reddo2dDopesheetRow *rows;
    unsigned int rows_room;
    unsigned int rows_count;
    Reddo2dDopesheetKey *keys;
    unsigned int keys_room;
    unsigned int keys_count;
    int full;
} DopesheetWalk;

// the order of the `count` numbers of two keys, the first of them the first to count
static int dopesheet_parts_order(const unsigned int *one, const unsigned int *other, unsigned int count)
{
    int order = 0;
    for (unsigned int part = count; part > 0u; part -= 1u)
    {
        const unsigned int at = part - 1u;
        const int apart = (one[at] < other[at]) ? -1 : ((one[at] > other[at]) ? 1 : 0);
        order = (apart != 0) ? apart : order;
    }
    return order;
}

// The order of two keys in the rows. The record comes first, and then the item, the attachment and the timeline. The
// place and the place in the table of keys come last
static int dopesheet_order(const void *left, const void *right)
{
    const DopesheetOrder *const one = (const DopesheetOrder *)left;
    const DopesheetOrder *const other = (const DopesheetOrder *)right;
    const unsigned int one_parts[6] = {one->rank, one->target, one->attachment, one->timeline, one->place, one->key};
    const unsigned int other_parts[6] = {other->rank,     other->target, other->attachment,
                                         other->timeline, other->place,  other->key};
    return dopesheet_parts_order(one_parts, other_parts, 6u);
}

// the order of two keys by their record and their place, and then by the row of their timeline
static int dopesheet_place_order(const void *left, const void *right)
{
    const DopesheetOrder *const one = (const DopesheetOrder *)left;
    const DopesheetOrder *const other = (const DopesheetOrder *)right;
    const unsigned int one_parts[5] = {one->owner, one->place, one->target, one->attachment, one->timeline};
    const unsigned int other_parts[5] = {other->owner, other->place, other->target, other->attachment, other->timeline};
    return dopesheet_parts_order(one_parts, other_parts, 5u);
}

// 1 where two keys are of one row of a timeline
static int dopesheet_row_same(const DopesheetOrder *one, const DopesheetOrder *other)
{
    return (one->owner == other->owner) && (one->target == other->target) && (one->attachment == other->attachment) &&
           (one->timeline == other->timeline);
}

// The mark `shared` of each of the `count` keys, which the sort put in the order of their records and their places
static void dopesheet_shared_marked(DopesheetOrder *orders, unsigned int count)
{
    unsigned int from = 0u;
    while (from < count)
    {
        unsigned int to = from;
        while ((to < count) && (orders[to].owner == orders[from].owner) && (orders[to].place == orders[from].place))
        {
            to += 1u;
        }
        // the keys of one row stand together, and thus the first and the last differ where there are two rows
        const unsigned int shared = dopesheet_row_same(&orders[from], &orders[to - 1u]) ? 0u : 1u;
        for (unsigned int at = from; at < to; at += 1u)
        {
            orders[at].shared = shared;
        }
        from = to;
    }
}

// a row put where the room holds it. The answer is the row, EMBED_NULL where the table is full
static Reddo2dDopesheetRow *dopesheet_row_put(DopesheetWalk *walk, unsigned int kind, unsigned int target,
                                              unsigned int timeline, unsigned int line)
{
    if (walk->rows_count >= walk->rows_room)
    {
        walk->full = 1;
        return EMBED_NULL;
    }
    Reddo2dDopesheetRow *const row = &walk->rows[walk->rows_count];
    *row = (Reddo2dDopesheetRow){kind, target, timeline, walk->keys_count, 0u, line, 0u, REDDO2D_NONE};
    walk->rows_count += 1u;
    return row;
}

// The sorted keys from `from` to `to` put as the keys of `row`, each where the room holds it. With `shared` at 1, only
// a key that shares its place with another timeline of its record goes in
static void dopesheet_keys_put(DopesheetWalk *walk, Reddo2dDopesheetRow *row, unsigned int from, unsigned int to,
                               int shared)
{
    for (unsigned int at = from; at < to; at += 1u)
    {
        const DopesheetOrder *const order = &walk->orders[at];
        if (shared && (order->shared == 0u))
        {
            continue;
        }
        if (walk->keys_count >= walk->keys_room)
        {
            walk->full = 1;
            return;
        }
        const Reddo2dKey *const key = &walk->skeleton->keys[order->key];
        // a curve of its own comes before the curve of its `time`
        const unsigned int curve = (key->owned != 0u) ? key->own : key->curve;
        walk->keys[walk->keys_count] = (Reddo2dDopesheetKey){order->place / REDDO2D_DOPESHEET_PARTS, order->key, curve,
                                                             key->line, order->place % REDDO2D_DOPESHEET_PARTS};
        walk->keys_count += 1u;
        row->keys += 1u;
    }
}

// whether the record at `target` is in the sorted places at `expanded`, by a binary search
static int dopesheet_expanded(const Reddo2dDopesheetCfg *args, unsigned int target)
{
    unsigned int low = 0u;
    unsigned int high = (args->expanded != EMBED_NULL) ? args->expansions : 0u;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = args->expanded[middle] < target;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return (args->expanded != EMBED_NULL) && (low < args->expansions) && (args->expanded[low] == target);
}

// The row of each record of the `count` sorted keys. A collapsed record has each of its keys. An expanded one has the
// keys that share a place, and the row of each of its timelines follows it
static void dopesheet_records_put(DopesheetWalk *walk, const Reddo2dDopesheetCfg *args, unsigned int count)
{
    unsigned int from = 0u;
    while ((from < count) && !walk->full)
    {
        const unsigned int owner = walk->orders[from].owner;
        unsigned int to = from;
        while ((to < count) && (walk->orders[to].owner == owner))
        {
            to += 1u;
        }
        // the draw order and an event have one timeline each, and their record shows its keys
        const int grouped =
            (REDDO2D_SKELETON_KIND(owner) < REDDO2D_SKELETON_EVENT) || (owner == REDDO2D_DOPESHEET_EVERY);
        Reddo2dDopesheetRow *const record = dopesheet_row_put(walk, REDDO2D_DOPESHEET_RECORD, owner, REDDO2D_NONE,
                                                              walk->skeleton->keys[walk->orders[from].key].line);
        if (record == EMBED_NULL)
        {
            return;
        }
        // the draw order is no item with a statement, and its row keeps the line of its first key
        const unsigned int line = EMBED_CALL(reddo2d_dopesheet_row.line, Reddo2dDopesheetRowCfg,
                                             .skeleton_read = walk->skeleton, .row = record);
        record->line = (line != 0u) ? line : record->line;
        record->expanded = (unsigned int)(grouped && dopesheet_expanded(args, owner));
        dopesheet_keys_put(walk, record, from, to, record->expanded != 0u);
        unsigned int part = (record->expanded != 0u) ? from : to;
        while ((part < to) && !walk->full)
        {
            const DopesheetOrder *const first = &walk->orders[part];
            unsigned int end = part;
            while ((end < to) && dopesheet_row_same(&walk->orders[end], first))
            {
                end += 1u;
            }
            Reddo2dDopesheetRow *const row = dopesheet_row_put(walk, REDDO2D_DOPESHEET_TIMELINE, first->target,
                                                               first->timeline, walk->skeleton->keys[first->key].line);
            if (row != EMBED_NULL)
            {
                row->attachment = (first->attachment != 0u) ? (first->attachment - 1u) : REDDO2D_NONE;
                dopesheet_keys_put(walk, row, part, end, 0);
            }
            part = end;
        }
        from = to;
    }
}

unsigned int reddo2d_dopesheet_made(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    const unsigned int all = animation->keys;
    *args->rows_count_out = 0u;
    *args->keys_count_out = 0u;
    // the cell holds the sorted keys and the room of the sort
    DopesheetOrder *const orders = (all != 0u)
                                       ? (DopesheetOrder *)g_platform_guard->temporary_buf_alloc(
                                             2ULL * (unsigned long long)all * EMBED_SIZEOF(DopesheetOrder), args->owner)
                                       : EMBED_NULL;
    if ((all != 0u) && (orders == EMBED_NULL))
    {
        return REDDO2D_NO_CELL;
    }
    // each key goes in, and the count moves past the keys that show
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < all; at += 1u)
    {
        const unsigned int place = animation->first_key + at;
        const Reddo2dKey *const key = &skeleton->keys[place];
        const unsigned int target =
            EMBED_CALL(reddo2d_dopesheet_row.item, Reddo2dDopesheetRowCfg, .skeleton_read = skeleton,
                       .animation = args->animation, .key_read = key);
        const unsigned int attachment = EMBED_CALL(reddo2d_dopesheet_row.attachment, Reddo2dDopesheetRowCfg,
                                                   .skeleton_read = skeleton, .key_read = key);
        const unsigned int owner = EMBED_CALL(reddo2d_dopesheet_row.owner, Reddo2dDopesheetRowCfg,
                                              .skeleton_read = skeleton, .target = target);
        const unsigned int bone = REDDO2D_SKELETON_INDEX(owner);
        const int ranked = (args->ranks_read != EMBED_NULL) &&
                           (REDDO2D_SKELETON_KIND(owner) == REDDO2D_SKELETON_BONE) && (bone < REDDO2D_BONES);
        orders[count] = (DopesheetOrder){
            owner,
            ranked ? args->ranks_read[bone] : owner,
            target,
            (attachment != REDDO2D_NONE) ? (attachment + 1u) : 0u,
            key->timeline,
            EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg, .seconds = key->time, .fps = skeleton->fps),
            place,
            0u};
        const int kept = (args->key_kept == EMBED_NULL) || args->key_kept(args->kept_context, skeleton, key);
        // a key that shows adds 1, and another adds 0
        count += (unsigned int)(kept != 0);
    }
    if (count > 1u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = orders, .bytes = EMBED_SIZEOF(DopesheetOrder),
                         .scratch = orders + all, .count = count, .order = dopesheet_place_order);
        dopesheet_shared_marked(orders, count);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = orders, .bytes = EMBED_SIZEOF(DopesheetOrder),
                         .scratch = orders + all, .count = count, .order = dopesheet_order);
    }
    DopesheetWalk walk = {skeleton, orders, args->rows_out, args->rows_room, 0u, args->keys_out, args->keys_room,
                          0u,       0};
    Reddo2dDopesheetRow *const overview =
        dopesheet_row_put(&walk, REDDO2D_DOPESHEET_OVERVIEW, REDDO2D_NONE, REDDO2D_NONE, animation->line);
    if (overview != EMBED_NULL)
    {
        dopesheet_keys_put(&walk, overview, 0u, count, 0);
        dopesheet_records_put(&walk, args, count);
    }
    if (orders != EMBED_NULL)
    {
        g_platform_guard->buf_release(orders, args->owner);
    }
    *args->rows_count_out = walk.rows_count;
    *args->keys_count_out = walk.keys_count;
    return walk.full ? REDDO2D_TABLE_FULL : REDDO2D_READ;
}
