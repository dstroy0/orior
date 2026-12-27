// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_find.c: the finds in the rows of the tree
#include "skeleton_tree_find.h"

#include "../../../includes/reddo/reddo2d/edit_tree.h"

#include "cellularum_laboro/cellularum_laboro.h"

unsigned int r2d_skeleton_tree_find_lined(const R2dSkeletonTreeFindCfg *args)
{
    unsigned int row = (args->line != 0ULL) ? 0u : args->count;
    while ((row < args->count) && ((((args->kinds >> args->rows_read[row].kind) & 1u) == 0u) ||
                                   ((unsigned long long)args->rows_read[row].line != args->line)))
    {
        row += 1u;
    }
    return row;
}

unsigned int r2d_skeleton_tree_find_placed(const R2dSkeletonTreeFindCfg *args)
{
    // the row of a group comes before the rows of the same record under a skin
    unsigned int row = 0u;
    while ((row < args->count) &&
           ((args->rows_read[row].kind != args->kind) || (args->places_read[row] != args->place)))
    {
        row += 1u;
    }
    return row;
}

// the name of the record of the row of the kind `kind` at the place `place`, EMBED_NULL for none
static const char *find_record_name(const Reddo2dSkeleton *skeleton, unsigned int kind, unsigned int place)
{
    if (kind == REDDO2D_TREE_EVENT)
    {
        return (place < skeleton->count.events) ? skeleton->events[place].name : EMBED_NULL;
    }
    if (kind == REDDO2D_TREE_CONSTRAINT)
    {
        return (place < skeleton->count.constraints) ? skeleton->constraints[place].name : EMBED_NULL;
    }
    return ((kind == REDDO2D_TREE_SKIN) && (place < skeleton->count.skins)) ? skeleton->skins[place].name : EMBED_NULL;
}

unsigned int r2d_skeleton_tree_find_named(const R2dSkeletonTreeFindCfg *args)
{
    unsigned int found = args->count;
    for (unsigned int row = 0u; (found == args->count) && (row < args->count); row += 1u)
    {
        const char *const name = (args->rows_read[row].kind == args->kind)
                                     ? find_record_name(args->skeleton_read, args->kind, args->places_read[row])
                                     : EMBED_NULL;
        const int own = (name != EMBED_NULL) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = args->name,
                                                           .cap = REDDO2D_CHAIN_BYTES);
        found = own ? row : found;
    }
    return found;
}

unsigned int r2d_skeleton_tree_find_identified(const R2dSkeletonTreeFindCfg *args)
{
    unsigned int row = (args->id != 0ULL) ? 0u : args->count;
    while ((row < args->count) && (args->rows_read[row].id != args->id))
    {
        row += 1u;
    }
    return row;
}

unsigned int r2d_skeleton_tree_find_animation(const R2dSkeletonTreeFindCfg *args)
{
    unsigned int row = 0u;
    while ((row < args->count) && ((args->rows_read[row].kind != REDDO2D_TREE_ANIMATION) ||
                                   !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->rows_read[row].name,
                                               .other = args->name, .cap = REDDO2D_CHAIN_BYTES)))
    {
        row += 1u;
    }
    *args->ordinal_out = (row < args->count) ? args->places_read[row] : REDDO2D_NONE;
    return row;
}

unsigned int r2d_skeleton_tree_find_foldered(const R2dSkeletonTreeFindCfg *args)
{
    unsigned int row = 0u;
    while ((row < args->count) &&
           ((args->rows_read[row].kind != REDDO2D_TREE_FOLDER) || (args->rows_read[row].records != args->kind) ||
            !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->rows_read[row].name, .other = args->name,
                        .cap = REDDO2D_CHAIN_BYTES)))
    {
        row += 1u;
    }
    return row;
}

unsigned int r2d_skeleton_tree_find_node(const R2dSkeletonTreeFindCfg *args)
{
    static const unsigned int s_kinds[REDDO2D_TREE_KINDS] = {[REDDO2D_TREE_BONE] = REDDO2D_SKELETON_BONE,
                                                             [REDDO2D_TREE_SLOT] = REDDO2D_SKELETON_SLOT,
                                                             [REDDO2D_TREE_ATTACHMENT] = REDDO2D_NODE_ATTACHMENT,
                                                             [REDDO2D_TREE_SKIN] = REDDO2D_SKELETON_SKIN,
                                                             [REDDO2D_TREE_CONSTRAINT] = REDDO2D_SKELETON_CONSTRAINT,
                                                             [REDDO2D_TREE_EVENT] = REDDO2D_SKELETON_EVENT,
                                                             [REDDO2D_TREE_ANIMATION] = REDDO2D_SKELETON_ANIMATION,
                                                             [REDDO2D_TREE_PLACEHOLDER] = REDDO2D_NODE_PLACEHOLDER,
                                                             [REDDO2D_TREE_DRAWN] = REDDO2D_SKELETON_SLOT};
    if (args->at >= args->count)
    {
        return REDDO2D_NONE;
    }
    const unsigned int kind = s_kinds[args->rows_read[args->at].kind % REDDO2D_TREE_KINDS];
    return (kind != 0u) ? REDDO2D_SKELETON_PLACE(kind, args->places_read[args->at]) : REDDO2D_NONE;
}

unsigned int r2d_skeleton_tree_find_noded(const R2dSkeletonTreeFindCfg *args)
{
    R2dSkeletonTreeFindCfg each = *args;
    each.at = (args->node != REDDO2D_NONE) ? 0u : args->count;
    while ((each.at < args->count) && (r2d_skeleton_tree_find_node(&each) != args->node))
    {
        each.at += 1u;
    }
    return each.at;
}

unsigned int r2d_skeleton_tree_find_skin(const R2dSkeletonTreeFindCfg *args)
{
    // the row of the skin comes before it, one shallower, with no shallower row between them
    unsigned int over = args->at;
    while ((over > 0u) && (args->rows_read[over - 1u].depth >= args->rows_read[args->at].depth))
    {
        over -= 1u;
    }
    return ((over > 0u) && (args->rows_read[over - 1u].kind == REDDO2D_TREE_SKIN)) ? args->places_read[over - 1u]
                                                                                   : REDDO2D_NONE;
}

unsigned int r2d_skeleton_tree_find_slot(const R2dSkeletonTreeFindCfg *args)
{
    // an attachment stands under its `slot`, with other attachments and placeholders between
    unsigned int row = args->at;
    while ((row < args->count) && (row > 0u) && (args->rows_read[row].kind != REDDO2D_TREE_SLOT))
    {
        row -= 1u;
    }
    const int slotted = (row < args->count) && (args->rows_read[row].kind == REDDO2D_TREE_SLOT);
    return slotted ? args->places_read[row] : REDDO2D_NONE;
}

void r2d_skeleton_tree_find_undotted(const R2dSkeletonTreeFindCfg *args)
{
    for (unsigned int word = 0u; word < args->words; word += 1u)
    {
        args->bits_out[word] = 0ULL;
    }
    for (unsigned int row = 0u; row < args->count; row += 1u)
    {
        const unsigned int place = args->places_read[row];
        const int off = (args->rows_read[row].kind == args->kind) &&
                        (args->rows_read[row].viewport == R2D_SKELETON_TREE_DOT_OFF) && ((place / 64u) < args->words);
        if (off)
        {
            args->bits_out[place / 64u] |= 1ULL << (place % 64u);
        }
    }
}

unsigned int r2d_skeleton_tree_find_slotted(const R2dSkeletonTreeFindCfg *args)
{
    unsigned int lead = REDDO2D_NONE;
    for (unsigned int word = 0u; word < args->words; word += 1u)
    {
        args->bits_out[word] = 0ULL;
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int kind = REDDO2D_SKELETON_KIND(args->nodes_read[at]);
        const unsigned int place = REDDO2D_SKELETON_INDEX(args->nodes_read[at]);
        const int attached = (kind == REDDO2D_NODE_ATTACHMENT) && (place < REDDO2D_ATTACHMENTS);
        const unsigned int owner = attached ? args->places_read[place] : REDDO2D_NONE;
        const unsigned int slot = (kind == REDDO2D_SKELETON_SLOT) ? place : owner;
        if ((slot < args->slots) && ((slot / 64u) < args->words))
        {
            args->bits_out[slot / 64u] |= 1ULL << (slot % 64u);
            lead = (lead == REDDO2D_NONE) ? slot : lead;
        }
    }
    return lead;
}

unsigned int r2d_skeleton_tree_find_gathered(const R2dSkeletonTreeFindCfg *args)
{
    const R2dSkeletonTreeRow *const folder = &args->rows_read[args->at];
    R2dSkeletonTreeFindCfg each = *args;
    unsigned int count = 0u;
    *args->first_out = args->count;
    for (each.at = args->at + 1u; (each.at < args->count) && (args->rows_read[each.at].depth > folder->depth);
         each.at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &args->rows_read[each.at];
        const int goes = (row->kind == folder->records) && (args->every || (row->depth == (folder->depth + 1u)));
        args->nodes_out[count] = r2d_skeleton_tree_find_node(&each);
        *args->first_out = (goes && (count == 0u)) ? each.at : *args->first_out;
        count += goes ? 1u : 0u;
    }
    return count;
}
