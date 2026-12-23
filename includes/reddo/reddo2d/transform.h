// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transform.h: the Transform of an instance, as a GameObject of Unity has one, and the Transform of a child inside that
// of its parent. A child moves, turns and scales with its parent. The values of a child inside its parent are its local
// values, and those of the room are its world values.
//
// A child with a turn of its own, in a parent with two sizes of scale, has a skew. Two scales and one turn do not hold
// a skew, and thus a Transform has one more value for it. Each value is in 16.16, and the module takes no memory
// (transform.c)
#ifndef REDDO2D_TRANSFORM_H
#define REDDO2D_TRANSFORM_H
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

typedef struct Reddo2dTransformCfg Reddo2dTransformCfg;

// the values of a Transform, without its cosines and its sines, in their order
#define REDDO2D_TRANSFORM_VALUES 6u

// A Transform: its place, its two scales, its turn and its skew. A turn is in degrees, and 90 is up. The skew is the
// turn of the way down past a right angle from the way across, in degrees too.
//
// `turn` holds the cosine and the sine of the turn, then those of the turn plus the skew. A point across and down of
// the Transform is at its place plus
// - across * cosine + down * sine of the turn plus the skew, across
// - down * cosine of the turn plus the skew - across * sine, down
// with each scale on its own axis first
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    embed_i32 xscale;
    embed_i32 yscale;
    embed_i32 angle;
    embed_i32 shear;
    embed_i32 turn[4];
} Reddo2dTransform;

// `value` stopped at the greatest value of 32 bits, whose opposite has 32 bits too
EMBED_INLINE embed_i32 reddo2d_transform_kept(embed_i64 value)
{
    const embed_i64 raised = (value < -2147483647LL) ? -2147483647LL : value;
    // the value lies inside 32 bits
    return (embed_i32)((raised > 2147483647LL) ? 2147483647LL : raised);
}

// the cosines and the sines of `transform` worked out from its turn and its skew
void reddo2d_transform_turned(const Reddo2dTransformCfg *args);
// The world Transform into `out` of a child with the local Transform `local` in the parent `parent`, which has its
// cosines and its sines. `local` needs none. A child of a parent with one scale below 0 faces the other way on that
// axis, and no child gets a half turn from it. A value past 32 bits stops at the greatest one, and a turn past them
// loses whole turns
void reddo2d_transform_out(const Reddo2dTransformCfg *args);
// The local Transform into `out` of a child with the world Transform `world` in the parent `parent`, the way back of
// reddo2d_transform_out. The answer is 1. It is 0 where `parent` has no area, as a scale of 0 gives, and `out` then
// stays as it is
int reddo2d_transform_in(const Reddo2dTransformCfg *args);

struct Reddo2dTransformCfg
{
    Reddo2dTransform *transform;
    const Reddo2dTransform *parent;
    const Reddo2dTransform *local;
    const Reddo2dTransform *world;
    Reddo2dTransform *out;
};

typedef struct
{
    void (*turned)(const Reddo2dTransformCfg *args);
    void (*out)(const Reddo2dTransformCfg *args);
    int (*in)(const Reddo2dTransformCfg *args);
} Reddo2dTransformNs;
EMBED_TABLE_LAYOUT(Reddo2dTransformNs, turned, out, in);
EMBED_TABLE_STORAGE Reddo2dTransformNs reddo2d_transform EMBED_UNUSED = {
    .turned = reddo2d_transform_turned,
    .out = reddo2d_transform_out,
    .in = reddo2d_transform_in,
};

#endif
