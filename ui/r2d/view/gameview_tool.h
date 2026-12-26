// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_tool.h: the overlays Tools and Tool Settings of the Scene, and the gizmo of the tool, as in the Scene view
// of the Unity editor.
//
// The column at the top left has a button for each tool: View, Move, Rotate, Scale, Rect and Transform. The tool of the
// Scene is lit. At the right of the column stand Pivot or Center, and Local or Global, and a press on one of them turns
// it round. The keys Q, W, E, R, T and Y are the tools in their order. The model of the tools is in
// ui/r2d/game/game_editor.h (gameview_tool.c)
#ifndef R2D_GAMEVIEW_TOOL_H
#define R2D_GAMEVIEW_TOOL_H
#include "../../../includes/window/work.h"
#include "../game/game_editor.h"
#include "../game/game_scene.h"

typedef struct GameviewToolCfg GameviewToolCfg;

// the controls of the two overlays: the tools in their order, then the place and the axes of the gizmo
#define R2D_GAMEVIEW_TOOL_PLACE R2D_SCENE_TOOLS
#define R2D_GAMEVIEW_TOOL_AXES (R2D_SCENE_TOOLS + 1u)
#define R2D_GAMEVIEW_TOOL_CONTROLS (R2D_SCENE_TOOLS + 2u)

// what a hit answers on a control, with its place added
#define R2D_GAMEVIEW_TOOLS 0x7D000300u

// the side of a button and of its icon, and the length of an axis of a gizmo, in unscaled pixels
#define R2D_GAMEVIEW_TOOL_BUTTON 26
#define R2D_GAMEVIEW_TOOL_ICON 16
#define R2D_GAMEVIEW_TOOL_AXIS 80

// the length of an axis of a gizmo in the pixels of the window
int gameview_tool_size(const GameviewToolCfg *args);
// The rectangles of the controls in the body `panel` of the Scene into `rects_out`, which holds
// R2D_GAMEVIEW_TOOL_CONTROLS. A control that does not fit has no width
void gameview_tool_laid(const GameviewToolCfg *args);
// the gizmo of the tool over the frame at `place`, and nothing where the selection has no instance
void gameview_tool_gizmo(const GameviewToolCfg *args);
// the two overlays over the body `panel` of the Scene
void gameview_tool_draw(const GameviewToolCfg *args);
// 1 where the place of the work is on a control, with its number into the index of the work
int gameview_tool_hit(const GameviewToolCfg *args);
// a press on the control whose number is the index of the work. 1, or 0 for each other number
int gameview_tool_pressed(const GameviewToolCfg *args);

struct GameviewToolCfg
{
    const WorkCfg *work;
    Rect panel;
    Rect place;
    Rect *rects_out;
};

typedef struct
{
    int (*size)(const GameviewToolCfg *args);
    void (*laid)(const GameviewToolCfg *args);
    void (*gizmo)(const GameviewToolCfg *args);
    void (*draw)(const GameviewToolCfg *args);
    int (*hit)(const GameviewToolCfg *args);
    int (*pressed)(const GameviewToolCfg *args);
} GameviewToolNs;
EMBED_TABLE_LAYOUT(GameviewToolNs, size, laid, gizmo, draw, hit, pressed);
EMBED_TABLE_STORAGE GameviewToolNs gameview_tool EMBED_UNUSED = {
    .size = gameview_tool_size,
    .laid = gameview_tool_laid,
    .gizmo = gameview_tool_gizmo,
    .draw = gameview_tool_draw,
    .hit = gameview_tool_hit,
    .pressed = gameview_tool_pressed,
};

#endif
