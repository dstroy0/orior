// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool.c: the calls of game_tool.h, with the steps that only they take
#include "game_tool.h"
#include "../../../includes/arith/arith.h"
#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/command_line/command_line_base_calls.h"
#include "../../../includes/command_line/commands.h"
#include "../../../includes/compositor/compositor.h"
#include "../../../includes/compositor/compositor_internal.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/system_calls/query_internal.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "game_lens.h"
#include "game_pose.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the reach outside a corner of the box where a drag turns the instance, in reaches of a press
#define TOOL_CORNER 3

// the place `x`, `y` of the room on the frame into `out`
void game_tool_framed(const GameToolCfg *args, double x, double y, int out[2])
{
    // a place of the room is far inside a long long in 16.16, as the pose of the instance holds it
    out[0] = game_lens_across(&args->lens, arith_round_whole(x * 65536.0));
    out[1] = game_lens_down(&args->lens, arith_round_whole(y * 65536.0));
}

// The end of an axis of `length` pixels along the turn of `pose` into `out`. The axis goes across, or up where `up`
// is 1. With `global` it goes along the room
void game_tool_axis(const R2dSceneGizmo *gizmo, const GamePose *pose, int length, int up, int global, int out[2])
{
    double way[2] = {up ? 0.0 : 1.0, up ? -1.0 : 0.0};
    if (!global)
    {
        game_pose_turned(pose, way[0], way[1], way);
    }
    // an axis is a few hundred pixels long, far inside an int
    out[0] = gizmo->x + (int)arith_round_whole(way[0] * (double)length);
    out[1] = gizmo->y + (int)arith_round_whole(way[1] * (double)length);
}

// the corners of the box of `pose` on the frame into `gizmo`, where it has a box
void game_tool_cornered(const GameToolCfg *args, const GamePose *pose, R2dSceneGizmo *gizmo)
{
    for (unsigned int corner = 0u; (gizmo->boxed != 0) && (corner < 4u); corner += 1u)
    {
        double place[2];
        game_pose_corner(pose, corner, place);
        game_tool_framed(args, place[0], place[1], gizmo->corner[corner]);
    }
}

// the distance from `x`, `y` to the line from `from` to `to`
double game_tool_distance(int x, int y, const int from[2], const int to[2])
{
    const double across = (double)to[0] - from[0];
    const double down = (double)to[1] - from[1];
    const double length = (across * across) + (down * down);
    const double along = (((double)x - from[0]) * across) + (((double)y - from[1]) * down);
    const double kept = (length > 0.0) ? arith_clamp(along / length, 0.0, 1.0) : 0.0;
    return arith_hypot((double)x - (from[0] + (across * kept)), (double)y - (from[1] + (down * kept)));
}

// The part of the box of `gizmo` at `x`, `y`. A corner comes before an edge, and an edge before the inside. A place
// just outside a corner turns the instance
unsigned int game_tool_box_grip(const R2dSceneGizmo *gizmo, int x, int y)
{
    static const unsigned int s_corners[4] = {0u, 2u, 8u, 6u};
    static const unsigned int s_edges[4] = {1u, 5u, 7u, 3u};
    int near = 0;
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const double away = game_tool_distance(x, y, gizmo->corner[corner], gizmo->corner[corner]);
        if (away <= R2D_GAME_EDITOR_GRIP)
        {
            return R2D_SCENE_GRIP_BOX + s_corners[corner];
        }
        near = near || (away <= (R2D_GAME_EDITOR_GRIP * TOOL_CORNER));
    }
    int left = 0;
    int right = 0;
    for (unsigned int edge = 0u; edge < 4u; edge += 1u)
    {
        const int *const from = gizmo->corner[edge];
        const int *const to = gizmo->corner[(edge + 1u) % 4u];
        if (game_tool_distance(x, y, from, to) <= (R2D_GAME_EDITOR_GRIP / 2))
        {
            return R2D_SCENE_GRIP_BOX + s_edges[edge];
        }
        // the places of the frame stay inside GAME_LENS_FAR, and a product of two fits a long long
        const long long side = (((long long)to[0] - from[0]) * ((long long)y - from[1])) -
                               (((long long)to[1] - from[1]) * ((long long)x - from[0]));
        left = left || (side < 0LL);
        right = right || (side > 0LL);
    }
    return !(left && right) ? R2D_SCENE_GRIP_MIDDLE : (near ? R2D_SCENE_GRIP_TURN : R2D_SCENE_GRIP_NONE);
}

// `angle` in degrees inside a half turn on each side
double game_tool_angle(double angle)
{
    return angle - (2.0 * GAME_POSE_HALF * arith_ceil((angle - GAME_POSE_HALF) / (2.0 * GAME_POSE_HALF)));
}

// the pixels `pixels` of the frame as a way of the room, with its part of a pixel
double game_tool_way(const GameToolCfg *args, double pixels)
{
    // a drag is a few thousand pixels, far inside a long long
    return (double)game_lens_way(&args->lens, arith_round_whole(pixels)) / 65536.0;
}

// 1 where each value fits 16.16, which the read of the line holds a number to
int game_tool_fits(const double value[GAME_TOOL_VALUES])
{
    int fits = 1;
    for (unsigned int at = 0u; at < GAME_TOOL_VALUES; at += 1u)
    {
        fits = fits && (arith_abs(value[at]) < GAME_TOOL_MOST);
    }
    return fits;
}

// The box `box` made wide enough for the place `x`, `y`. It has its left, its top, its right and its bottom
void game_group_bounded(double box[4], double x, double y)
{
    box[0] = arith_min(box[0], x);
    box[1] = arith_min(box[1], y);
    box[2] = arith_max(box[2], x);
    box[3] = arith_max(box[3], y);
}

// `angle` in degrees inside a half turn on each side
double game_group_angle(double angle)
{
    return angle - (2.0 * GAME_POSE_HALF * arith_ceil((angle - GAME_POSE_HALF) / (2.0 * GAME_POSE_HALF)));
}

// The part of the factors `along` and `over` that an axis takes. The axis is `angle` degrees from the way of `along`,
// and `over` goes at a right angle to that way
double game_group_factor(double along, double over, double angle)
{
    const double cosine = arith_cos(angle / GAME_POSE_DEGREES);
    const double part = cosine * cosine;
    return (along * part) + (over * (1.0 - part));
}
