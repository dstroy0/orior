// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// graph.h: the curves of the Graph of an animation as Spine shows them, made from a skeleton that the read gives
// (skeleton.h). A curve is one value of one timeline of a record, against the time. The keys of the timeline come from
// a row of the Dopesheet (dopesheet.h), in the order of their time.
//
// The value of each key comes from its curves (reddo2d_skeleton_curves). Between two keys the curve goes as the pose
// takes it (pose.h). A stepped curve holds its value up to the next key. A linear curve goes straight to the next key.
// A bezier curve goes through REDDO2D_GRAPH_STEPS lines. A bezier key has two handles in the time and the value: the
// handle out of the key, and the handle into the next key
#ifndef REDDO2D_GRAPH_H
#define REDDO2D_GRAPH_H
#include "dopesheet.h"

// the lines of a step of a bezier curve
#define REDDO2D_GRAPH_STEPS 16u

typedef struct Reddo2dGraphCfg Reddo2dGraphCfg;

// a point of a curve: its time in seconds and its value
typedef struct
{
    double time;
    float value;
} Reddo2dGraphPoint;

// A key of a curve: its time in seconds, its value, and the line of its statement from 1. Then 1 where it has the
// handles of a bezier to the next key, else 0. Then come those handles: the time and the value of the
// handle out of the key, then those of the handle into the next key. Then comes the curve of the key. A curve of its
// own comes before the curve of its `time`. Last come the states of its handles, `automatic` and `separate`
typedef struct
{
    double time;
    float value;
    unsigned int line;
    unsigned int handled;
    float handles[4];
    unsigned int curve;
    unsigned int automatic;
    unsigned int separate;
} Reddo2dGraphKey;

// The curve `value` of the `count` keys at `keys_read` of `skeleton_read`, the keys of one timeline in the order of
// their time. Each key goes into `keys_out`, which holds `count`. The points of the curve go into `points_out`, at
// most `points_room`, and their count into `points_count_out`.
//
// The answer is REDDO2D_READ, or REDDO2D_TABLE_FULL where the points pass their room. A full table holds the points
// that fit
unsigned int reddo2d_graph_traced(const Reddo2dGraphCfg *args);
// The name of the curve `value` of the key `key_read` of `skeleton_read`, as the JSON of Spine names it. A key with one
// curve gives the empty name
const char *reddo2d_graph_name(const Reddo2dGraphCfg *args);

struct Reddo2dGraphCfg
{
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dDopesheetKey *keys_read;
    unsigned int count;
    unsigned int value;
    Reddo2dGraphKey *keys_out;
    Reddo2dGraphPoint *points_out;
    unsigned int points_room;
    unsigned int *points_count_out;
    const Reddo2dKey *key_read;
};

typedef struct
{
    unsigned int (*traced)(const Reddo2dGraphCfg *args);
    const char *(*name)(const Reddo2dGraphCfg *args);
} Reddo2dGraphNs;
EMBED_TABLE_LAYOUT(Reddo2dGraphNs, traced, name);
EMBED_TABLE_STORAGE Reddo2dGraphNs reddo2d_graph EMBED_UNUSED = {
    .traced = reddo2d_graph_traced,
    .name = reddo2d_graph_name,
};

#endif
