// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_menus.c: the menu bar of r2d, on the thread of the window. It is the menu bar of tab (ui/gui/src/menubar.h) over
// the catalog of r2d (commands.json), with the titles of the Unity editor. The calls stand in the order of tab
// (window_input.c, window_step.c, window_pointer.c and window_tabs.c in ui/gui/src).
//
// A press on a title opens its menu, and a press on a row runs its command. A press on neither closes each open menu.
// A right press on the Hierarchy opens the menu of the row at the pointer, as in the Unity editor.
//
// Alt with the first letter of a title opens its menu, and the arrows, Enter and Escape work in an open menu. A row
// that is of no use to the file on show does nothing and shows faded
#include "../gui/src/thread.h"
#include "game/game_camera.h"
#include "r2d.h"
#include "view/skeletonview.h"

// the open menus placed under their titles or beside their rows, and a frame owed
static void menus_placed(R2d *r2d)
{
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = &r2d->menubar, .glyphs = &r2d->glyphs,
               .frame = &r2d->frame);
    r2d->owed = 1;
}

// each open menu closed, and a frame owed where one was open
static void menus_shut(R2d *r2d)
{
    if (menus_levels() != 0u)
    {
        menus_close(&(MenusCfg){.level = 0u});
        r2d->owed = 1;
    }
}

// What the place x, y is on, one of CLI_HIT_*. The level of the menu goes into `level`, and the place of the title or
// of the row into `index`
static unsigned int menus_hit(const R2d *r2d, const Input *input, unsigned int *level, unsigned int *index)
{
    return EMBED_CALL(gui_menubar_x.hit, GuiMenubarXCfg, .menubar_read = &r2d->menubar, .scale = r2d->frame.scale,
                      .x = input->x, .y = input->y, .level = level, .index = index);
}

int r2d_command_named(const R2dCfg *args)
{
    CommandLineItem item;
    const unsigned int titles = menu_titles();
    for (unsigned int at = 0u; at < titles; at += 1u)
    {
        if (command_line_menu_command(&(CommandsMenuCfg){
                .menu = menu_title_menu(&(MenusCfg){.at = at}), .word_text = args->text, .item = &item}))
        {
            return 1;
        }
    }
    // a popup menu stands on no title of the bar, and the settings of Preferences are in one
    return menus_named(&(MenusCfg){.name = args->text, .item = &item}) && (item.setting == 0);
}

int r2d_item_disabled(const CommandLineItem *item)
{
    // a skeleton takes Frame Selected too (r2d_chrome.c)
    if ((g_r2d.work.open == &r2d_skeletonview_table) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = item->command, .other = GAME_CAMERA_FRAME, .cap = LABEL_MAX_LEN))
    {
        return 0;
    }
    return !EMBED_CALL(r2d_command_named, R2dCfg, .text = item->command) ||
           EMBED_CALL(r2d_toolbar_off, R2dCfg, .r2d = &g_r2d, .text = item->command) ||
           EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = item->command);
}

void r2d_menus_laid(const R2dCfg *args)
{
    const GuiMenubar *const menubar = &args->r2d->menubar;
    const unsigned int titles = menu_titles();
    const int folded = menubar->folded_from < titles;
    menus_bar(&(MenusCfg){.displayed = folded ? menubar->folded_from : titles, .folded = folded});
}

void r2d_menus_closed(const R2dCfg *args)
{
    menus_shut(args->r2d);
}

unsigned int r2d_menus_clients(const R2dCfg *args)
{
    const GuiMenubar *const menubar = &args->r2d->menubar;
    unsigned int clients = 0u;
    for (unsigned int at = 0u; at < menubar->titles; at += 1u)
    {
        args->rects_out[clients] = menubar->title[at].rect;
        clients += 1u;
    }
    const unsigned int levels = menus_levels();
    for (unsigned int level = 0u; (level < levels) && (level < MENUBAR_MENU_LEVELS); level += 1u)
    {
        args->rects_out[clients] = menubar->menu_rect[level];
        clients += 1u;
    }
    return clients;
}

int r2d_menus_holds(const R2dCfg *args)
{
    unsigned int level = 0u;
    unsigned int index = 0u;
    return menus_hit(args->r2d, args->input, &level, &index) != CLI_HIT_NONE;
}

int r2d_menus_pressed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    unsigned int level = 0u;
    unsigned int index = 0u;
    const unsigned int hit = menus_hit(r2d, args->input, &level, &index);
    if (hit == CLI_HIT_NONE)
    {
        menus_shut(r2d);
        return 0;
    }
    if (args->input->button != BUTTON_LEFT)
    {
        return 1;
    }
    if (hit == CLI_HIT_MENU_TITLE)
    {
        menus_title_press(&(MenusCfg){.at = index});
        menus_placed(r2d);
        return 1;
    }
    CommandLineItem chosen;
    const int chose =
        (level < menus_levels()) && menus_row_press(&(MenusCfg){.level = level, .at = index, .chosen = &chosen});
    menus_placed(r2d);
    if (chose)
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = chosen.command, .asking = 1);
    }
    return 1;
}

void r2d_menus_popped(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame,
                                          .glyphs = &r2d->glyphs, .x = input->x, .y = input->y);
    if (EMBED_CALL(window_work.menu, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                   .index = index, .x = input->x, .y = input->y))
    {
        menus_own_open(&(MenusCfg){
            .rows = NULL, .count = menus_own_count(), .place = MENU_PLACE_POINT, .x = input->x, .y = input->y});
        menus_placed(r2d);
    }
}

void r2d_menus_moved(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    r2d->owed = EMBED_CALL(gui_menubar_glyphs_frame_x.move, GuiMenubarGlyphsFrameXCfg, .menubar = &r2d->menubar,
                           .glyphs = &r2d->glyphs, .frame = &r2d->frame, .x = args->input->x, .y = args->input->y) ||
                r2d->owed;
    unsigned int level = 0u;
    unsigned int index = 0u;
    const unsigned int hit = menus_hit(r2d, args->input, &level, &index);
    if (hit == CLI_HIT_MENU_TITLE)
    {
        menus_title_move(&(MenusCfg){.at = index});
        menus_placed(r2d);
    }
    else if (hit == CLI_HIT_MENU_ROW)
    {
        menus_row_move(&(MenusCfg){.level = level, .at = index});
        menus_placed(r2d);
    }
}

int r2d_menus_wheeled(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    if (EMBED_CALL(gui_menubar_glyphs_frame_x.wheel, GuiMenubarGlyphsFrameXCfg, .menubar = &r2d->menubar,
                   .glyphs = &r2d->glyphs, .frame = &r2d->frame, .x = input->x, .y = input->y, .rows = input->rows))
    {
        r2d->owed = 1;
        return 1;
    }
    menus_shut(r2d);
    return 0;
}

int r2d_menus_keyed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    CommandLineItem chosen;
    int chose = 0;
    if (!command_line_menus_key(&(MenusCfg){.name = args->text, .chosen = &chosen, .chose = &chose}))
    {
        return 0;
    }
    menus_placed(r2d);
    if (chose)
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = chosen.command, .asking = 1);
    }
    return 1;
}

void r2d_menus_ticked(const R2dCfg *args)
{
    if (menus_rest())
    {
        menus_placed(args->r2d);
    }
}
