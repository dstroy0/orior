// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool.c: the calls of game_tool.h, with the steps that only they take
#include "game_tool.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "game_lens.h"
#include "game_pose.h"
#include "game_snap.h"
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

unsigned int game_tool_drag_moved(const GameToolCfg *args, const GameTool *tool, const R2dSceneSnap *snap,
                                  double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &tool->start;
    const int x = args->x - tool->pressed[0];
    const int y = args->y - tool->pressed[1];
    const int axis = (tool->grip == R2D_SCENE_GRIP_ACROSS) || (tool->grip == R2D_SCENE_GRIP_UP);
    // a drag is a few thousand pixels of the room, and a double holds each of them whole
    double way[2] = {(double)game_lens_whole(&args->lens, x), (double)game_lens_whole(&args->lens, y)};
    double snapped[2] = {game_tool_way(args, x), game_tool_way(args, y)};
    if (axis)
    {
        const int up = tool->grip == R2D_SCENE_GRIP_UP;
        double along[2] = {up ? 0.0 : 1.0, up ? -1.0 : 0.0};
        if (!tool->global)
        {
            game_pose_turned(start, along[0], along[1], along);
        }
        // the pixels of the frame along the axis are far inside a long long
        const double pixels = ((double)x * along[0]) + ((double)y * along[1]);
        const double whole = (double)game_lens_whole(&args->lens, arith_round_whole(pixels));
        way[0] = along[0] * whole;
        way[1] = along[1] * whole;
        snapped[0] = along[0] * game_tool_way(args, pixels);
        snapped[1] = along[1] * game_tool_way(args, pixels);
    }
    const double across[2] = {tool->global ? 1.0 : start->cosine, tool->global ? 0.0 : -start->sine};
    const int turned = arith_abs(start->angle) > 0.0;
    if (game_snap_moved(&(GameSnapCfg){.snap = snap,
                                       .from = start->middle,
                                       .axis = across,
                                       .way = snapped,
                                       .parts = axis ? ((tool->grip == R2D_SCENE_GRIP_UP) ? 2u : 1u) : 3u,
                                       .aligned = tool->global || !turned,
                                       .stepped = args->stepped}))
    {
        way[0] = snapped[0];
        way[1] = snapped[1];
    }
    value[GAME_TOOL_X] = start->place[0] + way[0];
    value[GAME_TOOL_Y] = start->place[1] + way[1];
    return (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y);
}

// The scales of the instance times `wide` and `tall` from the middle of the gizmo to `value`
static unsigned int tool_scaled(const GameTool *tool, double wide, double tall, double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &tool->start;
    double way[2];
    game_pose_in(start, start->place[0] - start->middle[0], start->place[1] - start->middle[1], way);
    game_pose_skewed(start, way[0] * wide, way[1] * tall, way);
    value[GAME_TOOL_X] = start->middle[0] + way[0];
    value[GAME_TOOL_Y] = start->middle[1] + way[1];
    value[GAME_TOOL_XSCALE] = start->scale[0] * wide;
    value[GAME_TOOL_YSCALE] = start->scale[1] * tall;
    const unsigned int places = tool->center ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : 0u;
    return places | ((tool->grip != R2D_SCENE_GRIP_TALLER) ? (1u << GAME_TOOL_XSCALE) : 0u) |
           ((tool->grip != R2D_SCENE_GRIP_WIDER) ? (1u << GAME_TOOL_YSCALE) : 0u);
}

// the factor `factor` of a drag of Scale on its increments, where they are on
static double tool_factor(const GameToolCfg *args, const R2dSceneSnap *snap, double factor)
{
    return game_snap_scale(&(GameSnapCfg){.snap = snap, .amount = factor, .stepped = args->stepped});
}

unsigned int game_tool_drag_stretched(const GameToolCfg *args, const GameTool *tool, const R2dSceneSnap *snap,
                                      double value[GAME_TOOL_VALUES])
{
    const double x = (double)args->x - tool->pressed[0];
    const double y = (double)args->y - tool->pressed[1];
    const double size = (double)tool->size;
    if (tool->grip == R2D_SCENE_GRIP_SCALE)
    {
        const double both = tool_factor(args, snap, 1.0 + (((x - y) * TOOL_SCALE_PIXEL) / size));
        return tool_scaled(tool, both, both, value);
    }
    double own[2];
    game_pose_back(&tool->start, x, y, own);
    return (tool->grip == R2D_SCENE_GRIP_WIDER)
               ? tool_scaled(tool, tool_factor(args, snap, 1.0 + (own[0] / size)), 1.0, value)
               : tool_scaled(tool, 1.0, tool_factor(args, snap, 1.0 - (own[1] / size)), value);
}

unsigned int game_tool_drag_boxed(const GameToolCfg *args, const GameTool *tool, const R2dSceneSnap *snap,
                                  double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &tool->start;
    const unsigned int part = tool->grip - R2D_SCENE_GRIP_BOX;
    const unsigned int side[2] = {part % 3u, part / 3u};
    double way[2];
    game_pose_in(start, (double)args->x - tool->pressed[0], (double)args->y - tool->pressed[1], way);
    double steps[2] = {game_tool_way(args, way[0]), game_tool_way(args, way[1])};
    // the box snaps to no line of the grid, and thus its axes count as those of a turned instance
    const int snapped = game_snap_moved(&(GameSnapCfg){.snap = snap,
                                                       .from = start->place,
                                                       .axis = (const double[]){1.0, 0.0},
                                                       .way = steps,
                                                       .parts = 3u,
                                                       .stepped = args->stepped});
    double times[2] = {1.0, 1.0};
    double fixed[2] = {0.0, 0.0};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const double moved = start->box[axis + ((side[axis] == 2u) ? 2u : 0u)];
        fixed[axis] = start->box[axis + ((side[axis] == 2u) ? 0u : 2u)];
        const double long_side = start->scale[axis] * (moved - fixed[axis]);
        const int moves = (side[axis] != 1u) && ((long_side > 0.0) || (long_side < 0.0));
        // the pixels of the frame along the axis are far inside a long long
        const double whole = (double)game_lens_whole(&args->lens, arith_round_whole(way[axis]));
        const double pixels = snapped ? steps[axis] : whole;
        times[axis] = moves ? (1.0 + (pixels / long_side)) : 1.0;
    }
    if ((args->even != 0) && (side[0] != 1u) && (side[1] != 1u))
    {
        const double both = (arith_abs(times[0] - 1.0) > arith_abs(times[1] - 1.0)) ? times[0] : times[1];
        times[0] = both;
        times[1] = both;
    }
    double shift[2];
    game_pose_out(start, fixed[0] * (1.0 - times[0]), fixed[1] * (1.0 - times[1]), shift);
    value[GAME_TOOL_X] = start->place[0] + shift[0];
    value[GAME_TOOL_Y] = start->place[1] + shift[1];
    value[GAME_TOOL_XSCALE] = start->scale[0] * times[0];
    value[GAME_TOOL_YSCALE] = start->scale[1] * times[1];
    return (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y) | ((side[0] != 1u) ? (1u << GAME_TOOL_XSCALE) : 0u) |
           ((side[1] != 1u) ? (1u << GAME_TOOL_YSCALE) : 0u);
}

// the values that the drag gives the top at `value`, from those at the press
static void group_dragged(const GameToolGroup *group, double value[GAME_TOOL_VALUES])
{
    const GamePose *const from = &group->from;
    const GamePose *const to = &group->to;
    const double angle = value[GAME_TOOL_ANGLE] - from->angle;
    double times[2] = {group->times[0], group->times[1]};
    double way[2] = {value[GAME_TOOL_X] - from->place[0], value[GAME_TOOL_Y] - from->place[1]};
    if (group->round)
    {
        game_pose_back(from, way[0], way[1], way);
        game_pose_turned(to, way[0] * times[0], way[1] * times[1], way);
        times[0] = game_group_factor(group->times[0], group->times[1], angle);
        times[1] = game_group_factor(group->times[1], group->times[0], angle);
    }
    value[GAME_TOOL_X] = to->place[0] + way[0];
    value[GAME_TOOL_Y] = to->place[1] + way[1];
    value[GAME_TOOL_XSCALE] *= times[0];
    value[GAME_TOOL_YSCALE] *= times[1];
    value[GAME_TOOL_ANGLE] = game_group_angle(value[GAME_TOOL_ANGLE] + group->turn);
}

unsigned int game_tool_group_valued(const GameToolGroup *group, const R2dSceneSnap *snap, unsigned int at,
                                    double value[GAME_TOOL_VALUES])
{
    const Reddo2dTransform *const frame = &group->frame[at];
    const embed_i32 before[GAME_TOOL_VALUES] = {frame->x, frame->y, frame->xscale, frame->yscale, frame->angle};
    for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
    {
        value[each] = (double)before[each] / 65536.0;
    }
    if ((group->kind == GROUP_DRAG) || (group->kind == GROUP_LEVEL))
    {
        group_dragged(group, value);
        value[GAME_TOOL_ANGLE] = (group->kind == GROUP_LEVEL) ? 0.0 : value[GAME_TOOL_ANGLE];
    }
    else if (group->kind == GROUP_PUSH)
    {
        double way[2] = {0.0, 0.0};
        game_snap_pushed(&(GameSnapCfg){.snap = snap, .from = value, .way = way, .parts = group->parts});
        value[GAME_TOOL_X] += way[0];
        value[GAME_TOOL_Y] += way[1];
    }
    else
    {
        value[GAME_TOOL_ANGLE] = group->grid;
    }
    unsigned int written = group->wrote[at];
    for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
    {
        written |= (arith_abs(value[each] - ((double)before[each] / 65536.0)) >= GROUP_LEAST) ? (1u << each) : 0u;
    }
    return written;
}

int game_tool_group_fits(const GameToolCfg *tool, const GameToolGroup *group, const R2dSceneSnap *snap)
{
    int fits = 1;
    for (unsigned int at = 0u; fits && (at < tool->runner->play.game.count.placements); at += 1u)
    {
        double value[GAME_TOOL_VALUES] = {0.0, 0.0, 0.0, 0.0, 0.0};
        if (group->takes[at] != 0u)
        {
            (void)game_tool_group_valued(group, snap, at, value);
        }
        for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
        {
            fits = fits && (arith_abs(value[each]) < GAME_TOOL_MOST);
        }
    }
    return fits;
}

unsigned int game_tool_gizmo_grip(const R2dSceneGizmo *gizmo, unsigned int tool, int x, int y)
{
    if (gizmo->boxed != 0)
    {
        return game_tool_box_grip(gizmo, x, y);
    }
    const int middle[2] = {gizmo->x, gizmo->y};
    const double away = game_tool_distance(x, y, middle, middle);
    if ((away <= R2D_GAME_EDITOR_GRIP) && (tool != R2D_SCENE_TOOL_ROTATE))
    {
        return (tool == R2D_SCENE_TOOL_SCALE) ? R2D_SCENE_GRIP_SCALE : R2D_SCENE_GRIP_PLANE;
    }
    const int half = R2D_GAME_EDITOR_GRIP / 2;
    const int alone = tool == R2D_SCENE_TOOL_SCALE;
    // an axis of no length is the middle, and only its end takes a press for the scale of Transform
    const struct
    {
        const int *from;
        const int *to;
        int reach;
        unsigned int grip;
    } parts[] = {{gizmo->wider, gizmo->wider, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_WIDER},
                 {gizmo->taller, gizmo->taller, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_TALLER},
                 {gizmo->across, gizmo->across, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_ACROSS},
                 {gizmo->up, gizmo->up, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_UP},
                 {alone ? middle : gizmo->across, alone ? gizmo->wider : middle, half,
                  alone ? R2D_SCENE_GRIP_WIDER : R2D_SCENE_GRIP_ACROSS},
                 {alone ? middle : gizmo->up, alone ? gizmo->taller : middle, half,
                  alone ? R2D_SCENE_GRIP_TALLER : R2D_SCENE_GRIP_UP}};
    for (unsigned int part = 0u; part < (unsigned int)(sizeof(parts) / sizeof(parts[0])); part += 1u)
    {
        const int drawn = (parts[part].to[0] != middle[0]) || (parts[part].to[1] != middle[1]) ||
                          (parts[part].from[0] != middle[0]) || (parts[part].from[1] != middle[1]);
        if (drawn && (game_tool_distance(x, y, parts[part].from, parts[part].to) <= parts[part].reach))
        {
            return parts[part].grip;
        }
    }
    const int ringed = (gizmo->ring != 0) && (arith_abs(away - (double)gizmo->ring) <= half);
    return ringed ? R2D_SCENE_GRIP_TURN : R2D_SCENE_GRIP_NONE;
}
