// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_transform_copy.c: the copy of transforms and of the places of vertices
#include "skeleton_transform_copy.h"

#include "../../../includes/base/arith/arith.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "clz/clz.h"
#include "memoria_operor/memoria_operor.h"

// the least determinant of a bone that gives a place in the world back
#define TRANSFORM_SMALL 0.0001f

void r2d_skeleton_transform_copy_put(const R2dSkeletonTransformCopyCfg *args)
{
    R2dSkeletonTransformCopied *const copied = args->copied_out;
    if (copied->count < REDDO2D_BONES)
    {
        Reddo2dEditTransform *const copy = &copied->copy[copied->count];
        copy->local = args->drag->local;
        copy->world = args->drag->world;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = copy->name, .src = args->name, .cap = EMBED_SIZEOF(copy->name));
        copied->count += 1u;
    }
}

// the transform of `copied` with the name `name`, or EMBED_NULL
static const Reddo2dEditTransform *transform_found(const R2dSkeletonTransformCopied *copied, const char *name)
{
    const Reddo2dEditTransform *found = EMBED_NULL;
    for (unsigned int at = 0u; (found == EMBED_NULL) && (at < copied->count); at += 1u)
    {
        const int own = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = copied->copy[at].name, .other = name,
                                   .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE;
        found = own ? &copied->copy[at] : EMBED_NULL;
    }
    return found;
}

int r2d_skeleton_transform_copy_named(const R2dSkeletonTransformCopyCfg *args)
{
    return transform_found(args->copied, args->name) != EMBED_NULL;
}

const Reddo2dEditTransform *r2d_skeleton_transform_copy_given(const R2dSkeletonTransformCopyCfg *args)
{
    if (args->by_name)
    {
        return transform_found(args->copied, args->name);
    }
    const unsigned int place = (args->copied->count == 1u) ? 0u : args->at;
    return (place < args->copied->count) ? &args->copied->copy[place] : EMBED_NULL;
}

void r2d_skeleton_transform_copy_ordered(const R2dSkeletonTransformCopyCfg *args)
{
    R2dSkeletonVertexOrder *const order = args->order_out;
    const unsigned long long *const picks = args->picks;
    if (order->shape != args->shape)
    {
        *order = (R2dSkeletonVertexOrder){.shape = args->shape};
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = order->picks, .other = picks, .bytes = EMBED_SIZEOF(order->picks)) ==
        0)
    {
        return;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < order->count; at += 1u)
    {
        const unsigned int vertex = order->vertex[at];
        const unsigned long long bits = picks[vertex / 64u] >> (vertex % 64u);
        // a vertex that the selection lost gives its place to the next one
        order->vertex[count] = vertex;
        count += (unsigned int)(bits & 1ULL);
    }
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        unsigned long long added = picks[word] & ~order->picks[word];
        for (; (added != 0ULL) && (count < REDDO2D_EDIT_VERTICES); added &= added - 1ULL)
        {
            // the count of the zeros under a bit of a word is below 64
            order->vertex[count] = (word * 64u) + (unsigned int)EMBED_CALL(clz.trail, ClzCfg, .val = added);
            count += 1u;
        }
        order->picks[word] = picks[word];
    }
    order->count = count;
}

unsigned int r2d_skeleton_transform_copy_places(const R2dSkeletonTransformCopyCfg *args)
{
    const Reddo2dPoseBone *const bone = args->bone;
    const float whole = (bone->a * bone->d) - (bone->b * bone->c);
    unsigned int count = 0u;
    for (unsigned int at = 0u; (arith_abs_f32(whole) > TRANSFORM_SMALL) && (at < args->order->count); at += 1u)
    {
        const unsigned int vertex = args->order->vertex[at];
        if (vertex >= args->vertices->vertices)
        {
            continue;
        }
        float *const world = &args->world_out[2u * count];
        float *const local = &args->local_out[2u * count];
        world[0] = args->vertices->world[2u * vertex];
        world[1] = args->vertices->world[(2u * vertex) + 1u];
        const float across = world[0] - bone->world_x;
        const float down = world[1] - bone->world_y;
        local[0] = ((bone->d * across) - (bone->b * down)) / whole;
        local[1] = ((bone->a * down) - (bone->c * across)) / whole;
        count += 1u;
    }
    return count;
}
