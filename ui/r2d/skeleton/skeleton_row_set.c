// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_row_set.c: the bones and the events whose rows the Dopesheet or the Graph shows
#include "skeleton_row_set.h"

#include "../../../includes/reddo/reddo2d/edit_tree.h"
#include "skeleton_sorted.h"
#include "skeleton_tree_find.h"

#include "memoria_operor/memoria_operor.h"

// the place of the identity `id` among the `count` ones at `ids`, and `count` for none
static unsigned int row_set_at(const unsigned long long *ids, unsigned int count, unsigned long long id)
{
    unsigned int at = 0u;
    while ((at < count) && (ids[at] != id))
    {
        at += 1u;
    }
    return at;
}

// The record that shows the keys of the node `node`, a place of the table of names, or REDDO2D_NONE for a node with no
// row. `drawn` takes 1 for a node of a `slot`
static unsigned int row_set_owner(const Reddo2dSkeleton *skeleton, unsigned int node, unsigned int *drawn)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(node);
    const unsigned int index = REDDO2D_SKELETON_INDEX(node);
    const int attached = ((kind == REDDO2D_NODE_ATTACHMENT) || (kind == REDDO2D_NODE_PLACEHOLDER)) &&
                         (index < skeleton->count.attachments);
    const unsigned int target =
        attached ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, skeleton->attachments[index].slot) : node;
    const unsigned int own = REDDO2D_SKELETON_KIND(target);
    *drawn |= (own == REDDO2D_SKELETON_SLOT) ? 1u : 0u;
    if ((own < REDDO2D_SKELETON_BONE) || (own > REDDO2D_SKELETON_EVENT))
    {
        return REDDO2D_NONE;
    }
    return EMBED_CALL(reddo2d_dopesheet_row.owner, Reddo2dDopesheetRowCfg, .skeleton_read = skeleton, .target = target);
}

// the identity of the row of the record `owner` in the tree, 0 for none
static unsigned long long row_set_id(const R2dSkeletonRowSetCfg *args, unsigned int owner)
{
    // the kinds of the tree for the kinds of the table of names, each record of its own kind
    static const unsigned int s_kinds[REDDO2D_SKELETON_EVENT + 1u] = {
        REDDO2D_TREE_KINDS, REDDO2D_TREE_BONE, REDDO2D_TREE_SLOT, REDDO2D_TREE_CONSTRAINT, REDDO2D_TREE_EVENT};
    if (owner == REDDO2D_NONE)
    {
        return 0ULL;
    }
    const unsigned int row =
        EMBED_CALL(r2d_skeleton_tree_find.placed, R2dSkeletonTreeFindCfg, .rows_read = args->rows_read,
                   .places_read = args->tree_places_read, .count = args->rows,
                   .kind = s_kinds[REDDO2D_SKELETON_KIND(owner)], .place = REDDO2D_SKELETON_INDEX(owner));
    return (row < args->rows) ? args->rows_read[row].id : 0ULL;
}

void r2d_skeleton_row_set_chosen(const R2dSkeletonRowSetCfg *args)
{
    R2dSkeletonRowSet *const set = args->set;
    unsigned long long fresh[R2D_SKELETON_ROW_SET];
    unsigned int count = 0u;
    unsigned int drawn = args->drawn;
    int full = 0;
    for (unsigned int at = 0u; !full && (at < args->nodes_count); at += 1u)
    {
        const unsigned long long id =
            row_set_id(args, row_set_owner(args->skeleton_read, args->nodes_read[at], &drawn));
        if ((id == 0ULL) || (row_set_at(fresh, count, id) < count))
        {
            continue;
        }
        full = count >= R2D_SKELETON_ROW_SET;
        if (!full)
        {
            fresh[count] = id;
            count += 1u;
        }
    }
    count = full ? 0u : count;
    set->drawn = full ? 0u : drawn;
    // an order of the rows goes where a record comes in, and else it stays
    set->count = ((set->ordered != 0u) && (count != 0u)) ? 0u : set->count;
    set->ordered = (count != 0u) ? 0u : set->ordered;
    if (set->ordered != 0u)
    {
        return;
    }
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        // each record that stays moves down over those that go
        set->ids[kept] = set->ids[at];
        kept += (row_set_at(fresh, count, set->ids[at]) < count) ? 1u : 0u;
    }
    const unsigned int stays = kept;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (row_set_at(set->ids, stays, fresh[at]) == stays)
        {
            set->ids[kept] = fresh[at];
            kept += 1u;
        }
    }
    set->count = kept;
}

void r2d_skeleton_row_set_placed(const R2dSkeletonRowSetCfg *args)
{
    const R2dSkeletonRowSet *const set = args->set_read;
    R2dSkeletonRowPlaces *const places = args->places_out;
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        // a bone out of the set comes after each bone of the set
        places->ranks[bone] = R2D_SKELETON_ROW_SET + bone;
    }
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        const unsigned int row =
            EMBED_CALL(r2d_skeleton_tree_find.identified, R2dSkeletonTreeFindCfg, .rows_read = args->rows_read,
                       .places_read = args->tree_places_read, .count = args->rows, .id = set->ids[at]);
        const unsigned int node =
            (row < args->rows)
                ? EMBED_CALL(r2d_skeleton_tree_find.node, R2dSkeletonTreeFindCfg, .rows_read = args->rows_read,
                             .places_read = args->tree_places_read, .count = args->rows, .at = row)
                : REDDO2D_NONE;
        places->places[count] = node;
        if ((node != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(node) == REDDO2D_SKELETON_BONE) &&
            (REDDO2D_SKELETON_INDEX(node) < REDDO2D_BONES))
        {
            places->ranks[REDDO2D_SKELETON_INDEX(node)] = count;
        }
        count += (node != REDDO2D_NONE) ? 1u : 0u;
    }
    // an `ordered` set gives the ranks alone
    places->count = (set->ordered != 0u) ? 0u
                                         : EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg,
                                                      .dst = places->places, .count = count, .owner = args->owner);
    places->drawn = set->drawn;
    places->each = ((places->count == 0u) && (set->drawn == 0u)) ? 1u : 0u;
}

int r2d_skeleton_row_set_shows(const R2dSkeletonRowSetCfg *args)
{
    const R2dSkeletonRowPlaces *const places = args->placed_read;
    const Reddo2dKey *const key = args->key_read;
    if (places->each != 0u)
    {
        return 1;
    }
    if ((key->timeline == REDDO2D_TIMELINE_DRAWORDER) || (key->timeline == REDDO2D_TIMELINE_FOLDER))
    {
        return places->drawn != 0u;
    }
    // a key of each global constraint shows with the bone of any one of them
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const int every = REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_EVERY;
    int shows = 0;
    for (unsigned int at = 0u; every && !shows && (at < skeleton->count.constraints); at += 1u)
    {
        const int global = (EMBED_CALL(reddo2d_skeleton.keyed_place, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                       .constraint = at, .timeline = key->timeline) == key->target) ||
                           ((key->timeline == REDDO2D_TIMELINE_RESET) &&
                            (skeleton->constraints[at].kind == REDDO2D_CONSTRAINT_PHYSICS));
        const unsigned int bone =
            EMBED_CALL(reddo2d_dopesheet_row.owner, Reddo2dDopesheetRowCfg, .skeleton_read = skeleton,
                       .target = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, at));
        shows = global && EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = places->places,
                                     .count = places->count, .bytes = sizeof(unsigned int), .name = bone);
    }
    if (every)
    {
        return shows;
    }
    const unsigned int owner = EMBED_CALL(reddo2d_dopesheet_row.owner, Reddo2dDopesheetRowCfg,
                                          .skeleton_read = args->skeleton_read, .target = key->target);
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = places->places, .count = places->count,
                      .bytes = sizeof(unsigned int), .name = owner);
}

unsigned int r2d_skeleton_row_set_landed(const R2dSkeletonRowSetCfg *args)
{
    const unsigned int *const starts = args->starts_read;
    const unsigned int rows = starts[args->from + 1u] - starts[args->from];
    unsigned int to = args->from;
    // down past each bone whose rows go up over the first row of the moved bone
    while ((to + 1u < args->nodes_count) && ((args->row + rows) >= starts[to + 2u]))
    {
        to += 1u;
    }
    // up over each bone whose first row the moved bone takes
    while ((to > 0u) && (to <= args->from) && (args->row < (starts[to - 1u] + rows)))
    {
        to -= 1u;
    }
    return to;
}

void r2d_skeleton_row_set_moved(const R2dSkeletonRowSetCfg *args)
{
    R2dSkeletonRowSet *const set = args->set;
    if ((set->count == 0u) || (set->ordered != 0u))
    {
        set->count = 0u;
        set->ordered = 1u;
        for (unsigned int at = 0u; (at < args->nodes_count) && (set->count < R2D_SKELETON_ROW_SET); at += 1u)
        {
            set->ids[set->count] = row_set_id(args, args->nodes_read[at]);
            set->count += (set->ids[set->count] != 0ULL) ? 1u : 0u;
        }
    }
    const unsigned int to = row_set_at(set->ids, set->count, row_set_id(args, args->nodes_read[args->to]));
    unsigned int at = row_set_at(set->ids, set->count, row_set_id(args, args->nodes_read[args->from]));
    if ((at >= set->count) || (to >= set->count))
    {
        return;
    }
    // the bone changes places with its neighbor up to its new place, and each bone between moves by one
    while (at != to)
    {
        const unsigned int next = (at < to) ? (at + 1u) : (at - 1u);
        const unsigned long long id = set->ids[at];
        set->ids[at] = set->ids[next];
        set->ids[next] = id;
        at = next;
    }
}

int r2d_skeleton_row_set_same(const R2dSkeletonRowSetCfg *args)
{
    const R2dSkeletonRowSet *const one = args->set_read;
    const R2dSkeletonRowSet *const other = args->other_read;
    // the count is at most R2D_SKELETON_ROW_SET, and thus the bytes are inside the table
    return (one->count == other->count) && (one->drawn == other->drawn) && (one->ordered == other->ordered) &&
           ((one->count == 0u) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->ids, .other = other->ids,
                                              .bytes = (size_t)one->count * sizeof(one->ids[0])) == 0));
}
