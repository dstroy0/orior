// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_menu_choices.c: what a choice of a menu or of the quick open runs, and the close of the open menus
// (window_menu_choices.h)
#include "window_menu_choices.h"
#include "window_commands.h"
#include "window_file_opens.h"
#include "window_hits.h"
#include "window_own.h"
#include "window_texts.h"

// The open menus closed, as menu.js closes them on a press or the wheel away from them. They also close as the window
// resizes or its keys go to another window
void window_menus_close(const GuiWindowCtx *args)
{
    if (menus_levels() != 0u)
    {
        menus_close(&(MenusCfg){.level = 0u});
        gui_redraw.owe();
    }
}

// The right button pressed or the wheel turned at x, y. Away from the open menus it closes them, as menu.js closes them
// on any press or wheel outside them. On a menu, or on the bar's titles while the bar's menu is open, it does nothing
void window_menus_away(const GuiWindowCtx *args)
{
    if (menus_levels() == 0u)
    {
        return;
    }
    GuiWindowHit pressed = {WINDOW_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = args->window_read, .x = args->x, .y = args->y,
               .hit = &pressed);
    if ((pressed.hit != WINDOW_HIT_MENU_ROW) && ((pressed.hit != WINDOW_HIT_MENU_TITLE) || (menus_open_title() < 0)))
    {
        EMBED_CALL(window_menus_close, GuiWindowCtx, .window_read = args->window_read);
    }
}

// a menu's choice: the menus laid out again and, `on` where the reader chose an item, the `item`'s command run with
// its keys
void window_menu_chosen(const GuiWindowCtx *args)
{
    EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
    if (args->on)
    {
        // A part's own row runs with the words its args carry, a tab between two of them. A path or an id holds no
        // tab
        const char *const own_word = menus_own_word(&(MenusCfg){.item_args = args->item->args});
        char copied[PATH_MAX_LEN];
        const char *words[GUI_WINDOW_WORDS];
        const unsigned int count = (own_word != EMBED_NULL)
                                       ? EMBED_CALL(window_words_split, GuiWindowCtx, .name = own_word,
                                                    .value_out = copied, .words_out = words, .byte = '\t')
                                       : 0u;
        // a person chose the row, and a command that needs its words asks for them
        EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 1);
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window_own_read(),
                         .name = args->item->command, .item = args->item, .words = words, .count = count);
        EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 0);
    }
}

// What a choice of the quick open opens: a file at its place where it has one, or a command run with its keys
void window_quick_chosen(const GuiWindowCtx *args)
{
    const CliQuickChoice *const choice = args->choice;
    if (choice->type == CLI_QUICK_CHOSE_PATH)
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window_read = window_own_read(), .name = choice->path,
                   .place = choice->placed ? &choice->place : EMBED_NULL);
    }
    else if (choice->type == CLI_QUICK_CHOSE_COMMAND)
    {
        // a person chose the command, and a command that needs its words asks for them
        EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 1);
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window_own_read(), .name = choice->command);
        EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 0);
    }
}
