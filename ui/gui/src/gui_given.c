// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_given.c: what the window last gave each part (gui_given.h)
#include "gui_given.h"
#include "cellularum_laboro/cellularum_laboro.h"

static GuiGiven s_given = {.view = -1, .beside = -1};

const GuiGiven *gui_given_state(void)
{
    return &s_given;
}

void gui_given_clear(void)
{
    s_given = (GuiGiven){.view = -1, .beside = -1};
}

int gui_given_view(const GuiGivenCfg *args)
{
    const int moved = args->view != s_given.view;
    s_given.view = args->view;
    s_given.map = s_given.map && !moved;
    return moved;
}

int gui_given_size(const GuiGivenCfg *args)
{
    const int moved = (args->rows != s_given.rows) || (args->columns != s_given.columns);
    s_given.rows = args->rows;
    s_given.columns = args->columns;
    return moved;
}

int gui_given_beside(const GuiGivenCfg *args)
{
    if (args->view < 0)
    {
        s_given.beside = -1;
        return 0;
    }
    const int moved = (args->view != s_given.beside) || (args->rows != s_given.beside_rows) ||
                      (args->columns != s_given.beside_columns);
    s_given.beside = args->view;
    s_given.beside_rows = args->rows;
    s_given.beside_columns = args->columns;
    return moved;
}

int gui_given_map(const GuiGivenCfg *args)
{
    const int moved = !s_given.map || (args->first != s_given.map_first) || (args->last != s_given.map_last);
    s_given.map = 1;
    s_given.map_first = args->first;
    s_given.map_last = args->last;
    return moved;
}

int gui_given_colors(const GuiGivenCfg *args)
{
    const char *const key = (args->key != EMBED_NULL) ? args->key : "";
    s_given.recolored = (args->key == EMBED_NULL) || (args->serial != s_given.colors_serial) ||
                        !cellul.eq(&(CatenaFinitaCfg){.src = s_given.colors_key, .other = key, .cap = NAME_MAX_LEN});
    s_given.colors_serial = args->serial;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_given.colors_key, .src = key, .cap = NAME_MAX_LEN});
    return s_given.recolored;
}

int gui_given_terminal(const GuiGivenCfg *args)
{
    unsigned int *const columns = &s_given.terminal_columns[args->view];
    unsigned int *const rows = &s_given.terminal_rows[args->view];
    const int moved = (args->columns != *columns) || (args->rows != *rows);
    *columns = args->columns;
    *rows = args->rows;
    return moved;
}
