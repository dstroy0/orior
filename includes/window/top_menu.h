// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// top_menu.h: the top menu, the row across the head of the window.
//
// Its pane has the tint of the ink over the ground. It shows the name of the tree and the tools that the program gives
// it, at most TOP_MENU_TOOLS. Each tool is a bead of water over its icon. The part also tells which tool the pointer is
// on (top_menu.c). The titles of the menu bar on the row belong to the menu bar (menubar.h). The window controls at
// its right end belong to the controls (controls.h)
#ifndef WINDOW_TOP_MENU_H
#define WINDOW_TOP_MENU_H
#include "button.h"
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "glyphs.h"
#include "icons.h"
#include "palette.h"

typedef struct TopMenuRasterCfg TopMenuRasterCfg;
typedef struct TopMenuCfg TopMenuCfg;

// the interface text's size in the page's pixels
#define HEAD_SIZE 13u

// no tool of the top menu, past the most tools it holds. Then the sizes in page pixels: the side of a tool icon, and
// the line width of the icon in its units. Then the size of a character icon and the side of the mark. Last, how far
// in from the corner of the button the mark is
#define TOP_MENU_TOOL_NONE ((unsigned int)TOP_MENU_TOOLS)
#define TOP_MENU_TOOL_ICON 18
// A tool's bead bends what is under it evenly out to two thirds of its side, and more past that
_Static_assert((3 * TOP_MENU_TOOL_ICON) <= (2 * TOP_MENU_TOOL),
               "TOP_MENU_TOOL_ICON passes two thirds of TOP_MENU_TOOL, where the bead bends the icon's edges");
#define TOP_MENU_TOOL_STROKE 1.4f
#define TOP_MENU_TOOL_CHARACTER 16u
#define TOP_MENU_TOOL_MARK 6
#define TOP_MENU_TOOL_MARK_IN 5

// A tool of the top menu: the command that it runs, and its icon name, or a character where the name is one
// character. Then the catalog ID of its label. The catalog row of the command holds its keys
typedef struct
{
    const char *name;
    const char *glyph;
    const char *label;
} TopMenuTool;

// The top menu drawn at `time_ms` on its pane, which the base of the frame positions. `title`, the name of the tree,
// goes in the interface face at its right, before the tools. `tool_list` holds the tools left to right, as many as the
// frame lays out. Each tool shows its icon on the glass, and the tool `pointed` shows it in the bright color. The tool
// `marked` has a mark at its top right, and TOP_MENU_TOOL_NONE marks none. Each tool has its bead over its icon.
//
// The atlas of the beads sits at the rest places of the tools. The call bakes the frames of a tool the first time that
// it draws the tool. Where the frame hides the tools, or lays out none, it draws the name alone
void top_menu_draw(const TopMenuRasterCfg *args);
// the rectangle of the tool `which`; and the tool the pointer at x, y is on, TOP_MENU_TOOL_NONE off them all or
// where the frame hides them
Rect top_menu_tool_rect(const TopMenuCfg *args);
unsigned int top_menu_tools_hit(const TopMenuCfg *args);
struct TopMenuRasterCfg
{
    Raster *raster;
    Glyphs *glyphs;
    Icons *icons;
    const Palette *palette;
    const WindowFrame *frame;
    const char *title;
    const TopMenuTool *tool_list;
    Buttons *buttons;
    unsigned long long time_ms;
    unsigned int pointed;
    unsigned int marked;
};

struct TopMenuCfg
{
    const WindowFrame *frame;
    const Rect *tools;
    int x;
    int y;
    unsigned int which;
};

typedef struct
{
    void (*draw)(const TopMenuRasterCfg *args);
} TopMenuRasterNs;
EMBED_TABLE_LAYOUT(TopMenuRasterNs, draw);
EMBED_TABLE_STORAGE TopMenuRasterNs top_menu_raster EMBED_UNUSED = {
    .draw = top_menu_draw,
};

typedef struct
{
    unsigned int (*tools_hit)(const TopMenuCfg *args);
    Rect (*tool_rect)(const TopMenuCfg *args);
} TopMenuNs;
EMBED_TABLE_LAYOUT(TopMenuNs, tools_hit, tool_rect);
EMBED_TABLE_STORAGE TopMenuNs window_top_menu EMBED_UNUSED = {
    .tools_hit = top_menu_tools_hit,
    .tool_rect = top_menu_tool_rect,
};

#endif
