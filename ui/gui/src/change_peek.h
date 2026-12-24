// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// change_peek.h: the change peek over the editor, under the lines of the change that it shows. It goes above them where
// the editor's foot cannot fit it. It has a head with the sentence `Change i of n` and its controls from the right:
// revert, the change before, the change after, and close. Under the head is a row for each line of the change, in the
// code face. The last commit's lines come first, with a minus sign in the first mark's color. Then come the
// lines now, with a plus sign in the second's.
//
// The CLI holds the change that the peek shows (editor/change_shown.h). The box and the controls are where the part
// last drew them, which a press reads (change_peek.c)
#ifndef GUI_WINDOW_CHANGE_PEEK_H
#define GUI_WINDOW_CHANGE_PEEK_H
#include "../../../includes/editor/document.h"
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/icons.h"
#include "../../../includes/window/palette.h"
#include "editor.h"
#include "embed_dispatch_layout.h"
typedef struct GuiChangePeekCfg GuiChangePeekCfg;
// What a press on the peek is on: the box off its controls, revert, the change before, the change after, and close.
// Then how many controls are in the head
#define GUI_CHANGE_PEEK_BOX 0u
#define GUI_CHANGE_PEEK_REVERT 1u
#define GUI_CHANGE_PEEK_PREVIOUS 2u
#define GUI_CHANGE_PEEK_NEXT 3u
#define GUI_CHANGE_PEEK_CLOSE 4u
#define GUI_CHANGE_PEEK_CONTROLS 4u
// The sizes in the page's pixels: the head, a line's row, the padding, a control's side and its icon's. Then the
// head's text size, and the max rows the box shows. Then the max units of a line a row shows, with the bytes they can
// take. Last, the milliseconds a change on display stops a scroll
#define GUI_CHANGE_PEEK_HEAD 26
#define GUI_CHANGE_PEEK_ROW 20
#define GUI_CHANGE_PEEK_PAD 8
#define GUI_CHANGE_PEEK_CONTROL 20
#define GUI_CHANGE_PEEK_ICON 14
#define GUI_CHANGE_PEEK_TEXT_SIZE 12u
#define GUI_CHANGE_PEEK_ROWS 12u
#define GUI_CHANGE_PEEK_LINE_UNITS 256ULL
#define GUI_CHANGE_PEEK_LINE_BYTES 769u
#define GUI_CHANGE_PEEK_SETTLE_MS 300ULL
// The peek drawn for the editor `editor_read` drawn in `place` at `scale` with the code cell `cell`, inside `bounds`.
// It draws nothing and keeps no box where no change is on display, or its line is out of the rows drawn. Then what a
// press at x, y is on, into `action_out`: 1, or 0 off the box. Last, the box as last drawn, empty where none is
void gui_change_peek_draw(const GuiChangePeekCfg *args);
int gui_change_peek_hit(const GuiChangePeekCfg *args);
Rect gui_change_peek_box(const GuiChangePeekCfg *args);
// The key `name` while a change is on display, and Escape closes it: 1 where taken. Then whether a scroll moves the
// view: 1 where no change is on display, or GUI_CHANGE_PEEK_SETTLE_MS passed since it came on display
int gui_change_peek_key(const GuiChangePeekCfg *args);
int gui_change_peek_settled(const GuiChangePeekCfg *args);
struct GuiChangePeekCfg
{
    Raster *raster;
    Glyphs *glyphs;
    Icons *icons;
    const Palette *palette;
    const GuiEditor *editor_read;
    Rect place;
    Rect bounds;
    float cell;
    int scale;
    int x;
    int y;
    unsigned int *action_out;
    const char *name;
};
typedef struct
{
    void (*draw)(const GuiChangePeekCfg *args);
    int (*hit)(const GuiChangePeekCfg *args);
    Rect (*box)(const GuiChangePeekCfg *args);
    int (*key)(const GuiChangePeekCfg *args);
    int (*settled)(const GuiChangePeekCfg *args);
} GuiChangePeekNs;
EMBED_TABLE_LAYOUT(GuiChangePeekNs, draw, hit, box, key, settled);
EMBED_TABLE_STORAGE GuiChangePeekNs gui_change_peek EMBED_UNUSED = {
    .draw = gui_change_peek_draw,
    .hit = gui_change_peek_hit,
    .box = gui_change_peek_box,
    .key = gui_change_peek_key,
    .settled = gui_change_peek_settled,
};
#endif
