// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_frame_outline.c: the finds in the outlines of a frame
#include "skeleton_frame_outline.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/reddo/reddo2d/mesh_source.h"

int r2d_skeleton_frame_outline_imaged(const R2dSkeletonFrameOutlineCfg *args)
{
    return (args->type == REDDO2D_ATTACHMENT_REGION) || (args->type == REDDO2D_ATTACHMENT_MESH) ||
           (args->type == REDDO2D_ATTACHMENT_LINKEDMESH);
}

void r2d_skeleton_frame_outline_middle(const R2dSkeletonFrameOutlineCfg *args)
{
    const float *const places = &args->places_read[2u * args->outline_read->first];
    float low[2] = {places[0], places[1]};
    float high[2] = {places[0], places[1]};
    for (unsigned int at = 1u; at < args->outline_read->count; at += 1u)
    {
        low[0] = arith_min_f32(low[0], places[2u * at]);
        low[1] = arith_min_f32(low[1], places[(2u * at) + 1u]);
        high[0] = arith_max_f32(high[0], places[2u * at]);
        high[1] = arith_max_f32(high[1], places[(2u * at) + 1u]);
    }
    args->middle_out[0] = (low[0] + high[0]) * 0.5f;
    args->middle_out[1] = (low[1] + high[1]) * 0.5f;
}

// 1 where the outline `outline` is of an attachment that a press takes, in the skeleton of `args`
static int outline_pressed(const R2dSkeletonFrameOutlineCfg *args, const Reddo2dBakeOutline *outline)
{
    const unsigned int at = outline->attachment;
    return (at < args->skeleton_read->count.attachments) && (outline->slot < args->skeleton_read->count.slots) &&
           (((args->foreign_read[at / 64u] >> (at % 64u)) & 1ULL) == 0ULL);
}

// the count of the places of the outline `outline` that are its edge: the hull of a mesh, and each place of another
static unsigned int outline_edge(const Reddo2dSkeleton *skeleton, const Reddo2dBakeOutline *outline)
{
    const unsigned int hull = EMBED_CALL(reddo2d_mesh_source.hull, Reddo2dMeshSourceCfg, .skeleton_read = skeleton,
                                         .attachment = outline->attachment);
    return ((hull != 0u) && (hull < outline->count)) ? hull : outline->count;
}

unsigned int r2d_skeleton_frame_outline_front(const R2dSkeletonFrameOutlineCfg *args)
{
    unsigned int place_of[REDDO2D_SLOTS];
    // the last of the draw order stands in front
    for (unsigned int at = 0u; at < args->skeleton_read->count.slots; at += 1u)
    {
        place_of[args->order_read[at]] = at;
    }
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &args->outlines_read[at];
        const int imaged = (outline->type == REDDO2D_ATTACHMENT_REGION) || (outline->type == REDDO2D_ATTACHMENT_MESH);
        if (!imaged || !outline_pressed(args, outline))
        {
            continue;
        }
        const int nearer = (found == REDDO2D_NONE) || (place_of[outline->slot] > place_of[found]);
        const int inside =
            nearer && EMBED_CALL(reddo2d_box_select.inside, Reddo2dBoxSelectCfg,
                                 .places_read = &args->places_read[2u * outline->first],
                                 .count = outline_edge(args->skeleton_read, outline), .from = {args->x, args->y});
        found = inside ? outline->slot : found;
    }
    return found;
}

void r2d_skeleton_frame_outline_boxed(const R2dSkeletonFrameOutlineCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const float *const drag = args->drag_read;
    const Reddo2dSelectBox box = EMBED_CALL(reddo2d_box_select.dragged, Reddo2dBoxSelectCfg, .from = {drag[0], drag[1]},
                                            .to = {drag[2], drag[3]});
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &args->outlines_read[at];
        const int imaged =
            EMBED_CALL(r2d_skeleton_frame_outline_imaged, R2dSkeletonFrameOutlineCfg, .type = outline->type);
        if (!outline_pressed(args, outline) || (outline->count == 0u) || !(imaged ? args->images : args->others))
        {
            continue;
        }
        const float *const places = &args->places_read[2u * outline->first];
        const int closed = skeleton->attachments[outline->attachment].value[REDDO2D_ATTACHMENT_CLOSED] != 0.0;
        const int meets = (outline->type == REDDO2D_ATTACHMENT_PATH)
                              ? EMBED_CALL(reddo2d_box_select.path, Reddo2dBoxSelectCfg, .box = box,
                                           .places_read = places, .count = outline->count, .closed = closed ? 1u : 0u)
                              : EMBED_CALL(reddo2d_box_select.polygon, Reddo2dBoxSelectCfg, .box = box,
                                           .places_read = places, .count = outline_edge(skeleton, outline));
        args->slots_out[outline->slot / 64u] |= (meets ? 1ULL : 0ULL) << (outline->slot % 64u);
    }
}

void r2d_skeleton_frame_outline_vertex(const R2dSkeletonFrameOutlineCfg *args)
{
    float nearest = args->grip * args->grip;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &args->outlines_read[at];
        const unsigned int shown = outline->attachment;
        if ((shown >= REDDO2D_ATTACHMENTS) || (outline->type == REDDO2D_ATTACHMENT_REGION))
        {
            continue;
        }
        const int foreign = ((args->foreign_read[shown / 64u] >> (shown % 64u)) & 1ULL) != 0ULL;
        if ((outline->slot != args->slot) && (!args->others || (outline->type == REDDO2D_ATTACHMENT_MESH) || foreign))
        {
            continue;
        }
        const float *const places = &args->places_read[2u * outline->first];
        for (unsigned int vertex = 0u; vertex < outline->count; vertex += 1u)
        {
            const float across = places[2u * vertex] - args->x;
            const float down = places[(2u * vertex) + 1u] - args->y;
            const float far = (across * across) + (down * down);
            const int nearer = far <= nearest;
            *args->slot_out = nearer ? outline->slot : *args->slot_out;
            *args->vertex_out = nearer ? vertex : *args->vertex_out;
            nearest = nearer ? far : nearest;
        }
    }
}
