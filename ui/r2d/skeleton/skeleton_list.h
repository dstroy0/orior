// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_list.h: the lists of the Animations view and of the Skins view of Spine, read from the rows of the tree. The
// Export pane has the names alone. The calls hold no state (skeleton_list.c)
#ifndef R2D_SKELETON_LIST_H
#define R2D_SKELETON_LIST_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "skeleton_tree_row.h"

// The lists of the two views, and the pinned skins. An entry of the first two is a record or a folder, as the tree
// shows them. Then come the names of the animations and of the skins with no folder. Last come the count of the lists
// and the rows of each one on show
#define R2D_SKELETON_LIST_ANIMATIONS 0u
#define R2D_SKELETON_LIST_SKINS 1u
#define R2D_SKELETON_LIST_PINS 2u
#define R2D_SKELETON_LIST_ANIMATION_NAMES 3u
#define R2D_SKELETON_LIST_SKIN_NAMES 4u
#define R2D_SKELETON_LISTS 5u
#define R2D_SKELETON_LIST_ROWS 8u

// The lists as the view shows them. First come the count of each list and its first entry on show. Then come the row of
// the tree of each entry on show, REDDO2D_NONE for none. The row of the active animation and that of the active skin
// follow, REDDO2D_NONE for none.
//
// Then comes a bit for each entry of the skins on show that has a pin. A folder has a pin where each skin in it has
// one. Last comes the pin that a drag holds plus 1, 0 for none
typedef struct
{
    unsigned int count[R2D_SKELETON_LISTS];
    unsigned int first[R2D_SKELETON_LISTS];
    unsigned int rows[R2D_SKELETON_LISTS][R2D_SKELETON_LIST_ROWS];
    unsigned int active[2];
    unsigned int pinned;
    unsigned int held;
} R2dSkeletonListsShown;

typedef struct R2dSkeletonListCfg R2dSkeletonListCfg;

// The lists of the `count` rows at `rows_read` into `shown_out`, from its `first` entries on. `places_read` has the
// place of the record of each row. `skin` is the place of the active skin, and `animation` is the name of the active
// animation, EMBED_NULL for none. The `pins` pins at `pins_read` are the places of their skins, the top one first. A
// closed folder shows no entry under it
void r2d_skeleton_list_read(const R2dSkeletonListCfg *args);

struct R2dSkeletonListCfg
{
    const R2dSkeletonTreeRow *rows_read;
    const unsigned int *places_read;
    unsigned int count;
    unsigned int skin;
    const char *animation;
    const unsigned int *pins_read;
    unsigned int pins;
    R2dSkeletonListsShown *shown_out;
};

typedef struct
{
    void (*read)(const R2dSkeletonListCfg *args);
} R2dSkeletonListNs;
EMBED_TABLE_LAYOUT(R2dSkeletonListNs, read);
EMBED_TABLE_STORAGE R2dSkeletonListNs r2d_skeleton_list EMBED_UNUSED = {
    .read = r2d_skeleton_list_read,
};

#endif
