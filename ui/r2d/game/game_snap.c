// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_snap.c: the calls of game_snap.h, with the steps that only they take
#include "game_snap.h"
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
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the bytes of the name of a command, with the 0 at the end
#define SNAP_NAME_BYTES 48u

// the commands, in the order of game_editor.h
static const char *const s_snap_commands[R2D_SNAP_COMMANDS] = {"grid-and-snap-settings",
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

unsigned int game_snap_command(const GameSnapCfg *args)
{
    unsigned int at = 0u;
    while ((at < R2D_SNAP_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name,
                                                   .other = s_snap_commands[at], .cap = SNAP_NAME_BYTES))
    {
        at += 1u;
    }
    return at;
}

// `value` on the nearest multiple of `size`, which is above 0
double game_snap_nearest(double value, double size)
{
    return arith_round(value / size) * size;
}

// the degrees of a radian
#define SNAP_DEGREES (180.0 / ARITH_PI)

static void snap_axes(const R2dSceneSnap *snap, double axes[2][2]);
static double snap_along(const R2dSceneSnap *snap, const double axis[2], double x, double y);
static void snap_gridded(const GameSnapCfg *args, const double direction[2]);

// the two axes of the grid as ways of one pixel into `axes`, the axis across first
static void snap_axes(const R2dSceneSnap *snap, double axes[2][2])
{
    const double turn = snap->value[R2D_SNAP_TURN] / SNAP_DEGREES;
    axes[0][0] = arith_cos(turn);
    axes[0][1] = -arith_sin(turn);
    axes[1][0] = -axes[0][1];
    axes[1][1] = axes[0][0];
}

// the place `x`, `y` of the room along the axis `axis` of the grid, from the place of the grid
static double snap_along(const R2dSceneSnap *snap, const double axis[2], double x, double y)
{
    return ((x - snap->value[R2D_SNAP_PLACE_X]) * axis[0]) + ((y - snap->value[R2D_SNAP_PLACE_Y]) * axis[1]);
}

void game_snap_pushed(const GameSnapCfg *args)
{
    double axes[2][2];
    snap_axes(args->snap, axes);
    args->way[0] = 0.0;
    args->way[1] = 0.0;
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const double along = snap_along(args->snap, axes[axis], args->from[0], args->from[1]);
        const double moved = (((args->parts >> axis) & 1u) != 0u)
                                 ? (game_snap_nearest(along, args->snap->value[R2D_SNAP_GRID_X + axis]) - along)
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
    snap_axes(args->snap, axes);
    const double across = (direction[0] * axes[0][0]) + (direction[1] * axes[0][1]);
    const double down = (direction[0] * axes[1][0]) + (direction[1] * axes[1][1]);
    const unsigned int axis = (arith_abs(across) >= arith_abs(down)) ? 0u : 1u;
    const double along = snap_along(args->snap, axes[axis], args->from[0] + args->way[0], args->from[1] + args->way[1]);
    const double rest = game_snap_nearest(along, args->snap->value[R2D_SNAP_GRID_X + axis]) - along;
    // the greater of the two shares of a way of one pixel is 0.7 or more, and thus never 0
    const double length = rest / ((axis == 0u) ? across : down);
    args->way[0] += length * direction[0];
    args->way[1] += length * direction[1];
}

int game_snap_moved(const GameSnapCfg *args)
{
    const int gridded = args->snap->on[R2D_SNAP_GRIDDED] && args->aligned && !args->stepped;
    const int stepped = args->stepped || args->snap->on[R2D_SNAP_STEPPED] || args->snap->on[R2D_SNAP_GRIDDED];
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
        const double length = (((args->parts >> axis) & 1u) != 0u)
                                  ? game_snap_nearest(along, args->snap->value[R2D_SNAP_STEP_X + axis])
                                  : 0.0;
        way[0] += length * axes[axis][0];
        way[1] += length * axes[axis][1];
    }
    args->way[0] = way[0];
    args->way[1] = way[1];
    return 1;
}

double game_snap_turn(const GameSnapCfg *args)
{
    const int on = args->stepped || args->snap->on[R2D_SNAP_TURNED];
    return on ? game_snap_nearest(args->amount, args->snap->value[R2D_SNAP_ANGLE]) : args->amount;
}

double game_snap_scale(const GameSnapCfg *args)
{
    const int on = args->stepped || args->snap->on[R2D_SNAP_SCALED];
    return on ? game_snap_nearest(args->amount, args->snap->value[R2D_SNAP_SCALE]) : args->amount;
}
