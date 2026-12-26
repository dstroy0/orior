// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_find.h: the finds in the rows of the tree of the skeleton editor. Each call reads the rows that its
// caller gives and holds no state (skeleton_tree_find.c)
#ifndef R2D_SKELETON_TREE_FIND_H
#define R2D_SKELETON_TREE_FIND_H
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_tree_row.h"

typedef struct R2dSkeletonTreeFindCfg R2dSkeletonTreeFindCfg;

// The bit of a kind of row REDDO2D_TREE_*, the bits of all of them, and those of the rows with a record
#define R2D_SKELETON_TREE_KIND(kind_) (1u << (kind_))
#define R2D_SKELETON_TREE_KINDS_ALL ((1u << REDDO2D_TREE_KINDS) - 1u)
#define R2D_SKELETON_TREE_KINDS_RECORDS                                                                                \
    (R2D_SKELETON_TREE_KINDS_ALL &                                                                                     \
     ~(R2D_SKELETON_TREE_KIND(REDDO2D_TREE_GROUP) | R2D_SKELETON_TREE_KIND(REDDO2D_TREE_FOLDER)))

// Each call reads the `count` rows at `rows_read`, with the place of each in its table at `places_read`. A find of a
// row gives `count` where no row fits
//
// the first row of the kinds `kinds` whose statement is at the line `line` from 1
unsigned int r2d_skeleton_tree_find_lined(const R2dSkeletonTreeFindCfg *args);
// The row of the kind `kind` at the place `place`. A constraint has rows under the skins too, and the one under
// Constraints comes first and is the answer
unsigned int r2d_skeleton_tree_find_placed(const R2dSkeletonTreeFindCfg *args);
// the first row of the kind `kind`, an event, a constraint or a skin, whose record in `skeleton_read` has the name
// `name`
unsigned int r2d_skeleton_tree_find_named(const R2dSkeletonTreeFindCfg *args);
// the first row with the identity `id`, which is not 0
unsigned int r2d_skeleton_tree_find_identified(const R2dSkeletonTreeFindCfg *args);
// The first animation whose row shows the name `name`, with its place among the animations of the file into
// `ordinal_out`
unsigned int r2d_skeleton_tree_find_animation(const R2dSkeletonTreeFindCfg *args);
// the first row of the folder `name`, a path with no last slash, of the records of the kind `kind`
unsigned int r2d_skeleton_tree_find_foldered(const R2dSkeletonTreeFindCfg *args);
// the node of the row `at`, REDDO2D_NONE for a row that is no node
unsigned int r2d_skeleton_tree_find_node(const R2dSkeletonTreeFindCfg *args);
// the first row of the node `node`
unsigned int r2d_skeleton_tree_find_noded(const R2dSkeletonTreeFindCfg *args);
// the place of the skin that the row `at` stands under, REDDO2D_NONE for none
unsigned int r2d_skeleton_tree_find_skin(const R2dSkeletonTreeFindCfg *args);
// the place of the `slot` that the attachment of the row `at` stands under, REDDO2D_NONE for none
unsigned int r2d_skeleton_tree_find_slot(const R2dSkeletonTreeFindCfg *args);
// a bit into the `words` words at `bits_out` for the place of each row of the kind `kind` with its visibility dot off
void r2d_skeleton_tree_find_undotted(const R2dSkeletonTreeFindCfg *args);

// The bits of the slots of the `count` nodes at `nodes_read` into `bits_out`, `words` words. An attachment gives its
// `slot`, from `places_read` for each attachment. The answer is the `slot` of the first of them under `slots`,
// REDDO2D_NONE for none
unsigned int r2d_skeleton_tree_find_slotted(const R2dSkeletonTreeFindCfg *args);

// The nodes of the records in the folder of the row `at` into `nodes_out`, with their count as the answer. Without
// `every`, the folders inside it give none. The row of the first of them goes into `first_out`, `count` for none.
// `nodes_out` has room for a node more than the rows
unsigned int r2d_skeleton_tree_find_gathered(const R2dSkeletonTreeFindCfg *args);

struct R2dSkeletonTreeFindCfg
{
    const R2dSkeletonTreeRow *rows_read;
    const unsigned int *places_read;
    unsigned int count;
    unsigned int kinds;
    unsigned long long line;
    unsigned int kind;
    unsigned int place;
    const Reddo2dSkeleton *skeleton_read;
    const char *name;
    unsigned long long id;
    unsigned int at;
    unsigned int node;
    unsigned int *ordinal_out;
    unsigned long long *bits_out;
    unsigned int words;
    const unsigned int *nodes_read;
    unsigned int slots;
    int every;
    unsigned int *nodes_out;
    unsigned int *first_out;
};

typedef struct
{
    unsigned int (*lined)(const R2dSkeletonTreeFindCfg *args);
    unsigned int (*placed)(const R2dSkeletonTreeFindCfg *args);
    unsigned int (*named)(const R2dSkeletonTreeFindCfg *args);
    unsigned int (*identified)(const R2dSkeletonTreeFindCfg *args);
    unsigned int (*animation)(const R2dSkeletonTreeFindCfg *args);
    unsigned int (*foldered)(const R2dSkeletonTreeFindCfg *args);
    unsigned int (*node)(const R2dSkeletonTreeFindCfg *args);
    unsigned int (*noded)(const R2dSkeletonTreeFindCfg *args);
    unsigned int (*skin)(const R2dSkeletonTreeFindCfg *args);
    unsigned int (*slot)(const R2dSkeletonTreeFindCfg *args);
    void (*undotted)(const R2dSkeletonTreeFindCfg *args);
    unsigned int (*slotted)(const R2dSkeletonTreeFindCfg *args);
    unsigned int (*gathered)(const R2dSkeletonTreeFindCfg *args);
} R2dSkeletonTreeFindNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTreeFindNs, lined, placed, named, identified, animation, foldered, node, noded, skin,
                   slot, undotted, slotted, gathered);
EMBED_TABLE_STORAGE R2dSkeletonTreeFindNs r2d_skeleton_tree_find EMBED_UNUSED = {
    .lined = r2d_skeleton_tree_find_lined,
    .placed = r2d_skeleton_tree_find_placed,
    .named = r2d_skeleton_tree_find_named,
    .identified = r2d_skeleton_tree_find_identified,
    .animation = r2d_skeleton_tree_find_animation,
    .foldered = r2d_skeleton_tree_find_foldered,
    .node = r2d_skeleton_tree_find_node,
    .noded = r2d_skeleton_tree_find_noded,
    .skin = r2d_skeleton_tree_find_skin,
    .slot = r2d_skeleton_tree_find_slot,
    .undotted = r2d_skeleton_tree_find_undotted,
    .slotted = r2d_skeleton_tree_find_slotted,
    .gathered = r2d_skeleton_tree_find_gathered,
};

#endif
