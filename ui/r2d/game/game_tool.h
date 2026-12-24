// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool.h: the tools of the Scene, as the overlays Tools and Tool Settings of the Unity editor hold them. View
// moves the camera. Move, Rotate, Scale, Rect and Transform draw a gizmo at the selected instance, and a drag of a part
// of the gizmo writes the `instance` line. Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_TOOL_H
#define R2D_GAME_TOOL_H
#include "game_editor.h"

// the place `x`, `y` of the room on the frame into `out`
void game_tool_framed(const GameToolCfg *args, double x, double y, int out[2]);

// The end of an axis of `length` pixels along the turn of `pose` into `out`. The axis goes across, or up where `up`
// is 1. With `global` it goes along the room
void game_tool_axis(const R2dSceneGizmo *gizmo, const GamePose *pose, int length, int up, int global, int out[2]);

// the corners of the box of `pose` on the frame into `gizmo`, where it has a box
void game_tool_cornered(const GameToolCfg *args, const GamePose *pose, R2dSceneGizmo *gizmo);

// the distance from `x`, `y` to the line from `from` to `to`
double game_tool_distance(int x, int y, const int from[2], const int to[2]);

// The part of the box of `gizmo` at `x`, `y`. A corner comes before an edge, and an edge before the inside. A place
// just outside a corner turns the instance
unsigned int game_tool_box_grip(const R2dSceneGizmo *gizmo, int x, int y);

// `angle` in degrees inside a half turn on each side
double game_tool_angle(double angle);

// the pixels `pixels` of the frame as a way of the room, with its part of a pixel
double game_tool_way(const GameToolCfg *args, double pixels);

// 1 where each value fits 16.16, which the read of the line holds a number to
int game_tool_fits(const double value[GAME_TOOL_VALUES]);

// The box `box` made wide enough for the place `x`, `y`. It has its left, its top, its right and its bottom
void game_group_bounded(double box[4], double x, double y);

// `angle` in degrees inside a half turn on each side
double game_group_angle(double angle);

// The part of the factors `along` and `over` that an axis takes. The axis is `angle` degrees from the way of `along`,
// and `over` goes at a right angle to that way
double game_group_factor(double along, double over, double angle);

#endif
