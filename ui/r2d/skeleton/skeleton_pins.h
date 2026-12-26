// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_pins.h: the pinned skins of the Skins view of Spine, the top pin first. Each call changes the pins that its
// caller gives and holds no state (skeleton_pins.c)
#ifndef R2D_SKELETON_PINS_H
#define R2D_SKELETON_PINS_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_tree_row.h"

typedef struct R2dSkeletonPinsCfg R2dSkeletonPinsCfg;

// The pins, the top one first: their count, the place of each skin in its table, and its name. A read of the text can
// move a skin in its table, and the name finds it again
typedef struct
{
    unsigned int count;
    unsigned int places[REDDO2D_SKINS];
    char names[REDDO2D_SKINS][REDDO2D_CHAIN_BYTES];
} R2dSkeletonPins;

// 1 where the row `row` is a skin with a dot, which each skin but `default` has
int r2d_skeleton_pins_dotted(const R2dSkeletonTreeRow *row);
// The place in `skeleton_read` of the skin with the name `name`, whose place was `place` at the last read. A skin with
// a new name keeps its place where the count of the skins is still `known`, and `name` takes the new name. The answer
// is REDDO2D_NONE, with an empty name, where the skin is not there
unsigned int r2d_skeleton_pins_skin(const R2dSkeletonPinsCfg *args);
// Each pin of `pins` found again in `skeleton_read`, where `known` is the count of the skins at the last read. A pin
// whose skin is not there goes. 1 where each pin stays as it was
int r2d_skeleton_pins_followed(const R2dSkeletonPinsCfg *args);
// the pin of the skin at the place `place`, or the count of the pins for none
unsigned int r2d_skeleton_pins_at(const R2dSkeletonPinsCfg *args);
// the pin `from` moved to the place `to`, and each pin between them one place the other way
void r2d_skeleton_pins_moved(const R2dSkeletonPinsCfg *args);
// The pin of the skin at the row `row` of the tree turned. A new pin goes on top. A folder of skins puts a pin on each
// skin in it, in the order of the tree. Where each of them has one, it takes them off
void r2d_skeleton_pins_turned(const R2dSkeletonPinsCfg *args);

struct R2dSkeletonPinsCfg
{
    R2dSkeletonPins *pins;
    const R2dSkeletonPins *pins_read;
    const Reddo2dSkeleton *skeleton_read;
    unsigned int known;
    char *name;
    unsigned int place;
    unsigned int from;
    unsigned int to;
    // the rows of the tree with the place of each in its table, and their count
    const R2dSkeletonTreeRow *rows_read;
    const unsigned int *places_read;
    unsigned int rows;
    unsigned int row;
};

typedef struct
{
    int (*dotted)(const R2dSkeletonTreeRow *row);
    unsigned int (*skin)(const R2dSkeletonPinsCfg *args);
    int (*followed)(const R2dSkeletonPinsCfg *args);
    unsigned int (*at)(const R2dSkeletonPinsCfg *args);
    void (*moved)(const R2dSkeletonPinsCfg *args);
    void (*turned)(const R2dSkeletonPinsCfg *args);
} R2dSkeletonPinsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPinsNs, dotted, skin, followed, at, moved, turned);
EMBED_TABLE_STORAGE R2dSkeletonPinsNs r2d_skeleton_pins EMBED_UNUSED = {
    .dotted = r2d_skeleton_pins_dotted,
    .skin = r2d_skeleton_pins_skin,
    .followed = r2d_skeleton_pins_followed,
    .at = r2d_skeleton_pins_at,
    .moved = r2d_skeleton_pins_moved,
    .turned = r2d_skeleton_pins_turned,
};

#endif
