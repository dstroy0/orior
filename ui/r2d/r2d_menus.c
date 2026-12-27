// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_menus.c: the menu bar of r2d and its open menus
#include "game/game_camera.h"
#include "r2d_parts.h"

// The menu bar of r2d, on the thread of the window. It is the menu bar of tab (ui/gui/src/menubar.h) over
// the catalog of r2d (commands.json), with the titles of the Unity editor. The calls stand in the order of tab
// (window.c in ui/gui/src).
//
// A press on a title opens its menu, and a press on a row runs its command. A press on neither closes each open menu.
// A right press on the Hierarchy opens the menu of the row at the pointer, as in the Unity editor.
//
// Alt with the first letter of a title opens its menu, and the arrows, Enter and Escape work in an open menu. A row
// that is of no use to the file on show does nothing and shows faded

// the open menus placed under their titles or beside their rows, and a frame owed
static void menus_placed(R2d *r2d)
{
    EMBED_CALL(window_menubar_bar.menus_layout, WindowMenubarBarCfg, .menubar = &r2d->menubar, .frame = &r2d->frame);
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

// The command of the row `chosen` run. A row that r2d fills has the whole path of its file as its words. The words of a
// row of the catalog are the help of its command, and the command then asks for its own
static void menus_chosen_run(R2d *r2d, const CommandLineItem *chosen)
{
    // the texts of a row stand until the next read of a row, and the command can read one
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, chosen->args);
    (void)mmgr_line_finish(&line);
    const char *const words[1u] = {path};
    const int given = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = path) != 0ULL;
    (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = chosen->command, .words = given ? words : EMBED_NULL,
                     .count = given ? 1u : 0u, .asking = 1);
}

int r2d_item_disabled(const CommandLineItem *item)
{
    // the skeleton view takes the commands of its hotkeys
    const int barred = r2d_hotkey_barred(r2d_state(), item->command);
    if (barred != REACH_NONE)
    {
        return barred;
    }
    const int packages = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = item->command, .other = R2D_COMMAND_PACKAGE,
                                    .cap = LABEL_MAX_LEN);
    return !EMBED_CALL(r2d_command_named, R2dReadCfg, .text = item->command) || (packages && r2d_state()->game) ||
           EMBED_CALL(r2d_toolbar_off, R2dReadCfg, .r2d = r2d_state(), .text = item->command) ||
           EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = item->command);
}

void r2d_menus_closed(const R2dCfg *args)
{
    menus_shut(args->r2d);
}

int r2d_menus_pressed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    unsigned int level = 0u;
    unsigned int index = 0u;
    const unsigned int hit = r2d_menus_hit(r2d, args->input, &level, &index);
    if (hit == WINDOW_HIT_NONE)
    {
        menus_shut(r2d);
        return 0;
    }
    if (args->input->button != BUTTON_LEFT)
    {
        return 1;
    }
    if (hit == WINDOW_HIT_MENU_TITLE)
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
        menus_chosen_run(r2d, &chosen);
    }
    return 1;
}

void r2d_menus_popped(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame,
                                          .x = input->x, .y = input->y);
    if (EMBED_CALL(window_work.menu, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame, .index = index,
                   .x = input->x, .y = input->y))
    {
        menus_own_open(&(MenusCfg){
            .rows = EMBED_NULL, .count = menus_own_count(), .place = MENU_PLACE_POINT, .x = input->x, .y = input->y});
        menus_placed(r2d);
    }
}

void r2d_menus_moved(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    r2d->owed = EMBED_CALL(window_menubar_glyphs_frame_x.move, WindowMenubarGlyphsFrameXCfg, .menubar = &r2d->menubar,
                           .frame = &r2d->frame, .x = args->input->x, .y = args->input->y) ||
                r2d->owed;
    unsigned int level = 0u;
    unsigned int index = 0u;
    const unsigned int hit = r2d_menus_hit(r2d, args->input, &level, &index);
    if (hit == WINDOW_HIT_MENU_TITLE)
    {
        menus_title_move(&(MenusCfg){.at = index});
        menus_placed(r2d);
    }
    else if (hit == WINDOW_HIT_MENU_ROW)
    {
        menus_row_move(&(MenusCfg){.level = level, .at = index});
        menus_placed(r2d);
    }
}

int r2d_menus_wheeled(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    if (EMBED_CALL(window_menubar_glyphs_frame_x.wheel, WindowMenubarGlyphsFrameXCfg, .menubar = &r2d->menubar,
                   .frame = &r2d->frame, .x = input->x, .y = input->y, .rows = input->rows))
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
        menus_chosen_run(r2d, &chosen);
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
