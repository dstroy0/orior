// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_row_set.h: the bones and the events whose rows the Dopesheet or the Graph shows, as Spine takes them from
// the selection. The calls hold no state (skeleton_row_set.c)
#ifndef R2D_SKELETON_ROW_SET_H
#define R2D_SKELETON_ROW_SET_H
#include "../../../includes/reddo/reddo2d/dopesheet_row.h"
#include "skeleton_tree_row.h"

typedef struct R2dSkeletonRowSetCfg R2dSkeletonRowSetCfg;

// the most records of a set. A selection of more of them shows each record
#define R2D_SKELETON_ROW_SET (2u * REDDO2D_BONES)

// The records of a set in the order of their selection, each as the identity of its row in the tree. Thus an edit of
// the text that moves a record keeps it in the set. `drawn` is 1 where the draw order shows too. A set with no record
// and with `drawn` at 0 shows each record. `sprung` is 1 where a physics constraint of the selection shows the keys of
// the global values too.
//
// `ordered` is 1 where a drag of the rows put bones in order while the set has no record. The identities then give the
// order of the rows alone, and the set still counts as one with no record
typedef struct
{
    unsigned int count;
    unsigned int drawn;
    unsigned int sprung;
    unsigned int ordered;
    unsigned long long ids[R2D_SKELETON_ROW_SET];
} R2dSkeletonRowSet;

// The records of a set in one read of the text. `each` is 1 where each record shows. `places` has the place of each
// record in the table of names, sorted, and `ranks` the place of each bone in the order of the set
typedef struct
{
    unsigned int each;
    unsigned int drawn;
    unsigned int sprung;
    unsigned int count;
    unsigned int places[R2D_SKELETON_ROW_SET];
    unsigned int ranks[REDDO2D_BONES];
} R2dSkeletonRowPlaces;

// The set `set` made of the `nodes_count` nodes at `nodes_read` of the selection. A `slot`, an attachment and a
// constraint give their bone, and a `slot` and an attachment the draw order too. A node of another kind gives nothing.
// A record that the set has keeps its place, and a new one goes after the others. `drawn` puts the draw order in. A
// selection with no record leaves the order of an `ordered` set
void r2d_skeleton_row_set_chosen(const R2dSkeletonRowSetCfg *args);
// the records of the set `set_read` in the read `skeleton_read` into `places_out`, without those that the text lost
void r2d_skeleton_row_set_placed(const R2dSkeletonRowSetCfg *args);
// 1 where the records at `placed_read` have the row of the key `key_read`
int r2d_skeleton_row_set_shows(const R2dSkeletonRowSetCfg *args);
// 1 where the sets `set_read` and `other_read` have the same records in the same order
int r2d_skeleton_row_set_same(const R2dSkeletonRowSetCfg *args);
// The place where a drag puts the bone `from` of `nodes_count` bones, with the pointer on the row `row`. `starts_read`
// has the first row of each bone, and then the row after the last one. The pointer is then on the rows of the
// bone, and the next move of the pointer does not put the bone back
unsigned int r2d_skeleton_row_set_landed(const R2dSkeletonRowSetCfg *args);
// The bone `from` of the `nodes_count` bones at `nodes_read`, the bones on show in their order, moved to the place `to`
// in the set `set`. A set with no record takes the order of the bones first
void r2d_skeleton_row_set_moved(const R2dSkeletonRowSetCfg *args);

struct R2dSkeletonRowSetCfg
{
    const Reddo2dSkeleton *skeleton_read;
    // the rows of the tree with the place of each in its table, and their count
    const R2dSkeletonTreeRow *rows_read;
    const unsigned int *tree_places_read;
    unsigned int rows;
    const unsigned int *nodes_read;
    unsigned int nodes_count;
    unsigned int drawn;
    R2dSkeletonRowSet *set;
    const R2dSkeletonRowSet *set_read;
    const R2dSkeletonRowSet *other_read;
    R2dSkeletonRowPlaces *places_out;
    const R2dSkeletonRowPlaces *placed_read;
    const Reddo2dKey *key_read;
    const unsigned int *starts_read;
    unsigned int row;
    unsigned int from;
    unsigned int to;
    const CellOwner *owner;
};

typedef struct
{
    void (*chosen)(const R2dSkeletonRowSetCfg *args);
    void (*placed)(const R2dSkeletonRowSetCfg *args);
    int (*shows)(const R2dSkeletonRowSetCfg *args);
    int (*same)(const R2dSkeletonRowSetCfg *args);
    unsigned int (*landed)(const R2dSkeletonRowSetCfg *args);
    void (*moved)(const R2dSkeletonRowSetCfg *args);
} R2dSkeletonRowSetNs;
EMBED_TABLE_LAYOUT(R2dSkeletonRowSetNs, chosen, placed, shows, same, landed, moved);
EMBED_TABLE_STORAGE R2dSkeletonRowSetNs r2d_skeleton_row_set EMBED_UNUSED = {
    .chosen = r2d_skeleton_row_set_chosen,
    .placed = r2d_skeleton_row_set_placed,
    .shows = r2d_skeleton_row_set_shows,
    .same = r2d_skeleton_row_set_same,
    .landed = r2d_skeleton_row_set_landed,
    .moved = r2d_skeleton_row_set_moved,
};

#endif
