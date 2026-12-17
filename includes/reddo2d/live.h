// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// live.h: the live limbs of a skeleton. A skeleton whose regions are strokes alone plays live. Its bake paints no
// frame. It keeps the joints of each frame instead, and the draw puts each stroke through the compositor as a capsule.
//
// A stroke is a `line`, a `quad` or a `cubic` with a pen, a `dot`, or a `circle` with no pen. Each `slot` blends
// normal, with no dark color. The bake cuts each curve into REDDO2D_LIVE_STEPS capsules once. Each capsule has its ends
// and its radius in the units of its bone.
//
// A joint is the place of one `slot` in one frame: the matrix of its bone, the scale of its pen, and its light color.
// The matrix takes a point of the bone to the units of the skeleton, from the root of the frame. The joints of a frame
// go by `slot`, and the order of the frame gives the draw order. The frames go in the order of the bake, and the
// `frame` of each region of the atlas is the place of its frame. Each value is in 16.16 (live.c, bake_live.c)
#ifndef REDDO2D_LIVE_H
#define REDDO2D_LIVE_H
#include "embed_dispatch_layout.h"
#include "skeleton.h"

typedef struct Reddo2dLiveCfg Reddo2dLiveCfg;

// the capsules of a `quad` or a `cubic`
#define REDDO2D_LIVE_STEPS 8u

// A capsule: its ends and its radius in the units of its bone, and its color, BGRA multiplied by its alpha
typedef struct
{
    embed_i32 x0;
    embed_i32 y0;
    embed_i32 x1;
    embed_i32 y1;
    embed_i32 radius;
    embed_u32 color;
} Reddo2dLiveCapsule;

// A joint: the first of the capsules of its attachment and their count, 0 where it draws nothing. Then the matrix of
// its bone as a, b, c, d, x and y. A point x, y of the bone goes to a x + b y + x across and c x + d y + y down. Last
// come the scale of a pen on the bone, and the light color, BGRA multiplied by its alpha
typedef struct
{
    embed_u32 first;
    embed_u32 count;
    embed_i32 matrix[6];
    embed_i32 pen;
    embed_u32 light;
} Reddo2dLiveJoint;

// The live limbs of a skeleton: its capsules, and the joints and the draw order of each frame, `slots` of each. A
// count of 0 frames is a skeleton that does not play live
typedef struct
{
    Reddo2dLiveCapsule *capsules;
    unsigned int capsules_count;
    Reddo2dLiveJoint *joints;
    unsigned char *order;
    unsigned int slots;
    unsigned int frames;
} Reddo2dLive;

// Whether `skeleton_read` plays live. Its capsules go into `capsules_out`, at most. The answer is 1 for a skeleton of
// strokes alone, and 0 for one that bakes its frames
unsigned int reddo2d_live_counted(const Reddo2dLiveCfg *args);
// the bytes of the tables of a live skeleton of `capsules` capsules, `frames` frames and `slots` slots
unsigned long long reddo2d_live_bytes(const Reddo2dLiveCfg *args);
// The tables of `live` laid in `cell` of reddo2d_live_bytes, with its counts. The capsules stay for the bake to fill
void reddo2d_live_laid(const Reddo2dLiveCfg *args);

struct Reddo2dLiveCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int *capsules_out;
    unsigned int capsules;
    unsigned int frames;
    unsigned int slots;
    Reddo2dLive *live;
    void *cell;
};

typedef struct
{
    unsigned int (*counted)(const Reddo2dLiveCfg *args);
    unsigned long long (*bytes)(const Reddo2dLiveCfg *args);
    void (*laid)(const Reddo2dLiveCfg *args);
} Reddo2dLiveNs;
EMBED_TABLE_LAYOUT(Reddo2dLiveNs, counted, bytes, laid);
EMBED_TABLE_STORAGE Reddo2dLiveNs reddo2d_live EMBED_UNUSED = {
    .counted = reddo2d_live_counted,
    .bytes = reddo2d_live_bytes,
    .laid = reddo2d_live_laid,
};

#endif
