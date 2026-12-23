// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_menu.h: the rows of the menus of a right press on the game view, as in the Unity editor. Each row comes from
// the catalog by its command (gameview_menu.c)
#ifndef R2D_GAMEVIEW_MENU_H
#define R2D_GAMEVIEW_MENU_H

// the rows of the menu of the Hierarchy, as the own rows of the menus
void gameview_menu_tree(void);
// The rows of the menu of the Scene, as the own rows of the menus. With `picked` 1 they are those of the selected
// instance, and with 0 those of the room
void gameview_menu_scene(int picked);

#endif
