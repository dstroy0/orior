// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tabs.h: the tabs row above the editor: a tab for each open view, read where the views are (editor/view.h). Each has
// its file's name in the code face, with a close mark after it. A ● goes before the name in the hover's color while its
// text holds unsaved changes. The mark shows ×? while its close waits on a second press. The shown tab goes on its own
// ground, with a line along its top and down its left.
//
// Each tab goes under a bead of water in the tab's own shape, which a press sinks. A press on a tab's name shows its
// file, and one on its close mark closes it (tabs.c)
#ifndef GUI_WINDOW_TABS_H
#define GUI_WINDOW_TABS_H
#include "../../../includes/window/button.h"
#include "../../../includes/window/frame.h"
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/palette.h"
#include "../../../includes/editor/view.h"
#include "embed_dispatch_layout.h"

typedef struct GuiTabsGlyphsFrameCountCfg GuiTabsGlyphsFrameCountCfg;
typedef struct GuiTabsGlyphsFrameCfg GuiTabsGlyphsFrameCfg;
typedef struct GuiTabsGlyphsCfg GuiTabsGlyphsCfg;
typedef struct GuiTabsCfg GuiTabsCfg;

// The sizes in unscaled pixels: a tab's text size, and its padding at its left and its right. Also the gap between its
// name and its close mark. Then its top corners' radius, and the dot of unsaved changes. Also the line along the shown
// tab's top and left, and the close mark's padding each side. Last, the room that the row keeps clear of the work's
// lines above the tabs and before the first
#define GUI_TAB_SIZE 12u
#define GUI_TAB_PAD_LEFT 14
#define GUI_TAB_PAD_RIGHT 6
#define GUI_TAB_GAP 7
#define GUI_TAB_RADIUS 6
#define GUI_TAB_DOT 6
#define GUI_TAB_LINE 2
#define GUI_TAB_CLOSE_PAD 5
#define GUI_TAB_CLEAR 3
// the space between one tab's box and the next
#define GUI_TAB_SPACE 2
// the pixels the tabs row moves for an arrow of its scrollbar and for one step of the wheel
#define GUI_TABS_STEP 40
// the max tabs under beads, the first of the row's. The call bakes a bead a tab from the row's head
#define GUI_TABS_BEADS 16u
// The tabs of a group are next to each other. A label with the group's name goes before them in the group's color. A
// line in that color goes under them, and a folded group shows its label alone. The label has this padding each side
// of its name. The groups' colors are the palette's signal, link, note, warning, number and hover, in turn along the
// row
#define GUI_TAB_GROUP_PAD 8
#define GUI_TAB_GROUP_COLORS 6u

// The name the tab `at` shows, the last part of its file's path, with its length into `length`
const char *gui_tab_name(const GuiTabsCfg *args);

// The rectangle of the tab `at` in the frame's tabs row, of no width where its group folds
GuiRect gui_tab_rect(const GuiTabsGlyphsCfg *args);

// The rectangle of the close mark of the tab `at`
GuiRect gui_tab_close_rect(const GuiTabsGlyphsCfg *args);

// The rectangle of the label before the tab `at`, of no width where the tab is not its group's first
GuiRect gui_tab_group_rect(const GuiTabsGlyphsCfg *args);

// The width of the strip of all tabs from the row's left edge, with the strip at its start, in pixels. It does not read
// `at`
int gui_tabs_whole(const GuiTabsGlyphsCfg *args);

// The tab at x, y: 1 with its place into `at` and whether the pixel is on its close mark into `closing`, else 0. On a
// group's label it is 1, the group's first tab into `at` and 1 into `grouped` where `grouped` is not NULL
int gui_tabs_hit(const GuiTabsGlyphsFrameCountCfg *args);

// the row drawn in the frame's tabs rectangle: its ground, the line along its foot, and each tab. The shown tab goes on
// its own ground with its lines. Also the beads over the first GUI_TABS_BEADS tabs as their presses are at `time_ms`,
// none where `buttons` is NULL. The beads' atlas holds the widest tab at the tabs' places in the row's whole strip.
// Thus the row's scroll moves the beads, and the call does not bake them again. One tab's frames bake a draw, and the
// draw says how many tabs still wait to bake, 0 when it baked every bead
unsigned int gui_tabs_draw(const GuiTabsGlyphsFrameCfg *args);
struct GuiTabsGlyphsFrameCountCfg
{
    GuiGlyphs *glyphs;
    const GuiFrame *frame;
    int x;
    int y;
    unsigned int *at_pointer;
    int *closing;
    int *grouped;
};

struct GuiTabsGlyphsFrameCfg
{
    GuiGlyphs *glyphs;
    const GuiFrame *frame;
    GuiRaster *raster;
    const GuiPalette *palette;
    GuiButtons *buttons;
    unsigned long long time_ms;
};

struct GuiTabsGlyphsCfg
{
    GuiGlyphs *glyphs;
    const GuiFrame *frame;
    unsigned int at;
};

struct GuiTabsCfg
{
    unsigned int at;
    unsigned long long *length;
};

typedef struct
{
    const char *(*tab_name)(const GuiTabsCfg *args);
} GuiTabsNs;
EMBED_TABLE_LAYOUT(GuiTabsNs, tab_name);
EMBED_TABLE_STORAGE GuiTabsNs gui_tabs EMBED_UNUSED = {
    .tab_name = gui_tab_name,
};

typedef struct
{
    GuiRect (*tab_rect)(const GuiTabsGlyphsCfg *args);
    GuiRect (*tab_close_rect)(const GuiTabsGlyphsCfg *args);
    int (*whole)(const GuiTabsGlyphsCfg *args);
    GuiRect (*group_rect)(const GuiTabsGlyphsCfg *args);
} GuiTabsGlyphsNs;
EMBED_TABLE_LAYOUT(GuiTabsGlyphsNs, tab_rect, tab_close_rect, whole, group_rect);
EMBED_TABLE_STORAGE GuiTabsGlyphsNs gui_tabs_glyphs EMBED_UNUSED = {
    .tab_rect = gui_tab_rect,
    .tab_close_rect = gui_tab_close_rect,
    .whole = gui_tabs_whole,
    .group_rect = gui_tab_group_rect,
};

typedef struct
{
    int (*hit)(const GuiTabsGlyphsFrameCountCfg *args);
} GuiTabsGlyphsFrameCountNs;
EMBED_TABLE_LAYOUT(GuiTabsGlyphsFrameCountNs, hit);
EMBED_TABLE_STORAGE GuiTabsGlyphsFrameCountNs gui_tabs_glyphs_frame_count EMBED_UNUSED = {
    .hit = gui_tabs_hit,
};

typedef struct
{
    unsigned int (*draw)(const GuiTabsGlyphsFrameCfg *args);
} GuiTabsGlyphsFrameNs;
EMBED_TABLE_LAYOUT(GuiTabsGlyphsFrameNs, draw);
EMBED_TABLE_STORAGE GuiTabsGlyphsFrameNs gui_tabs_glyphs_frame EMBED_UNUSED = {
    .draw = gui_tabs_draw,
};

#endif
