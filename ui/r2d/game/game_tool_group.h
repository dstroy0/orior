// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool_group.h: the tools of the Scene on a selection of more than one instance (game_tool.h, game_picks.h), as
// the Unity editor has them. One gizmo stands for the group of the tops. An instance below a top moves with it, and an
// instance whose hand is off takes no part.
//
// With Pivot the gizmo is at the active instance, and a turn or a scale goes round the place of each top. With Center
// it is at the middle of the box round the group, and each top goes round that middle. The box of Rect is round the
// whole group, and an edge of it scales the group with both (game_tool.c)
#ifndef R2D_GAME_TOOL_GROUP_H
#define R2D_GAME_TOOL_GROUP_H
#include "game_pose.h"
#include "game_tool.h"

typedef struct GameToolGroupCfg GameToolGroupCfg;

// The pose of the gizmo of the group into `pose_out`, where the instance `index` of `tool` is the active one. Its
// scales are 1, and it has no skew. Its turn is that of the active instance, or 0 for the box of Rect with Global. 1,
// or 0 where the selection has no group: the instance then has the gizmo of its own
int game_tool_group_pose(const GameToolGroupCfg *args);
// The group moved by one way, and the middle of its gizmo goes to the place `value` of the room. With `turned`, each
// top gets the turn 0 too. 1 where the text or the world changed. 0 where the selection has no group
int game_tool_group_sent(const GameToolGroupCfg *args);
// Each top pushed to the grid on the axes of `parts` of `tool`, or with `push` of 0 turned as the grid. 1 where the
// text or the world changed
int game_tool_group_gridded(const GameToolGroupCfg *args);

struct GameToolGroupCfg
{
    const GameToolCfg *tool;
    GamePose *pose_out;
    const GamePose *start;
    const double *value;
    int round;
    int push;
    int turned;
};

#endif
