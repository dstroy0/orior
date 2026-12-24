// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool.c: the tools of the Scene, their gizmos and their drags (game_tool.h). A drag works out the new values from
// those at the press, in doubles and in pixels of the room. The state is two static records: the tools with their drag,
// and the places of the group of that drag. They have the shape of the state of the camera (game_camera.c)
#include "game_tool.h"
#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "game_family.h"
#include "game_live.h"
#include "game_nested.h"
#include "game_picks.h"
#include "game_pose.h"
#include "game_snap.h"
#include "game_tool_group.h"

#include "cellularum_laboro/cellularum_laboro.h"

// The place of each top at the press of a drag kept. 1, or 0 where the selection has no group
static int game_tool_group_taken(const GameToolGroupCfg *args);
// The group moved from the pose `start` of the press to the values `value` of that pose. The tops go round the pose
// where `round` is 1. The lines go into the view `key` of `tool` as one write with its `drag`, or into the world while
// the game plays. 1 where the text or the world changed
static int game_tool_group_moved(const GameToolGroupCfg *args);

// the part of the size of a gizmo that a drag of the middle of Scale adds to the scale at each pixel
#define TOOL_SCALE_PIXEL 0.8

// the reach outside a corner of the box where a drag turns the instance, in reaches of a press
#define TOOL_CORNER 3

// The tools: the tool of the Scene, and whether Center and Global are on. Then the drag: its part, whether it wrote,
// and whether it moves a group. Then the place of the press, and the pose at the press. Then the place of the gizmo and
// the size of its axes. Last, the last angle of the pointer round it, and the turn since the press
typedef struct
{
    unsigned int tool;
    int center;
    int global;
    unsigned int grip;
    unsigned int written;
    int group;
    int pressed[2];
    GamePose start;
    int at[2];
    int size;
    double pointer;
    double turned;
} GameTool;

static GameTool s_tool = {.tool = R2D_SCENE_TOOL_MOVE};

// the keys of the tools, in their order
static const char *const s_keys[R2D_SCENE_TOOLS] = {"Q", "W", "E", "R", "T", "Y"};

unsigned int r2d_scene_tool_picked(const R2dSceneToolCfg *args)
{
    (void)args;
    return s_tool.tool;
}

void r2d_scene_tool_used(const R2dSceneToolCfg *args)
{
    s_tool.tool = (args->tool < R2D_SCENE_TOOLS) ? args->tool : s_tool.tool;
}

int r2d_scene_tool_keyed(const R2dSceneToolCfg *args)
{
    for (unsigned int tool = 0u; tool < R2D_SCENE_TOOLS; tool += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = s_keys[tool], .cap = 16u))
        {
            s_tool.tool = tool;
            return 1;
        }
    }
    return 0;
}

int r2d_scene_tool_centered(const R2dSceneToolCfg *args)
{
    (void)args;
    return s_tool.center;
}

void r2d_scene_tool_centering(const R2dSceneToolCfg *args)
{
    (void)args;
    s_tool.center = !s_tool.center;
}

int r2d_scene_tool_global(const R2dSceneToolCfg *args)
{
    (void)args;
    return s_tool.global;
}

void r2d_scene_tool_globalizing(const R2dSceneToolCfg *args)
{
    (void)args;
    s_tool.global = !s_tool.global;
}

// The pose of the gizmo of `args` into `pose_out`: that of the group, or that of the instance where the selection has
// no group. 1, or 0 where the game has no such instance
static int tool_pose(const GameToolCfg *args, GamePose *pose_out)
{
    return game_tool_group_pose(&(GameToolGroupCfg){.tool = args, .pose_out = pose_out}) ||
           game_pose_read(&(GamePoseCfg){
               .runner = args->runner, .index = args->index, .center = s_tool.center, .pose_out = pose_out});
}

int game_tool_placed(const GameToolCfg *args)
{
    GamePose own;
    GamePose pose;
    if (!tool_pose(args, &pose) ||
        !game_pose_read(&(GamePoseCfg){.runner = args->runner, .index = args->index, .pose_out = &own}))
    {
        return 0;
    }
    *args->place_out = (GameToolPlace){
        .place = {own.place[0], own.place[1]}, .middle = {pose.middle[0], pose.middle[1]}, .angle = own.angle};
    return 1;
}

// the place `x`, `y` of the room on the frame into `out`
static void tool_framed(const GameToolCfg *args, double x, double y, int out[2])
{
    // a place of the room is far inside a long long in 16.16, as the pose of the instance holds it
    out[0] = game_lens_across(&args->lens, arith_round_whole(x * 65536.0));
    out[1] = game_lens_down(&args->lens, arith_round_whole(y * 65536.0));
}

// The end of an axis of `length` pixels along the turn of `pose` into `out`. The axis goes across, or up where `up`
// is 1. With `global` it goes along the room
static void tool_axis(const R2dSceneGizmo *gizmo, const GamePose *pose, int length, int up, int global, int out[2])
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
static void tool_cornered(const GameToolCfg *args, const GamePose *pose, R2dSceneGizmo *gizmo)
{
    for (unsigned int corner = 0u; (gizmo->boxed != 0) && (corner < 4u); corner += 1u)
    {
        double place[2];
        game_pose_corner(pose, corner, place);
        tool_framed(args, place[0], place[1], gizmo->corner[corner]);
    }
}

int game_tool_box(const GameToolCfg *args)
{
    *args->gizmo_out = (R2dSceneGizmo){.tool = s_tool.tool};
    GamePose pose;
    if (!game_pose_read(&(GamePoseCfg){.runner = args->runner, .index = args->index, .pose_out = &pose}))
    {
        return 0;
    }
    args->gizmo_out->boxed = pose.boxed;
    tool_cornered(args, &pose, args->gizmo_out);
    return 1;
}

int game_tool_gizmo(const GameToolCfg *args)
{
    R2dSceneGizmo *const gizmo = args->gizmo_out;
    *gizmo = (R2dSceneGizmo){.tool = s_tool.tool, .grip = s_tool.grip};
    GamePose pose;
    if (!tool_pose(args, &pose))
    {
        return 0;
    }
    int middle[2];
    tool_framed(args, pose.middle[0], pose.middle[1], middle);
    gizmo->x = middle[0];
    gizmo->y = middle[1];
    const int whole = s_tool.tool == R2D_SCENE_TOOL_TRANSFORM;
    const int moves = whole || (s_tool.tool == R2D_SCENE_TOOL_MOVE);
    const int turns = whole || (s_tool.tool == R2D_SCENE_TOOL_ROTATE);
    const int scales = (whole && !s_tool.global) || (s_tool.tool == R2D_SCENE_TOOL_SCALE);
    // the parts of Transform stand past each other: its ring, then its axes, then the squares of its scale
    const int scaled = whole ? (args->size + (args->size / 4)) : args->size;
    tool_axis(gizmo, &pose, moves ? args->size : 0, 0, s_tool.global, gizmo->across);
    tool_axis(gizmo, &pose, moves ? args->size : 0, 1, s_tool.global, gizmo->up);
    tool_axis(gizmo, &pose, scales ? scaled : 0, 0, 0, gizmo->wider);
    tool_axis(gizmo, &pose, scales ? scaled : 0, 1, 0, gizmo->taller);
    gizmo->ring = turns ? (whole ? (args->size / 2) : args->size) : 0;
    gizmo->boxed = pose.boxed && (s_tool.tool == R2D_SCENE_TOOL_RECT);
    tool_cornered(args, &pose, gizmo);
    return 1;
}

// the distance from `x`, `y` to the line from `from` to `to`
static double tool_distance(int x, int y, const int from[2], const int to[2])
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
static unsigned int tool_box_grip(const R2dSceneGizmo *gizmo, int x, int y)
{
    static const unsigned int s_corners[4] = {0u, 2u, 8u, 6u};
    static const unsigned int s_edges[4] = {1u, 5u, 7u, 3u};
    int near = 0;
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const double away = tool_distance(x, y, gizmo->corner[corner], gizmo->corner[corner]);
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
        if (tool_distance(x, y, from, to) <= (R2D_GAME_EDITOR_GRIP / 2))
        {
            return R2D_SCENE_GRIP_BOX + s_edges[edge];
        }
        // the places of the frame stay inside R2D_GAME_EDITOR_FAR, and a product of two fits a long long
        const long long side = (((long long)to[0] - from[0]) * ((long long)y - from[1])) -
                               (((long long)to[1] - from[1]) * ((long long)x - from[0]));
        left = left || (side < 0LL);
        right = right || (side > 0LL);
    }
    return !(left && right) ? R2D_SCENE_GRIP_MIDDLE : (near ? R2D_SCENE_GRIP_TURN : R2D_SCENE_GRIP_NONE);
}

unsigned int game_tool_grip(const GameToolCfg *args)
{
    R2dSceneGizmo gizmo;
    GameToolCfg read = *args;
    read.gizmo_out = &gizmo;
    if ((s_tool.tool == R2D_SCENE_TOOL_VIEW) || !game_tool_gizmo(&read))
    {
        return R2D_SCENE_GRIP_NONE;
    }
    if (gizmo.boxed != 0)
    {
        return tool_box_grip(&gizmo, args->x, args->y);
    }
    const int middle[2] = {gizmo.x, gizmo.y};
    const double away = tool_distance(args->x, args->y, middle, middle);
    if ((away <= R2D_GAME_EDITOR_GRIP) && (s_tool.tool != R2D_SCENE_TOOL_ROTATE))
    {
        return (s_tool.tool == R2D_SCENE_TOOL_SCALE) ? R2D_SCENE_GRIP_SCALE : R2D_SCENE_GRIP_PLANE;
    }
    const int half = R2D_GAME_EDITOR_GRIP / 2;
    const int alone = s_tool.tool == R2D_SCENE_TOOL_SCALE;
    // an axis of no length is the middle, and only its end takes a press for the scale of Transform
    const struct
    {
        const int *from;
        const int *to;
        int reach;
        unsigned int grip;
    } parts[] = {{gizmo.wider, gizmo.wider, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_WIDER},
                 {gizmo.taller, gizmo.taller, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_TALLER},
                 {gizmo.across, gizmo.across, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_ACROSS},
                 {gizmo.up, gizmo.up, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_UP},
                 {alone ? middle : gizmo.across, alone ? gizmo.wider : middle, half,
                  alone ? R2D_SCENE_GRIP_WIDER : R2D_SCENE_GRIP_ACROSS},
                 {alone ? middle : gizmo.up, alone ? gizmo.taller : middle, half,
                  alone ? R2D_SCENE_GRIP_TALLER : R2D_SCENE_GRIP_UP}};
    for (unsigned int part = 0u; part < (unsigned int)(sizeof(parts) / sizeof(parts[0])); part += 1u)
    {
        const int drawn = (parts[part].to[0] != middle[0]) || (parts[part].to[1] != middle[1]) ||
                          (parts[part].from[0] != middle[0]) || (parts[part].from[1] != middle[1]);
        if (drawn && (tool_distance(args->x, args->y, parts[part].from, parts[part].to) <= parts[part].reach))
        {
            return parts[part].grip;
        }
    }
    const int ringed = (gizmo.ring != 0) && (arith_abs(away - (double)gizmo.ring) <= half);
    return ringed ? R2D_SCENE_GRIP_TURN : R2D_SCENE_GRIP_NONE;
}

// the angle of the place `x`, `y` of the frame round the place of the gizmo, in degrees, counterclockwise
static double tool_pointer(int x, int y)
{
    return arith_atan2((double)s_tool.at[1] - y, (double)x - s_tool.at[0]) * GAME_POSE_DEGREES;
}

void game_tool_taken(const GameToolCfg *args)
{
    R2dSceneGizmo gizmo;
    GameToolCfg read = *args;
    read.gizmo_out = &gizmo;
    GamePose start;
    if ((args->grip == R2D_SCENE_GRIP_NONE) || !game_tool_gizmo(&read) || !tool_pose(args, &start))
    {
        return;
    }
    s_tool.grip = args->grip;
    s_tool.written = 0u;
    s_tool.pressed[0] = args->x;
    s_tool.pressed[1] = args->y;
    s_tool.start = start;
    s_tool.group = game_tool_group_taken(&(GameToolGroupCfg){.tool = args});
    s_tool.at[0] = gizmo.x;
    s_tool.at[1] = gizmo.y;
    s_tool.size = (args->size > 0) ? args->size : 1;
    s_tool.pointer = tool_pointer(args->x, args->y);
    s_tool.turned = 0.0;
}

// `angle` in degrees inside a half turn on each side
static double tool_angle(double angle)
{
    return angle - (2.0 * GAME_POSE_HALF * arith_ceil((angle - GAME_POSE_HALF) / (2.0 * GAME_POSE_HALF)));
}

// the pixels `pixels` of the frame as a way of the room, with its part of a pixel
static double tool_way(const GameToolCfg *args, double pixels)
{
    // a drag is a few thousand pixels, far inside a long long
    return (double)game_lens_way(&args->lens, arith_round_whole(pixels)) / 65536.0;
}

// The instance moved by the drag to `value`: along one axis by whole pixels, or freely by whole pixels across and down.
// A snap takes the way with its parts of a pixel, and puts it on the grid or on the increments
static unsigned int tool_moved(const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &s_tool.start;
    const int x = args->x - s_tool.pressed[0];
    const int y = args->y - s_tool.pressed[1];
    const int axis = (s_tool.grip == R2D_SCENE_GRIP_ACROSS) || (s_tool.grip == R2D_SCENE_GRIP_UP);
    // a drag is a few thousand pixels of the room, and a double holds each of them whole
    double way[2] = {(double)game_lens_whole(&args->lens, x), (double)game_lens_whole(&args->lens, y)};
    double snapped[2] = {tool_way(args, x), tool_way(args, y)};
    if (axis)
    {
        const int up = s_tool.grip == R2D_SCENE_GRIP_UP;
        double along[2] = {up ? 0.0 : 1.0, up ? -1.0 : 0.0};
        if (!s_tool.global)
        {
            game_pose_turned(start, along[0], along[1], along);
        }
        // the pixels of the frame along the axis are far inside a long long
        const double pixels = ((double)x * along[0]) + ((double)y * along[1]);
        const double whole = (double)game_lens_whole(&args->lens, arith_round_whole(pixels));
        way[0] = along[0] * whole;
        way[1] = along[1] * whole;
        snapped[0] = along[0] * tool_way(args, pixels);
        snapped[1] = along[1] * tool_way(args, pixels);
    }
    const double across[2] = {s_tool.global ? 1.0 : start->cosine, s_tool.global ? 0.0 : -start->sine};
    const int turned = arith_abs(start->angle) > 0.0;
    if (game_snap_moved(&(GameSnapCfg){.from = start->middle,
                                       .axis = across,
                                       .way = snapped,
                                       .parts = axis ? ((s_tool.grip == R2D_SCENE_GRIP_UP) ? 2u : 1u) : 3u,
                                       .aligned = s_tool.global || !turned,
                                       .stepped = args->stepped}))
    {
        way[0] = snapped[0];
        way[1] = snapped[1];
    }
    value[GAME_TOOL_X] = start->place[0] + way[0];
    value[GAME_TOOL_Y] = start->place[1] + way[1];
    return (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y);
}

// The instance turned round the middle of the gizmo to `value`, by the way of the pointer round it
static unsigned int tool_spun(const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &s_tool.start;
    const double pointer = tool_pointer(args->x, args->y);
    s_tool.turned += tool_angle(pointer - s_tool.pointer);
    s_tool.pointer = pointer;
    const double turned_by = game_snap_turn(&(GameSnapCfg){.amount = s_tool.turned, .stepped = args->stepped});
    const double angle = arith_round(tool_angle(start->angle + turned_by) * 100.0) / 100.0;
    value[GAME_TOOL_ANGLE] = angle;
    const double turn = (angle - start->angle) / GAME_POSE_DEGREES;
    const GamePose turned = {.cosine = arith_cos(turn), .sine = arith_sin(turn)};
    double way[2];
    game_pose_turned(&turned, start->place[0] - start->middle[0], start->place[1] - start->middle[1], way);
    value[GAME_TOOL_X] = start->middle[0] + way[0];
    value[GAME_TOOL_Y] = start->middle[1] + way[1];
    const unsigned int places = s_tool.center ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : 0u;
    return places | (1u << GAME_TOOL_ANGLE);
}

// The scales of the instance times `wide` and `tall` from the middle of the gizmo to `value`
static unsigned int tool_scaled(double wide, double tall, double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &s_tool.start;
    double way[2];
    game_pose_in(start, start->place[0] - start->middle[0], start->place[1] - start->middle[1], way);
    game_pose_skewed(start, way[0] * wide, way[1] * tall, way);
    value[GAME_TOOL_X] = start->middle[0] + way[0];
    value[GAME_TOOL_Y] = start->middle[1] + way[1];
    value[GAME_TOOL_XSCALE] = start->scale[0] * wide;
    value[GAME_TOOL_YSCALE] = start->scale[1] * tall;
    const unsigned int places = s_tool.center ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : 0u;
    return places | ((s_tool.grip != R2D_SCENE_GRIP_TALLER) ? (1u << GAME_TOOL_XSCALE) : 0u) |
           ((s_tool.grip != R2D_SCENE_GRIP_WIDER) ? (1u << GAME_TOOL_YSCALE) : 0u);
}

// the factor `factor` of a drag of Scale on its increments, where they are on
static double tool_factor(const GameToolCfg *args, double factor)
{
    return game_snap_scale(&(GameSnapCfg){.amount = factor, .stepped = args->stepped});
}

// The scales by the drag of a part of Scale. A drag of an axis by its length doubles the scale
static unsigned int tool_stretched(const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const double x = (double)args->x - s_tool.pressed[0];
    const double y = (double)args->y - s_tool.pressed[1];
    const double size = (double)s_tool.size;
    if (s_tool.grip == R2D_SCENE_GRIP_SCALE)
    {
        const double both = tool_factor(args, 1.0 + (((x - y) * TOOL_SCALE_PIXEL) / size));
        return tool_scaled(both, both, value);
    }
    double own[2];
    game_pose_back(&s_tool.start, x, y, own);
    return (s_tool.grip == R2D_SCENE_GRIP_WIDER) ? tool_scaled(tool_factor(args, 1.0 + (own[0] / size)), 1.0, value)
                                                 : tool_scaled(1.0, tool_factor(args, 1.0 - (own[1] / size)), value);
}

// The scale and the place by the drag of an edge or a corner of the box. The edge or the corner across from it stays
// still. An axis with a scale of 0, or that the part does not move, keeps its scale
static unsigned int tool_boxed(const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &s_tool.start;
    const unsigned int part = s_tool.grip - R2D_SCENE_GRIP_BOX;
    const unsigned int side[2] = {part % 3u, part / 3u};
    double way[2];
    game_pose_in(start, (double)args->x - s_tool.pressed[0], (double)args->y - s_tool.pressed[1], way);
    double steps[2] = {tool_way(args, way[0]), tool_way(args, way[1])};
    // the box snaps to no line of the grid, and thus its axes count as those of a turned instance
    const int snapped = game_snap_moved(&(GameSnapCfg){
        .from = start->place, .axis = (const double[]){1.0, 0.0}, .way = steps, .parts = 3u, .stepped = args->stepped});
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

// 1 where each value fits 16.16, which the read of the line holds a number to
static int tool_fits(const double value[GAME_TOOL_VALUES])
{
    int fits = 1;
    for (unsigned int at = 0u; at < GAME_TOOL_VALUES; at += 1u)
    {
        fits = fits && (arith_abs(value[at]) < GAME_TOOL_MOST);
    }
    return fits;
}

int game_tool_moved(const GameToolCfg *args)
{
    if ((s_tool.grip == R2D_SCENE_GRIP_NONE) || !game_pose_lives(&(GamePoseCfg){.index = args->index}))
    {
        return 0;
    }
    const GamePose *const start = &s_tool.start;
    double value[GAME_TOOL_VALUES] = {start->place[0], start->place[1], start->scale[0], start->scale[1], start->angle};
    unsigned int written = 0u;
    switch (s_tool.grip)
    {
    case R2D_SCENE_GRIP_TURN:
        written = tool_spun(args, value);
        break;
    case R2D_SCENE_GRIP_WIDER:
    case R2D_SCENE_GRIP_TALLER:
    case R2D_SCENE_GRIP_SCALE:
        written = tool_stretched(args, value);
        break;
    case R2D_SCENE_GRIP_ACROSS:
    case R2D_SCENE_GRIP_UP:
    case R2D_SCENE_GRIP_PLANE:
    case R2D_SCENE_GRIP_MIDDLE:
        written = tool_moved(args, value);
        break;
    default:
        written = tool_boxed(args, value);
        break;
    }
    if (!tool_fits(value))
    {
        return 0;
    }
    GameToolCfg line = *args;
    line.value = value;
    line.written = written;
    line.drag = (s_tool.written != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    // the box of Rect scales a group round its own edges with Pivot too
    const int round = s_tool.center || (s_tool.grip >= R2D_SCENE_GRIP_BOX);
    const int taken =
        s_tool.group
            ? game_tool_group_moved(&(GameToolGroupCfg){.tool = &line, .start = start, .value = value, .round = round})
            : game_tool_written(&line);
    s_tool.written = (taken || (s_tool.written != 0u)) ? 1u : 0u;
    return taken;
}

void game_tool_released(const GameToolCfg *args)
{
    (void)args;
    s_tool.grip = R2D_SCENE_GRIP_NONE;
}

// The gizmo and the drags of a group of instances (game_tool_group.h). The gizmo of a group is that
// of one pose, and game_tool.c works out a drag of that pose. This module takes the drag to each top.
//
// The state is one static record with a row for each instance, as that of the rectangle of the Scene is
// (game_region.c). The lines go in through the write of a family (game_family.h)

// a place past each place of a room, where the box of a group begins
#define GROUP_FAR 1.0e9

// the least change of a value that the write of a number shows
#define GROUP_LEAST 0.0005

// The changes of a group. They are a drag of its pose, a push to the grid and the turn of the grid. The last one is a
// move by one way with the turn 0
#define GROUP_DRAG 0u
#define GROUP_PUSH 1u
#define GROUP_ALIGN 2u
#define GROUP_LEVEL 3u

// The group. First a mark for each instance that is a top, at the draw of a gizmo and at the press of a drag. Then the
// Transform of each top in the room at the press, and the bits of the values that the drag wrote.
//
// Then the change: its kind, the pose at the press, and the pose that the drag gives. Then the turn between the two,
// the two factors of the scale, and whether the tops go round the pose. Last, the axes of a push and the turn of the
// grid
typedef struct
{
    unsigned char marks[REDDO2D_INSTANCES];
    unsigned char takes[REDDO2D_INSTANCES];
    unsigned char wrote[REDDO2D_INSTANCES];
    Reddo2dTransform frame[REDDO2D_INSTANCES];
    unsigned int kind;
    GamePose from;
    GamePose to;
    double turn;
    double times[2];
    int round;
    unsigned int parts;
    double grid;
} GameToolGroup;

static GameToolGroup s_group;

// The tops that a write for the instance of `args` takes, into `marks`. The answer is the count of them, or 0 where the
// one top is that instance itself
static unsigned int group_marked(const GameToolCfg *args, unsigned char *marks)
{
    const unsigned int count = args->runner->play.game.count.placements;
    r2d_game_picks.tops(&(R2dGamePicksCfg){.index = args->index, .count = count, .tops_out = marks});
    unsigned int tops = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int goes = (marks[at] != 0u) && game_pose_lives(&(GamePoseCfg){.index = at}) &&
                         !EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = at);
        marks[at] = goes ? 1u : 0u;
        tops += goes ? 1u : 0u;
    }
    return ((tops == 1u) && (marks[args->index] != 0u)) ? 0u : tops;
}

// The box `box` made wide enough for the place `x`, `y`. It has its left, its top, its right and its bottom
static void group_bounded(double box[4], double x, double y)
{
    box[0] = arith_min(box[0], x);
    box[1] = arith_min(box[1], y);
    box[2] = arith_max(box[2], x);
    box[3] = arith_max(box[3], y);
}

int game_tool_group_pose(const GameToolGroupCfg *args)
{
    const GameToolCfg *const tool = args->tool;
    GamePose *const pose = args->pose_out;
    if (!game_pose_read(&(GamePoseCfg){.runner = tool->runner, .index = tool->index, .pose_out = pose}) ||
        (group_marked(tool, s_group.marks) == 0u))
    {
        return 0;
    }
    const int along = EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u) &&
                      (EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u) == R2D_SCENE_TOOL_RECT);
    pose->scale[0] = 1.0;
    pose->scale[1] = 1.0;
    pose->shear = 0.0;
    pose->angle = along ? 0.0 : pose->angle;
    game_pose_turning(pose);
    // the box of the group from the place of the pose, along the room and along the axes of the pose
    double room[4] = {GROUP_FAR, GROUP_FAR, -GROUP_FAR, -GROUP_FAR};
    double own[4] = {GROUP_FAR, GROUP_FAR, -GROUP_FAR, -GROUP_FAR};
    for (unsigned int at = 0u; at < tool->runner->play.game.count.placements; at += 1u)
    {
        GamePose top;
        const int goes = (s_group.marks[at] != 0u) &&
                         game_pose_read(&(GamePoseCfg){.runner = tool->runner, .index = at, .pose_out = &top});
        // an instance with no box counts with its place
        const unsigned int corners = goes ? (top.boxed ? 4u : 1u) : 0u;
        for (unsigned int corner = 0u; corner < corners; corner += 1u)
        {
            double place[2] = {top.place[0], top.place[1]};
            if (top.boxed)
            {
                game_pose_corner(&top, corner, place);
            }
            double way[2] = {place[0] - pose->place[0], place[1] - pose->place[1]};
            group_bounded(room, way[0], way[1]);
            game_pose_in(pose, way[0], way[1], way);
            group_bounded(own, way[0], way[1]);
        }
    }
    double middle[2] = {0.0, 0.0};
    if (EMBED_CALL(r2d_scene_tool.centered, R2dSceneToolCfg, .tool = 0u))
    {
        middle[0] = (room[0] + room[2]) * 0.5;
        middle[1] = (room[1] + room[3]) * 0.5;
    }
    double shift[2];
    game_pose_in(pose, middle[0], middle[1], shift);
    for (unsigned int side = 0u; side < 4u; side += 1u)
    {
        pose->box[side] = own[side] - shift[side % 2u];
    }
    pose->boxed = (own[2] > own[0]) && (own[3] > own[1]);
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        pose->place[axis] += middle[axis];
        pose->middle[axis] = pose->place[axis];
    }
    return 1;
}

static int game_tool_group_taken(const GameToolGroupCfg *args)
{
    if (group_marked(args->tool, s_group.takes) == 0u)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < args->tool->runner->play.game.count.placements; at += 1u)
    {
        s_group.wrote[at] = 0u;
        if (s_group.takes[at] != 0u)
        {
            (void)game_nested_frame(&(GameNestedCfg){.index = at, .frame_out = &s_group.frame[at]});
        }
    }
    return 1;
}

// `angle` in degrees inside a half turn on each side
static double group_angle(double angle)
{
    return angle - (2.0 * GAME_POSE_HALF * arith_ceil((angle - GAME_POSE_HALF) / (2.0 * GAME_POSE_HALF)));
}

// The part of the factors `along` and `over` that an axis takes. The axis is `angle` degrees from the way of `along`,
// and `over` goes at a right angle to that way
static double group_factor(double along, double over, double angle)
{
    const double cosine = arith_cos(angle / GAME_POSE_DEGREES);
    const double part = cosine * cosine;
    return (along * part) + (over * (1.0 - part));
}

// the values that the drag gives the top at `value`, from those at the press
static void group_dragged(double value[GAME_TOOL_VALUES])
{
    const GamePose *const from = &s_group.from;
    const GamePose *const to = &s_group.to;
    const double angle = value[GAME_TOOL_ANGLE] - from->angle;
    double times[2] = {s_group.times[0], s_group.times[1]};
    double way[2] = {value[GAME_TOOL_X] - from->place[0], value[GAME_TOOL_Y] - from->place[1]};
    if (s_group.round)
    {
        game_pose_back(from, way[0], way[1], way);
        game_pose_turned(to, way[0] * times[0], way[1] * times[1], way);
        times[0] = group_factor(s_group.times[0], s_group.times[1], angle);
        times[1] = group_factor(s_group.times[1], s_group.times[0], angle);
    }
    value[GAME_TOOL_X] = to->place[0] + way[0];
    value[GAME_TOOL_Y] = to->place[1] + way[1];
    value[GAME_TOOL_XSCALE] *= times[0];
    value[GAME_TOOL_YSCALE] *= times[1];
    value[GAME_TOOL_ANGLE] = group_angle(value[GAME_TOOL_ANGLE] + s_group.turn);
}

// The values of the room that the top `at` gets, into `value`. The answer has the bit of each value that goes in: one
// that changes from the press on, or one that the drag wrote
static unsigned int group_valued(unsigned int at, double value[GAME_TOOL_VALUES])
{
    const Reddo2dTransform *const frame = &s_group.frame[at];
    const embed_i32 before[GAME_TOOL_VALUES] = {frame->x, frame->y, frame->xscale, frame->yscale, frame->angle};
    for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
    {
        value[each] = (double)before[each] / 65536.0;
    }
    if ((s_group.kind == GROUP_DRAG) || (s_group.kind == GROUP_LEVEL))
    {
        group_dragged(value);
        value[GAME_TOOL_ANGLE] = (s_group.kind == GROUP_LEVEL) ? 0.0 : value[GAME_TOOL_ANGLE];
    }
    else if (s_group.kind == GROUP_PUSH)
    {
        double way[2] = {0.0, 0.0};
        game_snap_pushed(&(GameSnapCfg){.from = value, .way = way, .parts = s_group.parts});
        value[GAME_TOOL_X] += way[0];
        value[GAME_TOOL_Y] += way[1];
    }
    else
    {
        value[GAME_TOOL_ANGLE] = s_group.grid;
    }
    unsigned int written = s_group.wrote[at];
    for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
    {
        written |= (arith_abs(value[each] - ((double)before[each] / 65536.0)) >= GROUP_LEAST) ? (1u << each) : 0u;
    }
    return written;
}

// The new values of the line of the top `at`: those inside its parent that change from the press on, and those that the
// drag wrote. 1, or 0 where a parent with no area gives no way back
static int group_edited(const void *context, unsigned int at, GameNestEdit *edit_out)
{
    (void)context;
    double value[GAME_TOOL_VALUES];
    const unsigned int written = group_valued(at, value);
    const Reddo2dTransform *const frame = &s_group.frame[at];
    Reddo2dTransform room = *frame;
    embed_i32 *const rooms[GAME_TOOL_VALUES] = {&room.x, &room.y, &room.xscale, &room.yscale, &room.angle};
    int taken = 1;
    for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
    {
        taken =
            taken && ((((written >> each) & 1u) == 0u) || (statement_fixed(value[each], rooms[each]) == REDDO2D_READ));
    }
    EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &room);
    Reddo2dTransform before = {0};
    Reddo2dTransform now = {0};
    taken = taken && game_nested_local(&(GameNestedCfg){.index = at, .frame = frame, .local_out = &before}) &&
            game_nested_local(&(GameNestedCfg){.index = at, .frame = &room, .local_out = &now});
    EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &now, .before = &before, .edit_out = edit_out);
    // the bits of five values are inside a byte
    s_group.wrote[at] = (unsigned char)(s_group.wrote[at] | edit_out->written);
    edit_out->written = s_group.wrote[at];
    return taken;
}

// the values of each top put into the world of the game that plays. 1 where the world took one
static int group_played(const GameToolCfg *tool)
{
    int taken = 0;
    for (unsigned int at = 0u; at < tool->runner->play.game.count.placements; at += 1u)
    {
        if ((s_group.takes[at] != 0u) && game_pose_lives(&(GamePoseCfg){.index = at}))
        {
            double value[GAME_TOOL_VALUES];
            GameToolCfg line = *tool;
            line.index = at;
            line.value = value;
            line.written = group_valued(at, value);
            // the bits of five values are inside a byte
            s_group.wrote[at] = (unsigned char)line.written;
            const int put = game_tool_written(&line);
            taken = taken || put;
        }
    }
    return taken;
}

// 1 where each value that a top gets fits 16.16, which the read of a line holds a number to
static int group_fits(const GameToolCfg *tool)
{
    int fits = 1;
    for (unsigned int at = 0u; fits && (at < tool->runner->play.game.count.placements); at += 1u)
    {
        double value[GAME_TOOL_VALUES] = {0.0, 0.0, 0.0, 0.0, 0.0};
        if (s_group.takes[at] != 0u)
        {
            (void)group_valued(at, value);
        }
        for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
        {
            fits = fits && (arith_abs(value[each]) < GAME_TOOL_MOST);
        }
    }
    return fits;
}

// the change of the group put into the text or into the world. 1 where that changed
static int group_put(const GameToolCfg *tool)
{
    if (!group_fits(tool))
    {
        return 0;
    }
    if (game_live_plays(&(GameLiveCfg){.index = tool->index}))
    {
        return group_played(tool);
    }
    return EMBED_CALL(game_family_written, GameFamilyCfg, .game = &tool->runner->play.game, .key = tool->key,
                      .marks = s_group.takes, .edited = group_edited, .drag = tool->drag) == REDDO2D_READ;
}

static int game_tool_group_moved(const GameToolGroupCfg *args)
{
    s_group.kind = GROUP_DRAG;
    s_group.from = *args->start;
    s_group.to = *args->start;
    s_group.to.place[0] = args->value[GAME_TOOL_X];
    s_group.to.place[1] = args->value[GAME_TOOL_Y];
    s_group.to.angle = args->value[GAME_TOOL_ANGLE];
    game_pose_turning(&s_group.to);
    s_group.turn = s_group.to.angle - s_group.from.angle;
    s_group.times[0] = args->value[GAME_TOOL_XSCALE];
    s_group.times[1] = args->value[GAME_TOOL_YSCALE];
    s_group.round = args->round;
    return group_put(args->tool);
}

int game_tool_group_sent(const GameToolGroupCfg *args)
{
    GamePose pose;
    GameToolGroupCfg read = *args;
    read.pose_out = &pose;
    if (!game_tool_group_pose(&read) || !game_tool_group_taken(args))
    {
        return 0;
    }
    s_group.kind = args->turned ? GROUP_LEVEL : GROUP_DRAG;
    s_group.from = pose;
    s_group.to = pose;
    s_group.to.place[0] = args->value[GAME_TOOL_X];
    s_group.to.place[1] = args->value[GAME_TOOL_Y];
    s_group.turn = 0.0;
    s_group.times[0] = 1.0;
    s_group.times[1] = 1.0;
    s_group.round = 0;
    return group_put(args->tool);
}

int game_tool_group_gridded(const GameToolGroupCfg *args)
{
    if (!game_tool_group_taken(args))
    {
        return 0;
    }
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    s_group.kind = args->push ? GROUP_PUSH : GROUP_ALIGN;
    s_group.parts = args->tool->parts;
    s_group.grid = snap.value[R2D_SNAP_TURN];
    GameToolCfg tool = *args->tool;
    tool.drag = VIEW_DRAG_NONE;
    return group_put(&tool);
}
