// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part_tool.c: the tools of the Scene, their snaps and their handles
#include "game_part.h"

int game_align_offered(const GamePart *part, const GameAlignCfg *args)
{
    if ((args->runner == NULL) || (args->index >= args->runner->play.game.count.placements))
    {
        return 0;
    }
    GameAlignCenter center;
    const GameFrames frames = game_frames_view(part);
    return (game_align_command(args->name) != GAME_ALIGN_CENTER) ||
           (!game_live_plays(part, &(GameLiveCfg){.runner = NULL}) && game_align_centered(args, &frames, &center));
}

void game_snap_kept(const GamePart *part)
{
    const double *const value = part->owns->snap->snap.value;
    const int custom = (arith_abs(value[R2D_SNAP_PLACE_X]) > 0.0) || (arith_abs(value[R2D_SNAP_PLACE_Y]) > 0.0) ||
                       (arith_abs(value[R2D_SNAP_TURN]) > 0.0);
    if (custom)
    {
        part->owns->snap->custom[0] = value[R2D_SNAP_PLACE_X];
        part->owns->snap->custom[1] = value[R2D_SNAP_PLACE_Y];
        part->owns->snap->custom[2] = value[R2D_SNAP_TURN];
        part->owns->snap->snap.custom = 1;
    }
}

void game_snap_cleared(const GamePart *part, const GameSnapCfg *args)
{
    (void)args;
    part->owns->snap->begun = 0;
    game_snap_world(part, args);
    part->owns->snap->snap.custom = 0;
}

void game_snap_begun(const GamePart *part, const GameSnapCfg *args)
{
    if (part->owns->snap->begun)
    {
        return;
    }
    part->owns->snap->begun = 1;
    const Reddo2dPlay *const play = &args->runner->play;
    const int mapped = (play->game.count.maps != 0u) && (play->maps[0].tile_width != 0u);
    part->owns->snap->snap.value[R2D_SNAP_GRID_X] = mapped ? (double)play->maps[0].tile_width : R2D_SNAP_GRID;
    part->owns->snap->snap.value[R2D_SNAP_GRID_Y] = mapped ? (double)play->maps[0].tile_height : R2D_SNAP_GRID;
    part->owns->snap->snap.value[R2D_SNAP_STEP_X] = part->owns->snap->snap.value[R2D_SNAP_GRID_X] / 2.0;
    part->owns->snap->snap.value[R2D_SNAP_STEP_Y] = part->owns->snap->snap.value[R2D_SNAP_GRID_Y] / 2.0;
}

void game_snap_carried(const GamePart *part, const GameSnapCfg *args)
{
    if (args->parts != 0u)
    {
        part->owns->snap->snap.value[R2D_SNAP_PLACE_X] = args->from[0];
        part->owns->snap->snap.value[R2D_SNAP_PLACE_Y] = args->from[1];
    }
    else
    {
        part->owns->snap->snap.value[R2D_SNAP_TURN] = args->amount;
    }
    game_snap_kept(part);
}

void game_snap_world(const GamePart *part, const GameSnapCfg *args)
{
    (void)args;
    part->owns->snap->snap.value[R2D_SNAP_PLACE_X] = 0.0;
    part->owns->snap->snap.value[R2D_SNAP_PLACE_Y] = 0.0;
    part->owns->snap->snap.value[R2D_SNAP_TURN] = 0.0;
}

void game_snap_custom(const GamePart *part, const GameSnapCfg *args)
{
    (void)args;
    if (part->owns->snap->snap.custom)
    {
        part->owns->snap->snap.value[R2D_SNAP_PLACE_X] = part->owns->snap->custom[0];
        part->owns->snap->snap.value[R2D_SNAP_PLACE_Y] = part->owns->snap->custom[1];
        part->owns->snap->snap.value[R2D_SNAP_TURN] = part->owns->snap->custom[2];
    }
}

double game_tool_pointer(const GamePart *part, int x, int y)
{
    return arith_atan2((double)part->state->tool->at[1] - y, (double)x - part->state->tool->at[0]) * GAME_POSE_DEGREES;
}

unsigned int game_tool_spun(const GamePart *part, const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &part->owns->tool->start;
    const double pointer = game_tool_pointer(part, args->x, args->y);
    part->owns->tool->turned += game_tool_angle(pointer - part->owns->tool->pointer);
    part->owns->tool->pointer = pointer;
    const double turned_by = game_snap_turn(
        &(GameSnapCfg){.snap = &part->owns->snap->snap, .amount = part->owns->tool->turned, .stepped = args->stepped});
    const double angle = arith_round(game_tool_angle(start->angle + turned_by) * 100.0) / 100.0;
    value[GAME_TOOL_ANGLE] = angle;
    const double turn = (angle - start->angle) / GAME_POSE_DEGREES;
    const GamePose turned = {.cosine = arith_cos(turn), .sine = arith_sin(turn)};
    double way[2];
    game_pose_turned(&turned, start->place[0] - start->middle[0], start->place[1] - start->middle[1], way);
    value[GAME_TOOL_X] = start->middle[0] + way[0];
    value[GAME_TOOL_Y] = start->middle[1] + way[1];
    const unsigned int places = part->owns->tool->center ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : 0u;
    return places | (1u << GAME_TOOL_ANGLE);
}

void game_tool_released(const GamePart *part, const GameToolCfg *args)
{
    (void)args;
    part->owns->tool->grip = R2D_SCENE_GRIP_NONE;
}
