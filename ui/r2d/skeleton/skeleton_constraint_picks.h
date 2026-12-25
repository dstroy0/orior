// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_constraint_picks.h: the selected constraints by their places and their names. An edit of the text can move
// the places, and the names find the constraints again. The calls hold no state (skeleton_constraint_picks.c)
#ifndef R2D_SKELETON_CONSTRAINT_PICKS_H
#define R2D_SKELETON_CONSTRAINT_PICKS_H
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_tree_row.h"

typedef struct R2dSkeletonConstraintPicksCfg R2dSkeletonConstraintPicksCfg;

// a bit for each selected constraint by its place, and the name of each one
typedef struct
{
    unsigned long long picks;
    char names[REDDO2D_CONSTRAINTS][REDDO2D_CHAIN_BYTES];
} R2dSkeletonConstraintPicks;

// the constraint at the place `place` with the name `name` alone into `picks_out`, and none for a place past the table
void r2d_skeleton_constraint_picks_alone(const R2dSkeletonConstraintPicksCfg *args);
// The constraints of `picks_read` at their places in `skeleton_read`, into `picks_out`, which is another record. A name
// that the skeleton does not have goes
void r2d_skeleton_constraint_picks_followed(const R2dSkeletonConstraintPicksCfg *args);
// The rows `rows_out` of the constraints `picks_read` lit as a selection. `places_read` has the place of each row in
// its table
void r2d_skeleton_constraint_picks_lit(const R2dSkeletonConstraintPicksCfg *args);

struct R2dSkeletonConstraintPicksCfg
{
    const Reddo2dSkeleton *skeleton_read;
    const R2dSkeletonConstraintPicks *picks_read;
    R2dSkeletonConstraintPicks *picks_out;
    unsigned int place;
    const char *name;
    R2dSkeletonTreeRow *rows_out;
    unsigned int count;
    const unsigned int *places_read;
};

typedef struct
{
    void (*alone)(const R2dSkeletonConstraintPicksCfg *args);
    void (*followed)(const R2dSkeletonConstraintPicksCfg *args);
    void (*lit)(const R2dSkeletonConstraintPicksCfg *args);
} R2dSkeletonConstraintPicksNs;
EMBED_TABLE_LAYOUT(R2dSkeletonConstraintPicksNs, alone, followed, lit);
EMBED_TABLE_STORAGE R2dSkeletonConstraintPicksNs r2d_skeleton_constraint_picks EMBED_UNUSED = {
    .alone = r2d_skeleton_constraint_picks_alone,
    .followed = r2d_skeleton_constraint_picks_followed,
    .lit = r2d_skeleton_constraint_picks_lit,
};

#endif
