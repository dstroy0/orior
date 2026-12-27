// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_vertex_number.c: the numbers of the tools on an attachment with vertices
#include "skeleton_vertex_number.h"

#include "../../../includes/base/arith/arith.h"

#include "memoria_operor/memoria_operor.h"

// the reach of the computed press from the origin of the tool, in the units of the pose
#define VERTICES_REACH 64.0f
// the degrees of half a turn
#define VERTICES_HALF 180.0f
// the least determinant or scale that a number divides by
#define VERTICES_SMALL 0.0001f

int r2d_skeleton_vertex_number_taken(const R2dSkeletonVertexNumberCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->pose_read->skeleton;
    const unsigned int at =
        (args->slot < skeleton->count.slots) ? args->pose_read->slots[args->slot].attachment : REDDO2D_NONE;
    return (at != REDDO2D_NONE) && (skeleton->attachments[at].type != REDDO2D_ATTACHMENT_REGION) &&
           EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = args->pose_read, .slot = args->slot,
                      .vertices_out = args->vertices_out) &&
           (args->vertices_out->vertices != 0u);
}

int r2d_skeleton_vertex_number_read(const R2dSkeletonVertexNumberCfg *args)
{
    static const unsigned long long s_none[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    const Reddo2dSkeleton *const skeleton = args->pose_read->skeleton;
    const Reddo2dEditVertices *const vertices = args->vertices_read;
    const unsigned long long *const held = (args->picks_read != EMBED_NULL) ? args->picks_read : s_none;
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= held[word];
    }
    // a linked mesh has the vertices and the transform of its parent
    const double *const value = skeleton->attachments[vertices->attachment].value;
    const int whole = (vertices->type == REDDO2D_ATTACHMENT_MESH) && (picked == 0ULL);
    // the count of a hull is a small whole number, not negative
    const unsigned int hull = whole ? (unsigned int)value[REDDO2D_ATTACHMENT_HULL] : 0u;
    const unsigned int count = ((hull != 0u) && (hull < vertices->vertices)) ? hull : vertices->vertices;
    // a deform key keeps no rotation and no scale, as in Spine
    const int turned = whole && args->setup;
    float center[2] = {0.0f, 0.0f};
    (void)EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg, .places_read = vertices->world, .count = count,
                     .options = vertices->type, .vertex_picks = held, .transform_out = center);
    const Reddo2dPoseBone *const bone = &args->pose_read->bones[skeleton->slots[vertices->slot].bone];
    const float size = (bone->a * bone->d) - (bone->b * bone->c);
    if (arith_abs_f32(size) < VERTICES_SMALL)
    {
        return 0;
    }
    const float across = center[0] - bone->world_x;
    const float down = center[1] - bone->world_y;
    // the keys of an attachment are far inside the range of a float
    const Reddo2dPoseValues local = {.x = ((bone->d * across) - (bone->b * down)) / size,
                                     .y = ((bone->a * down) - (bone->c * across)) / size,
                                     .rotation = turned ? (float)value[REDDO2D_ATTACHMENT_ROTATION] : 0.0f,
                                     .scale_x = turned ? (float)value[REDDO2D_ATTACHMENT_SCALE_X] : 1.0f,
                                     .scale_y = turned ? (float)value[REDDO2D_ATTACHMENT_SCALE_Y] : 1.0f,
                                     .inherit = REDDO2D_INHERIT_NORMAL};
    EMBED_CALL(reddo2d_edit_region.placed, Reddo2dEditCfg, .pose_read = args->pose_read,
               .bone = skeleton->slots[vertices->slot].bone, .values_read = &local, .drag = args->drag_out);
    return 1;
}

int r2d_skeleton_vertex_number_moved(const R2dSkeletonVertexNumberCfg *args)
{
    const Reddo2dEditMatrix *const bone = args->parent_read;
    const Reddo2dPoseValues *const pressed = args->from_read;
    const Reddo2dPoseValues *const to = args->to_read;
    float *const press = args->press_out;
    float *const place = args->place_out;
    press[0] = VERTICES_REACH;
    press[1] = 0.0f;
    place[0] = VERTICES_REACH;
    place[1] = 0.0f;
    if (args->tool == REDDO2D_TOOL_ROTATE)
    {
        // a bone that mirrors turns its attachment the other way in the world
        const int mirrors = ((bone->a * bone->d) - (bone->b * bone->c)) < 0.0f;
        const float turn = (to->rotation - pressed->rotation) * (mirrors ? -1.0f : 1.0f);
        // an angle of a few turns is far inside the range of a float
        const float angle = turn * ((float)ARITH_PI / VERTICES_HALF);
        place[0] = VERTICES_REACH * (float)arith_cos((double)angle);
        place[1] = VERTICES_REACH * (float)arith_sin((double)angle);
    }
    else if (args->tool == REDDO2D_TOOL_TRANSLATE)
    {
        const float across = to->x - pressed->x;
        const float down = to->y - pressed->y;
        place[0] = press[0] + (bone->a * across) + (bone->b * down);
        place[1] = press[1] + (bone->c * across) + (bone->d * down);
    }
    else
    {
        if ((arith_abs_f32(pressed->scale_x) < VERTICES_SMALL) || (arith_abs_f32(pressed->scale_y) < VERTICES_SMALL))
        {
            return 0;
        }
        const float share[2] = {to->scale_x / pressed->scale_x, to->scale_y / pressed->scale_y};
        press[0] = VERTICES_REACH * (bone->a + bone->b);
        press[1] = VERTICES_REACH * (bone->c + bone->d);
        place[0] = VERTICES_REACH * ((bone->a * share[0]) + (bone->b * share[1]));
        place[1] = VERTICES_REACH * ((bone->c * share[0]) + (bone->d * share[1]));
    }
    return 1;
}

void r2d_skeleton_vertex_number_pasted(const R2dSkeletonVertexNumberCfg *args)
{
    const R2dSkeletonVertexPaste *const paste = args->paste_read;
    const Reddo2dEditVertices *const vertices = args->vertices_read;
    const Reddo2dPose *const pose = args->pose_read;
    const Reddo2dPoseBone *const bone = &pose->bones[pose->skeleton->slots[vertices->slot].bone];
    float *const places = args->place_out;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = places, .src = vertices->world,
               .bytes = 2u * REDDO2D_EDIT_VERTICES * EMBED_SIZEOF(float));
    for (unsigned int at = 0u; at < paste->count; at += 1u)
    {
        const unsigned int vertex = paste->vertex[at];
        if (vertex >= vertices->vertices)
        {
            continue;
        }
        const float x = paste->places[2u * at];
        const float y = paste->places[(2u * at) + 1u];
        places[2u * vertex] = paste->world ? x : ((bone->a * x) + (bone->b * y) + bone->world_x);
        places[(2u * vertex) + 1u] = paste->world ? y : ((bone->c * x) + (bone->d * y) + bone->world_y);
    }
}
