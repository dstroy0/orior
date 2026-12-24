// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_tree.h: the Hierarchy of the game view, inside the game view alone (gameview.c). It draws the rows of the
// tree of the game editor (ui/r2d/game/game_editor.h) as the skeleton view draws those of a skeleton. The rows have the
// lines and the arrows of the explorer of tabvla (gameview_tree.c)
#ifndef R2D_GAMEVIEW_TREE_H
#define R2D_GAMEVIEW_TREE_H
#include "../../../includes/window/work.h"
#include "../game/game_editor.h"

// What a hit of the game view answers on a row of the Hierarchy, on its arrow and on its hand. The answer adds the
// place of the row to it. Each is past each row of the inspector, and before the spaces between the panels
#define R2D_GAMEVIEW_TREE_ROWS 0x40000000u
#define R2D_GAMEVIEW_TREE_ARROWS 0x50000000u
#define R2D_GAMEVIEW_TREE_HANDS 0x60000000u
#define R2D_GAMEVIEW_TREE_EYES 0x68000000u

// the width of the column of the eyes and of that of the hands at the left of the rows, in unscaled pixels
#define R2D_GAMEVIEW_TREE_HAND 20

// the rows of the tree drawn in `body`, the room of the Hierarchy. The selection stands on the ground of the
// current row of the explorer. While a rename lasts, the row of the instance shows the field of `shown`
void gameview_tree_draw(const WorkCfg *args, Rect body, const R2dGameEditorShown *shown);
// The number of the row, of the arrow, of the hand or of the eye under the place of the work in `body` into
// `index_out`. 1, or 0 for no row
int gameview_tree_hit(const WorkCfg *args, Rect body);
// The press of the number `index`. An arrow opens or closes its row, with each row under it where Alt is down. A hand
// or an eye goes off or on, with each row under it where Alt is not down. A row becomes the selection of the editor. 1,
// or 0 where the number is none of these
int gameview_tree_pressed(const WorkCfg *args);
// The menu of the place of the work, built as the own rows of the menus. The row under that place becomes the
// selection, and past the rows the selection is the room. 1, or 0 where the place is not in `body`
int gameview_tree_menu(const WorkCfg *args, Rect body);
// The place of the pointer with no press, which shows the hand and the eye of the row under it. Off `body`, the pointer
// shows no hand and no eye
void gameview_tree_pointed(const WorkCfg *args, Rect body);
// The wheel over `body` moves the rows, no further than the last row at the foot. 1, or 0 where the place of the work
// is not in `body`
int gameview_tree_wheel(const WorkCfg *args, Rect body);
// A move of the pointer while a press holds the row of an instance. Past a few pixels, the drag shows where it puts the
// row. 1, or 0 where no press holds a row
int gameview_tree_moved(const WorkCfg *args, Rect body);
// The press let go. A drag puts the row at the place that it shows. 1, or 0 where no press holds a row
int gameview_tree_released(void);
// the rows moved as far as the selection needs to show in `body`
void gameview_tree_followed(const WorkCfg *args, Rect body);

#endif
