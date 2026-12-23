// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet.c: the rows of the Dopesheet of an animation. One sort puts the keys of the animation in the order of their
// record, their timeline and their frame. One walk of the sorted keys then puts the row of each record, and the row of
// each timeline of an expanded record
#include "dopesheet.h"

#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"
#include "tree.h"

// A key in the order of the sort: its record, its timeline, its frame, and its place in the table of keys
typedef struct
{
    unsigned int target;
    unsigned int timeline;
    unsigned int frame;
    unsigned int key;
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

// the order of two keys: by record, then by timeline, then by frame, then by their place in the table of keys
static int dopesheet_order(const void *left, const void *right)
{
    const DopesheetOrder *const one = (const DopesheetOrder *)left;
    const DopesheetOrder *const other = (const DopesheetOrder *)right;
    const unsigned int one_parts[4] = {one->target, one->timeline, one->frame, one->key};
    const unsigned int other_parts[4] = {other->target, other->timeline, other->frame, other->key};
    int order = 0;
    for (unsigned int part = 4u; part > 0u; part -= 1u)
    {
        const unsigned int at = part - 1u;
        const int apart = (one_parts[at] < other_parts[at]) ? -1 : ((one_parts[at] > other_parts[at]) ? 1 : 0);
        order = (apart != 0) ? apart : order;
    }
    return order;
}

// the frame of the time `time` at `fps`, rounded, and 0 for a time before 0
static unsigned int dopesheet_frame(double time, double fps)
{
    const double frames = time * fps;
    // a frame of an animation is far inside an unsigned int
    return (frames > 0.0) ? (unsigned int)(frames + 0.5) : 0u;
}

// the name of the record of the draw order, as Spine has it
static const char s_draw_order[] = "Draw Order";

// the line of the record at `target`, a bone, a `slot`, a constraint or an event
static unsigned int dopesheet_record_line(const Reddo2dSkeleton *skeleton, unsigned int target)
{
    const unsigned int index = REDDO2D_SKELETON_INDEX(target);
    switch (REDDO2D_SKELETON_KIND(target))
    {
    case REDDO2D_SKELETON_BONE:
        return skeleton->bones[index].line;
    case REDDO2D_SKELETON_SLOT:
        return skeleton->slots[index].line;
    case REDDO2D_SKELETON_CONSTRAINT:
        return skeleton->constraints[index].line;
    default:
        return skeleton->events[index].line;
    }
}

// a row put where the room holds it. The answer is the row, NULL where the table is full
static Reddo2dDopesheetRow *dopesheet_row_put(DopesheetWalk *walk, unsigned int kind, unsigned int target,
                                              unsigned int timeline, unsigned int line)
{
    if (walk->rows_count >= walk->rows_room)
    {
        walk->full = 1;
        return NULL;
    }
    Reddo2dDopesheetRow *const row = &walk->rows[walk->rows_count];
    *row = (Reddo2dDopesheetRow){kind, target, timeline, walk->keys_count, 0u, line, 0u};
    walk->rows_count += 1u;
    return row;
}

// The sorted keys from `from` to `to` put as the keys of `row`, each where the room holds it
static void dopesheet_keys_put(DopesheetWalk *walk, Reddo2dDopesheetRow *row, unsigned int from, unsigned int to)
{
    for (unsigned int at = from; at < to; at += 1u)
    {
        if (walk->keys_count >= walk->keys_room)
        {
            walk->full = 1;
            return;
        }
        const DopesheetOrder *const order = &walk->orders[at];
        const Reddo2dKey *const key = &walk->skeleton->keys[order->key];
        // a curve of its own comes before the curve of its `time`
        const unsigned int curve = (key->owned != 0u) ? key->own : key->curve;
        walk->keys[walk->keys_count] = (Reddo2dDopesheetKey){order->frame, order->key, curve, key->line};
        walk->keys_count += 1u;
        row->keys += 1u;
    }
}

// whether the record at `target` is in the sorted places at `expanded`, by a binary search
static int dopesheet_expanded(const Reddo2dDopesheetCfg *args, unsigned int target)
{
    unsigned int low = 0u;
    unsigned int high = (args->expanded != NULL) ? args->expansions : 0u;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = args->expanded[middle] < target;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return (args->expanded != NULL) && (low < args->expansions) && (args->expanded[low] == target);
}

// The row of each record of the `count` sorted keys, with each of its keys. The row of each timeline of an expanded
// record follows it, with the keys of that timeline
static void dopesheet_records_put(DopesheetWalk *walk, const Reddo2dDopesheetCfg *args, unsigned int count)
{
    unsigned int from = 0u;
    while ((from < count) && !walk->full)
    {
        const unsigned int target = walk->orders[from].target;
        unsigned int to = from;
        while ((to < count) && (walk->orders[to].target == target))
        {
            to += 1u;
        }
        const int drawn = target == REDDO2D_DOPESHEET_DRAW_ORDER;
        const unsigned int line =
            drawn ? walk->skeleton->keys[walk->orders[from].key].line : dopesheet_record_line(walk->skeleton, target);
        Reddo2dDopesheetRow *const record =
            dopesheet_row_put(walk, REDDO2D_DOPESHEET_RECORD, target, REDDO2D_NONE, line);
        if (record == NULL)
        {
            return;
        }
        dopesheet_keys_put(walk, record, from, to);
        record->expanded = (unsigned int)(!drawn && dopesheet_expanded(args, target));
        unsigned int part = (record->expanded != 0u) ? from : to;
        while ((part < to) && !walk->full)
        {
            const unsigned int timeline = walk->orders[part].timeline;
            unsigned int end = part;
            while ((end < to) && (walk->orders[end].timeline == timeline))
            {
                end += 1u;
            }
            Reddo2dDopesheetRow *const row = dopesheet_row_put(walk, REDDO2D_DOPESHEET_TIMELINE, target, timeline,
                                                               walk->skeleton->keys[walk->orders[part].key].line);
            if (row != NULL)
            {
                dopesheet_keys_put(walk, row, part, end);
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
                                             2ULL * (unsigned long long)all * sizeof(DopesheetOrder), args->owner)
                                       : NULL;
    if ((all != 0u) && (orders == NULL))
    {
        return REDDO2D_NO_CELL;
    }
    // each key goes in, and the count moves past the keys that show
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < all; at += 1u)
    {
        const unsigned int place = animation->first_key + at;
        const Reddo2dKey *const key = &skeleton->keys[place];
        // the keys of the draw order of each `slot` go on one record
        const int drawn = key->timeline == REDDO2D_TIMELINE_DRAWORDER;
        orders[count] = (DopesheetOrder){drawn ? REDDO2D_DOPESHEET_DRAW_ORDER : key->target, key->timeline,
                                         dopesheet_frame(key->time, skeleton->fps), place};
        const int kept = (args->key_kept == NULL) || args->key_kept(skeleton, key);
        // a key that shows adds 1, and another adds 0
        count += (unsigned int)(kept != 0);
    }
    if (count > 1u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = orders, .bytes = sizeof(DopesheetOrder),
                         .scratch = orders + all, .count = count, .order = dopesheet_order);
    }
    DopesheetWalk walk = {skeleton, orders, args->rows_out, args->rows_room, 0u, args->keys_out, args->keys_room,
                          0u,       0};
    Reddo2dDopesheetRow *const overview =
        dopesheet_row_put(&walk, REDDO2D_DOPESHEET_OVERVIEW, REDDO2D_NONE, REDDO2D_NONE, animation->line);
    if (overview != NULL)
    {
        dopesheet_keys_put(&walk, overview, 0u, count);
        dopesheet_records_put(&walk, args, count);
    }
    if (orders != NULL)
    {
        g_platform_guard->buf_release(orders, args->owner);
    }
    *args->rows_count_out = walk.rows_count;
    *args->keys_count_out = walk.keys_count;
    return walk.full ? REDDO2D_TABLE_FULL : REDDO2D_READ;
}

const char *reddo2d_dopesheet_name(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dDopesheetRow *const row = args->row;
    if (row->kind == REDDO2D_DOPESHEET_OVERVIEW)
    {
        return skeleton->animations[args->animation].name;
    }
    if (row->kind == REDDO2D_DOPESHEET_TIMELINE)
    {
        return EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = row->timeline);
    }
    if (row->target == REDDO2D_DOPESHEET_DRAW_ORDER)
    {
        return s_draw_order;
    }
    // the kinds of the table of names map to the kinds of the tree, each record of its own kind
    static const unsigned int s_tree_kinds[REDDO2D_SKELETON_EVENT + 1u] = {
        REDDO2D_TREE_BONE, REDDO2D_TREE_BONE, REDDO2D_TREE_SLOT, REDDO2D_TREE_CONSTRAINT, REDDO2D_TREE_EVENT};
    const unsigned int kind = REDDO2D_SKELETON_KIND(row->target);
    const Reddo2dTreeRow tree = {s_tree_kinds[(kind <= REDDO2D_SKELETON_EVENT) ? kind : REDDO2D_SKELETON_BONE],
                                 REDDO2D_SKELETON_INDEX(row->target), 0u, 0u};
    return EMBED_CALL(reddo2d_tree.name, Reddo2dTreeCfg, .skeleton_read = skeleton, .row = &tree);
}

const char *reddo2d_dopesheet_record(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int target = args->row->target;
    const unsigned int index = REDDO2D_SKELETON_INDEX(target);
    if (args->row->kind == REDDO2D_DOPESHEET_OVERVIEW)
    {
        return "";
    }
    if (target == REDDO2D_DOPESHEET_DRAW_ORDER)
    {
        return s_draw_order;
    }
    switch (REDDO2D_SKELETON_KIND(target))
    {
    case REDDO2D_SKELETON_BONE:
        return skeleton->bones[index].name;
    case REDDO2D_SKELETON_SLOT:
        return skeleton->slots[index].name;
    case REDDO2D_SKELETON_CONSTRAINT:
        return skeleton->constraints[index].name;
    default:
        return skeleton->events[index].name;
    }
}
