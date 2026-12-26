// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool.h: the tools of the Scene, as the overlays Tools and Tool Settings of the Unity editor hold them. View
// moves the camera. Move, Rotate, Scale, Rect and Transform draw a gizmo at the selected instance, and a drag of a part
// of the gizmo writes the `instance` line. Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_TOOL_H
#define R2D_GAME_TOOL_H
#include "game_editor.h"
#include "game_pose.h"
#include "game_scene.h"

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

// the part of the size of a gizmo that a drag of the middle of Scale adds to the scale at each pixel
#define TOOL_SCALE_PIXEL 0.8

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

// The instance moved by the drag to `value`: along one axis by whole pixels, or freely by whole pixels across and down.
// A snap takes the way with its parts of a pixel, and puts it on the grid or on the increments
unsigned int game_tool_drag_moved(const GameToolCfg *args, const GameTool *tool, const R2dSceneSnap *snap,
                                  double value[GAME_TOOL_VALUES]);

// The scales by the drag of a part of Scale. A drag of an axis by its length doubles the scale
unsigned int game_tool_drag_stretched(const GameToolCfg *args, const GameTool *tool, const R2dSceneSnap *snap,
                                      double value[GAME_TOOL_VALUES]);

// The scale and the place by the drag of an edge or a corner of the box. The edge or the corner across from it stays
// still. An axis with a scale of 0, or that the part does not move, keeps its scale
unsigned int game_tool_drag_boxed(const GameToolCfg *args, const GameTool *tool, const R2dSceneSnap *snap,
                                  double value[GAME_TOOL_VALUES]);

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

// The values of the room that the top `at` gets, into `value`. The answer has the bit of each value that goes in: one
// that changes from the press on, or one that the drag wrote
unsigned int game_tool_group_valued(const GameToolGroup *group, const R2dSceneSnap *snap, unsigned int at,
                                    double value[GAME_TOOL_VALUES]);

// 1 where each value that a top gets fits 16.16, which the read of a line holds a number to
int game_tool_group_fits(const GameToolCfg *tool, const GameToolGroup *group, const R2dSceneSnap *snap);

// The part of the gizmo `gizmo` of the tool `tool` at `x`, `y`, R2D_SCENE_GRIP_NONE for none. The box comes
// first where the gizmo has one. Then come the middle, the ends and the lines of the axes, and last the ring
unsigned int game_tool_gizmo_grip(const R2dSceneGizmo *gizmo, unsigned int tool, int x, int y);

#endif
