// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// graph.c: the curves of the Graph. One walk of the keys of a timeline puts each key and the points of its step. The
// value of a step comes from the calls of the pose, and thus the Graph shows the curve that the pose plays
#include "graph.h"

#include "pose.h"

// The names of the curves of each timeline with more than one curve, as the JSON of Spine names them. The names of
// the colors serve the light and the dark colors of rgba, rgb, rgba2 and rgb2
static const char *const s_axes[2] = {"X", "Y"};
static const char *const s_light[4] = {"red", "green", "blue", "alpha"};
static const char *const s_dark[6] = {"red", "green", "blue", "dark red", "dark green", "dark blue"};
static const char *const s_dark_alpha[7] = {"red", "green", "blue", "alpha", "dark red", "dark green", "dark blue"};
static const char *const s_ik[2] = {"mix", "softness"};
static const char *const s_transform[6] = {"mixRotate", "mixX", "mixY", "mixScaleX", "mixScaleY", "mixShearY"};

// A walk of the points of a curve: the points with their room and count. The table is full where a point passes its
// room
typedef struct
{
    Reddo2dGraphPoint *points;
    unsigned int room;
    unsigned int count;
    int full;
} GraphWalk;

// the point at `time` and `value` put where the room holds it
static void graph_point_put(GraphWalk *walk, double time, float value)
{
    if (walk->count >= walk->room)
    {
        walk->full = 1;
        return;
    }
    walk->points[walk->count] = (Reddo2dGraphPoint){time, value};
    walk->count += 1u;
}

// the value of the curve `value` of the key `key`, at the end of the step before it where `end` is 1
static float graph_value(const Reddo2dGraphCfg *args, const Reddo2dKey *key, int end)
{
    float values[REDDO2D_CURVES] = {0.0f};
    (void)EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton_read, .key_read = key,
                     .values_out = values, .end = end);
    return values[(args->value < REDDO2D_CURVES) ? args->value : 0u];
}

// The value at `time` of the step from `key`, at the value `from` and the time `start`, to the value `to` at the time
// `stop`. A bezier of its own takes the handles of its value, and another curve takes the curve of its time
static float graph_between(const Reddo2dGraphCfg *args, const Reddo2dKey *key, double start, double stop, float from,
                           float to, double time)
{
    if (key->owned != 0u)
    {
        return EMBED_CALL(reddo2d_pose.bezier, Reddo2dPoseCfg, .start = start, .stop = stop, .time = time, .from = from,
                          .to = to, .handles_read = key->handles[args->value]);
    }
    // the share of a step is from 0 to 1, far inside a float
    const float share = (float)((time - start) / (stop - start));
    const float curved = EMBED_CALL(reddo2d_pose.curved, Reddo2dPoseCfg, .key_read = key, .percent = share);
    return from + ((to - from) * curved);
}

// The handles of the bezier step from `key` into `handles`, in the time and the value. A bezier of its own holds them
// so. The bezier of a time holds them from 0 to 1 across the time and the value of the step
static void graph_handles(const Reddo2dGraphCfg *args, const Reddo2dKey *key, double start, double stop, float from,
                          float to, float *handles)
{
    if (key->owned != 0u)
    {
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            handles[at] = key->handles[args->value][at];
        }
        return;
    }
    // a time of an animation is a few minutes at most, far inside a float
    const float span = (float)(stop - start);
    handles[0] = (float)start + (key->bezier[0] * span);
    handles[1] = from + (key->bezier[1] * (to - from));
    handles[2] = (float)start + (key->bezier[2] * span);
    handles[3] = from + (key->bezier[3] * (to - from));
}

unsigned int reddo2d_graph_traced(const Reddo2dGraphCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    GraphWalk walk = {args->points_out, args->points_room, 0u, 0};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[args->keys_read[at].key];
        const float from = graph_value(args, key, 0);
        // a curve of its own comes before the curve of its `time`
        const unsigned int curve = (key->owned != 0u) ? key->own : key->curve;
        Reddo2dGraphKey *const put = &args->keys_out[at];
        *put = (Reddo2dGraphKey){key->time, from,           key->line,    0u, {0.0f, 0.0f, 0.0f, 0.0f},
                                 curve,     key->automatic, key->separate};
        graph_point_put(&walk, key->time, from);
        if (at + 1u == args->count)
        {
            continue;
        }
        const Reddo2dKey *const next = &skeleton->keys[args->keys_read[at + 1u].key];
        const float to = graph_value(args, next, 1);
        const int stepped = curve == REDDO2D_CURVE_STEPPED;
        const int bezier = (curve == REDDO2D_CURVE_BEZIER) && (next->time > key->time);
        if (stepped)
        {
            graph_point_put(&walk, next->time, from);
        }
        for (unsigned int part = 1u; bezier && (part < REDDO2D_GRAPH_STEPS); part += 1u)
        {
            // a part of a step is a few dozen at most, far inside a double
            const double time = key->time + (((next->time - key->time) * (double)part) / (double)REDDO2D_GRAPH_STEPS);
            graph_point_put(&walk, time, graph_between(args, key, key->time, next->time, from, to, time));
        }
        // a deform step ends at 1, and the next key starts again from 0
        if (!stepped && (key->timeline == REDDO2D_TIMELINE_DEFORM))
        {
            graph_point_put(&walk, next->time, to);
        }
        if (bezier)
        {
            put->handled = 1u;
            graph_handles(args, key, key->time, next->time, from, to, put->handles);
        }
    }
    *args->points_count_out = walk.count;
    return walk.full ? REDDO2D_TABLE_FULL : REDDO2D_READ;
}

const char *reddo2d_graph_name(const Reddo2dGraphCfg *args)
{
    const Reddo2dKey *const key = args->key_read;
    const unsigned int count =
        EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton_read, .key_read = key);
    const unsigned int value = args->value;
    if ((count <= 1u) || (value >= count))
    {
        return "";
    }
    switch (key->timeline)
    {
    case REDDO2D_TIMELINE_RGBA:
    case REDDO2D_TIMELINE_RGB:
        return s_light[value];
    case REDDO2D_TIMELINE_RGBA2:
        return s_dark_alpha[value];
    case REDDO2D_TIMELINE_RGB2:
        return s_dark[value];
    case REDDO2D_TIMELINE_MIX:
        return ((REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_CONSTRAINT) &&
                (args->skeleton_read->constraints[REDDO2D_SKELETON_INDEX(key->target)].kind == REDDO2D_CONSTRAINT_IK))
                   ? s_ik[value]
                   : s_transform[value];
    default:
        return s_axes[value];
    }
}
