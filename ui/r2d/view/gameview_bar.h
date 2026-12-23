// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_bar.h: the bar of the Game tab, a row under the tabs of the middle. It has the controls of the Game view of
// the Unity editor. The size of the view and its scale stand at the left. The mode of Play, Mute Audio, Unity
// Shortcuts, Stats and Gizmos stand at the right, each lit while it is on.
//
// The scale is a whole one. At first it is the largest that fits, and it then follows the size of the panel. A press on
// the scale takes the next one, and a press with Shift takes the one before. The wheel over the frame does the same. A
// frame larger than the panel moves with a drag (gameview_bar.c)
#ifndef R2D_GAMEVIEW_BAR_H
#define R2D_GAMEVIEW_BAR_H
#include "../../../includes/window/work.h"
#include "../game/game_editor.h"

typedef struct GameviewBarCfg GameviewBarCfg;

// the height of the bar in unscaled pixels, and the greatest side of a frame that a scale can give, in pixels
#define R2D_GAMEVIEW_BAR 28
#define R2D_GAMEVIEW_BAR_SIDE 4096u

// The controls, from the left. The size of the view takes no press
#define R2D_GAMEVIEW_BAR_SIZE 0u
#define R2D_GAMEVIEW_BAR_SCALE 1u
#define R2D_GAMEVIEW_BAR_PLAY 2u
#define R2D_GAMEVIEW_BAR_MUTE 3u
#define R2D_GAMEVIEW_BAR_SHORTCUTS 4u
#define R2D_GAMEVIEW_BAR_STATS 5u
#define R2D_GAMEVIEW_BAR_GIZMOS 6u
#define R2D_GAMEVIEW_BAR_CONTROLS 7u

// what a hit of the game view answers on a control of the bar, with its place added. It is after the numbers of the
// tabs (gameview.h)
#define R2D_GAMEVIEW_BARS 0x7D000200u

// the room of the frame in the panel `panel` of the middle: the panel without the bar
Rect gameview_bar_room(const GameviewBarCfg *args);
// The rectangle of each of the R2D_GAMEVIEW_BAR_CONTROLS controls into `rects_out`, for the panel `panel` and the
// editor `shown`. A control that has no room is empty
void gameview_bar_laid(const GameviewBarCfg *args);
// the bar drawn, and the Stats over the frame while they are on
void gameview_bar_draw(const GameviewBarCfg *args);
// the control under the place of the work into `index_out`, as R2D_GAMEVIEW_BARS and its place. 1, or 0 for none
int gameview_bar_hit(const GameviewBarCfg *args);
// The press of the work on the control `index` of the bar, or on the frame, which then moves with the pointer. 1 where
// the index is one of the bar, else 0
int gameview_bar_pressed(const GameviewBarCfg *args);
// the frame moved with the pointer while a press on it holds. 1 where one holds, else 0
int gameview_bar_moved(const GameviewBarCfg *args);
// the press on the frame let go
void gameview_bar_released(const GameviewBarCfg *args);
// the wheel of the work over the frame or the bar: the next scale up, or the next one down
void gameview_bar_wheel(const GameviewBarCfg *args);
// the scale that the bar asks of the frame, 0 for the largest that fits
unsigned int gameview_bar_scale(const GameviewBarCfg *args);
// the place of the frame `place`, which stands in the middle of the room, moved as the drags moved it. The frame covers
// the room on each axis where it is larger
Rect gameview_bar_placed(const GameviewBarCfg *args);
// 1 where the handles draw over the Game too, else 0
int gameview_bar_gizmos(const GameviewBarCfg *args);

struct GameviewBarCfg
{
    const WorkCfg *work;
    Rect panel;
    Rect place;
    const R2dGameEditorShown *shown;
    Rect *rects_out;
};

typedef struct
{
    Rect (*room)(const GameviewBarCfg *args);
    void (*laid)(const GameviewBarCfg *args);
    void (*draw)(const GameviewBarCfg *args);
    int (*hit)(const GameviewBarCfg *args);
    int (*pressed)(const GameviewBarCfg *args);
    int (*moved)(const GameviewBarCfg *args);
    void (*released)(const GameviewBarCfg *args);
    void (*wheel)(const GameviewBarCfg *args);
    unsigned int (*scale)(const GameviewBarCfg *args);
    Rect (*placed)(const GameviewBarCfg *args);
    int (*gizmos)(const GameviewBarCfg *args);
} GameviewBarNs;
EMBED_TABLE_LAYOUT(GameviewBarNs, room, laid, draw, hit, pressed, moved, released, wheel, scale, placed, gizmos);
EMBED_TABLE_STORAGE GameviewBarNs gameview_bar EMBED_UNUSED = {
    .room = gameview_bar_room,
    .laid = gameview_bar_laid,
    .draw = gameview_bar_draw,
    .hit = gameview_bar_hit,
    .pressed = gameview_bar_pressed,
    .moved = gameview_bar_moved,
    .released = gameview_bar_released,
    .wheel = gameview_bar_wheel,
    .scale = gameview_bar_scale,
    .placed = gameview_bar_placed,
    .gizmos = gameview_bar_gizmos,
};

#endif
