// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_inspector.h: the inspector of the game view, inside the game view alone (gameview.c). It draws the sections
// of the selection (ui/r2d/game/game_sections.h). Each section has a head with an arrow, and its rows stand under the
// head. While the light batches or the 2D profiler are open, it draws their rows with no head (gameview_inspector.c)
#ifndef R2D_GAMEVIEW_INSPECTOR_H
#define R2D_GAMEVIEW_INSPECTOR_H
#include "../../../includes/window/work.h"
#include "../game/game_editor.h"

// What a hit of the game view answers on the head of a section, with the place of the section added. It is past each
// row of the inspector, whose number is 1 past its place, and before the rows of the Hierarchy
#define R2D_GAMEVIEW_SECTIONS 0x30000000u

// `pixels` of the page at the scale of the frame
int gameview_scaled(const WorkCfg *args, int pixels);
// the height of a line of the inspector
int gameview_row_height(const WorkCfg *args);
// the `length` bytes of `text` drawn in `color` on the line `line`, from its left, no further than `clip`
void gameview_text_draw(const WorkCfg *args, Rect line, const char *text, unsigned long long length, Color color,
                        Rect clip);
// the same in the bold face
void gameview_bold_draw(const WorkCfg *args, Rect line, const char *text, unsigned long long length, Color color,
                        Rect clip);
// The lines of the inspector drawn in its panel `body`, from the first that shows. The reason that the field refused
// its last text stands at the foot
void gameview_inspector_draw(const WorkCfg *args, Rect body, const R2dGameEditorShown *shown);
// The field of the edit in `value`: its ground, its text and the caret after its last character
void gameview_field_draw(const WorkCfg *args, Rect value, const R2dGameEditorShown *shown);
// The number of the row or of the head under the place of the work in `body` into `index_out`. 1, or 0 for no line
int gameview_inspector_hit(const WorkCfg *args, Rect body, const R2dGameEditorShown *shown);
// The press of the number `index`. A row opens its field. A head opens or closes its section, and each section with it
// where Alt is down
void gameview_inspector_pressed(const WorkCfg *args);
// the wheel moves the lines, from the first line to the last
void gameview_inspector_wheel(const WorkCfg *args, const R2dGameEditorShown *shown);

#endif
