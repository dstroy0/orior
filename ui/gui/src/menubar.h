// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// menubar.h: the menu bar's titles across the bar, and the menus open under them. A part's menu opens at the place
// where the reader asked for it. They are open as the command line's menus are (commands.h).
//
// The bar holds the titles that the window's width has room for. It folds the rest into a last title, which the window
// passes to the menus. This file works out where each is and which pixel is on what. Every press and key means what the
// menus take it to mean (menubar.c).
#ifndef GUI_WINDOW_MENUBAR_H
#define GUI_WINDOW_MENUBAR_H
#include "../../../includes/gui_menubar/gui_menubar_calls.h"
#include "../../../includes/window/frame.h"
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/palette.h"
#include "../../../includes/command_line/commands.h"
#include "embed_dispatch_layout.h"
#include "thread.h"

typedef struct GuiMenubarBarCfg GuiMenubarBarCfg;
typedef struct GuiMenubarGlyphsFrameXCfg GuiMenubarGlyphsFrameXCfg;
typedef struct GuiMenubarGlyphsFrameCfg GuiMenubarGlyphsFrameCfg;
typedef struct GuiMenubarFrameCfg GuiMenubarFrameCfg;
typedef struct GuiMenubarXCfg GuiMenubarXCfg;
typedef struct GuiMenubarCfg GuiMenubarCfg;
typedef struct GuiMenubarItemCfg GuiMenubarItemCfg;

// A title on the bar: its place among the menus' titles, or the folded menus where `folded` is 1; and its rectangle
typedef struct
{
    unsigned int menu;
    int folded;
    GuiRect rect;
} GuiTitle;

// The menu bar: the titles in their places, how many, and the place among the titles from which they fold into the
// last. Also the title that the pointer is on, -1 for none, and where each open menu is. Last, each menu's rows as they
// scroll: the pixels scrolled off its top, and the height that all its rows take. With them go the serial of the menu
// they scroll in, and the row last marked in it, which the scroll brought into view
typedef struct
{
    GuiTitle title[GUI_MENUBAR_TITLES];
    unsigned int titles;
    unsigned int folded_from;
    int pointed;
    GuiRect menu_rect[GUI_MENU_LEVELS];
    int scrolled[GUI_MENU_LEVELS];
    int content[GUI_MENU_LEVELS];
    unsigned int serial[GUI_MENU_LEVELS];
    int pointed_seen[GUI_MENU_LEVELS];
} GuiMenubar;

// a menu bar that holds no menus
void gui_menubar_init(const GuiMenubarCfg *args);
// the titles set out across the frame's bar, as many as the window's width shows, with the rest folded into the last.
// The open menus follow them
void gui_menubar_titles_layout(const GuiMenubarBarCfg *args);
// the titles as a stage of the claim's movement set them out, `count` of them, with the titles from `folded_from` on
// folded. The open menus follow the same way
void gui_menubar_titles_alloc(const GuiMenubarFrameCfg *args);
// the open menus placed under their titles, or the first at the place where the reader asked for it, and beside their
// items
void gui_menubar_menus_layout(const GuiMenubarBarCfg *args);
// whether the pixel at x, y is on a title or an open menu
int gui_menubar_holds(const GuiMenubarXCfg *args);
// what the pixel at x, y is on: a title's place into `index`, or a menu's level into `level` and its row into `index`.
// The rows' count where it is on none of them. CLI_HIT_NONE, CLI_HIT_MENU_TITLE or CLI_HIT_MENU_ROW
unsigned int gui_menubar_hit(const GuiMenubarXCfg *args);
// The next control on the way to the item that runs the command `command`, its rectangle at the scale into `rect_out`.
// That is the item's row where an open menu has it, the deepest menu first. Else it is the row whose items hold it, or
// where no menu is open, the title of the menu that holds it. A row out of its menu's view scrolls into it by the least
// that shows it whole, as a marked row does. 1, or 0 where nothing on the bar leads to it
int gui_menubar_item_rect(const GuiMenubarItemCfg *args);
// the pointer moved to x, y, with the title that it is on marked. 1 where that changed
int gui_menubar_move(const GuiMenubarGlyphsFrameXCfg *args);
// the wheel turned `rows` rows at x, y, down where positive. The open menu there scrolls, no further than its ends. 1
// where the pixel is on an open menu, and the wheel is then the menu's
int gui_menubar_wheel(const GuiMenubarGlyphsFrameXCfg *args);
// the titles drawn on the bar, the one pointed or open on its ground; and the menus open drawn, each over what is under
// it
void gui_menubar_titles_draw(const GuiMenubarGlyphsFrameCfg *args);
void gui_menubar_menus_draw(const GuiMenubarGlyphsFrameCfg *args);
struct GuiMenubarBarCfg
{
    GuiMenubar *menubar;
    GuiGlyphs *glyphs;
    const GuiFrame *frame;
};

struct GuiMenubarGlyphsFrameXCfg
{
    GuiMenubar *menubar;
    GuiGlyphs *glyphs;
    const GuiFrame *frame;
    int x;
    int y;
    int rows;
};

struct GuiMenubarGlyphsFrameCfg
{
    GuiGlyphs *glyphs;
    const GuiFrame *frame;
    const GuiMenubar *menubar_read;
    GuiRaster *raster;
    const GuiPalette *palette;
};

struct GuiMenubarFrameCfg
{
    GuiMenubar *menubar;
    GuiGlyphs *glyphs;
    const GuiFrame *frame;
    const GuiTitle *title;
    unsigned int count;
    unsigned int folded_from;
};

struct GuiMenubarXCfg
{
    const GuiMenubar *menubar_read;
    int scale;
    int x;
    int y;
    unsigned int *level;
    unsigned int *index;
};

struct GuiMenubarCfg
{
    GuiMenubar *menubar;
};

struct GuiMenubarItemCfg
{
    GuiMenubar *menubar;
    int scale;
    const char *command;
    GuiRect *rect_out;
};

typedef struct
{
    void (*init)(const GuiMenubarCfg *args);
} GuiMenubarNs;
EMBED_TABLE_LAYOUT(GuiMenubarNs, init);
EMBED_TABLE_STORAGE GuiMenubarNs gui_menubar EMBED_UNUSED = {
    .init = gui_menubar_init,
};

typedef struct
{
    void (*titles_layout)(const GuiMenubarBarCfg *args);
    void (*menus_layout)(const GuiMenubarBarCfg *args);
} GuiMenubarBarNs;
EMBED_TABLE_LAYOUT(GuiMenubarBarNs, titles_layout, menus_layout);
EMBED_TABLE_STORAGE GuiMenubarBarNs gui_menubar_bar EMBED_UNUSED = {
    .titles_layout = gui_menubar_titles_layout,
    .menus_layout = gui_menubar_menus_layout,
};

typedef struct
{
    void (*titles_alloc)(const GuiMenubarFrameCfg *args);
} GuiMenubarFrameNs;
EMBED_TABLE_LAYOUT(GuiMenubarFrameNs, titles_alloc);
EMBED_TABLE_STORAGE GuiMenubarFrameNs gui_menubar_frame EMBED_UNUSED = {
    .titles_alloc = gui_menubar_titles_alloc,
};

typedef struct
{
    int (*holds)(const GuiMenubarXCfg *args);
    unsigned int (*hit)(const GuiMenubarXCfg *args);
} GuiMenubarXNs;
EMBED_TABLE_LAYOUT(GuiMenubarXNs, holds, hit);
EMBED_TABLE_STORAGE GuiMenubarXNs gui_menubar_x EMBED_UNUSED = {
    .holds = gui_menubar_holds,
    .hit = gui_menubar_hit,
};

typedef struct
{
    int (*move)(const GuiMenubarGlyphsFrameXCfg *args);
    int (*wheel)(const GuiMenubarGlyphsFrameXCfg *args);
} GuiMenubarGlyphsFrameXNs;
EMBED_TABLE_LAYOUT(GuiMenubarGlyphsFrameXNs, move, wheel);
EMBED_TABLE_STORAGE GuiMenubarGlyphsFrameXNs gui_menubar_glyphs_frame_x EMBED_UNUSED = {
    .move = gui_menubar_move,
    .wheel = gui_menubar_wheel,
};

typedef struct
{
    void (*titles_draw)(const GuiMenubarGlyphsFrameCfg *args);
    void (*menus_draw)(const GuiMenubarGlyphsFrameCfg *args);
} GuiMenubarGlyphsFrameNs;
EMBED_TABLE_LAYOUT(GuiMenubarGlyphsFrameNs, titles_draw, menus_draw);
EMBED_TABLE_STORAGE GuiMenubarGlyphsFrameNs gui_menubar_glyphs_frame EMBED_UNUSED = {
    .titles_draw = gui_menubar_titles_draw,
    .menus_draw = gui_menubar_menus_draw,
};

typedef struct
{
    int (*item_rect)(const GuiMenubarItemCfg *args);
} GuiMenubarItemNs;
EMBED_TABLE_LAYOUT(GuiMenubarItemNs, item_rect);
EMBED_TABLE_STORAGE GuiMenubarItemNs gui_menubar_item EMBED_UNUSED = {
    .item_rect = gui_menubar_item_rect,
};

#endif
