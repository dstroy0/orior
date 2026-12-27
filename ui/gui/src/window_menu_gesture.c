// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_menu_gesture.c: the gesture of the system for a menu, which opens the menu of what is under the pointer
// (window_menu_gesture.h)
#include "window_menu_gesture.h"
#include "gui_work.h"
#include "window_frame.h"
#include "window_hits.h"
#include "window_menu_choices.h"
#include "window_own.h"

// The system's gesture for a menu. The open menus close first, and the menu of what is at the pointer opens there. No
// menu opens on an open menu. The terminal's panel gives its own for every place on it. Then a tab's, the side_menu's,
// the editor's, and the displayed pane's table's for a row of it or for the pane off its rows
void window_menu(const InputHandlerCfg *args)
{
    const WindowWindow *const window = args->window;
    const int x = args->input->x;
    const int y = args->input->y;
    // the menu of a right press that a view of the work took goes nowhere
    if ((args->input->button == BUTTON_RIGHT) && gui_press.menu_take())
    {
        return;
    }
    GuiWindowHit asked = {WINDOW_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = x, .y = y, .hit = &asked);
    if (asked.hit == WINDOW_HIT_MENU_ROW)
    {
        return;
    }
    EMBED_CALL(window_menus_close, GuiWindowCtx, .window_read = window);
    int built = 0;
    if ((asked.hit >= GUI_HIT_TERMINAL) && (asked.hit <= GUI_HIT_TERMINAL_PANEL))
    {
        menus_own_open(&(MenusCfg){
            .rows = terminal_tabs_menu(), .count = TERMINAL_MENU_ROWS, .place = MENU_PLACE_POINT, .x = x, .y = y});
        EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
        return;
    }
    if ((asked.hit == GUI_HIT_TAB) || (asked.hit == GUI_HIT_TAB_CLOSE))
    {
        built = EMBED_CALL(window_tab_menu, GuiWindowCtx, .at = asked.index);
    }
    else if (asked.hit == GUI_HIT_TAB_GROUP)
    {
        built = EMBED_CALL(window_group_menu, GuiWindowCtx, .at = asked.index);
    }
    else if (asked.hit == GUI_HIT_TOOL)
    {
        built = EMBED_CALL(window_strip_menu, GuiWindowCtx, .at = asked.index);
    }
    else if ((asked.hit == WINDOW_HIT_NONE) &&
             EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.side_menu, .x = x, .y = y))
    {
        built = EMBED_CALL(window_strip_menu, GuiWindowCtx, .at = cli_view_tools_count);
    }
    else if ((asked.hit == GUI_HIT_EDITOR) || (asked.hit == GUI_HIT_GUTTER))
    {
        built = EMBED_CALL(window_editor_menu, GuiWindowCtx, .window_read = window);
    }
    else if (asked.hit == GUI_HIT_WORK)
    {
        built = EMBED_CALL(window_work.menu, WorkCfg, .work_read = gui_work.here(), .frame = &window->frame,
                           .index = asked.index, .x = x, .y = y);
    }
    else if ((asked.hit == GUI_HIT_PANE_ROW) || (asked.hit == GUI_HIT_PANE_ACTION) ||
             ((asked.hit == WINDOW_HIT_NONE) &&
              EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.side, .x = x, .y = y)))
    {
        built = EMBED_CALL(
            gui_pane.menu, GuiPaneCfg, .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
            .row = (asked.hit == GUI_HIT_PANE_ROW) ? asked.index : GUI_PANE_OFF_ROWS, .root = command_line_root());
    }
    else if ((asked.hit == GUI_HIT_RIGHT_ROW) || (asked.hit == GUI_HIT_RIGHT_ACTION) ||
             ((asked.hit == WINDOW_HIT_NONE) &&
              (EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window) != EMBED_NULL) &&
              EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.right, .x = x, .y = y)))
    {
        built = EMBED_CALL(
            gui_pane.menu, GuiPaneCfg, .table = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window),
            .row = (asked.hit == GUI_HIT_RIGHT_ROW) ? asked.index : GUI_PANE_OFF_ROWS, .root = command_line_root());
    }
    else if ((asked.hit == GUI_HIT_FOOT_ROW) || (asked.hit == GUI_HIT_FOOT_ACTION) ||
             ((asked.hit == WINDOW_HIT_NONE) &&
              (EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window) != EMBED_NULL) &&
              EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.terminal, .x = x, .y = y)))
    {
        built = EMBED_CALL(
            gui_pane.menu, GuiPaneCfg, .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
            .row = (asked.hit == GUI_HIT_FOOT_ROW) ? asked.index : GUI_PANE_OFF_ROWS, .root = command_line_root());
    }
    if (built)
    {
        menus_own_open(
            &(MenusCfg){.rows = EMBED_NULL, .count = menus_own_count(), .place = MENU_PLACE_POINT, .x = x, .y = y});
        EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
    }
}
