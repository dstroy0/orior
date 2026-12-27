// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_control_places.c: the place on the window of a control that the pointer command names
// (window_control_places.h)
#include "window_control_places.h"
#include "gui_chrome.h"
#include "window_frame.h"
#include "window_own.h"

// Find the row of `table_read` in the pane `at` whose text is `name`. Put its rectangle into `rect_out` and return 1.
// If the row is out of view, scroll the pane to it first. Return 0 if no row has that text.
static int window_pane_row_named(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const GuiPaneTable *const table = args->table_read;
    const unsigned int pane_number = args->at + 1u;
    const GuiPaneCfg shape = {
        .table = table, .pane_number = pane_number, .frame = &window->frame, .root = command_line_root()};
    const unsigned int count = (table->rows != EMBED_NULL) ? table->rows(&shape) : 0u;
    const unsigned long long wanted = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = PATH_MAX_LEN});
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        unsigned long long length = 0ULL;
        GuiPaneCfg each = shape;
        each.row = row;
        each.length_out = &length;
        const char *const text = gui_pane.row_text(&each);
        if ((text == EMBED_NULL) || (length != wanted) ||
            (memor.cmp(&(MemoriaCfg){.src = text, .other = args->name, .bytes = length}) != 0))
        {
            continue;
        }
        const Rect region = gui_pane.region(&shape);
        const int top = gui_pane.rows_top(&shape);
        Rect rect = gui_pane.row_rect(&each);
        if ((rect.y < top) || (rect.y + rect.height > region.y + region.height))
        {
            EMBED_CALL(gui_pane_record.scroll_set, GuiPaneCfg, .pane_number = pane_number, .scroll_rows = row);
            rect = gui_pane.row_rect(&each);
            gui_redraw.owe();
        }
        *args->rect_out = rect;
        return 1;
    }
    return 0;
}

// Find the control of the type `key` with the name `name`, as the pointer command's `to` names one. Put its
// rectangle into `rect_out` and return 1. Return 0 if the window has no such control.
//
// The types are a strip tool, a bar tool, a menu, an item, a tab, a window control, the grip, a row and an action. A
// tool and a tab go by name, and a menu by its title. An item goes by the command it runs, to the next control on the
// way to it. That is its menu's title, the row whose items hold it, or its own row.
//
// A window control is minimize, maximize or close. The grip is the foot panel's top line. A row of the side pane or the
// foot pane goes by its text, and a pane head's action by its label.
int window_control_rect(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const WindowFrame *const frame = &window->frame;
    const char *const type = args->key;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "tool"))
    {
        const unsigned int at = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = name);
        if (at == cli_view_tools_count)
        {
            return 0;
        }
        *args->rect_out = EMBED_CALL(window_side_menu.button, SideMenuCfg,
                                     .side_menu_read = &gui_chrome_record.state()->side_menu, .frame = frame, .at = at);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "bar"))
    {
        for (unsigned int which = 0u; window_own_top_tool(which) != EMBED_NULL; which += 1u)
        {
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = window_own_top_tool(which)->name))
            {
                *args->rect_out = EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = frame, .which = which);
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "item"))
    {
        return EMBED_CALL(gui_chrome_menubar.item_rect, WindowMenubarItemCfg, .scale = frame->scale, .command = name,
                          .rect_out = args->rect_out);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "menu"))
    {
        for (unsigned int at = 0u; at < gui_chrome_menubar.state()->titles; at += 1u)
        {
            const char *const title = menu_title_text(
                &(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = gui_chrome_menubar.state()->title[at].menu})});
            if ((title != EMBED_NULL) && EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = title))
            {
                *args->rect_out = gui_chrome_menubar.state()->title[at].rect;
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "tab"))
    {
        for (unsigned int at = 0u; at < editor_view_count(); at += 1u)
        {
            unsigned long long length = 0ULL;
            const char *const tab = EMBED_CALL(gui_tabs.tab_name, GuiTabsCfg, .at = at, .length = &length);
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = tab))
            {
                *args->rect_out = EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .frame = frame, .at = at);
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "control"))
    {
        static const char *const s_controls[CONTROL_NONE] = {
            [CONTROL_MINIMIZE] = "minimize", [CONTROL_MAXIMIZE] = "maximize", [CONTROL_CLOSE] = "close"};
        for (unsigned int which = 0u; which < CONTROL_NONE; which += 1u)
        {
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = s_controls[which]))
            {
                *args->rect_out = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = which);
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "grip"))
    {
        if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->terminal))
        {
            return 0;
        }
        *args->rect_out = (Rect){frame->terminal.x, frame->terminal.y, frame->terminal.width, 1};
        return 1;
    }
    const int row = EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "row");
    if (!row && !EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "action"))
    {
        return 0;
    }
    // Try the side pane first, then the foot pane, then the pane of the side at the right.
    const GuiPaneTable *const tables[3] = {EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                                           EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
                                           EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window)};
    const int indexes[3] = {gui_chrome_record.state()->side_menu.panes->displayed,
                            gui_chrome_record.state()->side_menu.panes->foot,
                            gui_chrome_record.state()->side_menu.panes->right};
    for (unsigned int part = 0u; part < 3u; part += 1u)
    {
        const GuiPaneTable *const table = tables[part];
        const int index = indexes[part];
        if ((table == EMBED_NULL) || (index < 0))
        {
            continue;
        }
        // The tool shown is one of the tools.
        const unsigned int at = (unsigned int)index;
        if (row)
        {
            if (EMBED_CALL(window_pane_row_named, GuiWindowCtx, .window_read = window, .table_read = table, .at = at,
                           .name = name, .rect_out = args->rect_out))
            {
                return 1;
            }
            continue;
        }
        const unsigned int which = EMBED_CALL(gui_pane.action_named, GuiPaneCfg, .table = table, .name = name);
        if (which == 0u)
        {
            continue;
        }
        const Rect rect = EMBED_CALL(gui_pane.action_rect, GuiPaneCfg, .table = table, .pane_number = at + 1u,
                                     .frame = frame, .which = which, .root = command_line_root());
        if (rect.width != 0)
        {
            *args->rect_out = rect;
            return 1;
        }
    }
    return 0;
}
