// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rename.h: Rename Symbol's box over the name at the cursor. The box selects the name in it as it opens, and typed text
// goes over the selection and after it. Backspace erases, Enter accepts the new name, and Escape closes the box. Every
// key and all text go to the box first while it is open, and a press off it closes it (rename.c)
#ifndef GUI_WINDOW_RENAME_H
#define GUI_WINDOW_RENAME_H
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/palette.h"
#include "embed_dispatch_layout.h"
typedef struct GuiRenameCfg GuiRenameCfg;

// the sizes in the page's pixels: the box's padding across and down, its least width, the caret's width and the text
// size
#define GUI_RENAME_PAD_X 6
#define GUI_RENAME_PAD_Y 3
#define GUI_RENAME_MIN_WIDTH 120
#define GUI_RENAME_CARET 2
#define GUI_RENAME_SIZE 13u
// what a key comes to: not the box's, taken, taken and the box closes, and taken with the new name accepted
#define GUI_RENAME_PASSED 0u
#define GUI_RENAME_TAKEN 1u
#define GUI_RENAME_CLOSES 2u
#define GUI_RENAME_ACCEPTS 3u
// the boxes: Rename Symbol's, the remote address's and the words that a command takes. Then their count
#define GUI_RENAME_SYMBOL 0u
#define GUI_RENAME_REMOTE 1u
#define GUI_RENAME_WORDS 2u
#define GUI_RENAME_BOXES 3u

// The box, static state of rename.c for each box number above. First, whether it is open. Then whether its text is
// whole as the selection, as it is until the first edit. Also the name's span in the view, its line and its units, and
// the text with its bytes. Then the box as the call drew it last. Last, the label over the text and the example that
// shows in the empty field, each empty for none
typedef struct
{
    int open;
    int selected;
    Position from;
    Position to;
    char text[NAME_MAX_LEN];
    unsigned long long length;
    Rect rect;
    char label[NAME_MAX_LEN];
    char hint[NAME_MAX_LEN];
} GuiRename;

// the box `box` closed
void gui_rename_init(const GuiRenameCfg *args);
// the box `box`, to read
const GuiRename *gui_rename_state(const GuiRenameCfg *args);
// the box opened over the word at the cursor of the view `key`, with the word as its text, selected. 1, or 0 where no
// word is at the cursor or no view is open under the key
int gui_rename_open(const GuiRenameCfg *args);
// the box opened over no view, for the words that a command takes. Its text is `text` selected where the caller passes
// one, and empty where it passes EMBED_NULL. A row over the text shows `label`, and the empty field shows `hint`, where
// the caller passes them
void gui_rename_open_empty(const GuiRenameCfg *args);
void gui_rename_close(const GuiRenameCfg *args);
// the key `name` pressed while the box is open: one of the answers above
unsigned int gui_rename_key(const GuiRenameCfg *args);
// `length` bytes of `text` typed, written over the selection where the selection holds the whole text. 1 where the box
// took it
int gui_rename_text(const GuiRenameCfg *args);
// the box drawn over the name's cell `anchor`, inside `bounds`, at `scale`
void gui_rename_draw(const GuiRenameCfg *args);
// whether x, y is on the box as the call drew it last
int gui_rename_hit(const GuiRenameCfg *args);
struct GuiRenameCfg
{
    unsigned int box;
    const char *key;
    const char *name;
    const char *text;
    const char *label;
    const char *hint;
    unsigned long long length;
    Raster *raster;
    const Palette *palette;
    Rect anchor;
    Rect bounds;
    int scale;
    int x;
    int y;
};

typedef struct
{
    void (*init)(const GuiRenameCfg *args);
    const GuiRename *(*state)(const GuiRenameCfg *args);
    int (*open)(const GuiRenameCfg *args);
    void (*open_empty)(const GuiRenameCfg *args);
    void (*close)(const GuiRenameCfg *args);
    unsigned int (*key)(const GuiRenameCfg *args);
    int (*text)(const GuiRenameCfg *args);
    void (*draw)(const GuiRenameCfg *args);
    int (*hit)(const GuiRenameCfg *args);
} GuiRenameNs;
EMBED_TABLE_LAYOUT(GuiRenameNs, init, state, open, open_empty, close, key, text, draw, hit);
EMBED_TABLE_STORAGE GuiRenameNs gui_rename EMBED_UNUSED = {
    .init = gui_rename_init,
    .state = gui_rename_state,
    .open = gui_rename_open,
    .open_empty = gui_rename_open_empty,
    .close = gui_rename_close,
    .key = gui_rename_key,
    .text = gui_rename_text,
    .draw = gui_rename_draw,
    .hit = gui_rename_hit,
};

#endif
