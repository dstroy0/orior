// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_weights_tool.h: what the Weights tool of Spine finds in a table of weights, and the stroke of its brush. Each
// call reads what its caller gives and holds no state (edit_weights_tool.c)
#ifndef REDDO2D_EDIT_WEIGHTS_TOOL_H
#define REDDO2D_EDIT_WEIGHTS_TOOL_H

#include "edit_weights.h"

typedef struct Reddo2dWeightsToolCfg Reddo2dWeightsToolCfg;

// the most difference of two weights that show as one
#define REDDO2D_WEIGHTS_SAME 0.0005f

// The weight of one bone on the vertices of a selection: the weight of the first one, and 1 where they differ. Then
// come 1 where one of them has a weight on the bone, and 1 where the selection has a vertex
typedef struct
{
    float weight;
    unsigned int mixed;
    unsigned int has;
    unsigned int weighs;
} Reddo2dWeightsRow;

// The attachment that the `slot` `slot` of `pose_read` shows and that weights work on, or REDDO2D_NONE. A linked mesh
// gives its source, whose vertices it has
unsigned int reddo2d_weights_tool_attached(const Reddo2dWeightsToolCfg *args);
// a bit in `picks_out` for each vertex of `weights_read` with a weight on a bone of the bits `bone_picks`
void reddo2d_weights_tool_boned(const Reddo2dWeightsToolCfg *args);
// The weight of the first bone of `bone_picks` on the first vertex of `vertex_picks`. With `greatest` 1, it is the
// greatest weight of those bones on those vertices. 0 where one of the two has no bit
float reddo2d_weights_tool_weighed(const Reddo2dWeightsToolCfg *args);
// The weights of the bone `bone` of `weights_read` on the vertices of `vertex_picks`, EMBED_NULL for each vertex
Reddo2dWeightsRow reddo2d_weights_tool_row(const Reddo2dWeightsToolCfg *args);
// The brush `brush_read` moved from `from` to `to` over `weights`, with a dab at each quarter of its size. The table at
// the press of the stroke is `begun_read`
void reddo2d_weights_tool_brushed(const Reddo2dWeightsToolCfg *args);
// The place from 1 in the list of `weights_read` for each bone of the table `other_read` into `places_out`, 0 for none.
// The answer is a bit for each bone of the list that the other table has
unsigned long long reddo2d_weights_tool_matched(const Reddo2dWeightsToolCfg *args);
// the bits of the `count` bones whose places in the list are `places_read`, where `bone_picks` has the bit of the place
unsigned long long reddo2d_weights_tool_placed(const Reddo2dWeightsToolCfg *args);

struct Reddo2dWeightsToolCfg
{
    const Reddo2dPose *pose_read;
    unsigned int slot;
    const Reddo2dEditWeights *weights_read;
    const Reddo2dEditWeights *other_read;
    const Reddo2dEditWeights *begun_read;
    Reddo2dEditWeights *weights;
    unsigned int bone;
    unsigned long long bone_picks;
    // REDDO2D_EDIT_VERTEX_WORDS words, EMBED_NULL for no selection
    const unsigned long long *vertex_picks;
    unsigned long long *picks_out;
    const float *shares_read;
    const Reddo2dWeightBrush *brush_read;
    float from[2];
    float to[2];
    unsigned int greatest;
    const unsigned char *places_read;
    unsigned char *places_out;
    unsigned int count;
};

typedef struct
{
    unsigned int (*attached)(const Reddo2dWeightsToolCfg *args);
    void (*boned)(const Reddo2dWeightsToolCfg *args);
    float (*weighed)(const Reddo2dWeightsToolCfg *args);
    Reddo2dWeightsRow (*row)(const Reddo2dWeightsToolCfg *args);
    void (*brushed)(const Reddo2dWeightsToolCfg *args);
    unsigned long long (*matched)(const Reddo2dWeightsToolCfg *args);
    unsigned long long (*placed)(const Reddo2dWeightsToolCfg *args);
} Reddo2dWeightsToolNs;
EMBED_TABLE_LAYOUT(Reddo2dWeightsToolNs, attached, boned, weighed, row, brushed, matched, placed);
EMBED_TABLE_STORAGE Reddo2dWeightsToolNs reddo2d_weights_tool EMBED_UNUSED = {
    .attached = reddo2d_weights_tool_attached,
    .boned = reddo2d_weights_tool_boned,
    .weighed = reddo2d_weights_tool_weighed,
    .row = reddo2d_weights_tool_row,
    .brushed = reddo2d_weights_tool_brushed,
    .matched = reddo2d_weights_tool_matched,
    .placed = reddo2d_weights_tool_placed,
};

#endif
