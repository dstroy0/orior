// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_field.h: the fields of the skeleton editor that take a typed text. The calls say what a field belongs to,
// which characters it takes, and what a key does to its text. They hold no state (skeleton_field.c)
#ifndef R2D_SKELETON_FIELD_H
#define R2D_SKELETON_FIELD_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"

// What a field belongs to: the bar of the Dopesheet, a transform tool, and Length of a bone. Then come the digits of a
// color, the count of Split, the name of Rename, the search of the tree, and Find and replace. Slot Color, an event, a
// constraint, the Export pane and a slider of a floating pane follow. Last is the grid of a transform constraint
#define R2D_SKELETON_FIELD_OF_BAR 0u
#define R2D_SKELETON_FIELD_OF_VALUE 1u
#define R2D_SKELETON_FIELD_OF_LENGTH 2u
#define R2D_SKELETON_FIELD_OF_COLOR 3u
#define R2D_SKELETON_FIELD_OF_SPLIT 4u
#define R2D_SKELETON_FIELD_OF_RENAME 5u
#define R2D_SKELETON_FIELD_OF_SEARCH 6u
#define R2D_SKELETON_FIELD_OF_REPLACE 7u
#define R2D_SKELETON_FIELD_OF_TINT 8u
#define R2D_SKELETON_FIELD_OF_EVENT 9u
#define R2D_SKELETON_FIELD_OF_CONSTRAINT 10u
#define R2D_SKELETON_FIELD_OF_EXPORT 11u
#define R2D_SKELETON_FIELD_OF_SLIDER 12u
#define R2D_SKELETON_FIELD_OF_GRID 13u

typedef struct R2dSkeletonFieldCfg R2dSkeletonFieldCfg;

// what a field belongs to, one of R2D_SKELETON_FIELD_OF_*, and its place among the fields of that owner
typedef struct
{
    unsigned int owner;
    unsigned int at;
} R2dSkeletonFieldOwner;

// A step of a field by a key: 1 up, -1 down, and 0 for a key that is no step. `fine` is 1 while Shift is down
typedef struct
{
    float steps;
    int fine;
} R2dSkeletonFieldStep;

// what the field `field` belongs to
R2dSkeletonFieldOwner r2d_skeleton_field_owner(const R2dSkeletonFieldCfg *args);
// 1 where the field takes words, as a name or a path. `paths` is 1 while the rows of a constraint show the files of a
// folder
int r2d_skeleton_field_worded(const R2dSkeletonFieldCfg *args);
// 1 where the field takes a step by a key. The digits of a color and a text have none, and nor has the bar
int r2d_skeleton_field_steps(const R2dSkeletonFieldCfg *args);
// The `length` bytes at `text` put after the `kept` bytes of the text `text_out` of the field. A color has `digits`
// digits. The answer is the new length. A text with a byte that the field does not take, or with no room, changes
// nothing and gives REDDO2D_NONE
unsigned int r2d_skeleton_field_put(const R2dSkeletonFieldCfg *args);
// the length of the `kept` bytes at `text` with no last character
unsigned int r2d_skeleton_field_erased(const R2dSkeletonFieldCfg *args);
// the step of the key `text`
R2dSkeletonFieldStep r2d_skeleton_field_stepped(const R2dSkeletonFieldCfg *args);

struct R2dSkeletonFieldCfg
{
    unsigned int field;
    int paths;
    const char *text;
    unsigned long long length;
    unsigned int kept;
    unsigned int digits;
    char *text_out;
};

typedef struct
{
    R2dSkeletonFieldOwner (*owner)(const R2dSkeletonFieldCfg *args);
    int (*worded)(const R2dSkeletonFieldCfg *args);
    int (*steps)(const R2dSkeletonFieldCfg *args);
    unsigned int (*put)(const R2dSkeletonFieldCfg *args);
    unsigned int (*erased)(const R2dSkeletonFieldCfg *args);
    R2dSkeletonFieldStep (*stepped)(const R2dSkeletonFieldCfg *args);
} R2dSkeletonFieldRuleNs;
EMBED_TABLE_LAYOUT(R2dSkeletonFieldRuleNs, owner, worded, steps, put, erased, stepped);
EMBED_TABLE_STORAGE R2dSkeletonFieldRuleNs r2d_skeleton_field_rule EMBED_UNUSED = {
    .owner = r2d_skeleton_field_owner,
    .worded = r2d_skeleton_field_worded,
    .steps = r2d_skeleton_field_steps,
    .put = r2d_skeleton_field_put,
    .erased = r2d_skeleton_field_erased,
    .stepped = r2d_skeleton_field_stepped,
};

#endif
