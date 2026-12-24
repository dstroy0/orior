// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_weights_internal.h: what the two files of the weights share (edit_weights.c, edit_weights_auto.c)
#ifndef REDDO2D_EDIT_WEIGHTS_INTERNAL_H
#define REDDO2D_EDIT_WEIGHTS_INTERNAL_H
#include "edit_mesh_internal.h"
#include "edit_weights.h"

// the way between two vertices that Weld takes as one place
#define EDIT_WELD_NEAR 0.01f

// a bit for each bone of the list of `weights` (edit_weights.c)
unsigned long long edit_weights_all(const Reddo2dEditWeights *weights);
// 1 where the tool of `args` takes the vertex `vertex`: it has its bit, or no vertex has one (edit_weights.c)
int edit_weights_vertex_picked(const Reddo2dWeightsCfg *args, unsigned int vertex);
// the square of the way from `place` on the axes of a bone of the length `length` to that bone (edit_weights.c)
float edit_weights_bone_far(const float *place, float length);
// The weights of the vertex `vertex` made to add to 1. The bones with no lock change by one factor. Where none
// of them has a weight, the nearest takes the room (edit_weights.c)
void edit_weights_filled(Reddo2dEditWeights *weights, const Reddo2dPose *pose, unsigned int vertex);
// The two ends of the hull edge or of the manual edge `at` of the attachment into `side`. 1, or 0 past the last
// (edit_weights.c)
unsigned int edit_weights_neighbors(const Reddo2dWeightsCfg *args, unsigned int at, unsigned int *side);
// the world places of the vertices of `set` from their weights in `pose` (edit_weights.c)
void edit_weights_world_put(Reddo2dEditVertices *set, const Reddo2dPose *pose);

#endif
