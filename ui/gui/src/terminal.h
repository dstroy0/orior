// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// terminal.h: the terminal's panel at the work's foot under both views, as the terminal's tabs are. It has its top
// line, and its side_menu of tabs. Each tab has its number and folder, and a × that ends it. The displayed tab is on
// the ground with the signal under it, and an ended shell's tab is quieter. Then New Terminal and Split, with Split in
// the signal while the panel has a split.
//
// Under the side_menu are the displayed panes, one or two side by side with a line between. While there are two, the
// one that the keys go to has a mark at its top. Each has its view's rows of its text, with the selection under them.
// The xterm's rows go over the text's from the line they start on, each cell in its colors and weight. The cursor is
// solid where the panel takes the keys, and an outline where it does not (terminal.c)
#ifndef GUI_WINDOW_TERMINAL_H
#define GUI_WINDOW_TERMINAL_H
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/develop/terminal/terminal_tabs.h"
#include "../../../includes/window/frame.h"
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/palette.h"
#include "embed_dispatch_layout.h"
#include "gui_hits.h"
#include "thread.h"

typedef struct GuiTerminalCfg GuiTerminalCfg;

// Sizes in the page's pixels. First the side_menu's padding at its top and its left, and the gap between its items.
// Then a tab's height, its padding at the left and the right, the gap before its ×, and the ×'s own padding. Then a
// tool's width and height and its icon's side, a tab's corner, and the line under the tab on display. Then the views'
// padding at the top, the sides and the foot, the text's size, and a row's height, 13px at 1.3. Last, the tabs' text
// size, and the line that marks the screen the keys go to
#define GUI_TERMINAL_STRIP_PAD_TOP 2
#define GUI_TERMINAL_STRIP_PAD_LEFT 6
#define GUI_TERMINAL_STRIP_GAP 2
#define GUI_TERMINAL_TAB_HEIGHT 20
#define GUI_TERMINAL_TAB_PAD_LEFT 9
#define GUI_TERMINAL_TAB_PAD_RIGHT 4
#define GUI_TERMINAL_TAB_GAP 6
#define GUI_TERMINAL_CLOSE_PAD 3
#define GUI_TERMINAL_TOOL_WIDTH 24
#define GUI_TERMINAL_TOOL_HEIGHT 22
#define GUI_TERMINAL_ICON 14
#define GUI_TERMINAL_RADIUS 6
#define GUI_TERMINAL_DISPLAYED_LINE 2
#define GUI_TERMINAL_PAD_TOP 3
#define GUI_TERMINAL_PAD_SIDE 10
#define GUI_TERMINAL_PAD_BOTTOM 6
#define GUI_TERMINAL_TEXT_SIZE 13u
#define GUI_TERMINAL_ROW 17
#define GUI_TERMINAL_TAB_SIZE 12u
#define GUI_TERMINAL_CHOSEN_LINE 2

// The terminal as the window last read it of the terminal's tabs: the panel, and its two panes. The one on display
// comes first, then the one beside it. Then each pane's frame of its tab's text, read for the window's call alone,
// EMBED_NULL for none.
// Last, whether each pane's view keeps a frame to read
typedef struct
{
    TerminalPanel panel;
    TerminalView view[2];
    const ViewFrame *frame[2];
    int framed[2];
} GuiTerminal;

// the terminal of the program, which terminal.c holds
const GuiTerminal *gui_terminal_state(void);
// the terminal taken from `terminal_read`, its frames too
void gui_terminal_set(const GuiTerminalCfg *args);
// the frame of the pane `view` set to `text_frame`, EMBED_NULL for none
void gui_terminal_frame_set(const GuiTerminalCfg *args);
// The columns and rows the pane `view` shows, 0 the one on display and 1 the one beside it, into `columns` and `rows`.
// There are two of each at the least. Returns 1, or 0 where the panel is not open or the view not on display
int gui_terminal_size(const GuiTerminalCfg *args);
// What the pixel at x, y is on in the panel. GUI_HIT_TERMINAL comes with the pane into `index`, and the row and the
// column whose left edge the pixel is nearest into `row` and `column`. GUI_HIT_TERMINAL_TAB or
// GUI_HIT_TERMINAL_TAB_CLOSE comes with the tab. Then GUI_HIT_TERMINAL_NEW or GUI_HIT_TERMINAL_SPLIT, and
// GUI_HIT_TERMINAL_PANEL on none of these. WINDOW_HIT_NONE is outside the panel, or where it is not open
unsigned int gui_terminal_hit(const GuiTerminalCfg *args);
// The row and the column of the pane `view` the pixel at x, y is nearest, into `row` and `column`. A pixel outside the
// pane takes the nearest of its rows and columns. Returns 1, or 0 where the pane is not on display
int gui_terminal_cell_at(const GuiTerminalCfg *args);
// the panel drawn in the frame's terminal, and nothing while it is not open
void gui_terminal_draw(const GuiTerminalCfg *args);
struct GuiTerminalCfg
{
    const GuiTerminal *terminal_read;
    const ViewFrame *text_frame;
    const WindowFrame *frame;
    Raster *raster;
    const Palette *palette;
    unsigned int view;
    unsigned int *columns;
    unsigned int *rows;
    int x;
    int y;
    unsigned int *index;
    unsigned long long *row;
    unsigned long long *column;
};

typedef struct
{
    const GuiTerminal *(*state)(void);
    void (*set)(const GuiTerminalCfg *args);
    void (*frame_set)(const GuiTerminalCfg *args);
    int (*size)(const GuiTerminalCfg *args);
    unsigned int (*hit)(const GuiTerminalCfg *args);
    int (*cell_at)(const GuiTerminalCfg *args);
    void (*draw)(const GuiTerminalCfg *args);
} GuiTerminalNs;
EMBED_TABLE_LAYOUT(GuiTerminalNs, state, set, frame_set, size, hit, cell_at, draw);
EMBED_TABLE_STORAGE GuiTerminalNs gui_terminal EMBED_UNUSED = {
    .state = gui_terminal_state,
    .set = gui_terminal_set,
    .frame_set = gui_terminal_frame_set,
    .size = gui_terminal_size,
    .hit = gui_terminal_hit,
    .cell_at = gui_terminal_cell_at,
    .draw = gui_terminal_draw,
};

#endif
