// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_snap.h: the overlay Grid and Snap of the Scene, its panel and the lines of the grid, as in the Unity editor.
//
// The overlay stands at the right of Tool Settings. It has the switch and the size of the grid, and the button of the
// panel. Then come the switches of the snap to the grid and of the increments, with a size after each increment.
//
// The panel stands under its button, with a row for each setting. A press on a number opens it as a field. Enter takes
// the field, and Escape leaves the number as it is. The model is in ui/r2d/game/game_editor.h (gameview_snap.c)
#ifndef R2D_GAMEVIEW_SNAP_H
#define R2D_GAMEVIEW_SNAP_H
#include "../../../includes/window/work.h"
#include "../game/game_editor.h"

typedef struct GameviewSnapCfg GameviewSnapCfg;

// the controls of the overlay, then those of the panel, in the order of the table of gameview_snap.c
#define R2D_GAMEVIEW_SNAP_BAR 10u
#define R2D_GAMEVIEW_SNAP_CONTROLS 25u

// the places of some of them in that table
#define R2D_GAMEVIEW_SNAP_SHOWN 0u
#define R2D_GAMEVIEW_SNAP_SIZE 1u
#define R2D_GAMEVIEW_SNAP_OPEN 2u
#define R2D_GAMEVIEW_SNAP_GRIDDED 3u
#define R2D_GAMEVIEW_SNAP_STEPPED 4u
#define R2D_GAMEVIEW_SNAP_STEP 5u
#define R2D_GAMEVIEW_SNAP_SIZE_Y 13u
#define R2D_GAMEVIEW_SNAP_PLACE_X 16u
#define R2D_GAMEVIEW_SNAP_ALIGN_X 19u
#define R2D_GAMEVIEW_SNAP_COPY 22u

// what a hit answers on a control, with its place added, and on the ground of the panel
#define R2D_GAMEVIEW_SNAPS 0x7D000400u
#define R2D_GAMEVIEW_SNAP_PANEL 0x7D000480u

// The rectangles of the controls in the body `panel` of the Scene into `rects_out`, which holds
// R2D_GAMEVIEW_SNAP_CONTROLS. A control that does not fit has no width, as has each one of a panel that is not open
void gameview_snap_laid(const GameviewSnapCfg *args);
// the lines of the grid over the frame at `place`, no further than the Scene
void gameview_snap_lines(const GameviewSnapCfg *args);
// the overlay and the panel over the body `panel` of the Scene
void gameview_snap_draw(const GameviewSnapCfg *args);
// 1 where the place of the work is on the overlay or on the panel, with its number into the index of the work
int gameview_snap_hit(const GameviewSnapCfg *args);
// A press on the control whose number is the index of the work. It ends an open field with no change. 1, or 0 for each
// other number
int gameview_snap_pressed(const GameviewSnapCfg *args);
// the key `name` for the open field. 1, or 0 where no field is open
int gameview_snap_keyed(const GameviewSnapCfg *args);
// the text of the work put after the text of the open field. 1, or 0 where no field is open
int gameview_snap_typed(const GameviewSnapCfg *args);

struct GameviewSnapCfg
{
    const WorkCfg *work;
    Rect panel;
    Rect place;
    const char *name;
    Rect *rects_out;
};

typedef struct
{
    void (*laid)(const GameviewSnapCfg *args);
    void (*lines)(const GameviewSnapCfg *args);
    void (*draw)(const GameviewSnapCfg *args);
    int (*hit)(const GameviewSnapCfg *args);
    int (*pressed)(const GameviewSnapCfg *args);
    int (*keyed)(const GameviewSnapCfg *args);
    int (*typed)(const GameviewSnapCfg *args);
} GameviewSnapNs;
EMBED_TABLE_LAYOUT(GameviewSnapNs, laid, lines, draw, hit, pressed, keyed, typed);
EMBED_TABLE_STORAGE GameviewSnapNs gameview_snap EMBED_UNUSED = {
    .laid = gameview_snap_laid,
    .lines = gameview_snap_lines,
    .draw = gameview_snap_draw,
    .hit = gameview_snap_hit,
    .pressed = gameview_snap_pressed,
    .keyed = gameview_snap_keyed,
    .typed = gameview_snap_typed,
};

#endif
