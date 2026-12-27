// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_list.c: the lists of the Animations view and of the Skins view (skeleton_list.h)
#include "skeleton_list.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the place of the skin `place` among the pins, the count of the pins where it has none
static unsigned int list_pin(const R2dSkeletonListCfg *args, unsigned int place)
{
    unsigned int at = 0u;
    while ((at < args->pins) && (args->pins_read[at] != place))
    {
        at += 1u;
    }
    return at;
}

// The row `row` put at the end of the list `list`. The answer is its place among the entries on show, and a larger
// number for an entry that is not on show
static unsigned int list_put(R2dSkeletonListsShown *shown, unsigned int list, unsigned int row)
{
    // an entry over the first on show wraps past the rows on show
    const unsigned int entry = shown->count[list] - shown->first[list];
    shown->count[list] += 1u;
    if (entry < R2D_SKELETON_LIST_ROWS)
    {
        shown->rows[list][entry] = row;
    }
    return entry;
}

// 1 where the row `row` is a skin with a pin, or a folder whose skins each have one
static int list_pinned(const R2dSkeletonListCfg *args, unsigned int row)
{
    const R2dSkeletonTreeRow *const rows = args->rows_read;
    int pinned = 1;
    unsigned int at = row;
    while (pinned && (at < args->count) && ((at == row) || (rows[at].depth > rows[row].depth)))
    {
        pinned = (rows[at].kind != REDDO2D_TREE_SKIN) || (list_pin(args, args->places_read[at]) < args->pins);
        at += 1u;
    }
    return pinned;
}

// the row `row` of an animation or of a skin put into the list of its name, among the pins, and as the active one
static void list_record_put(const R2dSkeletonListCfg *args, unsigned int row)
{
    R2dSkeletonListsShown *const shown = args->shown_out;
    const int skin = args->rows_read[row].kind == REDDO2D_TREE_SKIN;
    (void)list_put(shown, skin ? R2D_SKELETON_LIST_SKIN_NAMES : R2D_SKELETON_LIST_ANIMATION_NAMES, row);
    const int active = skin ? (args->places_read[row] == args->skin)
                            : ((args->animation != EMBED_NULL) &&
                               EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->rows_read[row].name,
                                          .other = args->animation, .cap = REDDO2D_CHAIN_BYTES));
    unsigned int *const lit = &shown->active[skin ? R2D_SKELETON_LIST_SKINS : R2D_SKELETON_LIST_ANIMATIONS];
    *lit = active ? row : *lit;
    const unsigned int pin = skin ? list_pin(args, args->places_read[row]) : args->pins;
    // a pin over the first on show wraps past the rows on show
    const unsigned int place = pin - shown->first[R2D_SKELETON_LIST_PINS];
    if ((pin < args->pins) && (place < R2D_SKELETON_LIST_ROWS))
    {
        shown->rows[R2D_SKELETON_LIST_PINS][place] = row;
    }
}

void r2d_skeleton_list_read(const R2dSkeletonListCfg *args)
{
    R2dSkeletonListsShown *const shown = args->shown_out;
    // REDDO2D_NONE has each bit on
    EMBED_CALL(memor.set, MemoriaCfg, .dst = shown->rows, .val = 0xff, .bytes = EMBED_SIZEOF(shown->rows));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = shown->active, .val = 0xff, .bytes = EMBED_SIZEOF(shown->active));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = shown->count, .val = 0u, .bytes = EMBED_SIZEOF(shown->count));
    shown->pinned = 0u;
    // the depth of the closed folder that hides the rows after it, and a depth past each row for none
    unsigned int hiding = REDDO2D_NONE;
    for (unsigned int row = 0u; row < args->count; row += 1u)
    {
        const R2dSkeletonTreeRow *const own = &args->rows_read[row];
        const int folder = own->kind == REDDO2D_TREE_FOLDER;
        const unsigned int records = folder ? own->records : own->kind;
        const int skin = records == REDDO2D_TREE_SKIN;
        if (!skin && (records != REDDO2D_TREE_ANIMATION))
        {
            continue;
        }
        if (!folder)
        {
            list_record_put(args, row);
        }
        hiding = (own->depth <= hiding) ? REDDO2D_NONE : hiding;
        if (hiding != REDDO2D_NONE)
        {
            continue;
        }
        const unsigned int entry = list_put(shown, skin ? R2D_SKELETON_LIST_SKINS : R2D_SKELETON_LIST_ANIMATIONS, row);
        const int pinned = skin && (entry < R2D_SKELETON_LIST_ROWS) && list_pinned(args, row);
        shown->pinned |= pinned ? (1u << entry) : 0u;
        hiding = (folder && (own->closed != 0u)) ? own->depth : REDDO2D_NONE;
    }
    shown->count[R2D_SKELETON_LIST_PINS] = args->pins;
}
