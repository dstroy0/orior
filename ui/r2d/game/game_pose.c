// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_pose.c: the calls of game_pose.h, with the steps that only they take
#include "game_pose.h"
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

// the least area of two axes of the length 1 that go along two ways
#define POSE_AREA_LEAST 1.0e-9

// a value of the game in 16.16 as a double
double game_pose_value(long long value)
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
