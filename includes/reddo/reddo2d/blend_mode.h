// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// blend_mode.h: the mix of two colors by a blend mode. The first 16 modes are those of the compositing of the W3C, in
// its order. The feBlend of SVG and the layers of Aseprite have them with the same numbers. The last three are of
// Aseprite alone. A mix takes the colors without their alpha, and the caller puts the alpha of the two pixels to it
// (blend_mode.c)
#ifndef REDDO2D_BLEND_MODE_H
#define REDDO2D_BLEND_MODE_H
#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct Reddo2dBlendCfg Reddo2dBlendCfg;

// the blend modes
#define REDDO2D_BLEND_NORMAL 0u
#define REDDO2D_BLEND_MULTIPLY 1u
#define REDDO2D_BLEND_SCREEN 2u
#define REDDO2D_BLEND_OVERLAY 3u
#define REDDO2D_BLEND_DARKEN 4u
#define REDDO2D_BLEND_LIGHTEN 5u
#define REDDO2D_BLEND_DODGE 6u
#define REDDO2D_BLEND_BURN 7u
#define REDDO2D_BLEND_HARD 8u
#define REDDO2D_BLEND_SOFT 9u
#define REDDO2D_BLEND_DIFFERENCE 10u
#define REDDO2D_BLEND_EXCLUSION 11u
#define REDDO2D_BLEND_HUE 12u
#define REDDO2D_BLEND_SATURATION 13u
#define REDDO2D_BLEND_COLOR 14u
#define REDDO2D_BLEND_LUMINOSITY 15u
#define REDDO2D_BLEND_ADDITION 16u
#define REDDO2D_BLEND_SUBTRACT 17u
#define REDDO2D_BLEND_DIVIDE 18u
#define REDDO2D_BLEND_MODES 19u

// The mix of `under`, the backdrop, and `over`, the source, by `mode` into `made`. Each holds red, green and blue from
// 0 to 1. A mode of REDDO2D_BLEND_MODES or more mixes as normal does. `made` is not `under` and not `over`
void reddo2d_blend_mixed(const Reddo2dBlendCfg *args);

struct Reddo2dBlendCfg
{
    unsigned int mode;
    const float *under;
    const float *over;
    float *made;
};

typedef struct
{
    void (*mixed)(const Reddo2dBlendCfg *args);
} Reddo2dBlendNs;
EMBED_TABLE_LAYOUT(Reddo2dBlendNs, mixed);
EMBED_TABLE_STORAGE Reddo2dBlendNs reddo2d_blend EMBED_UNUSED = {
    .mixed = reddo2d_blend_mixed,
};

#endif
