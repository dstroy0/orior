// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_internal.h: what the draw of a scene and its lights share. That is the place between two steps, and the lamps
// and the casters of a draw. The sources of the draw alone include this (scene_draw.c, scene_light.c)
#ifndef REDDO2D_SCENE_INTERNAL_H
#define REDDO2D_SCENE_INTERNAL_H
#include "scene.h"

// the whole share of the way between two steps, and of an opacity, in 16.16
#define SCENE_WHOLE 65536

// The bits of the four layers of a room. The edges of a caster cast onto them, and the renderer of a caster marks its
// stencil on them
#define SCENE_CASTER_LAYERS                                                                                            \
    ((1u << REDDO2D_LAYER_FAR) | (1u << REDDO2D_LAYER_NEAR) | (1u << REDDO2D_LAYER_INSTANCES) |                        \
     (1u << REDDO2D_LAYER_FRONT))

// the alpha cutoff of the renderer of a caster, 0.1 of a byte as Unity sets it, rounded
#define SCENE_CASTER_CUTOFF 26u

// the place the share `alpha` of the way from `before` to `after`, all in 16.16
EMBED_INLINE embed_i32 scene_between(embed_i32 before, embed_i32 after, embed_i32 alpha)
{
    // two places of a room lie inside 32767 pixels, and a share of their way stays inside 32 bits
    return before + (embed_i32)((((embed_i64)after - (embed_i64)before) * alpha) / SCENE_WHOLE);
}

// The view of a draw. It holds the scene, the world, the surface of the compositor, and the top left of the view in
// 16.16. Then it holds the share of the way between the two steps and the whole scale of the window
typedef struct
{
    Reddo2dScene *scene;
    const Reddo2dWorld *world;
    Compositor *compositor;
    embed_u32 surface;
    embed_i32 view_x;
    embed_i32 view_y;
    embed_i32 alpha;
    embed_i32 scale;
} SceneView;

// The lamps of the lights of the world of `view` and the edges of its shadow casters, given to the compositor. The
// bits of the layers that the lamps light go into `layers_out`. The answer is the count of the lamps, the points and
// the edges past their bounds, with each that the compositor refused. A game with no lights gives nothing and 0
unsigned int scene_lamps_set(const SceneView *view, embed_u32 *layers_out);

#endif
