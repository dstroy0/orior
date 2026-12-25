// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// statusbar.h: the status bar across the foot, tinted with the ink. At its left go the crumbs of the shown file, its
// folders then the file. After them goes the shown notice, its first line cut short with an ellipsis past half the
// window's width, a failure's in the fail color. Silence goes beside it, quieter.
//
// At its right go the items that the program gives it, in the order of its layout, each shown or hidden. Each item is
// of a kind that the bar draws itself, or of the host's kind, whose text the program writes. In tab, from the left,
// they are the badges of the script plugins while one sets a badge, and what orior holds in RAM. Then Do Not Disturb
// while it holds the notices, with how many wait. Then the editor's line while a file shows: the cursor as line and
// column, and the selection. Last, the line ends, the encoding, the indentation and the lock (statusbar.c)
#ifndef WINDOW_STATUSBAR_H
#define WINDOW_STATUSBAR_H
#include "../../../includes/window/hits.h"
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "glyphs.h"
#include "icons.h"
#include "palette.h"

typedef struct WindowStatusbarStatusCfg WindowStatusbarStatusCfg;
typedef struct WindowStatusbarCfg WindowStatusbarCfg;
typedef struct WindowStatusCrumbsCfg WindowStatusCrumbsCfg;
typedef struct WindowStatusbarBytesCfg WindowStatusbarBytesCfg;
typedef struct WindowStatusbarXCfg WindowStatusbarXCfg;

// the sizes in unscaled pixels: the bar's text size, its padding at each end past the side menu, and the gap between
// its items. Also the gap about a crumb's mark, the lock's side, and how far it ends before the frame's gap. Then the
// memory reading's least width in zeros of the text, and the gap between the notice and its Silence, .6rem. Also the
// share of the window's width that the notice takes at max, in hundredths, and the share that the plugins' badges
// take. Last, the max bytes that an item's text takes
#define WINDOW_STATUS_SIZE 12u
#define WINDOW_STATUS_PAD 16
#define WINDOW_STATUS_GAP 18
#define WINDOW_STATUS_CRUMB_GAP 5
#define WINDOW_STATUS_LOCK 14
#define WINDOW_STATUS_LOCK_END 4
#define WINDOW_STATUS_MEMORY_ZEROS 7
#define WINDOW_STATUS_NOTICE_GAP 10
#define WINDOW_STATUS_NOTICE_SHARE 50
#define WINDOW_STATUS_BADGE_SHARE 30
#define WINDOW_STATUS_TEXT 64u

// The most items at the bar's right
#define WINDOW_STATUS_ITEMS 9u

// The kinds of item that the bar draws itself. They are the lock, the indentation, the encoding and the line ends. Then
// the selection, the cursor, Do Not Disturb, the memory reading and the plugins' badges. An item of the host's kind
// shows the text that the status's item_text writes for it
#define WINDOW_STATUS_ITEM_LOCK 0u
#define WINDOW_STATUS_ITEM_INDENTATION 1u
#define WINDOW_STATUS_ITEM_ENCODING 2u
#define WINDOW_STATUS_ITEM_LINE_ENDS 3u
#define WINDOW_STATUS_ITEM_SELECTION 4u
#define WINDOW_STATUS_ITEM_CURSOR 5u
#define WINDOW_STATUS_ITEM_FOCUS 6u
#define WINDOW_STATUS_ITEM_MEMORY 7u
#define WINDOW_STATUS_ITEM_PLUGINS 8u
#define WINDOW_STATUS_ITEM_HOST 9u

// An item at the bar's right: its name, as the program's commands name it, and its kind
typedef struct
{
    const char *name;
    unsigned int kind;
} WindowStatusItem;

// Where the items go: each place from the right holds the number of one of the program's items. A bit by the item's
// number hides it. The bar as it starts has them in the order of their numbers, none hidden
typedef struct
{
    unsigned char order[WINDOW_STATUS_ITEMS];
    unsigned int hidden;
} WindowStatusLayout;

// the layout as the bar starts
#define WINDOW_STATUS_LAYOUT_FIRST {{0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u}, 0u}

// What the bar shows: the shown file's path from the tree's top, empty for none. Also whether the editor has a cursor,
// its line and column from 0, and the anchor that the selection runs from. Then whether the file's lines end in a
// carriage return and a newline, and the indentation and its step. The indentation is tabs 1, spaces 0, or -1 where
// nothing set it. Then the bytes that orior holds in RAM, 0 where no reading came.
//
// Then the notice's first line, empty for none, and whether it is a failure's. Then whether Do Not Disturb holds the
// notices, and how many wait on it. Then where the items go, NULL for the bar as it starts. Then the plugins' badges,
// empty or NULL for none.
//
// Then the program's items and how many, NULL or 0 for none. The bar shows at most WINDOW_STATUS_ITEMS of them. Then
// the call that writes the text of an item of the host's kind, NULL where no item is of that kind. An empty text takes
// no room. Last, whether the notice stands alone, with no Silence beside it
typedef struct
{
    const char *path;
    int has_cursor;
    unsigned long long line;
    unsigned long long col;
    unsigned long long anchor_line;
    unsigned long long anchor_col;
    int crlf;
    int indent_tabs;
    unsigned int indent_size;
    unsigned long long memory;
    const char *notice;
    int notice_failed;
    int focus;
    unsigned int focus_waiting;
    const WindowStatusLayout *layout;
    const char *badge;
    const WindowStatusItem *items;
    unsigned int items_count;
    void (*item_text)(const WindowStatusbarCfg *args);
    // the call that draws the crumbs of the program at the left of the bar, NULL for none
    float (*crumbs)(const WindowStatusCrumbsCfg *args);
    int notice_alone;
} WindowStatus;

// Where the bar's pressable items are: the notice, its Silence and Do Not Disturb, each an empty rectangle where it
// shows not
typedef struct
{
    Rect notice;
    Rect silence;
    Rect focus;
} WindowStatusPlaces;

// the memory reading in megabytes, to a tenth under a hundred, into `text` of `size` bytes
void window_status_memory_text(const WindowStatusbarBytesCfg *args);
// the cursor as line:column from one, into `text` of `size` bytes
void window_status_cursor_text(const WindowStatusbarCfg *args);
// the selection as its lines or its characters, empty where none, into `text` of `size` bytes
void window_status_selection_text(const WindowStatusbarCfg *args);
// the indentation as a tab with its step or the step's spaces, into `text` of `size` bytes
void window_status_indent_text(const WindowStatusbarCfg *args);
// the bar drawn in the frame's status rectangle: its tint, the crumbs, the notice, and the items from the right. Where
// `places` is not NULL, the places of its pressable items go into it
void window_statusbar_draw(const WindowStatusbarStatusCfg *args);
// what the pixel at x, y is on: WINDOW_HIT_NONE, WINDOW_HIT_STATUS_NOTICE, WINDOW_HIT_STATUS_SILENCE or
// WINDOW_HIT_STATUS_FOCUS
unsigned int window_statusbar_hit(const WindowStatusbarXCfg *args);
struct WindowStatusbarStatusCfg
{
    const WindowStatus *status;
    Raster *raster;
    const Palette *palette;
    const WindowFrame *frame;
    WindowStatusPlaces *places;
};

struct WindowStatusbarXCfg
{
    const WindowStatus *status;
    const WindowFrame *frame;
    int x;
    int y;
};

// the text of `size` bytes that a call writes, and the status it writes from. For item_text, also the item's number
// among the program's items
struct WindowStatusbarCfg
{
    char *text;
    unsigned long long size;
    const WindowStatus *status;
    unsigned int item;
};

// The room of the crumbs: they start at `x_f32` on `baseline` at the size `size`, and `clip` cuts them. The raster is
// NULL where the call only lays them out. The call answers with the x after the last crumb
struct WindowStatusCrumbsCfg
{
    Raster *raster;
    const Palette *palette;
    unsigned int size;
    float x_f32;
    int baseline;
    Rect clip;
    int scale;
};

struct WindowStatusbarBytesCfg
{
    unsigned long long bytes;
    char *text;
    unsigned long long size;
};

typedef struct
{
    void (*status_memory_text)(const WindowStatusbarBytesCfg *args);
} WindowStatusbarBytesNs;
EMBED_TABLE_LAYOUT(WindowStatusbarBytesNs, status_memory_text);
EMBED_TABLE_STORAGE WindowStatusbarBytesNs window_statusbar_bytes EMBED_UNUSED = {
    .status_memory_text = window_status_memory_text,
};

typedef struct
{
    void (*status_cursor_text)(const WindowStatusbarCfg *args);
    void (*status_selection_text)(const WindowStatusbarCfg *args);
    void (*status_indent_text)(const WindowStatusbarCfg *args);
} WindowStatusbarNs;
EMBED_TABLE_LAYOUT(WindowStatusbarNs, status_cursor_text, status_selection_text, status_indent_text);
EMBED_TABLE_STORAGE WindowStatusbarNs window_statusbar EMBED_UNUSED = {
    .status_cursor_text = window_status_cursor_text,
    .status_selection_text = window_status_selection_text,
    .status_indent_text = window_status_indent_text,
};

typedef struct
{
    void (*draw)(const WindowStatusbarStatusCfg *args);
} WindowStatusbarStatusNs;
EMBED_TABLE_LAYOUT(WindowStatusbarStatusNs, draw);
EMBED_TABLE_STORAGE WindowStatusbarStatusNs window_statusbar_status EMBED_UNUSED = {
    .draw = window_statusbar_draw,
};

typedef struct
{
    unsigned int (*hit)(const WindowStatusbarXCfg *args);
} WindowStatusbarXNs;
EMBED_TABLE_LAYOUT(WindowStatusbarXNs, hit);
EMBED_TABLE_STORAGE WindowStatusbarXNs window_statusbar_x EMBED_UNUSED = {
    .hit = window_statusbar_hit,
};

#endif
