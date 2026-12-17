// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_menubar_calls.h: the part of menubar.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef GUI_MENUBAR_CALLS_H
#define GUI_MENUBAR_CALLS_H
#include "../../../includes/gui_menubar/gui_menubar_calls.h"
#include "../system_calls/system_calls.h"
#include "../window/frame.h"
#include "../window/glyphs.h"
#include "../window/palette.h"
#include "embed_dispatch_layout.h"

// the titles that the bar holds at max, and the menus open at once at max, one under another. Then the sizes in
// unscaled pixels:
//
// - a title's padding each side, its margins across and along, and its corner radius.
// - how far the titles start after the bar's left edge: the bar's padding of 16 less the eye's negative margin of 4.4.
// - the room that the eye takes before them while the claim does not hold, its width and the gap of .7rem after it.
// - the room kept at the bar's right for the tree's name.
// - a menu's least width, its padding and its corner radius.
// - an item's padding across, and its padding at its left in a menu with rows on or off. Also where the mark of an item
//   that is on is from its left.
// - an item's height, and the least gap between a label and its keys.
// - a line's height with its margins.
// - how far a menu opens below its title, and how far a menu of items opens beside and above its item.
// - how far a menu keeps from the window's edges, and the keys' size.
// - how far short of the window's height a menu is at its tallest, 3.5rem. Past that, its rows scroll inside it.
// - how far a notch of the wheel, three of its rows, scrolls a menu, as a browser on Windows scrolls a box.
#define GUI_MENUBAR_TITLES 40u
#define GUI_MENU_LEVELS 4u
#define GUI_TITLE_PAD 12
#define GUI_TITLE_MARGIN_X 2
#define GUI_TITLE_MARGIN_Y 2
#define GUI_TITLE_RADIUS 5
#define GUI_MENUBAR_START 12
#define GUI_MENUBAR_LOGO_CAPACITY 40
#define GUI_MENUBAR_NAME_CAPACITY 278
#define GUI_MENU_WIDTH_MIN 208
#define GUI_MENU_PAD 5
#define GUI_MENU_RADIUS 7
#define GUI_ITEM_PAD_X 11
#define GUI_ITEM_CHECKS_PAD_X 28
#define GUI_ITEM_CHECK_X 10
#define GUI_ITEM_HEIGHT 27
#define GUI_ITEM_GAP 26
#define GUI_MENU_LINE_HEIGHT 11
#define GUI_MENU_BELOW 2
#define GUI_MENU_ADJACENT 2
#define GUI_MENU_ABOVE 5
#define GUI_MENU_EDGE 4
#define GUI_KEYS_SIZE 12u
#define GUI_MENU_HEIGHT_SPARE 56
#define GUI_MENU_NOTCH_PIXELS 100
#define GUI_MENU_NOTCH_ROWS 3

#endif
