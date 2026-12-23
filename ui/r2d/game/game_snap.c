// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_snap.c: the model of the grid and the snaps (game_snap.h). The state is one static record, as that of the tools
// (game_tool.c). A turn goes counterclockwise and y goes down, as there
#include "game_snap.h"

#include "../../../includes/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"

// the degrees of a radian
#define SNAP_DEGREES (180.0 / ARITH_PI)

// the bytes of the name of a command, with the 0 at the end
#define SNAP_NAME_BYTES 48u

// the bounds of a value of the grid
typedef struct
{
    double least;
    double most;
} SnapBound;

// The bounds of the values, in their order. A size of 0 is no grid, and thus the least size is an eighth of a pixel
static const SnapBound s_bounds[R2D_SNAP_VALUES] = {
    {0.125, 32767.0}, {0.125, 32767.0}, {0.125, 32767.0},    {0.125, 32767.0},    {0.01, 360.0},
    {0.0001, 1000.0}, {0.0, 1.0},       {-32767.0, 32767.0}, {-32767.0, 32767.0}, {-360.0, 360.0}};

// the commands, in the order of game_snap.h
static const char *const s_commands[R2D_SNAP_COMMANDS] = {"grid-and-snap-settings",
                                                          "toggle-snapping",
                                                          "push-to-grid",
                                                          "align-to-grid",
                                                          "increase-grid-size",
                                                          "decrease-grid-size",
                                                          "move-grid-to-handle-position",
                                                          "move-grid-to-active-object-position",
                                                          "align-grid-to-handle-rotation",
                                                          "align-grid-to-active-object-rotation",
                                                          "reset-grid-to-world",
                                                          "apply-last-custom-grid"};

// the state: the switches and the values, the last custom place and turn, and whether the grid has the size of the game
typedef struct
{
    R2dSceneSnap snap;
    double custom[3];
    int begun;
} GameSnap;

static GameSnap s_snap = {.snap = {.on = {1, 0, 0, 0, 0, 0},
                                   .value = {R2D_SNAP_GRID, R2D_SNAP_GRID, R2D_SNAP_GRID / 2.0, R2D_SNAP_GRID / 2.0,
                                             15.0, 0.25, 0.25, 0.0, 0.0, 0.0}}};

void r2d_scene_snap_read(const R2dSceneSnapCfg *args)
{
    *args->snap_out = s_snap.snap;
}

void r2d_scene_snap_switched(const R2dSceneSnapCfg *args)
{
    if (args->at < R2D_SNAP_SWITCHES)
    {
        s_snap.snap.on[args->at] = !s_snap.snap.on[args->at];
    }
}

// the place and the turn of the grid kept as the last custom ones, where they are not those of the room
static void snap_kept(void)
{
    const double *const value = s_snap.snap.value;
    const int custom = (arith_abs(value[R2D_SNAP_PLACE_X]) > 0.0) || (arith_abs(value[R2D_SNAP_PLACE_Y]) > 0.0) ||
                       (arith_abs(value[R2D_SNAP_TURN]) > 0.0);
    if (custom)
    {
        s_snap.custom[0] = value[R2D_SNAP_PLACE_X];
        s_snap.custom[1] = value[R2D_SNAP_PLACE_Y];
        s_snap.custom[2] = value[R2D_SNAP_TURN];
        s_snap.snap.custom = 1;
    }
}

void r2d_scene_snap_valued(const R2dSceneSnapCfg *args)
{
    if (args->at >= R2D_SNAP_VALUES)
    {
        return;
    }
    const double value = arith_clamp(args->value, s_bounds[args->at].least, s_bounds[args->at].most);
    s_snap.snap.value[args->at] = value;
    // each size on x has its size on y after it
    if ((args->both != 0) && ((args->at == R2D_SNAP_GRID_X) || (args->at == R2D_SNAP_STEP_X)))
    {
        s_snap.snap.value[args->at + 1u] = value;
    }
    snap_kept();
}

void game_snap_cleared(const GameSnapCfg *args)
{
    (void)args;
    s_snap.begun = 0;
    game_snap_world(args);
    s_snap.snap.custom = 0;
}

void game_snap_begun(const GameSnapCfg *args)
{
    if (s_snap.begun)
    {
        return;
    }
    s_snap.begun = 1;
    const Reddo2dPlay *const play = &args->runner->play;
    const int mapped = (play->game.count.maps != 0u) && (play->maps[0].tile_width != 0u);
    s_snap.snap.value[R2D_SNAP_GRID_X] = mapped ? (double)play->maps[0].tile_width : R2D_SNAP_GRID;
    s_snap.snap.value[R2D_SNAP_GRID_Y] = mapped ? (double)play->maps[0].tile_height : R2D_SNAP_GRID;
    s_snap.snap.value[R2D_SNAP_STEP_X] = s_snap.snap.value[R2D_SNAP_GRID_X] / 2.0;
    s_snap.snap.value[R2D_SNAP_STEP_Y] = s_snap.snap.value[R2D_SNAP_GRID_Y] / 2.0;
}

unsigned int game_snap_command(const GameSnapCfg *args)
{
    unsigned int at = 0u;
    while ((at < R2D_SNAP_COMMANDS) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = s_commands[at], .cap = SNAP_NAME_BYTES))
    {
        at += 1u;
    }
    return at;
}

// `value` on the nearest multiple of `size`, which is above 0
static double snap_nearest(double value, double size)
{
    return arith_round(value / size) * size;
}

// the two axes of the grid as ways of one pixel into `axes`, the axis across first
static void snap_axes(double axes[2][2])
{
    const double turn = s_snap.snap.value[R2D_SNAP_TURN] / SNAP_DEGREES;
    axes[0][0] = arith_cos(turn);
    axes[0][1] = -arith_sin(turn);
    axes[1][0] = -axes[0][1];
    axes[1][1] = axes[0][0];
}

// the place `x`, `y` of the room along the axis `axis` of the grid, from the place of the grid
static double snap_along(const double axis[2], double x, double y)
{
    return ((x - s_snap.snap.value[R2D_SNAP_PLACE_X]) * axis[0]) +
           ((y - s_snap.snap.value[R2D_SNAP_PLACE_Y]) * axis[1]);
}

void game_snap_pushed(const GameSnapCfg *args)
{
    double axes[2][2];
    snap_axes(axes);
    args->way[0] = 0.0;
    args->way[1] = 0.0;
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const double along = snap_along(axes[axis], args->from[0], args->from[1]);
        const double moved = (((args->parts >> axis) & 1u) != 0u)
                                 ? (snap_nearest(along, s_snap.snap.value[R2D_SNAP_GRID_X + axis]) - along)
                                 : 0.0;
        args->way[0] += moved * axes[axis][0];
        args->way[1] += moved * axes[axis][1];
    }
}

// The way of a drag along one axis, `direction`, put on the lines of the grid that the axis crosses the most straight.
// The gizmo thus stays on its axis
static void snap_gridded(const GameSnapCfg *args, const double direction[2])
{
    double axes[2][2];
    snap_axes(axes);
    const double across = (direction[0] * axes[0][0]) + (direction[1] * axes[0][1]);
    const double down = (direction[0] * axes[1][0]) + (direction[1] * axes[1][1]);
    const unsigned int axis = (arith_abs(across) >= arith_abs(down)) ? 0u : 1u;
    const double along = snap_along(axes[axis], args->from[0] + args->way[0], args->from[1] + args->way[1]);
    const double rest = snap_nearest(along, s_snap.snap.value[R2D_SNAP_GRID_X + axis]) - along;
    // the greater of the two shares of a way of one pixel is 0.7 or more, and thus never 0
    const double length = rest / ((axis == 0u) ? across : down);
    args->way[0] += length * direction[0];
    args->way[1] += length * direction[1];
}

int game_snap_moved(const GameSnapCfg *args)
{
    const int gridded = s_snap.snap.on[R2D_SNAP_GRIDDED] && args->aligned && !args->stepped;
    const int stepped = args->stepped || s_snap.snap.on[R2D_SNAP_STEPPED] || s_snap.snap.on[R2D_SNAP_GRIDDED];
    const double axes[2][2] = {{args->axis[0], args->axis[1]}, {-args->axis[1], args->axis[0]}};
    if (gridded && (args->parts == 3u))
    {
        const double place[2] = {args->from[0] + args->way[0], args->from[1] + args->way[1]};
        double rest[2];
        GameSnapCfg pushed = *args;
        pushed.from = place;
        pushed.way = rest;
        game_snap_pushed(&pushed);
        args->way[0] += rest[0];
        args->way[1] += rest[1];
        return 1;
    }
    if (gridded)
    {
        snap_gridded(args, axes[((args->parts & 1u) != 0u) ? 0u : 1u]);
        return 1;
    }
    if (!stepped)
    {
        return 0;
    }
    double way[2] = {0.0, 0.0};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const double along = (args->way[0] * axes[axis][0]) + (args->way[1] * axes[axis][1]);
        const double length =
            (((args->parts >> axis) & 1u) != 0u) ? snap_nearest(along, s_snap.snap.value[R2D_SNAP_STEP_X + axis]) : 0.0;
        way[0] += length * axes[axis][0];
        way[1] += length * axes[axis][1];
    }
    args->way[0] = way[0];
    args->way[1] = way[1];
    return 1;
}

double game_snap_turn(const GameSnapCfg *args)
{
    const int on = args->stepped || s_snap.snap.on[R2D_SNAP_TURNED];
    return on ? snap_nearest(args->amount, s_snap.snap.value[R2D_SNAP_ANGLE]) : args->amount;
}

double game_snap_scale(const GameSnapCfg *args)
{
    const int on = args->stepped || s_snap.snap.on[R2D_SNAP_SCALED];
    return on ? snap_nearest(args->amount, s_snap.snap.value[R2D_SNAP_SCALE]) : args->amount;
}

void game_snap_carried(const GameSnapCfg *args)
{
    if (args->parts != 0u)
    {
        s_snap.snap.value[R2D_SNAP_PLACE_X] = args->from[0];
        s_snap.snap.value[R2D_SNAP_PLACE_Y] = args->from[1];
    }
    else
    {
        s_snap.snap.value[R2D_SNAP_TURN] = args->amount;
    }
    snap_kept();
}

void game_snap_world(const GameSnapCfg *args)
{
    (void)args;
    s_snap.snap.value[R2D_SNAP_PLACE_X] = 0.0;
    s_snap.snap.value[R2D_SNAP_PLACE_Y] = 0.0;
    s_snap.snap.value[R2D_SNAP_TURN] = 0.0;
}

void game_snap_custom(const GameSnapCfg *args)
{
    (void)args;
    if (s_snap.snap.custom)
    {
        s_snap.snap.value[R2D_SNAP_PLACE_X] = s_snap.custom[0];
        s_snap.snap.value[R2D_SNAP_PLACE_Y] = s_snap.custom[1];
        s_snap.snap.value[R2D_SNAP_TURN] = s_snap.custom[2];
    }
}
