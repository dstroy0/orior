// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_press.h: the press of a button on the main window. It holds what the press took and what the pointer is on. It
// also counts the presses in a row. The press is static state of gui_press.c, one for each program. The caller finds
// what a pixel is on, and does what the press asks (gui_press.c)
#ifndef GUI_PRESS_H
#define GUI_PRESS_H
#include "embed_dispatch_layout.h"

typedef struct GuiPressCfg GuiPressCfg;

// the milliseconds and the pixels within which a press counts with the last one
#define GUI_DOUBLE_CLICK_MS 500ULL
#define GUI_CLICK_ADJACENT 4

// the edges that a press grips: none, the top of the terminal, and the left of the preview
#define GUI_PRESS_GRIP_NONE 0u
#define GUI_PRESS_GRIP_TERMINAL 1u
#define GUI_PRESS_GRIP_PREVIEW 2u

// What a pixel of the main window is on, a CLI_HIT_*, with the level and the place among its rows of what it is on.
// Then the row and the cell it is on in the editor or a terminal's pane, and the pixel itself
typedef struct
{
    unsigned int hit;
    unsigned int level;
    unsigned int index;
    unsigned long long row;
    unsigned long long column;
    int x;
    int y;
} GuiWindowHit;

// What the pointer was last on. Whether a press on the editor's text drags its selection. Then the screen of the
// terminal that a drag began in, one past it, 0 for none, and the edge that a press grips. Then the table column line
// gripped, counted from one, 0 for none: the drag sets the width of the column before it.
//
// Then whether a press on a view of the work holds it: each move goes to it, until the release. Then whether the right
// button holds it, and whether the menu of the right press that the view took is still to come. That menu goes nowhere.
//
// Then the height that the drag of the terminal's top edge last gave it, 0 for none yet.
//
// Last, the presses in a row, the time until which the next one counts with them, and the place of the last one
typedef struct
{
    GuiWindowHit moved;
    int dragging;
    unsigned int terminal_dragged;
    unsigned int grip;
    unsigned int column_drag;
    int work_dragged;
    int work_right;
    int work_menu_skipped;
    unsigned int terminal_height;
    unsigned int clicks;
    unsigned long long double_click_deadline_ms;
    int clicked_x;
    int clicked_y;
} GuiPress;

// What a pixel is on, and whether that is the text of the editor or a screen of the terminal, one past it. Then a
// pixel, an edge, a column, whether the right button holds, and a height
struct GuiPressCfg
{
    const GuiWindowHit *hit;
    int editor;
    unsigned int terminal;
    int x;
    int y;
    unsigned int grip;
    unsigned int column;
    int right;
    unsigned int height;
};

const GuiPress *gui_press_state(void);
// The presses in a row counted at the press at x, y. A press within the time of a double press of the last, and near
// its place, counts up. Each other press counts 1
void gui_press_count(const GuiPressCfg *args);
// the press begun on `hit`: the drag of the editor's text or of the screen `terminal` starts with it
void gui_press_begin(const GuiPressCfg *args);
// the pointer moved onto `hit`
void gui_press_over(const GuiPressCfg *args);
// the edge `grip` gripped, or let go with GUI_PRESS_GRIP_NONE
void gui_press_grip(const GuiPressCfg *args);
// the height `height` that the drag of the terminal's top edge gives: 1 where it differs from the last one
int gui_press_height(const GuiPressCfg *args);
// the table column line `column` gripped, or let go with 0
void gui_press_column(const GuiPressCfg *args);
// The press holds a view of the work until the release. The menu of a press of the right button is then still to come
void gui_press_work_hold(const GuiPressCfg *args);
void gui_press_work_release(void);
// 1 where the menu of a right press that a view took was still to come, and it is then no longer to come
int gui_press_menu_take(void);
// the drag of the editor's text ended, and the drag in the terminal ended
void gui_press_editor_end(void);
void gui_press_terminal_end(void);

typedef struct
{
    const GuiPress *(*state)(void);
    void (*count)(const GuiPressCfg *args);
    void (*begin)(const GuiPressCfg *args);
    void (*over)(const GuiPressCfg *args);
    void (*grip)(const GuiPressCfg *args);
    int (*height)(const GuiPressCfg *args);
    void (*column)(const GuiPressCfg *args);
    void (*work_hold)(const GuiPressCfg *args);
    void (*work_release)(void);
    int (*menu_take)(void);
    void (*editor_end)(void);
    void (*terminal_end)(void);
} GuiPressNs;
EMBED_TABLE_LAYOUT(GuiPressNs, state, count, begin, over, grip, height, column, work_hold, work_release, menu_take,
                   editor_end, terminal_end);
EMBED_TABLE_STORAGE GuiPressNs gui_press EMBED_UNUSED = {
    .state = gui_press_state,
    .count = gui_press_count,
    .begin = gui_press_begin,
    .over = gui_press_over,
    .grip = gui_press_grip,
    .height = gui_press_height,
    .column = gui_press_column,
    .work_hold = gui_press_work_hold,
    .work_release = gui_press_work_release,
    .menu_take = gui_press_menu_take,
    .editor_end = gui_press_editor_end,
    .terminal_end = gui_press_terminal_end,
};

#endif
