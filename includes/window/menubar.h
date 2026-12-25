// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// menubar.h: the menu bar's titles across the bar, and the menus open under them. A part's menu opens at the place
// where the reader asked for it. They are open as the command line's menus are (commands.h).
//
// The bar holds the titles that the window's width has room for. It folds the rest into a last title, which the window
// passes to the menus. This file works out where each is and which pixel is on what. Every press and key means what the
// menus take it to mean (menubar.c).
#ifndef WINDOW_MENUBAR_H
#define WINDOW_MENUBAR_H
#include "../../../includes/window/hits.h"
#include "../command_line/commands.h"
#include "../menubar/menubar_calls.h"
#include "../window_thread/window_thread_calls.h"
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "glyphs.h"
#include "palette.h"

typedef struct WindowMenubarBarCfg WindowMenubarBarCfg;
typedef struct WindowMenubarGlyphsFrameXCfg WindowMenubarGlyphsFrameXCfg;
typedef struct WindowMenubarGlyphsFrameCfg WindowMenubarGlyphsFrameCfg;
typedef struct WindowMenubarFrameCfg WindowMenubarFrameCfg;
typedef struct WindowMenubarXCfg WindowMenubarXCfg;
typedef struct WindowMenubarCfg WindowMenubarCfg;
typedef struct WindowMenubarItemCfg WindowMenubarItemCfg;

// A title on the bar: its place among the menus' titles, or the folded menus where `folded` is 1; and its rectangle
typedef struct
{
    unsigned int menu;
    int folded;
    Rect rect;
} WindowTitle;

// The menu bar: the titles in their places, how many, and the place among the titles from which they fold into the
// last. Also the title that the pointer is on, -1 for none, and where each open menu is. Last, each menu's rows as they
// scroll: the pixels scrolled off its top, and the height that all its rows take. With them go the serial of the menu
// they scroll in, and the row last marked in it, which the scroll brought into view
typedef struct
{
    WindowTitle title[MENUBAR_TITLES];
    unsigned int titles;
    unsigned int folded_from;
    int pointed;
    Rect menu_rect[MENUBAR_MENU_LEVELS];
    int scrolled[MENUBAR_MENU_LEVELS];
    int content[MENUBAR_MENU_LEVELS];
    unsigned int serial[MENUBAR_MENU_LEVELS];
    int pointed_seen[MENUBAR_MENU_LEVELS];
} WindowMenubar;

// a menu bar that holds no menus
void window_menubar_init(const WindowMenubarCfg *args);
// the titles set out across the frame's bar, as many as the window's width shows, with the rest folded into the last.
// The open menus follow them
void window_menubar_titles_layout(const WindowMenubarBarCfg *args);
// the titles as a stage of the claim's movement set them out, `count` of them, with the titles from `folded_from` on
// folded. The open menus follow the same way
void window_menubar_titles_alloc(const WindowMenubarFrameCfg *args);
// the open menus placed under their titles, or the first at the place where the reader asked for it, and beside their
// items
void window_menubar_menus_layout(const WindowMenubarBarCfg *args);
// whether the pixel at x, y is on a title or an open menu
int window_menubar_holds(const WindowMenubarXCfg *args);
// what the pixel at x, y is on: a title's place into `index`, or a menu's level into `level` and its row into `index`.
// The rows' count where it is on none of them. WINDOW_HIT_NONE, WINDOW_HIT_MENU_TITLE or WINDOW_HIT_MENU_ROW
unsigned int window_menubar_hit(const WindowMenubarXCfg *args);
// The next control on the way to the item that runs the command `command`, its rectangle at the scale into `rect_out`.
// That is the item's row where an open menu has it, the deepest menu first. Else it is the row whose items hold it, or
// where no menu is open, the title of the menu that holds it. A row out of its menu's view scrolls into it by the least
// that shows it whole, as a marked row does. 1, or 0 where nothing on the bar leads to it
int window_menubar_item_rect(const WindowMenubarItemCfg *args);
// the pointer moved to x, y, with the title that it is on marked. 1 where that changed
int window_menubar_move(const WindowMenubarGlyphsFrameXCfg *args);
// the wheel turned `rows` rows at x, y, down where positive. The open menu there scrolls, no further than its ends. 1
// where the pixel is on an open menu, and the wheel is then the menu's
int window_menubar_wheel(const WindowMenubarGlyphsFrameXCfg *args);
// the titles drawn on the bar, the one pointed or open on its ground; and the menus open drawn, each over what is under
// it
void window_menubar_titles_draw(const WindowMenubarGlyphsFrameCfg *args);
void window_menubar_menus_draw(const WindowMenubarGlyphsFrameCfg *args);
struct WindowMenubarBarCfg
{
    WindowMenubar *menubar;
    const WindowFrame *frame;
};

struct WindowMenubarGlyphsFrameXCfg
{
    WindowMenubar *menubar;
    const WindowFrame *frame;
    int x;
    int y;
    int rows;
};

struct WindowMenubarGlyphsFrameCfg
{
    const WindowFrame *frame;
    const WindowMenubar *menubar_read;
    Raster *raster;
    const Palette *palette;
};

struct WindowMenubarFrameCfg
{
    WindowMenubar *menubar;
    const WindowFrame *frame;
    const WindowTitle *title;
    unsigned int count;
    unsigned int folded_from;
};

struct WindowMenubarXCfg
{
    const WindowMenubar *menubar_read;
    int scale;
    int x;
    int y;
    unsigned int *level;
    unsigned int *index;
};

struct WindowMenubarCfg
{
    WindowMenubar *menubar;
};

struct WindowMenubarItemCfg
{
    WindowMenubar *menubar;
    int scale;
    const char *command;
    Rect *rect_out;
};

typedef struct
{
    void (*init)(const WindowMenubarCfg *args);
} WindowMenubarNs;
EMBED_TABLE_LAYOUT(WindowMenubarNs, init);
EMBED_TABLE_STORAGE WindowMenubarNs window_menubar EMBED_UNUSED = {
    .init = window_menubar_init,
};

typedef struct
{
    void (*titles_layout)(const WindowMenubarBarCfg *args);
    void (*menus_layout)(const WindowMenubarBarCfg *args);
} WindowMenubarBarNs;
EMBED_TABLE_LAYOUT(WindowMenubarBarNs, titles_layout, menus_layout);
EMBED_TABLE_STORAGE WindowMenubarBarNs window_menubar_bar EMBED_UNUSED = {
    .titles_layout = window_menubar_titles_layout,
    .menus_layout = window_menubar_menus_layout,
};

typedef struct
{
    void (*titles_alloc)(const WindowMenubarFrameCfg *args);
} WindowMenubarFrameNs;
EMBED_TABLE_LAYOUT(WindowMenubarFrameNs, titles_alloc);
EMBED_TABLE_STORAGE WindowMenubarFrameNs window_menubar_frame EMBED_UNUSED = {
    .titles_alloc = window_menubar_titles_alloc,
};

typedef struct
{
    int (*holds)(const WindowMenubarXCfg *args);
    unsigned int (*hit)(const WindowMenubarXCfg *args);
} WindowMenubarXNs;
EMBED_TABLE_LAYOUT(WindowMenubarXNs, holds, hit);
EMBED_TABLE_STORAGE WindowMenubarXNs window_menubar_x EMBED_UNUSED = {
    .holds = window_menubar_holds,
    .hit = window_menubar_hit,
};

typedef struct
{
    int (*move)(const WindowMenubarGlyphsFrameXCfg *args);
    int (*wheel)(const WindowMenubarGlyphsFrameXCfg *args);
} WindowMenubarGlyphsFrameXNs;
EMBED_TABLE_LAYOUT(WindowMenubarGlyphsFrameXNs, move, wheel);
EMBED_TABLE_STORAGE WindowMenubarGlyphsFrameXNs window_menubar_glyphs_frame_x EMBED_UNUSED = {
    .move = window_menubar_move,
    .wheel = window_menubar_wheel,
};

typedef struct
{
    void (*titles_draw)(const WindowMenubarGlyphsFrameCfg *args);
    void (*menus_draw)(const WindowMenubarGlyphsFrameCfg *args);
} WindowMenubarGlyphsFrameNs;
EMBED_TABLE_LAYOUT(WindowMenubarGlyphsFrameNs, titles_draw, menus_draw);
EMBED_TABLE_STORAGE WindowMenubarGlyphsFrameNs window_menubar_glyphs_frame EMBED_UNUSED = {
    .titles_draw = window_menubar_titles_draw,
    .menus_draw = window_menubar_menus_draw,
};

typedef struct
{
    int (*item_rect)(const WindowMenubarItemCfg *args);
} WindowMenubarItemNs;
EMBED_TABLE_LAYOUT(WindowMenubarItemNs, item_rect);
EMBED_TABLE_STORAGE WindowMenubarItemNs window_menubar_item EMBED_UNUSED = {
    .item_rect = window_menubar_item_rect,
};

#endif
