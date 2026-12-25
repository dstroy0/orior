// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_weights_tool.c: what the Weights tool finds in a table of weights, and the stroke of its brush
#include "edit_weights_tool.h"

#include "../../base/arith/arith.h"

// the difference of two weights that show as one
#define WEIGHTS_SAME 0.0005f
// the most dabs of a brush in one move
#define WEIGHTS_DABS 32.0f

// 1 where `picks` has the bit of the vertex `vertex`
static int vertex_picked(const unsigned long long *picks, unsigned int vertex)
{
    return ((picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL;
}

unsigned int reddo2d_weights_tool_attached(const Reddo2dWeightsToolCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->pose_read->skeleton;
    const unsigned int shown =
        (args->slot < skeleton->count.slots) ? args->pose_read->slots[args->slot].attachment : REDDO2D_NONE;
    if (shown >= skeleton->count.attachments)
    {
        return REDDO2D_NONE;
    }
    const int linked = skeleton->attachments[shown].type == REDDO2D_ATTACHMENT_LINKEDMESH;
    const unsigned int at = linked ? skeleton->attachments[shown].parent : shown;
    if (at >= skeleton->count.attachments)
    {
        return REDDO2D_NONE;
    }
    const unsigned int type = skeleton->attachments[at].type;
    const int takes = (type == REDDO2D_ATTACHMENT_MESH) || (type == REDDO2D_ATTACHMENT_PATH) ||
                      (type == REDDO2D_ATTACHMENT_BOUNDINGBOX) || (type == REDDO2D_ATTACHMENT_CLIPPING);
    return takes ? at : REDDO2D_NONE;
}

void reddo2d_weights_tool_boned(const Reddo2dWeightsToolCfg *args)
{
    const Reddo2dEditWeights *const weights = args->weights_read;
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        unsigned long long weighs = 0ULL;
        for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
        {
            weighs |= (weights->weight[vertex][bone] > 0.0f) ? (1ULL << bone) : 0ULL;
        }
        args->picks_out[vertex / 64u] |= ((weighs & args->bone_picks) != 0ULL) ? (1ULL << (vertex % 64u)) : 0ULL;
    }
}

float reddo2d_weights_tool_weighed(const Reddo2dWeightsToolCfg *args)
{
    const Reddo2dEditWeights *const weights = args->weights_read;
    const unsigned long long *const picks = args->vertex_picks;
    float weight = 0.0f;
    int found = 0;
    for (unsigned int vertex = 0u; (picks != NULL) && (vertex < weights->vertices); vertex += 1u)
    {
        for (unsigned int bone = 0u; bone < weights->bones; bone += 1u)
        {
            const float own = weights->weight[vertex][bone];
            const int taken = (!found || ((args->greatest != 0u) && (own > weight))) && vertex_picked(picks, vertex) &&
                              (((args->bone_picks >> bone) & 1ULL) != 0ULL);
            weight = taken ? own : weight;
            found |= taken;
        }
    }
    return weight;
}

Reddo2dWeightsRow reddo2d_weights_tool_row(const Reddo2dWeightsToolCfg *args)
{
    const Reddo2dEditWeights *const weights = args->weights_read;
    const unsigned long long *const picks = args->vertex_picks;
    Reddo2dWeightsRow row = {0.0f, 0u, 0u, 0u};
    for (unsigned int vertex = 0u; vertex < weights->vertices; vertex += 1u)
    {
        if ((picks != NULL) && !vertex_picked(picks, vertex))
        {
            continue;
        }
        const float weight = weights->weight[vertex][args->bone];
        row.mixed |= ((row.weighs != 0u) && (arith_abs_f32(weight - row.weight) > WEIGHTS_SAME)) ? 1u : 0u;
        row.weight = (row.weighs == 0u) ? weight : row.weight;
        row.has |= (weight > 0.0f) ? 1u : 0u;
        row.weighs = 1u;
    }
    // with no selection, a row says whether its bone has weights, and gives no weight
    row.weighs = (picks != NULL) ? row.weighs : 0u;
    return row;
}

void reddo2d_weights_tool_brushed(const Reddo2dWeightsToolCfg *args)
{
    const float across = args->to[0] - args->from[0];
    const float down = args->to[1] - args->from[1];
    const float far = arith_root_f32((across * across) + (down * down));
    // the count of the dabs is from 1 to WEIGHTS_DABS
    const unsigned int dabs =
        (unsigned int)arith_clamp_f32(arith_ceil_f32((4.0f * far) / args->brush_read->size), 1.0f, WEIGHTS_DABS);
    for (unsigned int dab = 1u; dab <= dabs; dab += 1u)
    {
        const float share = (float)dab / (float)dabs;
        EMBED_CALL(reddo2d_weights.brushed, Reddo2dWeightsCfg, .weights = args->weights,
                   .weights_read = args->begun_read, .brush_read = args->brush_read, .bone_picks = args->bone_picks,
                   .vertex_picks = args->vertex_picks, .shares_read = args->shares_read,
                   .x = args->from[0] + (across * share), .y = args->from[1] + (down * share));
    }
}

unsigned long long reddo2d_weights_tool_matched(const Reddo2dWeightsToolCfg *args)
{
    const Reddo2dEditWeights *const list = args->weights_read;
    unsigned long long both = 0ULL;
    for (unsigned int own = 0u; own < args->other_read->bones; own += 1u)
    {
        unsigned int place = 0u;
        for (unsigned int bone = 0u; bone < list->bones; bone += 1u)
        {
            place = (list->bone[bone] == args->other_read->bone[own]) ? (bone + 1u) : place;
        }
        // the list has REDDO2D_BOUND_BONES bones at most, and a byte holds their count
        args->places_out[own] = (unsigned char)place;
        both |= (place != 0u) ? (1ULL << (place - 1u)) : 0ULL;
    }
    return both;
}

unsigned long long reddo2d_weights_tool_placed(const Reddo2dWeightsToolCfg *args)
{
    unsigned long long picks = 0ULL;
    for (unsigned int own = 0u; own < args->count; own += 1u)
    {
        const unsigned int place = args->places_read[own];
        picks |= ((place != 0u) && (((args->bone_picks >> (place - 1u)) & 1ULL) != 0ULL)) ? (1ULL << own) : 0ULL;
    }
    return picks;
}
