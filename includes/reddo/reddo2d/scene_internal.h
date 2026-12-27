// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_internal.h: what the draw of a scene and its lights share. That is the place between two steps and the matrix
// of an instance. Then it is the lamps and the casters of a draw, and the live limbs of an instance in their place. The
// sources of the draw and of the casters alone include this (scene.c, scene_draw.c, scene_light.c, scene_live.c)
#ifndef REDDO2D_SCENE_INTERNAL_H
#define REDDO2D_SCENE_INTERNAL_H
#include "scene.h"

// the whole share of the way between two steps, and of an opacity, in 16.16
#define SCENE_WHOLE 65536

// the alpha cutoff of the renderer of a tile caster, 0.1 of a byte as Unity sets it, rounded up
#define SCENE_CASTER_CUTOFF 26u

// the place the share `alpha` of the way from `before` to `after`, all in 16.16
EMBED_INLINE embed_i32 scene_between(embed_i32 before, embed_i32 after, embed_i32 alpha)
{
    // two places of a room lie inside 32767 pixels, and a share of their way stays inside 32 bits
    return before + (embed_i32)((((embed_i64)after - (embed_i64)before) * alpha) / SCENE_WHOLE);
}

// The most of a place in a view in 16.16. A view is far smaller, and thus a thing past it does not show
#define SCENE_FAR (32767LL * SCENE_WHOLE)

// The place `place` of the room from the place `view` of a view, in 16.16. A view of an editor can be far from it, and
// the answer then stops at SCENE_FAR
EMBED_INLINE embed_i32 scene_seen(embed_i64 place, embed_i64 view)
{
    const embed_i64 way = place - view;
    const embed_i64 raised = (way < -SCENE_FAR) ? -SCENE_FAR : way;
    // a place inside SCENE_FAR holds in 32 bits
    return (embed_i32)((raised > SCENE_FAR) ? SCENE_FAR : raised);
}

// The matrix of the row `row` of `world`: a place of the instance goes to the room by its scale and then by its turn.
// The way of a pixel across is in 0 and 2, and the way of a pixel down is in 1 and 3
EMBED_INLINE void scene_matrix(const Reddo2dWorld *world, unsigned int row, float matrix[4])
{
    const float across = (float)world->image_xscale[row] / (float)SCENE_WHOLE;
    const float down = (float)world->image_yscale[row] / (float)SCENE_WHOLE;
    const float cosine = (float)world->turn_cosine[row] / (float)SCENE_WHOLE;
    const float sine = (float)world->turn_sine[row] / (float)SCENE_WHOLE;
    const float rise_cosine = (float)world->rise_cosine[row] / (float)SCENE_WHOLE;
    const float rise_sine = (float)world->rise_sine[row] / (float)SCENE_WHOLE;
    matrix[0] = across * cosine;
    matrix[1] = down * rise_sine;
    matrix[2] = -across * sine;
    matrix[3] = down * rise_cosine;
}

// 1 where the row `row` has a scale of 1 or -1 on each axis, no turn and no skew. A turn below 0.22 degrees has a
// cosine of 1 in 16.16, and its sine alone shows it
EMBED_INLINE int scene_plain(const Reddo2dWorld *world, unsigned int row)
{
    const embed_i32 across = world->image_xscale[row];
    const embed_i32 down = world->image_yscale[row];
    return ((across == SCENE_WHOLE) || (across == -SCENE_WHOLE)) && ((down == SCENE_WHOLE) || (down == -SCENE_WHOLE)) &&
           (world->turn_cosine[row] == SCENE_WHOLE) && (world->turn_sine[row] == 0) &&
           (world->rise_cosine[row] == SCENE_WHOLE) && (world->rise_sine[row] == 0);
}

// The alpha cutoff of `object` as a byte. A pixel at or above the cutoff marks the stencil, as Unity's test keeps it.
// Thus the cutoff rounds up, and the outline of a sprite takes each pixel at or above it
EMBED_INLINE embed_u32 scene_cutoff(const Reddo2dObject *object)
{
    // a cutoff from 0 to 1 in 16.16 times 255, rounded up, is a byte
    return (embed_u32)((((embed_i64)object->value[REDDO2D_OBJECT_ALPHA_CUTOFF] * 255) + (SCENE_WHOLE - 1)) /
                       SCENE_WHOLE);
}

// The view of a draw. It holds the scene, the world, the surface of the compositor, and the top left of the view in
// 16.16. Then it holds the share of the way between the two steps and the whole scale of the window. Then is the owner
// of the cell of the lamps of the scene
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
    const CellOwner *owner;
    const Reddo2dSceneHidden *hidden;
} SceneView;

// 1 where an editor hides the part `part` of the instance at the row `row`, one of REDDO2D_HIDES_*
EMBED_INLINE int scene_instance_hidden(const Reddo2dSceneHidden *hidden, const Reddo2dWorld *world, unsigned int row,
                                       unsigned int part)
{
    const int tabled = (hidden != EMBED_NULL) && (hidden->placements != EMBED_NULL);
    const unsigned int placement = tabled ? world->placement[row] : REDDO2D_NONE;
    return (placement != REDDO2D_NONE) && ((hidden->placements[placement] & part) != 0u);
}

// the hidden layers of the map of the room `room`, or EMBED_NULL where each layer shows
EMBED_INLINE const unsigned char *scene_layers_hidden(const Reddo2dSceneHidden *hidden, unsigned int room)
{
    return ((hidden != EMBED_NULL) && (hidden->room == room)) ? hidden->layers : EMBED_NULL;
}

// The lamps of the lights of the world of `view` and the edges of its shadow casters, given to the compositor. The
// bits of the layers that the lamps light go into `layers_out`. The lamps and the edges take the cell of the scene at
// their counts, from the owner of the view. The answer is the count of the lamps and the edges that the compositor
// refused. Where the pool has no cell for them, it is the count of each lamp and edge. A game with no lights gives
// nothing and 0
unsigned int scene_lamps_set(const SceneView *view, embed_u32 *layers_out);

// A pose of live limbs: the frame of the live limbs before and after an image index. Then comes the share of the way
// from one to the other in 16.16
typedef struct
{
    unsigned int from;
    unsigned int to;
    embed_i32 share;
} ScenePose;

// A live instance. It holds its place in the view in 16.16, and the sign of each of its image scales. Then come the
// ways of a pixel across in 0 and 2 of `matrix`, and of a pixel down in 1 and 3, in 16.16. `size` is the greater size
// of the two scales in 16.16. It is 0 where a scale is 0, and such an instance has no capsules. An instance with a
// ragdoll has the signs alone in both.
//
// Then come its live limbs, and its pose before the step and after it. Then come the pose that its blend starts from,
// and the share of the way from it in 16.16, the whole share where no blend runs. Last is its ragdoll, EMBED_NULL for
// none
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    embed_i32 across;
    embed_i32 down;
    embed_i64 matrix[4];
    embed_i64 size;
    const Reddo2dLive *live;
    ScenePose before;
    ScenePose after;
    ScenePose start;
    embed_i32 blend;
    const PhysicsRagdoll *ragdoll;
} SceneLive;

// A capsule of a live instance in its place. It holds its two ends and its radius in the view in 16.16. Then come its
// color and the light of its joint, each BGRA multiplied by its alpha. Then comes the slot of its joint. Last come the
// origin and the end of the body of the slot in the view in 16.16, with `held` 0 where the slot has no body
typedef struct
{
    embed_i32 x0;
    embed_i32 y0;
    embed_i32 x1;
    embed_i32 y1;
    embed_i32 radius;
    embed_u32 color;
    embed_u32 light;
    unsigned int slot;
    embed_i32 body[4];
    int held;
} SceneCapsule;

// a call that takes each capsule of a live instance, with the context of its caller
typedef void (*SceneCapsulePut)(void *context, const SceneCapsule *capsule);

// The live instance at the row `row` with the sprite `sprite`, whose live limbs are not EMBED_NULL. Its place in the
// view is `x`, `y` in 16.16. The capsules of a slot whose bone has a point in its ragdoll turn onto the bone of the
// ragdoll (scene_live.c)
SceneLive scene_live_made(const SceneView *view, unsigned int row, unsigned int sprite, embed_i32 x, embed_i32 y);
// Each capsule of `instance` in the draw order of its pose, given to `put` with `context`. An instance with a `size` of
// 0 gives none (scene_live.c)
void scene_live_walked(const SceneView *view, const SceneLive *instance, SceneCapsulePut put, void *context);
// The part of the line `end` from -`bound` to `bound` on each axis, into `end`. A line has its first end across and
// down, and then its second end. The part keeps the way of the line, and a line inside stays as it is. The answer is
// 1, or 0 where no part lies inside, and `end` then stays as it is. A place of `end` stays inside 52 bits
// (scene_live.c)
int scene_line_cut(embed_i64 end[4], embed_i64 bound);
// The place in the view in 16.16 of the point `point` of the rig of `instance`, across then down into `place`. It is
// the point of its ragdoll where it has one, else the point of its pose (scene_live.c)
void scene_live_point(const SceneView *view, const SceneLive *instance, unsigned int point, embed_i32 place[2]);

#endif
