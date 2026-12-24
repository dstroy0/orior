// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_pose.c: the pose of an instance in the room, and the ways along its axes (game_pose.h). The module takes no
// memory
#include "game_pose.h"
#include "game_live.h"
#include "game_nested.h"

// the least area of two axes of the length 1 that go along two ways
#define POSE_AREA_LEAST 1.0e-9

// a value of the game in 16.16 as a double
static double pose_value(long long value)
{
    return (double)value / 65536.0;
}

void game_pose_turning(GamePose *pose)
{
    pose->cosine = arith_cos(pose->angle / GAME_POSE_DEGREES);
    pose->sine = arith_sin(pose->angle / GAME_POSE_DEGREES);
    pose->rise_cosine = arith_cos((pose->angle + pose->shear) / GAME_POSE_DEGREES);
    pose->rise_sine = arith_sin((pose->angle + pose->shear) / GAME_POSE_DEGREES);
}

void game_pose_turned(const GamePose *pose, double x, double y, double out[2])
{
    out[0] = (x * pose->cosine) + (y * pose->sine);
    out[1] = (y * pose->cosine) - (x * pose->sine);
}

void game_pose_back(const GamePose *pose, double x, double y, double out[2])
{
    out[0] = (x * pose->cosine) - (y * pose->sine);
    out[1] = (y * pose->cosine) + (x * pose->sine);
}

void game_pose_skewed(const GamePose *pose, double x, double y, double out[2])
{
    out[0] = (x * pose->cosine) + (y * pose->rise_sine);
    out[1] = (y * pose->rise_cosine) - (x * pose->sine);
}

void game_pose_out(const GamePose *pose, double x, double y, double out[2])
{
    game_pose_skewed(pose, x * pose->scale[0], y * pose->scale[1], out);
}

void game_pose_in(const GamePose *pose, double x, double y, double out[2])
{
    const double area = (pose->cosine * pose->rise_cosine) + (pose->sine * pose->rise_sine);
    const int flat = arith_abs(area) < POSE_AREA_LEAST;
    out[0] = flat ? 0.0 : (((x * pose->rise_cosine) - (y * pose->rise_sine)) / area);
    out[1] = flat ? 0.0 : (((y * pose->cosine) + (x * pose->sine)) / area);
}

void game_pose_corner(const GamePose *pose, unsigned int corner, double out[2])
{
    const int right = (corner == 1u) || (corner == 2u);
    const int low = corner >= 2u;
    double way[2];
    game_pose_out(pose, pose->box[right ? 2 : 0], pose->box[low ? 3 : 1], way);
    out[0] = pose->place[0] + way[0];
    out[1] = pose->place[1] + way[1];
}

int game_pose_lives(const GamePoseCfg *args)
{
    Reddo2dTransform frame;
    return game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame});
}

int game_pose_read(const GamePoseCfg *args)
{
    const Reddo2dWorld *const world = &args->runner->world;
    Reddo2dTransform frame = {0};
    if (!game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame}))
    {
        return 0;
    }
    const Reddo2dPlacement *const placement = &args->runner->play.game.placements[args->index];
    // the instance of a game that plays shows the sprite that the world gives it
    const unsigned int row = game_live_plays(&(GameLiveCfg){.index = args->index})
                                 ? game_live_row(&(GameLiveCfg){.index = args->index})
                                 : REDDO2D_NONE;
    const unsigned int sprite = (row != REDDO2D_NONE) ? world->sprite[row] : world->object_sprite[placement->object];
    GamePose *const pose = args->pose_out;
    *pose = (GamePose){.place = {pose_value(frame.x), pose_value(frame.y)},
                       .scale = {pose_value(frame.xscale), pose_value(frame.yscale)},
                       .angle = pose_value(frame.angle),
                       .shear = pose_value(frame.shear)};
    game_pose_turning(pose);
    pose->middle[0] = pose->place[0];
    pose->middle[1] = pose->place[1];
    if (sprite == REDDO2D_NONE)
    {
        return 1;
    }
    const Reddo2dSprite *const drawn = &world->sprites[sprite];
    pose->boxed = (drawn->right > drawn->left) && (drawn->bottom > drawn->top);
    pose->box[0] = pose_value(drawn->left);
    pose->box[1] = pose_value(drawn->top);
    pose->box[2] = pose_value(drawn->right);
    pose->box[3] = pose_value(drawn->bottom);
    if (pose->boxed && args->center)
    {
        double way[2];
        game_pose_out(pose, (pose->box[0] + pose->box[2]) * 0.5, (pose->box[1] + pose->box[3]) * 0.5, way);
        pose->middle[0] += way[0];
        pose->middle[1] += way[1];
    }
    return 1;
}
