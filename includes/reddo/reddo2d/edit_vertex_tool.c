// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_vertex_tool.c: the Rotate, Translate and Scale tools of Spine on the vertices of a path, a `boundingbox` or a
// clip. The tool takes the selected vertices, or each vertex where the selection has none. A selected knot of a path
// takes its two handles with it. The vertices near the selection take the share of the change that the soft selection
// gives them.
//
//
// Rotate and Scale go round the centroid of the vertices that the tool takes, or round the origin that the drag gives.
// The attachment keeps no rotation and no scale, and thus its vertices alone change
#include "edit_internal.h"

#include "memoria_operor/memoria_operor.h"

// the least length or determinant that a tool divides by
#define EDIT_TOOL_SMALL 0.0001f
// Shift of Spine turns by steps of this many degrees
#define EDIT_TOOL_STEP 15.0f

// The matrix that a tool puts on each vertex round `x`, `y`, and then the move. Last come the degrees of a turn and the
// two shares of a stretch
typedef struct
{
    float a;
    float b;
    float c;
    float d;
    float x;
    float y;
    float move_x;
    float move_y;
    float degrees;
    float across;
    float down;
} EditToolChange;

// the bits of the vertices that a tool takes from the selection `held` of `vertices` vertices of the type `type`, into
// `picks`
static void tool_picks_made(const unsigned long long *held, unsigned int vertices, unsigned int type,
                            unsigned long long *picks)
{
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        any |= held[word];
        picks[word] = held[word];
    }
    // a selection with no vertex takes each vertex
    const unsigned long long every = (any == 0ULL) ? ~0ULL : 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picks[word] |= every;
    }
    const int path = type == REDDO2D_ATTACHMENT_PATH;
    for (unsigned int knot = 1u; path && ((knot + 1u) < vertices); knot += 3u)
    {
        const unsigned long long bit = (held[knot / 64u] >> (knot % 64u)) & 1ULL;
        picks[(knot - 1u) / 64u] |= bit << ((knot - 1u) % 64u);
        picks[(knot + 1u) / 64u] |= bit << ((knot + 1u) % 64u);
    }
}

// The centroid of the vertices of `picks` among the `vertices` places of `places`, into `center`. The answer is the
// count of them
static unsigned int tool_centered(const float *places, unsigned int vertices, const unsigned long long *picks,
                                  float *center)
{
    float across = 0.0f;
    float down = 0.0f;
    unsigned int taken = 0u;
    for (unsigned int vertex = 0u; vertex < vertices; vertex += 1u)
    {
        // a bit is 0 or 1, and it fits an unsigned int
        const unsigned int bit = (unsigned int)((picks[vertex / 64u] >> (vertex % 64u)) & 1ULL);
        const float held = (float)bit;
        across += places[2u * vertex] * held;
        down += places[(2u * vertex) + 1u] * held;
        taken += bit;
    }
    // a count of vertices is at most REDDO2D_EDIT_VERTICES, and a float holds it whole
    const float share = (taken != 0u) ? (1.0f / (float)taken) : 0.0f;
    center[0] = across * share;
    center[1] = down * share;
    return taken;
}

unsigned int reddo2d_edit_vertices_centered(const Reddo2dEditCfg *args)
{
    const unsigned int vertices = (args->count < REDDO2D_EDIT_VERTICES) ? args->count : REDDO2D_EDIT_VERTICES;
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS];
    tool_picks_made(args->vertex_picks, vertices, args->options, picks);
    return tool_centered(args->places_read, vertices, picks, args->transform_out);
}

float edit_feathered(float size, float feather, float far)
{
    const float edge = size * arith_clamp_f32(feather, 0.0f, 1.0f);
    const float inside = size - arith_root_f32(far);
    const float share = (edge > 0.0f) ? arith_clamp_f32(inside / edge, 0.0f, 1.0f) : 1.0f;
    return (inside < 0.0f) ? 0.0f : share;
}

// The square of the way from the place `x`, `y` to the nearest of the `count` places at `places`, more than 0 of them
static float tool_nearest(const float *places, unsigned int count, float x, float y)
{
    float nearest = 0.0f;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float across = places[2u * at] - x;
        const float down = places[(2u * at) + 1u] - y;
        const float far = (across * across) + (down * down);
        nearest = ((at == 0u) || (far < nearest)) ? far : nearest;
    }
    return nearest;
}

// the share of each handle of the knots of a path of `vertices` vertices put from the shares of the three
static void tool_path_shared(const unsigned long long *held, unsigned int vertices, float *shares)
{
    for (unsigned int knot = 1u; (knot + 1u) < vertices; knot += 3u)
    {
        float own[3];
        float sum = 0.0f;
        for (unsigned int side = 0u; side < 3u; side += 1u)
        {
            const unsigned int vertex = knot - 1u + side;
            own[side] = (((held[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL) ? 1.0f : 0.0f;
            sum += own[side];
        }
        for (unsigned int side = 0u; side < 3u; side += 1u)
        {
            const unsigned int vertex = knot - 1u + side;
            const float soft = arith_max_f32(shares[vertex], shares[knot]);
            shares[vertex] = (sum > 0.0f) ? own[side] : soft;
        }
    }
}

void reddo2d_edit_vertices_softened(const Reddo2dEditCfg *args)
{
    const unsigned int vertices = (args->count < REDDO2D_EDIT_VERTICES) ? args->count : REDDO2D_EDIT_VERTICES;
    const unsigned long long *const held = args->vertex_picks;
    const Reddo2dEditSoft *const soft = args->soft_read;
    float *const shares = args->shares_out;
    float picked[2u * REDDO2D_EDIT_VERTICES];
    unsigned int count = 0u;
    for (unsigned int vertex = 0u; vertex < vertices; vertex += 1u)
    {
        const int own = ((held[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL;
        shares[vertex] = own ? 1.0f : 0.0f;
        picked[2u * count] = args->places_read[2u * vertex];
        picked[(2u * count) + 1u] = args->places_read[(2u * vertex) + 1u];
        count += own ? 1u : 0u;
    }
    if ((soft == EMBED_NULL) || !(soft->size > 0.0f) || (count == 0u))
    {
        return;
    }
    for (unsigned int vertex = soft->hull; vertex < vertices; vertex += 1u)
    {
        const int out = (soft->out != EMBED_NULL) && (((soft->out[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL);
        const float far =
            tool_nearest(picked, count, args->places_read[2u * vertex], args->places_read[(2u * vertex) + 1u]);
        const float share = out ? 0.0f : edit_feathered(soft->size, soft->feather, far);
        shares[vertex] = arith_max_f32(shares[vertex], share);
    }
    if (args->options == REDDO2D_ATTACHMENT_PATH)
    {
        tool_path_shared(held, vertices, shares);
    }
}

// The turn of the pointer from the press to `x`, `y` round the origin of `change`. With Shift in `keep`, the turn goes
// by whole steps
static void tool_turned(EditToolChange *change, const Reddo2dEditCfg *args)
{
    const Reddo2dEditVertexDrag *const drag = args->vertex_drag_read;
    const float from_x = drag->from_x - change->x;
    const float from_y = drag->from_y - change->y;
    const float to_x = args->x - change->x;
    const float to_y = args->y - change->y;
    const float lengths = arith_hypot_f32(from_x, from_y) * arith_hypot_f32(to_x, to_y);
    if (lengths < EDIT_TOOL_SMALL)
    {
        return;
    }
    float cosine = ((from_x * to_x) + (from_y * to_y)) / lengths;
    float sine = ((from_x * to_y) - (from_y * to_x)) / lengths;
    change->degrees = arith_atan2_f32(sine, cosine) * POSE_DEGREES;
    if ((args->keep & REDDO2D_EDIT_ANGLE) != 0u)
    {
        change->degrees = arith_round_f32(change->degrees / EDIT_TOOL_STEP) * EDIT_TOOL_STEP;
        cosine = pose_cos(change->degrees);
        sine = pose_sin(change->degrees);
    }
    change->a = cosine;
    change->b = -sine;
    change->c = sine;
    change->d = cosine;
}

// The stretch of the pointer from the press to `x`, `y` along the axes of the bone of the `slot`. An axis along which
// the press is within `grip` of the origin does not stretch
static void tool_stretched(EditToolChange *change, const Reddo2dEditCfg *args)
{
    const Reddo2dEditVertexDrag *const drag = args->vertex_drag_read;
    const Reddo2dPose *const pose = args->pose_read;
    const Reddo2dPoseBone *const bone = &pose->bones[pose->skeleton->slots[drag->press.slot].bone];
    const float a = bone->a;
    const float b = bone->b;
    const float c = bone->c;
    const float d = bone->d;
    const float whole = (a * d) - (b * c);
    if (arith_abs_f32(whole) < EDIT_TOOL_SMALL)
    {
        return;
    }
    const float inverse = 1.0f / whole;
    const float from_x = drag->from_x - change->x;
    const float from_y = drag->from_y - change->y;
    const float to_x = args->x - change->x;
    const float to_y = args->y - change->y;
    const float from[2] = {((d * from_x) - (b * from_y)) * inverse, ((a * from_y) - (c * from_x)) * inverse};
    const float to[2] = {((d * to_x) - (b * to_y)) * inverse, ((a * to_y) - (c * to_x)) * inverse};
    const int held_x = (arith_abs_f32(from[0]) * arith_hypot_f32(a, c)) > args->grip;
    const int held_y = (arith_abs_f32(from[1]) * arith_hypot_f32(b, d)) > args->grip;
    const float across = held_x ? (to[0] / from[0]) : 1.0f;
    const float down = held_y ? (to[1] / from[1]) : 1.0f;
    change->across = across;
    change->down = down;
    // the stretch is the axes, then the shares, then the inverse of the axes
    change->a = ((a * across * d) - (b * down * c)) * inverse;
    change->b = ((b * down * a) - (a * across * b)) * inverse;
    change->c = ((c * across * d) - (d * down * c)) * inverse;
    change->d = ((d * down * a) - (c * across * b)) * inverse;
}

void reddo2d_edit_vertices_transformed(const Reddo2dEditCfg *args)
{
    const Reddo2dEditVertexDrag *const drag = args->vertex_drag_read;
    const Reddo2dEditVertices *const press = &drag->press;
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS];
    tool_picks_made(drag->picks, press->vertices, press->type, picks);
    float places[2u * REDDO2D_EDIT_VERTICES];
    float center[2];
    (void)tool_centered(press->world, press->vertices, picks, center);
    const float *const origin = (drag->origin_given != 0u) ? drag->origin : center;
    EditToolChange change = {.a = 1.0f, .d = 1.0f, .x = origin[0], .y = origin[1], .across = 1.0f, .down = 1.0f};
    if (args->tool == REDDO2D_TOOL_ROTATE)
    {
        tool_turned(&change, args);
    }
    if (args->tool == REDDO2D_TOOL_SCALE)
    {
        tool_stretched(&change, args);
    }
    const int moves = args->tool == REDDO2D_TOOL_TRANSLATE;
    change.move_x = moves ? (args->x - drag->from_x) : 0.0f;
    change.move_y = moves ? (args->y - drag->from_y) : 0.0f;
    for (unsigned int vertex = 0u; vertex < press->vertices; vertex += 1u)
    {
        const int held = ((picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL;
        const float share = held ? 1.0f : drag->share[vertex];
        const float x = press->world[2u * vertex];
        const float y = press->world[(2u * vertex) + 1u];
        const float across = x - change.x;
        const float down = y - change.y;
        const float to_x = change.x + (change.a * across) + (change.b * down) + change.move_x;
        const float to_y = change.y + (change.c * across) + (change.d * down) + change.move_y;
        // a vertex of the share 1 takes its place whole, with no rounding of a sum
        places[2u * vertex] = held ? to_x : (x + ((to_x - x) * share));
        places[(2u * vertex) + 1u] = held ? to_y : (y + ((to_y - y) * share));
    }
    edit_vertices_placed(args, places);
    if (args->transform_out != EMBED_NULL)
    {
        // a bone that mirrors turns the other way in its own axes
        const Reddo2dPose *const pose = args->pose_read;
        const Reddo2dPoseBone *const bone = &pose->bones[pose->skeleton->slots[press->slot].bone];
        const int mirrors = ((bone->a * bone->d) - (bone->b * bone->c)) < 0.0f;
        args->transform_out[0] = mirrors ? -change.degrees : change.degrees;
        args->transform_out[1] = change.across;
        args->transform_out[2] = change.down;
    }
}
