// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_options.h: the overlay View Options of the Scene and the panel of its gizmos, as in the Unity editor.
//
// The overlay stands at the top right of the Scene. It has the light of the Scene, and the switch of the eyes with the
// count of the rows that they hide. Then come the gizmos with the button of their panel. It goes one line down where
// Grid and Snap leaves no room for it.
//
// The panel has a row for each kind of gizmo. While an isolation of the selection runs, a button that ends it stands at
// the top of the Scene. The model is in ui/r2d/game/game_options.h (gameview_options.c)
#ifndef R2D_GAMEVIEW_OPTIONS_H
#define R2D_GAMEVIEW_OPTIONS_H
#include "../../../includes/window/work.h"
#include "../game/game_options.h"

typedef struct GameviewOptionsCfg GameviewOptionsCfg;

// The controls: the light, the eyes, the gizmos and the button of the panel. Then the rows of the panel in the order of
// the kinds of game_options.h, and the end of an isolation
#define R2D_GAMEVIEW_OPTIONS_LIT 0u
#define R2D_GAMEVIEW_OPTIONS_EYES 1u
#define R2D_GAMEVIEW_OPTIONS_GIZMOS 2u
#define R2D_GAMEVIEW_OPTIONS_OPEN 3u
#define R2D_GAMEVIEW_OPTIONS_KINDS 4u
#define R2D_GAMEVIEW_OPTIONS_EXIT 12u
#define R2D_GAMEVIEW_OPTIONS_CONTROLS 13u

// what a hit answers on a control, with its place added
#define R2D_GAMEVIEW_OPTIONS 0x7D000500u

// The rectangles of the controls in the body `panel` of the Scene into `rects_out`, which holds
// R2D_GAMEVIEW_OPTIONS_CONTROLS. A control that does not show has no width
void gameview_options_laid(const GameviewOptionsCfg *args);
// the overlay, the panel and the end of an isolation over the body `panel` of the Scene
void gameview_options_draw(const GameviewOptionsCfg *args);
// 1 where the place of the work is on a control, with its number into the index of the work
int gameview_options_hit(const GameviewOptionsCfg *args);
// A press on the control whose number is the index of the work. 1, or 0 for each other number
int gameview_options_pressed(const GameviewOptionsCfg *args);

struct GameviewOptionsCfg
{
    const WorkCfg *work;
    Rect panel;
    Rect *rects_out;
};

typedef struct
{
    void (*laid)(const GameviewOptionsCfg *args);
    void (*draw)(const GameviewOptionsCfg *args);
    int (*hit)(const GameviewOptionsCfg *args);
    int (*pressed)(const GameviewOptionsCfg *args);
} GameviewOptionsNs;
EMBED_TABLE_LAYOUT(GameviewOptionsNs, laid, draw, hit, pressed);
EMBED_TABLE_STORAGE GameviewOptionsNs gameview_options EMBED_UNUSED = {
    .laid = gameview_options_laid,
    .draw = gameview_options_draw,
    .hit = gameview_options_hit,
    .pressed = gameview_options_pressed,
};

#endif
