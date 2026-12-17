// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reference_peek.h: the reference peek over the editor, under the line that it opened on. Peek References, Peek
// Definition and Peek Call Hierarchy open it. It goes above the line where the editor's foot cannot fit it.
//
// It has a head with its title and a close control at the right. The title is the chosen file's name and folder, or
// the function that the callers call. The count of the results stands before the control. Under the head, the preview
// holds the lines around the chosen result at the left, with the result's line marked. The list holds the results at
// the right: a row for each file, then a row for each result in it.
//
// Up and Down choose the result before or after, Enter opens the chosen result in the editor, and Escape closes the
// peek. A press on a result's row chooses it, and a press on the chosen row or on the preview opens it. A press on a
// file's row closes or opens its results (reference_peek.c)
#ifndef GUI_WINDOW_REFERENCE_PEEK_H
#define GUI_WINDOW_REFERENCE_PEEK_H
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/icons.h"
#include "../../../includes/window/palette.h"
#include "../../cli/src/code/references.h"
#include "editor.h"
#include "embed_dispatch_layout.h"
#include "pane.h"
typedef struct GuiReferencePeekCfg GuiReferencePeekCfg;
// What the peek holds: the rows of the references table, or one place that the call gives
#define GUI_REFERENCE_PEEK_TABLE 0u
#define GUI_REFERENCE_PEEK_ONE 1u
// What a press on the peek is on: the box off its parts, the close control, the preview, and a row of the list
#define GUI_REFERENCE_PEEK_BOX 0u
#define GUI_REFERENCE_PEEK_CLOSE 1u
#define GUI_REFERENCE_PEEK_PREVIEW 2u
#define GUI_REFERENCE_PEEK_LIST 3u
// What a key or a press did: nothing, a change on the peek, or the chosen result to open
#define GUI_REFERENCE_PEEK_NONE 0
#define GUI_REFERENCE_PEEK_TAKEN 1
#define GUI_REFERENCE_PEEK_OPEN 2
// The sizes in the page's pixels: the head, a row, the padding, the close control's side and its icon's. Then the
// head's text size, and the rows that the preview and the list show. Then the parts of the width out of three that the
// preview takes. Last, the max units of a line that a row shows, with the bytes they can take
#define GUI_REFERENCE_PEEK_HEAD 26
#define GUI_REFERENCE_PEEK_ROW 20
#define GUI_REFERENCE_PEEK_PAD 8
#define GUI_REFERENCE_PEEK_CONTROL 20
#define GUI_REFERENCE_PEEK_ICON 14
#define GUI_REFERENCE_PEEK_TEXT_SIZE 12u
#define GUI_REFERENCE_PEEK_ROWS CLI_REFERENCES_PREVIEW_LINES
#define GUI_REFERENCE_PEEK_PREVIEW_THIRDS 2
// The peek opened on the line `line` of the view `key`, with the results of `from`. The table's result on that line of
// the view's file `path` is the chosen one, else its first result. One place is the file `path` at `position`. The
// title of callers is `name`, NULL for a title of the chosen file. The preview reads the files of the tree `root`.
// Returns 1, or 0 where the table holds no result.
//
// Then the peek closed, and whether it is open
int gui_reference_peek_open(const GuiReferencePeekCfg *args);
void gui_reference_peek_close(const GuiReferencePeekCfg *args);
int gui_reference_peek_shown(const GuiReferencePeekCfg *args);
// The peek drawn for the editor `editor_read` that holds `key`, drawn in `place` at `scale` with the code cell `cell`,
// inside `bounds`. It draws nothing and keeps no box for another key, or where its line is out of the rows drawn. Then
// what a press at x, y is on, into `action_out`, with a list row into `row_out`: 1, or 0 off the box. Last, the box as
// last drawn, empty where none is
void gui_reference_peek_draw(const GuiReferencePeekCfg *args);
int gui_reference_peek_hit(const GuiReferencePeekCfg *args);
GuiRect gui_reference_peek_box(const GuiReferencePeekCfg *args);
// The key `name` while the peek is open on the view `key`, and then the press on `action` and `row`. Each answers
// GUI_REFERENCE_PEEK_NONE where it did nothing, or GUI_REFERENCE_PEEK_OPEN with the chosen result into `open_out`. The
// peek closes as it answers that. Else GUI_REFERENCE_PEEK_TAKEN
int gui_reference_peek_key(const GuiReferencePeekCfg *args);
int gui_reference_peek_press(const GuiReferencePeekCfg *args);
struct GuiReferencePeekCfg
{
    GuiRaster *raster;
    GuiGlyphs *glyphs;
    GuiIcons *icons;
    const GuiPalette *palette;
    const GuiEditor *editor_read;
    GuiRect place;
    GuiRect bounds;
    float cell;
    int scale;
    int x;
    int y;
    unsigned int *action_out;
    unsigned int *row_out;
    unsigned int action;
    unsigned int row;
    const char *key;
    unsigned long long line;
    unsigned int from;
    const char *path;
    CliPosition position;
    const char *name;
    const char *root;
    GuiPaneOpen *open_out;
};
typedef struct
{
    int (*open)(const GuiReferencePeekCfg *args);
    void (*close)(const GuiReferencePeekCfg *args);
    int (*shown)(const GuiReferencePeekCfg *args);
    void (*draw)(const GuiReferencePeekCfg *args);
    int (*hit)(const GuiReferencePeekCfg *args);
    GuiRect (*box)(const GuiReferencePeekCfg *args);
    int (*key)(const GuiReferencePeekCfg *args);
    int (*press)(const GuiReferencePeekCfg *args);
} GuiReferencePeekNs;
EMBED_TABLE_LAYOUT(GuiReferencePeekNs, open, close, shown, draw, hit, box, key, press);
EMBED_TABLE_STORAGE GuiReferencePeekNs gui_reference_peek EMBED_UNUSED = {
    .open = gui_reference_peek_open,
    .close = gui_reference_peek_close,
    .shown = gui_reference_peek_shown,
    .draw = gui_reference_peek_draw,
    .hit = gui_reference_peek_hit,
    .box = gui_reference_peek_box,
    .key = gui_reference_peek_key,
    .press = gui_reference_peek_press,
};
#endif
