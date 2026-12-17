// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// top_menu.h: the top menu, the row across the head of the window.
//
// Its pane has the tint of the ink over the ground. It shows the name of the tree and four tools: Preferences,
// Notifications, Toolchains and Definitions. Each tool is a bead of water over its icon. The part also tells which tool
// the pointer is on (top_menu.c). The titles of the menu bar on the row belong to the menu bar (menubar.h). The window
// controls at its right end belong to the controls (controls.h)
#ifndef GUI_WINDOW_TOP_MENU_H
#define GUI_WINDOW_TOP_MENU_H
#include "button.h"
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "glyphs.h"
#include "icons.h"
#include "palette.h"

typedef struct GuiTopMenuRasterCfg GuiTopMenuRasterCfg;
typedef struct GuiTopMenuCfg GuiTopMenuCfg;

// the interface text's size in the page's pixels
#define GUI_HEAD_SIZE 13u

// the tools of the top menu, left to right, and none. Then their sizes in page pixels: the side of a tool icon, and
// the line width of the icon in its units. Then the size of a character icon and the side of the unread mark. Last,
// how far in from the corner of the button the mark is
#define GUI_TOP_MENU_TOOL_PREFERENCES 0u
#define GUI_TOP_MENU_TOOL_NOTIFICATIONS 1u
#define GUI_TOP_MENU_TOOL_TOOLCHAINS 2u
#define GUI_TOP_MENU_TOOL_DEFINITIONS 3u
#define GUI_TOP_MENU_TOOL_NONE 4u
#define GUI_TOP_MENU_TOOL_ICON 18
// A tool's bead bends what is under it evenly out to two thirds of its side, and more past that
_Static_assert((3 * GUI_TOP_MENU_TOOL_ICON) <= (2 * GUI_TOP_MENU_TOOL),
               "GUI_TOP_MENU_TOOL_ICON passes two thirds of GUI_TOP_MENU_TOOL, where the bead bends the icon's edges");
#define GUI_TOP_MENU_TOOL_STROKE 1.4f
#define GUI_TOP_MENU_TOOL_CHARACTER 16u
#define GUI_TOP_MENU_TOOL_MARK 6
#define GUI_TOP_MENU_TOOL_MARK_IN 5

// A tool of the top menu: the command that it runs, and its icon name, or a character where the name is one
// character. Then the catalog ID of its label. The catalog row of the command holds its keys
typedef struct
{
    const char *name;
    const char *glyph;
    const char *label;
} GuiTopMenuTool;

// the top menu's tools, left to right (top_menu.c)
extern const GuiTopMenuTool g_gui_top_menu_tools[GUI_TOP_MENU_TOOLS];

// The top menu drawn at `time_ms` on its pane, which the base of the frame positions. `title`, the name of the tree,
// goes in the interface face at its right, before the tools. Each tool shows its icon on the glass, and the tool
// `pointed` shows it in the bright color. The notifications tool has a mark while `unread` is 1, and each tool has its
// bead over its icon.
//
// The atlas of the beads sits at the rest places of the tools. The call bakes the frames of a tool the first time that
// it draws the tool. Where the frame hides the tools, it draws the name alone
void gui_top_menu_draw(const GuiTopMenuRasterCfg *args);
// the rectangle of the tool `which`; and the tool the pointer at x, y is on, GUI_TOP_MENU_TOOL_NONE off them all or
// where the frame hides them
GuiRect gui_top_menu_tool_rect(const GuiTopMenuCfg *args);
unsigned int gui_top_menu_tools_hit(const GuiTopMenuCfg *args);
struct GuiTopMenuRasterCfg
{
    GuiRaster *raster;
    GuiGlyphs *glyphs;
    GuiIcons *icons;
    const GuiPalette *palette;
    const GuiFrame *frame;
    const char *title;
    GuiButtons *buttons;
    unsigned long long time_ms;
    unsigned int pointed;
    int unread;
};

struct GuiTopMenuCfg
{
    const GuiFrame *frame;
    const GuiRect *tools;
    int x;
    int y;
    unsigned int which;
};

typedef struct
{
    void (*draw)(const GuiTopMenuRasterCfg *args);
} GuiTopMenuRasterNs;
EMBED_TABLE_LAYOUT(GuiTopMenuRasterNs, draw);
EMBED_TABLE_STORAGE GuiTopMenuRasterNs gui_top_menu_raster EMBED_UNUSED = {
    .draw = gui_top_menu_draw,
};

typedef struct
{
    unsigned int (*tools_hit)(const GuiTopMenuCfg *args);
    GuiRect (*tool_rect)(const GuiTopMenuCfg *args);
} GuiTopMenuNs;
EMBED_TABLE_LAYOUT(GuiTopMenuNs, tools_hit, tool_rect);
EMBED_TABLE_STORAGE GuiTopMenuNs gui_top_menu EMBED_UNUSED = {
    .tools_hit = gui_top_menu_tools_hit,
    .tool_rect = gui_top_menu_tool_rect,
};

#endif
