// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_snap.h: the grid of the Scene and the snaps of its tools, as Grid and Snap of the Unity editor.
//
// The grid has a size on each axis, a place and a turn. A snap to the grid puts the gizmo of Move on a line of the
// grid. It needs axes along the room: with Local on a turned instance, the drag goes by increments. The increments of
// Move, of Rotate and of Scale each have a switch and a size. Control in a drag turns the increments on.
//
// The grid of a game starts at the size of the tiles of its first map, and at R2D_SNAP_GRID pixels with no map. The
// increment of Move starts at half of the grid (game_snap.c)
#ifndef R2D_GAME_SNAP_H
#define R2D_GAME_SNAP_H
#include "../../../includes/reddo/reddo2d/runner.h"

typedef struct R2dSceneSnapCfg R2dSceneSnapCfg;
typedef struct GameSnapCfg GameSnapCfg;

// The switches: the grid on show, the snap to the grid, and the increments of Move, of Rotate and of Scale. Last, the
// panel of the settings
#define R2D_SNAP_SHOWN 0u
#define R2D_SNAP_GRIDDED 1u
#define R2D_SNAP_STEPPED 2u
#define R2D_SNAP_TURNED 3u
#define R2D_SNAP_SCALED 4u
#define R2D_SNAP_OPEN 5u
#define R2D_SNAP_SWITCHES 6u

// The values: the size of the grid and the increment of Move. Then the increments of Rotate, in degrees, and of Scale,
// and the opacity of the grid from 0 to 1. Last the place of the grid in pixels of the room, and its turn in degrees
#define R2D_SNAP_GRID_X 0u
#define R2D_SNAP_GRID_Y 1u
#define R2D_SNAP_STEP_X 2u
#define R2D_SNAP_STEP_Y 3u
#define R2D_SNAP_ANGLE 4u
#define R2D_SNAP_SCALE 5u
#define R2D_SNAP_OPACITY 6u
#define R2D_SNAP_PLACE_X 7u
#define R2D_SNAP_PLACE_Y 8u
#define R2D_SNAP_TURN 9u
#define R2D_SNAP_VALUES 10u

// the size of the grid of a game with no map, in pixels of the room
#define R2D_SNAP_GRID 16.0

// The least pixels of the window between two lines of the grid. A grid with less shows each second line, or each
// fourth, and further by doubles
#define R2D_SNAP_LEAST 8.0

// The commands of Grid and Snap in the menu Edit, in the order of this table
#define R2D_SNAP_SETTINGS 0u
#define R2D_SNAP_TOGGLE 1u
#define R2D_SNAP_PUSH 2u
#define R2D_SNAP_ALIGN 3u
#define R2D_SNAP_GROW 4u
#define R2D_SNAP_SHRINK 5u
#define R2D_SNAP_TO_HANDLE 6u
#define R2D_SNAP_TO_OBJECT 7u
#define R2D_SNAP_TURN_TO_HANDLE 8u
#define R2D_SNAP_TURN_TO_OBJECT 9u
#define R2D_SNAP_WORLD 10u
#define R2D_SNAP_CUSTOM 11u
#define R2D_SNAP_COMMANDS 12u

// the switches and the values, and whether a last custom place of the grid is there for the command R2D_SNAP_CUSTOM
typedef struct
{
    int on[R2D_SNAP_SWITCHES];
    double value[R2D_SNAP_VALUES];
    int custom;
} R2dSceneSnap;

// The lines of the grid on the frame, in pixels of the window. A crossing of two lines comes first, then the ways from
// it to the next crossing across and down
typedef struct
{
    double x;
    double y;
    double across[2];
    double down[2];
} R2dSceneGrid;

// the switches and the values into `snap_out`
void r2d_scene_snap_read(const R2dSceneSnapCfg *args);
// the switch `at` turned round
void r2d_scene_snap_switched(const R2dSceneSnapCfg *args);
// The value `at` made `value`, inside its bounds. The size of the grid and the increment of Move take it on both axes
// where `both` is 1
void r2d_scene_snap_valued(const R2dSceneSnapCfg *args);
// The lines of the grid of the open editor into `grid_out`. 1, or 0 where the grid is off or no game shows
// (game_editor.c)
int r2d_scene_snap_grid(const R2dSceneSnapCfg *args);
// The command `at` of the table above run on the selection of the open editor. A push goes along the axes of `parts`,
// 1 for x, 2 for y and 3 for both. 1, or 0 where it changed nothing
// (game_editor.c)
int r2d_scene_snap_run(const R2dSceneSnapCfg *args);

struct R2dSceneSnapCfg
{
    unsigned int at;
    double value;
    int both;
    unsigned int parts;
    R2dSceneSnap *snap_out;
    R2dSceneGrid *grid_out;
};

typedef struct
{
    void (*read)(const R2dSceneSnapCfg *args);
    void (*switched)(const R2dSceneSnapCfg *args);
    void (*valued)(const R2dSceneSnapCfg *args);
    int (*grid)(const R2dSceneSnapCfg *args);
    int (*run)(const R2dSceneSnapCfg *args);
} R2dSceneSnapNs;
EMBED_TABLE_LAYOUT(R2dSceneSnapNs, read, switched, valued, grid, run);
EMBED_TABLE_STORAGE R2dSceneSnapNs r2d_scene_snap EMBED_UNUSED = {
    .read = r2d_scene_snap_read,
    .switched = r2d_scene_snap_switched,
    .valued = r2d_scene_snap_valued,
    .grid = r2d_scene_snap_grid,
    .run = r2d_scene_snap_run,
};

// the grid back at its start, as at the open of a game. The next call of game_snap_begun sizes it
void game_snap_cleared(const GameSnapCfg *args);
// the grid sized by the game of `runner`, once after each open
void game_snap_begun(const GameSnapCfg *args);
// The place of the command `name` in the table of the commands, R2D_SNAP_COMMANDS for none
unsigned int game_snap_command(const GameSnapCfg *args);
// The way `way` of the gizmo from `from`, in pixels of the room, put on the grid or on the increments. `axis` is the
// direction of the axis across, and `parts` has a bit for each axis that the drag moves. `aligned` is 1 where the axes
// go along the room, and `stepped` is 1 for the increments of Control. 1 where a snap is on
int game_snap_moved(const GameSnapCfg *args);
// The turn `amount` in degrees on the increments of Rotate, and the factor `amount` on those of Scale. Each comes back
// as it is where its switch is off and `stepped` is 0
double game_snap_turn(const GameSnapCfg *args);
double game_snap_scale(const GameSnapCfg *args);
// The place `from` of the room moved to the nearest crossing of the grid into `way`, on each axis of `parts`
void game_snap_pushed(const GameSnapCfg *args);
// The grid moved to the place `from` where `parts` is not 0, and turned to `amount` degrees where `parts` is 0. That
// becomes the last custom place
void game_snap_carried(const GameSnapCfg *args);
// the grid back at the place 0, 0 of the room with no turn. Then the grid at its last custom place
void game_snap_world(const GameSnapCfg *args);
void game_snap_custom(const GameSnapCfg *args);

struct GameSnapCfg
{
    const Reddo2dRunner *runner;
    const char *name;
    const double *from;
    const double *axis;
    double *way;
    unsigned int parts;
    int aligned;
    int stepped;
    double amount;
};

#endif
