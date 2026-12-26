// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_snap.h: the calls of the game editor for snap that keep no state. Each call
// reads its values from its arguments alone. The state machine is in game_editor.c
#ifndef R2D_GAME_SNAP_H
#define R2D_GAME_SNAP_H
#include "game_editor.h"
#include "game_scene.h"

// The place of the command `name` in the table of the commands, R2D_SNAP_COMMANDS for none
unsigned int game_snap_command(const GameSnapCfg *args);

// `value` on the nearest multiple of `size`, which is above 0
double game_snap_nearest(double value, double size);

// The place `from` of the room moved to the nearest crossing of the grid into `way`, on each axis of `parts`
void game_snap_pushed(const GameSnapCfg *args);

// The way `way` of the gizmo from `from`, in pixels of the room, put on the grid or on the increments. `axis` is the
// direction of the axis across, and `parts` has a bit for each axis that the drag moves. `aligned` is 1 where the axes
// go along the room, and `stepped` is 1 for the increments of Control. 1 where a snap is on
int game_snap_moved(const GameSnapCfg *args);

// The turn `amount` in degrees on the increments of Rotate, and the factor `amount` on those of Scale. Each comes back
// as it is where its switch is off and `stepped` is 0
double game_snap_turn(const GameSnapCfg *args);

double game_snap_scale(const GameSnapCfg *args);

#endif
