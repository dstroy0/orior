// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// work.h: the one host of the views that go over the editor in its place: a compare, a merge, a review. One table of
// hooks for each view, one open at a time. It draws in the editor rectangle of the frame in place of the editor, its
// map and the underlines of its text. While it is open it takes the presses, the wheel, the keys and the text
// there, and Escape closes it. The own state of the host is the open table and the rows scrolled off its top (work.c)
#ifndef WINDOW_WORK_H
#define WINDOW_WORK_H
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "glyphs.h"
#include "icons.h"
#include "palette.h"

typedef struct WorkCfg WorkCfg;
typedef struct WorkTable WorkTable;

// a pixel off the open table's rectangle, and one on it that is on no control or row of it
#define WORK_OUTSIDE 0xFFFFFFFFu
#define WORK_NOTHING 0xFFFFFFFEu

// What a hook answers of an input: not taken, taken, and taken with the view to close. Then taken with the cursor of
// the tab's view moved, and taken with the text of the tab's view changed
#define WORK_PASSED 0u
#define WORK_TAKEN 1u
#define WORK_CLOSES 2u
#define WORK_CURSOR 3u
#define WORK_EDITED 4u

// The state of the host: the open table, EMBED_NULL for none, and how many rows the view scrolled off its top
typedef struct
{
    const WorkTable *open;
    unsigned int scroll;
} Work;

// The table of a view:
// - its name;
// - the view drawn in `rect`;
// - the control or row at x, y in `rect`, with its index in `index_out`: 1, or 0 where the point is on none;
// - the control or row `index` pressed;
// - the wheel turned `rows` rows. A turn of none brings the first change of the view into sight;
// - the key `name` pressed, and `length` bytes of `text` typed. Each of these four gives one of the answers above;
// - the menu at `index`, built as the own rows of the menus: 1 where it has any, EMBED_NULL for none;
// - the view closed, with its data let go;
// - the pointer moved to x, y while a press on the view holds, which gives one of the answers above. EMBED_NULL for
// none;
// - the press let go. EMBED_NULL for none;
// - the control or row `index` pressed with the right button, which gives one of the answers above. A view that takes
//   it holds the press until the release, as a press of the left button does. WORK_PASSED leaves the press to the
//   menu of the view. EMBED_NULL for none;
// - the pointer moved to x, y with no press on the view. EMBED_NULL for none;
// - the control or row `index` pressed with the middle button, as `right_press` takes the right one. EMBED_NULL for
// none.
struct WorkTable
{
    const char *name;
    void (*draw)(const WorkCfg *args);
    int (*hit)(const WorkCfg *args);
    unsigned int (*press)(const WorkCfg *args);
    unsigned int (*wheel)(const WorkCfg *args);
    unsigned int (*key)(const WorkCfg *args);
    unsigned int (*text)(const WorkCfg *args);
    int (*menu)(const WorkCfg *args);
    void (*close)(const WorkCfg *args);
    unsigned int (*moved)(const WorkCfg *args);
    void (*released)(const WorkCfg *args);
    unsigned int (*right_press)(const WorkCfg *args);
    void (*pointed)(const WorkCfg *args);
    unsigned int (*middle_press)(const WorkCfg *args);
};

// The calls of the host:
// - the host begun with no table open;
// - `table` opened, after the call closes the one open before. The wheel turns none, and the view brings its first
//   change into sight;
// - the open view closed;
// - whether a view is open;
// - the open view drawn in the editor rectangle of the frame;
// - what the pixel at x, y is on. WORK_OUTSIDE is off the editor and the map, or with no view open.
//   WORK_NOTHING is on neither a control nor a row;
// - the control or row `index` pressed;
// - the wheel turned `rows` over the editor or the map;
// - the key `name`, where Escape closes the view;
// - `length` bytes of `text`;
// - the menu at `index`.
//
// The last five give 1 where the open view took the input, and 0 with no view open or where the view passed it on.
// The key gives the view's answer in place of 1, and WORK_TAKEN where Escape closes the view. The text gives the
// view's answer, and WORK_TAKEN where the view has no call for text. The press gives the view's answer, and
// WORK_TAKEN where the press is on no control or row of it.
//
// Then come the move of the pointer to x, y while a press on the view holds, which gives the view's answer. Then comes
// the release of that press. Last comes the control or row `index` pressed with the right button. It gives the view's
// answer, and WORK_PASSED with no view open, off the view, or where the view has no call for it.
// The move of the pointer to x, y with no press goes to the open view too, and it has no answer. A press of the middle
// button gives what a press of the right button gives.
//
// A press gives a command to `command_run`, with `context` as its first word. The call gives 1 where the command ran.
// It is EMBED_NULL where the program has no commands.
//
// A press and a move hold the modifier keys down in `mods`, as MOD_* bits. A press also holds the count of the
// presses in a row in `clicks`, 2 for a double press
void window_work_init(const WorkCfg *args);
void work_open(const WorkCfg *args);
void work_close(const WorkCfg *args);
int work_is_open(const WorkCfg *args);
void work_draw(const WorkCfg *args);
unsigned int work_hit(const WorkCfg *args);
int work_press(const WorkCfg *args);
int work_wheel(const WorkCfg *args);
int work_key(const WorkCfg *args);
int work_text(const WorkCfg *args);
int work_menu(const WorkCfg *args);
unsigned int work_moved(const WorkCfg *args);
void work_released(const WorkCfg *args);
unsigned int work_right_press(const WorkCfg *args);
void work_pointed(const WorkCfg *args);
unsigned int work_middle_press(const WorkCfg *args);
struct WorkCfg
{
    Work *work;
    const Work *work_read;
    const WorkTable *table;
    const WindowFrame *frame;
    Raster *raster;
    const Palette *palette;
    Rect rect;
    int x;
    int y;
    unsigned int index;
    unsigned int *index_out;
    int rows;
    const char *name;
    const char *text;
    unsigned long long length;
    const char *root;
    unsigned int mods;
    unsigned int clicks;
    int (*command_run)(void *context, const char *name, const char *const *words, unsigned int count);
    void *context;
};

typedef struct
{
    void (*init)(const WorkCfg *args);
    void (*open)(const WorkCfg *args);
    void (*close)(const WorkCfg *args);
    int (*is_open)(const WorkCfg *args);
    void (*draw)(const WorkCfg *args);
    unsigned int (*hit)(const WorkCfg *args);
    int (*press)(const WorkCfg *args);
    int (*wheel)(const WorkCfg *args);
    int (*key)(const WorkCfg *args);
    int (*text)(const WorkCfg *args);
    int (*menu)(const WorkCfg *args);
    unsigned int (*moved)(const WorkCfg *args);
    void (*released)(const WorkCfg *args);
    unsigned int (*right_press)(const WorkCfg *args);
    void (*pointed)(const WorkCfg *args);
    unsigned int (*middle_press)(const WorkCfg *args);
} WorkNs;
EMBED_TABLE_LAYOUT(WorkNs, init, open, close, is_open, draw, hit, press, wheel, key, text, menu, moved, released,
                   right_press, pointed, middle_press);
EMBED_TABLE_STORAGE WorkNs window_work EMBED_UNUSED = {
    .init = window_work_init,
    .open = work_open,
    .close = work_close,
    .is_open = work_is_open,
    .draw = work_draw,
    .hit = work_hit,
    .press = work_press,
    .wheel = work_wheel,
    .key = work_key,
    .text = work_text,
    .menu = work_menu,
    .moved = work_moved,
    .released = work_released,
    .right_press = work_right_press,
    .pointed = work_pointed,
    .middle_press = work_middle_press,
};

#endif
