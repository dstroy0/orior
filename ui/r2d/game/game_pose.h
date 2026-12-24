// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_pose.h: where an instance is in the room, in doubles, for the gizmos and the drags of the Scene (game_tool.h). A
// turn goes counterclockwise, and y goes down (game_pose.c)
#ifndef R2D_GAME_POSE_H
#define R2D_GAME_POSE_H
#include "../../../includes/arith/arith.h"
#include "../../../includes/reddo/reddo2d/runner.h"

typedef struct GamePoseCfg GamePoseCfg;

// the degrees of a radian, and those of a half turn
#define GAME_POSE_DEGREES (180.0 / ARITH_PI)
#define GAME_POSE_HALF 180.0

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
} GamePose;

// 1 where the game has the instance `index`, and the world has it still while the game plays. Else 0
int game_pose_lives(const GamePoseCfg *args);
// The pose of the instance `index` of the game of `runner` into `pose_out`. Its gizmo is at the middle of its sprite
// where `center` is 1, and at its place where that is 0. 1, or 0 where game_pose_lives gives 0
int game_pose_read(const GamePoseCfg *args);

struct GamePoseCfg
{
    const Reddo2dRunner *runner;
    unsigned int index;
    int center;
    GamePose *pose_out;
};

// the cosines and the sines of `pose` worked out from its turn and its skew
void game_pose_turning(GamePose *pose);
// the corner `corner` of the box of `pose` in pixels of the room into `out`, round from the top left
void game_pose_corner(const GamePose *pose, unsigned int corner, double out[2]);

// the way `x`, `y` turned by the cosine and the sine of `pose` into `out`
void game_pose_turned(const GamePose *pose, double x, double y, double out[2]);
// the way `x`, `y` turned back into `out`
void game_pose_back(const GamePose *pose, double x, double y, double out[2]);
// The way `x`, `y` along the own axes of `pose` as a way of the room into `out`. The way down has the skew of the
// instance
void game_pose_skewed(const GamePose *pose, double x, double y, double out[2]);
// the own place `x`, `y` of the sprite of `pose` as the way from its place in the room into `out`
void game_pose_out(const GamePose *pose, double x, double y, double out[2]);
// The way `x`, `y` of the room into `out`, as a way along each own axis of `pose`. An instance whose two axes go along
// one line has no such way, and `out` is then 0, 0
void game_pose_in(const GamePose *pose, double x, double y, double out[2]);

#endif
