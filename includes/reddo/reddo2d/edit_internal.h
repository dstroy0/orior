// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_internal.h: what the vertex tools share. A vertex of a set holds its numbers and the bones of its weights. The
// walk of the set finds the place of each vertex in each table. The tools put each vertex of a new set from an
// old set, and move it in the world through its bones (edit_vertex.c, edit_knot.c, edit_vertex_write.c)
#ifndef REDDO2D_EDIT_INTERNAL_H
#define REDDO2D_EDIT_INTERNAL_H
#include "edit.h"
#include "pose_internal.h"

// The count of the numbers of the vertex at the number `number` of `set`. A vertex has x and y, or the count of its
// bones and x, y and the weight for each bone
unsigned int edit_vertex_size(const Reddo2dEditVertices *set, unsigned int number);
// The head of `from` into `to`, with no vertices
void edit_vertices_emptied(Reddo2dEditVertices *to, const Reddo2dEditVertices *from);
// The vertex `vertex` of `from`, at the number `number` and the weight `weight`, put after the vertices of `to`. 1, or
// 0 where `to` is at its bounds
int edit_vertex_put(Reddo2dEditVertices *to, const Reddo2dEditVertices *from, unsigned int vertex, unsigned int number,
                    unsigned int weight);
// The vertex `vertex` of `set`, at the number `number` and the weight `weight`, moved to the world place `x`, `y`. The
// move goes back through the bones of `pose` into the place of the vertex on each bone
void edit_vertex_shifted(Reddo2dEditVertices *set, const Reddo2dPose *pose, unsigned int vertex, unsigned int number,
                         unsigned int weight, float x, float y);

#endif
