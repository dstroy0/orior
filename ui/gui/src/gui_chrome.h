// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_chrome.h: the chrome round the work of the main window, and its menu bar. The two are static state of
// gui_chrome.c, one of each for the program. Each call here is the call of that name in chrome.h, menubar.h or sides.h.
// It gives that call the program's own record, and the caller gives the other arguments (gui_chrome.c)
#ifndef GUI_CHROME_H
#define GUI_CHROME_H
#include "../../../includes/window/chrome.h"
#include "../../../includes/window/preferences_view.h"
#include "embed_dispatch_layout.h"

typedef struct GuiChromeCfg GuiChromeCfg;

// The view of Preferences that takes the chrome. Then the tool `at` of the strip with its dock `dock`. Then a switch
// `on` or a number `value`. Last, whether a movement is without its slide, and the time of the call
struct GuiChromeCfg
{
    WindowPreferencesView *view;
    unsigned int at;
    unsigned int dock;
    int on;
    unsigned int value;
    int still;
    unsigned long long time_ms;
};

// The chrome to read. Then the chrome and the menu bar with nothing in them, as the window begins. Then the chrome
// given to the view of Preferences, which changes its motion and its lattice. Then the tool `at` put on the dock
// `dock`. Then the arrival of the terminal's panel begun. Then the claim turned `on` at `time_ms`, with no layout
const WindowChrome *gui_chrome_state(void);
void gui_chrome_clear(void);
void gui_chrome_preferences_view(const GuiChromeCfg *args);
void gui_chrome_tool_dock(const GuiChromeCfg *args);
void gui_chrome_panel_show(const GuiChromeCfg *args);
void gui_chrome_claim_turn(const GuiChromeCfg *args);
// the calls of chrome.h on the program's chrome and menu bar
int gui_chrome_begin(const WindowChromeCfg *args);
void gui_chrome_end(const WindowChromeCfg *args);
int gui_chrome_taken(const WindowChromeCfg *args);
int gui_chrome_resized(const WindowChromeCfg *args);
void gui_chrome_layout(const WindowChromeCfg *args);
int gui_chrome_claim(const WindowChromeCfg *args);
void gui_chrome_motion(const WindowChromeCfg *args);
void gui_chrome_shown(const WindowChromeCfg *args);
int gui_chrome_ground_shown(const WindowChromeCfg *args);
unsigned int gui_chrome_tick(const WindowChromeCfg *args);
void gui_chrome_deadlines(const WindowChromeCfg *args);
int gui_chrome_ground(const WindowChromeCfg *args);
void gui_chrome_panes(const WindowChromeCfg *args);
void gui_chrome_parts(const WindowChromeCfg *args);
void gui_chrome_hits(const WindowChromeCfg *args);
int gui_chrome_top_band(const WindowChromeCfg *args);
unsigned int gui_chrome_press(const WindowChromeCfg *args);
void gui_chrome_tool_press(const WindowChromeCfg *args);
void gui_chrome_top_tool_press(const WindowChromeCfg *args);
unsigned int gui_chrome_move(const WindowChromeCfg *args);
void gui_chrome_leave(const WindowChromeCfg *args);
void gui_chrome_release(const WindowChromeCfg *args);
// the menu bar to read, and the calls of menubar.h on it
const WindowMenubar *gui_chrome_menubar_state(void);
void gui_chrome_menubar_titles_layout(const WindowMenubarBarCfg *args);
void gui_chrome_menubar_menus_layout(const WindowMenubarBarCfg *args);
unsigned int gui_chrome_menubar_hit(const WindowMenubarXCfg *args);
int gui_chrome_menubar_move(const WindowMenubarGlyphsFrameXCfg *args);
int gui_chrome_menubar_wheel(const WindowMenubarGlyphsFrameXCfg *args);
void gui_chrome_menubar_titles_draw(const WindowMenubarGlyphsFrameCfg *args);
void gui_chrome_menubar_menus_draw(const WindowMenubarGlyphsFrameCfg *args);
int gui_chrome_menubar_item_rect(const WindowMenubarItemCfg *args);
// the calls of sides.h on the side pane and the strip of the chrome
int gui_chrome_sides_follow(const SidesCfg *args);
int gui_chrome_sides_press(const SidesCfg *args);
void gui_chrome_sides_settle(const SidesCfg *args);
// One field of the chrome set to `on`. First come the stages to set out again, and less motion as the system asks it.
// Then the claim that the reader permits, and the strip away until its edge. Last come the title bar of the system,
// and the side pane that stays open at rest.
//
// One field set to `value`: the tool of the bar under the pointer and the control pressed. Then the tools of the strip
// that are lit, in signal or in error, a bit for each tool
void gui_chrome_set_stages_stale(const GuiChromeCfg *args);
void gui_chrome_set_motion_system(const GuiChromeCfg *args);
void gui_chrome_set_autohide_wanted(const GuiChromeCfg *args);
void gui_chrome_set_strip_edge(const GuiChromeCfg *args);
void gui_chrome_set_system_title(const GuiChromeCfg *args);
void gui_chrome_set_sides_open(const GuiChromeCfg *args);
void gui_chrome_set_top_tool_pointed(const GuiChromeCfg *args);
void gui_chrome_set_pressed(const GuiChromeCfg *args);
void gui_chrome_set_tools_lit(const GuiChromeCfg *args);
void gui_chrome_set_tools_signal(const GuiChromeCfg *args);
void gui_chrome_set_tools_error(const GuiChromeCfg *args);

typedef struct
{
    const WindowChrome *(*state)(void);
    void (*clear)(void);
    void (*preferences_view)(const GuiChromeCfg *args);
    void (*tool_dock)(const GuiChromeCfg *args);
    void (*panel_show)(const GuiChromeCfg *args);
    void (*claim_turn)(const GuiChromeCfg *args);
} GuiChromeRecordNs;
EMBED_TABLE_LAYOUT(GuiChromeRecordNs, state, clear, preferences_view, tool_dock, panel_show, claim_turn);
EMBED_TABLE_STORAGE GuiChromeRecordNs gui_chrome_record EMBED_UNUSED = {
    .state = gui_chrome_state,
    .clear = gui_chrome_clear,
    .preferences_view = gui_chrome_preferences_view,
    .tool_dock = gui_chrome_tool_dock,
    .panel_show = gui_chrome_panel_show,
    .claim_turn = gui_chrome_claim_turn,
};

typedef struct
{
    int (*begin)(const WindowChromeCfg *args);
    void (*end)(const WindowChromeCfg *args);
    int (*taken)(const WindowChromeCfg *args);
    int (*resized)(const WindowChromeCfg *args);
    void (*layout)(const WindowChromeCfg *args);
    int (*claim)(const WindowChromeCfg *args);
    void (*motion)(const WindowChromeCfg *args);
    void (*shown)(const WindowChromeCfg *args);
    int (*ground_shown)(const WindowChromeCfg *args);
    unsigned int (*tick)(const WindowChromeCfg *args);
    void (*deadlines)(const WindowChromeCfg *args);
    int (*ground)(const WindowChromeCfg *args);
    void (*panes)(const WindowChromeCfg *args);
    void (*parts)(const WindowChromeCfg *args);
    void (*hits)(const WindowChromeCfg *args);
    int (*top_band)(const WindowChromeCfg *args);
    unsigned int (*press)(const WindowChromeCfg *args);
    void (*tool_press)(const WindowChromeCfg *args);
    void (*top_tool_press)(const WindowChromeCfg *args);
    unsigned int (*move)(const WindowChromeCfg *args);
    void (*leave)(const WindowChromeCfg *args);
    void (*release)(const WindowChromeCfg *args);
} GuiChromeNs;
EMBED_TABLE_LAYOUT(GuiChromeNs, begin, end, taken, resized, layout, claim, motion, shown, ground_shown, tick, deadlines,
                   ground, panes, parts, hits, top_band, press, tool_press, top_tool_press, move, leave, release);
EMBED_TABLE_STORAGE GuiChromeNs gui_chrome EMBED_UNUSED = {
    .begin = gui_chrome_begin,
    .end = gui_chrome_end,
    .taken = gui_chrome_taken,
    .resized = gui_chrome_resized,
    .layout = gui_chrome_layout,
    .claim = gui_chrome_claim,
    .motion = gui_chrome_motion,
    .shown = gui_chrome_shown,
    .ground_shown = gui_chrome_ground_shown,
    .tick = gui_chrome_tick,
    .deadlines = gui_chrome_deadlines,
    .ground = gui_chrome_ground,
    .panes = gui_chrome_panes,
    .parts = gui_chrome_parts,
    .hits = gui_chrome_hits,
    .top_band = gui_chrome_top_band,
    .press = gui_chrome_press,
    .tool_press = gui_chrome_tool_press,
    .top_tool_press = gui_chrome_top_tool_press,
    .move = gui_chrome_move,
    .leave = gui_chrome_leave,
    .release = gui_chrome_release,
};

typedef struct
{
    const WindowMenubar *(*state)(void);
    void (*titles_layout)(const WindowMenubarBarCfg *args);
    void (*menus_layout)(const WindowMenubarBarCfg *args);
    unsigned int (*hit)(const WindowMenubarXCfg *args);
    int (*move)(const WindowMenubarGlyphsFrameXCfg *args);
    int (*wheel)(const WindowMenubarGlyphsFrameXCfg *args);
    void (*titles_draw)(const WindowMenubarGlyphsFrameCfg *args);
    void (*menus_draw)(const WindowMenubarGlyphsFrameCfg *args);
    int (*item_rect)(const WindowMenubarItemCfg *args);
} GuiChromeMenubarNs;
EMBED_TABLE_LAYOUT(GuiChromeMenubarNs, state, titles_layout, menus_layout, hit, move, wheel, titles_draw, menus_draw,
                   item_rect);
EMBED_TABLE_STORAGE GuiChromeMenubarNs gui_chrome_menubar EMBED_UNUSED = {
    .state = gui_chrome_menubar_state,
    .titles_layout = gui_chrome_menubar_titles_layout,
    .menus_layout = gui_chrome_menubar_menus_layout,
    .hit = gui_chrome_menubar_hit,
    .move = gui_chrome_menubar_move,
    .wheel = gui_chrome_menubar_wheel,
    .titles_draw = gui_chrome_menubar_titles_draw,
    .menus_draw = gui_chrome_menubar_menus_draw,
    .item_rect = gui_chrome_menubar_item_rect,
};

typedef struct
{
    int (*follow)(const SidesCfg *args);
    int (*press)(const SidesCfg *args);
    void (*settle)(const SidesCfg *args);
} GuiChromeSidesNs;
EMBED_TABLE_LAYOUT(GuiChromeSidesNs, follow, press, settle);
EMBED_TABLE_STORAGE GuiChromeSidesNs gui_chrome_sides EMBED_UNUSED = {
    .follow = gui_chrome_sides_follow,
    .press = gui_chrome_sides_press,
    .settle = gui_chrome_sides_settle,
};

typedef struct
{
    void (*stages_stale)(const GuiChromeCfg *args);
    void (*motion_system)(const GuiChromeCfg *args);
    void (*autohide_wanted)(const GuiChromeCfg *args);
    void (*strip_edge)(const GuiChromeCfg *args);
    void (*system_title)(const GuiChromeCfg *args);
    void (*sides_open)(const GuiChromeCfg *args);
    void (*top_tool_pointed)(const GuiChromeCfg *args);
    void (*pressed)(const GuiChromeCfg *args);
    void (*tools_lit)(const GuiChromeCfg *args);
    void (*tools_signal)(const GuiChromeCfg *args);
    void (*tools_error)(const GuiChromeCfg *args);
} GuiChromeSetNs;
EMBED_TABLE_LAYOUT(GuiChromeSetNs, stages_stale, motion_system, autohide_wanted, strip_edge, system_title, sides_open,
                   top_tool_pointed, pressed, tools_lit, tools_signal, tools_error);
EMBED_TABLE_STORAGE GuiChromeSetNs gui_chrome_set EMBED_UNUSED = {
    .stages_stale = gui_chrome_set_stages_stale,
    .motion_system = gui_chrome_set_motion_system,
    .autohide_wanted = gui_chrome_set_autohide_wanted,
    .strip_edge = gui_chrome_set_strip_edge,
    .system_title = gui_chrome_set_system_title,
    .sides_open = gui_chrome_set_sides_open,
    .top_tool_pointed = gui_chrome_set_top_tool_pointed,
    .pressed = gui_chrome_set_pressed,
    .tools_lit = gui_chrome_set_tools_lit,
    .tools_signal = gui_chrome_set_tools_signal,
    .tools_error = gui_chrome_set_tools_error,
};

#endif
