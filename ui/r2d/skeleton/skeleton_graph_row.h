// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_graph_row.h: the names and the dots of the rows of the Graph, as in Spine. A property has one name and one
// dot, and each of its curves follows the first one with no name of its own. The calls hold no state
// (skeleton_graph_row.c)
#ifndef R2D_SKELETON_GRAPH_ROW_H
#define R2D_SKELETON_GRAPH_ROW_H
#include "skeleton_curves.h"

typedef struct R2dSkeletonGraphRowCfg R2dSkeletonGraphRowCfg;

// The row with a name that stands `steps` names after the row `at`, or before it where `steps` is negative. With 0
// steps, a curve with no name gives the row of its name. The answer is `count` past the last name, and 0 before the
// first one
unsigned int r2d_skeleton_graph_row_stepped(const R2dSkeletonGraphRowCfg *args);
// 1 where the row `at` keeps a dot of its own: a row of a property, of an event or of the draw order. Else 0, as the
// dot of the overview and the dot of a bone show those of their rows
int r2d_skeleton_graph_row_dotted(const R2dSkeletonGraphRowCfg *args);
// The row after the last row that the dot of the row `at` sets. The dot of the overview sets each row, the dot of a
// bone its properties, and the dot of a property its curves
unsigned int r2d_skeleton_graph_row_reached(const R2dSkeletonGraphRowCfg *args);
// 1 where each dot that the row `at` sets is on, and each other dot is off
int r2d_skeleton_graph_row_alone(const R2dSkeletonGraphRowCfg *args);

struct R2dSkeletonGraphRowCfg
{
    const R2dSkeletonGraphRow *rows;
    unsigned int count;
    unsigned int at;
    long long steps;
};

typedef struct
{
    unsigned int (*stepped)(const R2dSkeletonGraphRowCfg *args);
    int (*dotted)(const R2dSkeletonGraphRowCfg *args);
    unsigned int (*reached)(const R2dSkeletonGraphRowCfg *args);
    int (*alone)(const R2dSkeletonGraphRowCfg *args);
} R2dSkeletonGraphRowNs;
EMBED_TABLE_LAYOUT(R2dSkeletonGraphRowNs, stepped, dotted, reached, alone);
EMBED_TABLE_STORAGE R2dSkeletonGraphRowNs r2d_skeleton_graph_row EMBED_UNUSED = {
    .stepped = r2d_skeleton_graph_row_stepped,
    .dotted = r2d_skeleton_graph_row_dotted,
    .reached = r2d_skeleton_graph_row_reached,
    .alone = r2d_skeleton_graph_row_alone,
};

#endif
