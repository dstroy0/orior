// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool_snap.c: the commands of Grid and Snap on the selection (game_tool.h). A push and an align write the
// line of the instance as one step of the undo, through the write of a drag (game_tool_write.c). The others change the
// grid alone (game_snap.h)
#include "game_snap.h"
#include "game_tool.h"
#include "game_tool_group.h"

#include "../../../includes/editor/view.h"

// The instance of `args` pushed on the grid on the axes of `parts`, or turned as the grid. With a group, each top of it
// goes. 1 where the text changed
static int tool_gridded(const GameToolCfg *args, const GameToolPlace *place, int push)
{
    GamePose pose;
    if (game_tool_group_pose(&(GameToolGroupCfg){.tool = args, .pose_out = &pose}))
    {
        return game_tool_group_gridded(&(GameToolGroupCfg){.tool = args, .push = push});
    }
    double way[2] = {0.0, 0.0};
    if (push)
    {
        game_snap_pushed(&(GameSnapCfg){.from = place->place, .way = way, .parts = args->parts});
    }
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    const double value[GAME_TOOL_VALUES] = {
        [GAME_TOOL_X] = place->place[0] + way[0],
        [GAME_TOOL_Y] = place->place[1] + way[1],
        [GAME_TOOL_ANGLE] = snap.value[R2D_SNAP_TURN],
    };
    GameToolCfg line = *args;
    line.value = value;
    line.written = push ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : (1u << GAME_TOOL_ANGLE);
    line.drag = VIEW_DRAG_NONE;
    return game_tool_written(&line);
}

int game_tool_snapped(const GameToolCfg *args)
{
    GameToolPlace place;
    GameToolCfg read = *args;
    read.place_out = &place;
    if (!game_tool_placed(&read))
    {
        return 0;
    }
    const int global = EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u);
    switch (args->command)
    {
    case R2D_SNAP_PUSH:
        return tool_gridded(args, &place, 1);
    case R2D_SNAP_ALIGN:
        return tool_gridded(args, &place, 0);
    case R2D_SNAP_TO_HANDLE:
        game_snap_carried(&(GameSnapCfg){.from = place.middle, .parts = 3u});
        return 1;
    case R2D_SNAP_TO_OBJECT:
        game_snap_carried(&(GameSnapCfg){.from = place.place, .parts = 3u});
        return 1;
    case R2D_SNAP_TURN_TO_HANDLE:
        game_snap_carried(&(GameSnapCfg){.amount = global ? 0.0 : place.angle});
        return 1;
    case R2D_SNAP_TURN_TO_OBJECT:
        game_snap_carried(&(GameSnapCfg){.amount = place.angle});
        return 1;
    default:
        return 0;
    }
}
