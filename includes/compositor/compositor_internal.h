// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_internal.h: what the sources of the compositor share. That is the gate of the vector blend and the
// vectors of four pixels, and the draw of a region into a tile. The compositor's own sources alone include this
// (compositor.c, compositor_blend.c)
#ifndef GUI_COMPOSITOR_INTERNAL_H
#define GUI_COMPOSITOR_INTERNAL_H
#include "compositor.h"

#include "embed_compiler_directives.h"

// whether the build has the vector blend: the target has vectors and the compiler has the builtins that turn and widen
// them
#if EMBED_HAS_VECTOR_SIZE && EMBED_HAS_BUILTIN(__builtin_shufflevector) && EMBED_HAS_BUILTIN(__builtin_convertvector)
#define COMPOSITOR_VECTOR 1
#else
#define COMPOSITOR_VECTOR 0
#endif

#if COMPOSITOR_VECTOR
// four pixels as sixteen bytes, and as sixteen lanes of 16 bits for the products
typedef unsigned char CompositorBytes EMBED_VECTOR(16);
typedef unsigned short CompositorWide EMBED_VECTOR(32);
typedef embed_u32 CompositorWords EMBED_VECTOR(16);
#endif

// A product of two channels of 255, 65025 at most, as a channel of 255: rounded to the nearest, as a divide by 255
// rounds it. The add of 128 and the shifts give the exact quotient for each product in that range (Blinn, "Three Wrongs
// Make a Right")
EMBED_INLINE embed_u32 compositor_rounded(embed_u32 product)
{
    const embed_u32 lifted = product + 128u;
    return (lifted + (lifted >> 8u)) >> 8u;
}

// one channel of `target` kept by `retain` of 255, rounded, as the vector rounds it
EMBED_INLINE embed_u32 compositor_scaled(embed_u32 value, embed_u32 retain)
{
    return compositor_rounded(value * retain);
}

typedef struct GuiCompositorDrawCfg GuiCompositorDrawCfg;

// The region `command` drawn into the target. The pixels `left` to `right` across and `top` to `bottom` down are the
// part that it draws, both ends in. The top left of the target is the pixel at the x and y of `rect`, `stride` pixels
// a row. A row of the part is a tile's at most
void gui_compositor_region_draw(const GuiCompositorDrawCfg *args);

struct GuiCompositorDrawCfg
{
    const GuiCompositor *compositor_read;
    const GuiCompositorSurface *surface_read;
    const GuiCompositorCommand *command;
    embed_u32 *target;
    embed_u32 stride;
    GuiCompositorRect rect;
    embed_i32 left;
    embed_i32 top;
    embed_i32 right;
    embed_i32 bottom;
};

#endif
