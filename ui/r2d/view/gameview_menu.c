// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_menu.c: the rows of the menus of a right press (gameview_menu.h). The rows come from the catalog by their
// commands, as those of the menu of the editor of tab do (ui/gui/src/window.c). Thus each has its label, its keys
// and its gray state from there. The module takes no memory
#include "gameview_menu.h"

#include "../../../includes/program/command_line/commands.h"

// the own rows of the menus begun with the `count` commands `items`, where a "-" is a line between two groups
static void menu_put(const char *const *items, unsigned int count)
{
    menus_own_begin();
    for (unsigned int item = 0u; item < count; item += 1u)
    {
        if (items[item][0] == '-')
        {
            menus_own_line();
        }
        else
        {
            (void)menus_own_named(&(MenusCfg){.command = items[item], .item_args = ""});
        }
    }
}

// the rows `items_`, which the menus have the room for
#define MENU_PUT(items_)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        _Static_assert((sizeof(items_) / sizeof((items_)[0])) <= MENU_OWN_ROWS,                                        \
                       "the rows pass the room of the menus");                                                         \
        menu_put((items_), (unsigned int)(sizeof(items_) / sizeof((items_)[0])));                                      \
    } while (0)

void gameview_menu_tree(void)
{
    static const char *const s_items[] = {"cut",
                                          "copy",
                                          "paste",
                                          "paste-as-child-world",
                                          "paste-as-child-local",
                                          "-",
                                          "rename",
                                          "duplicate",
                                          "delete",
                                          "-",
                                          "set-as-first-sibling",
                                          "set-as-last-sibling",
                                          "set-as-default-parent",
                                          "clear-default-parent",
                                          "-",
                                          "create-empty",
                                          "create-empty-child",
                                          "create-empty-parent",
                                          "-",
                                          "freeform-light-2d",
                                          "sprite-light-2d",
                                          "spot-light-2d",
                                          "global-light-2d"};
    MENU_PUT(s_items);
}

void gameview_menu_scene(int picked)
{
    static const char *const s_items[] = {"cut",
                                          "copy",
                                          "paste",
                                          "duplicate",
                                          "delete",
                                          "-",
                                          "frame-selected",
                                          "lock-view-to-selected",
                                          "align-view-to-selected",
                                          "move-to-view",
                                          "align-with-view",
                                          "isolate",
                                          "-",
                                          "light-2d",
                                          "shadow-caster-2d",
                                          "composite-shadow-caster-2d",
                                          "-",
                                          "center-on-children",
                                          "push-to-grid",
                                          "move-grid-to-handle-position",
                                          "reset-grid-to-world"};
    static const char *const s_room[] = {
        "paste",           "-", "create-empty",       "freeform-light-2d", "sprite-light-2d", "spot-light-2d",
        "global-light-2d", "-", "reset-grid-to-world"};
    if (picked)
    {
        MENU_PUT(s_items);
    }
    else
    {
        MENU_PUT(s_room);
    }
}
