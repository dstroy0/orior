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

// The most points of the ragdoll of a skeleton, and the place of no point
#define REDDO2D_LIVE_POINTS 32u
#define REDDO2D_LIVE_NO_POINT 255u

// The most reaches of the ragdoll of a skeleton
#define REDDO2D_LIVE_REACHES 8u

// A reach of a rig: an `ik` constraint of the skeleton on the points of its bones. `bone` is the chain of its target
// bone. `root` is the point at the origin of its first bone. `joint` is the point at the origin of its second bone,
// REDDO2D_LIVE_NO_POINT for a limb of one bone. `end` is the point at the end of its last bone. `softness` is in the
// units of the skeleton in 16.16, and `bend` is 1 for `bendPositive`, else -1
typedef struct
{
    char bone[REDDO2D_CHAIN_BYTES];
    unsigned char root;
    unsigned char joint;
    unsigned char end;
    embed_i32 softness;
    embed_i32 bend;
} Reddo2dLiveReach;

// The rig of the ragdoll of a skeleton: the count of its points, and the parent of each point, REDDO2D_LIVE_NO_POINT
// for the root. A parent comes before its child. Each point is a place on a bone: its bone, and its place in the units
// of the bone in 16.16.
//
// The origin of each bone under the root of the drawn bones is a point. A bone within 4 units of the origin of its
// parent shares the point of its parent. A drawn bone with no point at the end of it takes one more point at the far
// end of its capsules. A count of 0 points is a skeleton with no ragdoll.
//
// A point is upright, 1, where its parent is the root or an upright point. Its bone in the first frame also goes up
// more than it goes across. The upright points are the line of the body from the root to the head.
//
// Then come its reaches, one for each `ik` constraint of 1 or 2 bones whose bones have their own points. A rig keeps
// REDDO2D_LIVE_REACHES at most, the first in the order of the constraints
typedef struct
{
    unsigned int points;
    unsigned char parent[REDDO2D_LIVE_POINTS];
    unsigned char bone[REDDO2D_LIVE_POINTS];
    unsigned char upright[REDDO2D_LIVE_POINTS];
    embed_i32 local[REDDO2D_LIVE_POINTS][2];
    unsigned int reaches;
    Reddo2dLiveReach reach[REDDO2D_LIVE_REACHES];
} Reddo2dLiveRig;

// The body of a `slot` in the ragdoll: the point at the origin of its bone, and the point at the end of its bone. Each
// is REDDO2D_LIVE_NO_POINT where the bone has none. The turn from the end in the pose to the end in the ragdoll turns
// the capsules of the slot
typedef struct
{
    unsigned char origin;
    unsigned char tip;
} Reddo2dLiveBody;

// The live limbs of a skeleton: its capsules, and the joints and the draw order of each frame, `slots` of each. A
// count of 0 frames is a skeleton that does not play live.
//
// Then come the rig of its ragdoll and the body of each `slot`. Each frame then holds the place of each point from
// the root of the frame, across and down. It also holds the length of the link of each point to its parent. Each frame
// holds REDDO2D_LIVE_POINTS of each, in 16.16
typedef struct
{
    Reddo2dLiveCapsule *capsules;
    unsigned int capsules_count;
    Reddo2dLiveJoint *joints;
    unsigned char *order;
    unsigned int slots;
    unsigned int frames;
    Reddo2dLiveRig *rig;
    Reddo2dLiveBody *bodies;
    embed_i32 *targets;
    embed_i32 *rests;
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
