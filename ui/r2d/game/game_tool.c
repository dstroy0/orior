// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool.c: the tools of the Scene, their gizmos and their drags (game_tool.h). A drag works out the new values from
// those at the press, in doubles and in pixels of the room. The state is one static record, as that of the camera is
// (game_camera.c)
#include "game_tool.h"
#include "game_live.h"
#include "game_nested.h"
#include "game_snap.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"
#include "cellularum_laboro/cellularum_laboro.h"

// the degrees of a radian, and those of a half turn
#define TOOL_DEGREES (180.0 / ARITH_PI)
#define TOOL_HALF 180.0

// the part of the size of a gizmo that a drag of the middle of Scale adds to the scale at each pixel
#define TOOL_SCALE_PIXEL 0.8

// the least area of two axes of the length 1 that go along two ways
#define TOOL_AREA_LEAST 1.0e-9

// the reach outside a corner of the box where a drag turns the instance, in reaches of a press
#define TOOL_CORNER 3

// The instance that a gizmo is at. First its place in pixels of the room, its two scales, and its turn in degrees with
// the cosine and the sine. Then its skew in degrees, with the cosine and the sine of the turn of its way down. That
// skew comes from a parent with two sizes of scale (transform.h).
//
// Then the middle of the gizmo in pixels of the room. Then the box of its sprite from its origin, in its own pixels:
// the left, the top, the right and the bottom. Last, whether the sprite has a box
typedef struct
{
    double place[2];
    double scale[2];
    double angle;
    double cosine;
    double sine;
    double shear;
    double rise_cosine;
    double rise_sine;
    double middle[2];
    double box[4];
    int boxed;
} GameToolPose;

// The tools: the tool of the Scene, and whether Center and Global are on. Then the drag: its part, whether it wrote,
// the place of the press, and the instance at the press. Then the place of the gizmo and the size of its axes. Last,
// the last angle of the pointer round it, and the turn since the press
typedef struct
{
    unsigned int tool;
    int center;
    int global;
    unsigned int grip;
    unsigned int written;
    int pressed[2];
    GameToolPose start;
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

// a value of the game in 16.16 as a double
static double tool_value(long long value)
{
    return (double)value / 65536.0;
}

// The way `x`, `y` turned by the cosine and the sine of `pose` into `out`. A turn goes counterclockwise, and y goes
// down
static void tool_turned(const GameToolPose *pose, double x, double y, double out[2])
{
    out[0] = (x * pose->cosine) + (y * pose->sine);
    out[1] = (y * pose->cosine) - (x * pose->sine);
}

// the way `x`, `y` turned back into `out`
static void tool_back(const GameToolPose *pose, double x, double y, double out[2])
{
    out[0] = (x * pose->cosine) - (y * pose->sine);
    out[1] = (y * pose->cosine) + (x * pose->sine);
}

// The way `x`, `y` along the own axes of `pose` as a way of the room into `out`. The way down has the skew of the
// instance
static void tool_skewed(const GameToolPose *pose, double x, double y, double out[2])
{
    out[0] = (x * pose->cosine) + (y * pose->rise_sine);
    out[1] = (y * pose->rise_cosine) - (x * pose->sine);
}

// the own place `x`, `y` of the sprite of `pose` as the way from its place in the room into `out`
static void tool_out(const GameToolPose *pose, double x, double y, double out[2])
{
    tool_skewed(pose, x * pose->scale[0], y * pose->scale[1], out);
}

// The way `x`, `y` of the room into `out`, as a way along each own axis of `pose`. An instance whose two axes go along
// one line has no such way, and `out` is then 0, 0
static void tool_in(const GameToolPose *pose, double x, double y, double out[2])
{
    const double area = (pose->cosine * pose->rise_cosine) + (pose->sine * pose->rise_sine);
    const int flat = arith_abs(area) < TOOL_AREA_LEAST;
    out[0] = flat ? 0.0 : (((x * pose->rise_cosine) - (y * pose->rise_sine)) / area);
    out[1] = flat ? 0.0 : (((y * pose->cosine) + (x * pose->sine)) / area);
}

// the pose of the instance `index` of the game of `args` in the room
static GameToolPose tool_pose(const GameToolCfg *args)
{
    const Reddo2dWorld *const world = &args->runner->world;
    Reddo2dTransform frame = {0};
    (void)game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame});
    const Reddo2dPlacement *const placement = &args->runner->play.game.placements[args->index];
    // the instance of a game that plays shows the sprite that the world gives it
    const unsigned int row = game_live_plays(&(GameLiveCfg){.index = args->index})
                                 ? game_live_row(&(GameLiveCfg){.index = args->index})
                                 : REDDO2D_NONE;
    const unsigned int sprite = (row != REDDO2D_NONE) ? world->sprite[row] : world->object_sprite[placement->object];
    GameToolPose pose = {.place = {tool_value(frame.x), tool_value(frame.y)},
                         .scale = {tool_value(frame.xscale), tool_value(frame.yscale)},
                         .angle = tool_value(frame.angle),
                         .shear = tool_value(frame.shear)};
    pose.cosine = arith_cos(pose.angle / TOOL_DEGREES);
    pose.sine = arith_sin(pose.angle / TOOL_DEGREES);
    pose.rise_cosine = arith_cos((pose.angle + pose.shear) / TOOL_DEGREES);
    pose.rise_sine = arith_sin((pose.angle + pose.shear) / TOOL_DEGREES);
    pose.middle[0] = pose.place[0];
    pose.middle[1] = pose.place[1];
    if (sprite == REDDO2D_NONE)
    {
        return pose;
    }
    const Reddo2dSprite *const drawn = &world->sprites[sprite];
    pose.boxed = (drawn->right > drawn->left) && (drawn->bottom > drawn->top);
    pose.box[0] = tool_value(drawn->left);
    pose.box[1] = tool_value(drawn->top);
    pose.box[2] = tool_value(drawn->right);
    pose.box[3] = tool_value(drawn->bottom);
    if (pose.boxed && s_tool.center)
    {
        double way[2];
        tool_out(&pose, (pose.box[0] + pose.box[2]) * 0.5, (pose.box[1] + pose.box[3]) * 0.5, way);
        pose.middle[0] += way[0];
        pose.middle[1] += way[1];
    }
    return pose;
}

// 1 where the game has the instance of `args`, and the world has it still while the game plays. Else 0
static int tool_lives(const GameToolCfg *args)
{
    Reddo2dTransform frame;
    return game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame});
}

int game_tool_placed(const GameToolCfg *args)
{
    if (!tool_lives(args))
    {
        return 0;
    }
    const GameToolPose pose = tool_pose(args);
    *args->place_out = (GameToolPlace){
        .place = {pose.place[0], pose.place[1]}, .middle = {pose.middle[0], pose.middle[1]}, .angle = pose.angle};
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
static void tool_axis(const R2dSceneGizmo *gizmo, const GameToolPose *pose, int length, int up, int global, int out[2])
{
    double way[2] = {up ? 0.0 : 1.0, up ? -1.0 : 0.0};
    if (!global)
    {
        tool_turned(pose, way[0], way[1], way);
    }
    // an axis is a few hundred pixels long, far inside an int
    out[0] = gizmo->x + (int)arith_round_whole(way[0] * (double)length);
    out[1] = gizmo->y + (int)arith_round_whole(way[1] * (double)length);
}

int game_tool_gizmo(const GameToolCfg *args)
{
    R2dSceneGizmo *const gizmo = args->gizmo_out;
    *gizmo = (R2dSceneGizmo){.tool = s_tool.tool, .grip = s_tool.grip};
    if (!tool_lives(args))
    {
        return 0;
    }
    const GameToolPose pose = tool_pose(args);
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
    for (unsigned int corner = 0u; (gizmo->boxed != 0) && (corner < 4u); corner += 1u)
    {
        const int right = (corner == 1u) || (corner == 2u);
        const int low = corner >= 2u;
        double way[2];
        tool_out(&pose, pose.box[right ? 2 : 0], pose.box[low ? 3 : 1], way);
        tool_framed(args, pose.place[0] + way[0], pose.place[1] + way[1], gizmo->corner[corner]);
    }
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
    return arith_atan2((double)s_tool.at[1] - y, (double)x - s_tool.at[0]) * TOOL_DEGREES;
}

void game_tool_taken(const GameToolCfg *args)
{
    R2dSceneGizmo gizmo;
    GameToolCfg read = *args;
    read.gizmo_out = &gizmo;
    if ((args->grip == R2D_SCENE_GRIP_NONE) || !game_tool_gizmo(&read))
    {
        return;
    }
    s_tool.grip = args->grip;
    s_tool.written = 0u;
    s_tool.pressed[0] = args->x;
    s_tool.pressed[1] = args->y;
    s_tool.start = tool_pose(args);
    s_tool.at[0] = gizmo.x;
    s_tool.at[1] = gizmo.y;
    s_tool.size = (args->size > 0) ? args->size : 1;
    s_tool.pointer = tool_pointer(args->x, args->y);
    s_tool.turned = 0.0;
}

// `angle` in degrees inside a half turn on each side
static double tool_angle(double angle)
{
    return angle - (2.0 * TOOL_HALF * arith_ceil((angle - TOOL_HALF) / (2.0 * TOOL_HALF)));
}

// the pixels `pixels` of the frame as a way of the room, with its part of a pixel
static double tool_way(const GameToolCfg *args, double pixels)
{
    // a drag is a few thousand pixels, far inside a long long
    return tool_value(game_lens_way(&args->lens, arith_round_whole(pixels)));
}

// The instance moved by the drag to `value`: along one axis by whole pixels, or freely by whole pixels across and down.
// A snap takes the way with its parts of a pixel, and puts it on the grid or on the increments
static unsigned int tool_moved(const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const GameToolPose *const start = &s_tool.start;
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
            tool_turned(start, along[0], along[1], along);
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
    const GameToolPose *const start = &s_tool.start;
    const double pointer = tool_pointer(args->x, args->y);
    s_tool.turned += tool_angle(pointer - s_tool.pointer);
    s_tool.pointer = pointer;
    const double turned_by = game_snap_turn(&(GameSnapCfg){.amount = s_tool.turned, .stepped = args->stepped});
    const double angle = arith_round(tool_angle(start->angle + turned_by) * 100.0) / 100.0;
    value[GAME_TOOL_ANGLE] = angle;
    const double turn = (angle - start->angle) / TOOL_DEGREES;
    const GameToolPose turned = {.cosine = arith_cos(turn), .sine = arith_sin(turn)};
    double way[2];
    tool_turned(&turned, start->place[0] - start->middle[0], start->place[1] - start->middle[1], way);
    value[GAME_TOOL_X] = start->middle[0] + way[0];
    value[GAME_TOOL_Y] = start->middle[1] + way[1];
    const unsigned int places = s_tool.center ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : 0u;
    return places | (1u << GAME_TOOL_ANGLE);
}

// The scales of the instance times `wide` and `tall` from the middle of the gizmo to `value`
static unsigned int tool_scaled(double wide, double tall, double value[GAME_TOOL_VALUES])
{
    const GameToolPose *const start = &s_tool.start;
    double way[2];
    tool_in(start, start->place[0] - start->middle[0], start->place[1] - start->middle[1], way);
    tool_skewed(start, way[0] * wide, way[1] * tall, way);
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
    tool_back(&s_tool.start, x, y, own);
    return (s_tool.grip == R2D_SCENE_GRIP_WIDER) ? tool_scaled(tool_factor(args, 1.0 + (own[0] / size)), 1.0, value)
                                                 : tool_scaled(1.0, tool_factor(args, 1.0 - (own[1] / size)), value);
}

// The scale and the place by the drag of an edge or a corner of the box. The edge or the corner across from it stays
// still. An axis with a scale of 0, or that the part does not move, keeps its scale
static unsigned int tool_boxed(const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const GameToolPose *const start = &s_tool.start;
    const unsigned int part = s_tool.grip - R2D_SCENE_GRIP_BOX;
    const unsigned int side[2] = {part % 3u, part / 3u};
    double way[2];
    tool_in(start, (double)args->x - s_tool.pressed[0], (double)args->y - s_tool.pressed[1], way);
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
    tool_out(start, fixed[0] * (1.0 - times[0]), fixed[1] * (1.0 - times[1]), shift);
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
        fits = fits && (arith_abs(value[at]) < 32767.0);
    }
    return fits;
}

int game_tool_moved(const GameToolCfg *args)
{
    if ((s_tool.grip == R2D_SCENE_GRIP_NONE) || !tool_lives(args))
    {
        return 0;
    }
    const GameToolPose *const start = &s_tool.start;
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
    const int taken = game_tool_written(&line);
    s_tool.written = (taken || (s_tool.written != 0u)) ? 1u : 0u;
    return taken;
}

void game_tool_released(const GameToolCfg *args)
{
    (void)args;
    s_tool.grip = R2D_SCENE_GRIP_NONE;
}
