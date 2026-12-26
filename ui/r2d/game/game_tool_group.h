// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool_group.h: the tools of the Scene on a selection of more than one instance, inside the game editor alone
#ifndef R2D_GAME_TOOL_GROUP_H
#define R2D_GAME_TOOL_GROUP_H
#include "game_editor.h"
#include "game_pose.h"
#include "game_scene.h"

// The tools of the Scene on a selection of more than one instance (game_editor.h, game_editor.h), as
// the Unity editor has them. One gizmo stands for the group of the tops. An instance below a top moves with it, and an
// instance whose hand is off takes no part.
//
// With Pivot the gizmo is at the active instance, and a turn or a scale goes round the place of each top. With Center
// it is at the middle of the box round the group, and each top goes round that middle. The box of Rect is round the
// whole group, and an edge of it scales the group with both (game_editor.c)

typedef struct GameToolGroupCfg GameToolGroupCfg;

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
