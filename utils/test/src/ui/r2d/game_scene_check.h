// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_scene_check.h: what the checks of the pointer in the Scene share, on the game of game_picks_check.h. The check
// gives the places of the pointer in pixels of the room
#ifndef GAME_SCENE_CHECK_H
#define GAME_SCENE_CHECK_H
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_scene.h"
#include "game_picks_check.h"

// a place of the room in its pixels
typedef struct
{
    int x;
    int y;
} RoomPlace;

// the places of the six instances, in the order of their lines
static const RoomPlace s_places[INSTANCES] = {{8, 12}, {24, 12}, {26, 12}, {28, 12}, {16, 4}, {16, 20}};

// the place of the frame in the window
static inline Rect frame_laid(void)
{
    R2dGameEditorShown shown;
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    return gameview_laid(&work, &shown);
}

// the place `place` of the room in the window, by the handles of two instances on each axis
static inline RoomPlace window_place(RoomPlace place)
{
    const Rect frame = frame_laid();
    R2dGameEditorHandle one = {0};
    R2dGameEditorHandle two = {0};
    R2dGameEditorHandle three = {0};
    R2dGameEditorHandle lamp = {0};
    (void)EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = ONE, .handle_out = &one);
    (void)EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = TWO, .handle_out = &two);
    (void)EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = THREE, .handle_out = &three);
    (void)EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = LAMP, .handle_out = &lamp);
    return (RoomPlace){frame.x + one.x + (((place.x - 8) * (two.x - one.x)) / 16),
                       frame.y + three.y + (((place.y - 4) * (lamp.y - three.y)) / 16)};
}

// the event of the pointer at the place `at` of the room, with the keys `mods` down
static inline WorkCfg scene_event(RoomPlace at, unsigned int mods)
{
    const RoomPlace place = window_place(at);
    WorkCfg event = {.work_read = &s_check.work,
                     .work = &s_check.work,
                     .frame = &s_check.frame,
                     .x = place.x,
                     .y = place.y,
                     .mods = mods};
    event.index = window_work.hit(&event);
    return event;
}

// a press at the place `at` of the room with no release
static inline void scene_pressed(RoomPlace at, unsigned int mods)
{
    const WorkCfg event = scene_event(at, mods);
    cli_check(event.index == 0u, "the frame of the Scene takes the press");
    (void)window_work.press(&event);
}

// the pointer moved to the place `at` of the room
static inline void scene_moved(RoomPlace at)
{
    const WorkCfg event = scene_event(at, 0u);
    (void)window_work.moved(&event);
}

// the release
static inline void scene_released(void)
{
    const WorkCfg event = scene_event((RoomPlace){1, 1}, 0u);
    window_work.released(&event);
}

// the tool `tool` made the tool of the Scene
static inline void tool_used(unsigned int tool)
{
    EMBED_CALL(r2d_scene_tool.used, R2dSceneToolCfg, .tool = tool);
}

#endif
