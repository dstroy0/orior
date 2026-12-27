// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_chrome.c: the chrome of the main window and its menu bar, one of each for the program (gui_chrome.h)
#include "gui_chrome.h"
#include "memoria_operor/memoria_operor.h"

static WindowChrome s_chrome;
static WindowMenubar s_menubar;

const WindowChrome *gui_chrome_state(void)
{
    return &s_chrome;
}

void gui_chrome_clear(void)
{
    memor.set(&(MemoriaCfg){.dst = &s_chrome, .val = 0, .bytes = EMBED_SIZEOF(s_chrome)});
    memor.set(&(MemoriaCfg){.dst = &s_menubar, .val = 0, .bytes = EMBED_SIZEOF(s_menubar)});
    EMBED_CALL(window_menubar.init, WindowMenubarCfg, .menubar = &s_menubar);
}

void gui_chrome_preferences_view(const GuiChromeCfg *args)
{
    args->view->chrome = &s_chrome;
}

void gui_chrome_tool_dock(const GuiChromeCfg *args)
{
    EMBED_CALL(window_side_menu.dock_set, SideMenuCfg, .side_menu = &s_chrome.side_menu, .at = args->at,
               .dock = args->dock);
}

void gui_chrome_panel_show(const GuiChromeCfg *args)
{
    EMBED_CALL(window_docks.show, DocksCfg, .docks = &s_chrome.docks, .still = args->still, .time_ms = args->time_ms);
}

void gui_chrome_claim_turn(const GuiChromeCfg *args)
{
    EMBED_CALL(autohide_on.set, AutohideOnCfg, .claim = &s_chrome.claim, .on = args->on, .now_ms = args->time_ms);
}

int gui_chrome_begin(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    return window_chrome.begin(&own);
}

void gui_chrome_end(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome.end(&own);
}

int gui_chrome_taken(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    return window_chrome.taken(&own);
}

int gui_chrome_resized(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    return window_chrome.resized(&own);
}

void gui_chrome_layout(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome.layout(&own);
}

int gui_chrome_claim(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    return window_chrome.claim(&own);
}

void gui_chrome_motion(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome.motion(&own);
}

void gui_chrome_shown(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome.shown(&own);
}

int gui_chrome_ground_shown(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    return window_chrome_ground_table.shown(&own);
}

unsigned int gui_chrome_tick(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    return window_chrome.tick(&own);
}

void gui_chrome_deadlines(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome.deadlines(&own);
}

int gui_chrome_ground(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    return window_chrome.ground(&own);
}

void gui_chrome_panes(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome.panes(&own);
}

void gui_chrome_parts(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome.parts(&own);
}

void gui_chrome_hits(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome.hits(&own);
}

int gui_chrome_top_band(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    return window_chrome.top_band(&own);
}

unsigned int gui_chrome_press(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    return window_chrome.press(&own);
}

void gui_chrome_tool_press(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome.tool_press(&own);
}

void gui_chrome_top_tool_press(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome_top_menu.tool_press(&own);
}

unsigned int gui_chrome_move(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    return window_chrome.move(&own);
}

void gui_chrome_leave(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome.leave(&own);
}

void gui_chrome_release(const WindowChromeCfg *args)
{
    WindowChromeCfg own = *args;
    own.chrome = &s_chrome;
    own.chrome_read = &s_chrome;
    own.menubar = &s_menubar;
    window_chrome.release(&own);
}

const WindowMenubar *gui_chrome_menubar_state(void)
{
    return &s_menubar;
}

void gui_chrome_menubar_titles_layout(const WindowMenubarBarCfg *args)
{
    WindowMenubarBarCfg own = *args;
    own.menubar = &s_menubar;
    window_menubar_bar.titles_layout(&own);
}

void gui_chrome_menubar_menus_layout(const WindowMenubarBarCfg *args)
{
    WindowMenubarBarCfg own = *args;
    own.menubar = &s_menubar;
    window_menubar_bar.menus_layout(&own);
}

unsigned int gui_chrome_menubar_hit(const WindowMenubarXCfg *args)
{
    WindowMenubarXCfg own = *args;
    own.menubar_read = &s_menubar;
    return window_menubar_x.hit(&own);
}

int gui_chrome_menubar_move(const WindowMenubarGlyphsFrameXCfg *args)
{
    WindowMenubarGlyphsFrameXCfg own = *args;
    own.menubar = &s_menubar;
    return window_menubar_glyphs_frame_x.move(&own);
}

int gui_chrome_menubar_wheel(const WindowMenubarGlyphsFrameXCfg *args)
{
    WindowMenubarGlyphsFrameXCfg own = *args;
    own.menubar = &s_menubar;
    return window_menubar_glyphs_frame_x.wheel(&own);
}

void gui_chrome_menubar_titles_draw(const WindowMenubarGlyphsFrameCfg *args)
{
    WindowMenubarGlyphsFrameCfg own = *args;
    own.menubar_read = &s_menubar;
    window_menubar_glyphs_frame.titles_draw(&own);
}

void gui_chrome_menubar_menus_draw(const WindowMenubarGlyphsFrameCfg *args)
{
    WindowMenubarGlyphsFrameCfg own = *args;
    own.menubar_read = &s_menubar;
    window_menubar_glyphs_frame.menus_draw(&own);
}

int gui_chrome_menubar_item_rect(const WindowMenubarItemCfg *args)
{
    WindowMenubarItemCfg own = *args;
    own.menubar = &s_menubar;
    return window_menubar_item.item_rect(&own);
}

int gui_chrome_sides_follow(const SidesCfg *args)
{
    SidesCfg own = *args;
    own.sides = &s_chrome.sides;
    own.side_menu = &s_chrome.side_menu;
    return window_sides.follow(&own);
}

int gui_chrome_sides_press(const SidesCfg *args)
{
    SidesCfg own = *args;
    own.sides = &s_chrome.sides;
    own.side_menu = &s_chrome.side_menu;
    return window_sides.press(&own);
}

void gui_chrome_sides_settle(const SidesCfg *args)
{
    SidesCfg own = *args;
    own.sides = &s_chrome.sides;
    own.side_menu = &s_chrome.side_menu;
    window_sides.settle(&own);
}

void gui_chrome_set_stages_stale(const GuiChromeCfg *args)
{
    s_chrome.stages_stale = args->on;
}

void gui_chrome_set_motion_system(const GuiChromeCfg *args)
{
    s_chrome.motion_system = args->on;
}

void gui_chrome_set_autohide_wanted(const GuiChromeCfg *args)
{
    s_chrome.autohide_wanted = args->on;
}

void gui_chrome_set_strip_edge(const GuiChromeCfg *args)
{
    s_chrome.strip_edge = args->on;
}

void gui_chrome_set_system_title(const GuiChromeCfg *args)
{
    s_chrome.system_title = args->on;
}

void gui_chrome_set_sides_open(const GuiChromeCfg *args)
{
    s_chrome.sides.held = args->on;
}

void gui_chrome_set_top_tool_pointed(const GuiChromeCfg *args)
{
    s_chrome.top_menu_tool_pointed = args->value;
}

void gui_chrome_set_pressed(const GuiChromeCfg *args)
{
    s_chrome.pressed = args->value;
}

void gui_chrome_set_tools_lit(const GuiChromeCfg *args)
{
    s_chrome.side_menu.window_lit = args->value;
}

void gui_chrome_set_tools_signal(const GuiChromeCfg *args)
{
    s_chrome.side_menu.marks_signal = args->value;
}

void gui_chrome_set_tools_error(const GuiChromeCfg *args)
{
    s_chrome.side_menu.marks_error = args->value;
}
