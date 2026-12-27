// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_given.h: what the window last gave each part that takes a size, lines or colors of it. The window gives a value
// again only where it moved. Each call here keeps the value that it gets, and its answer is 1 where that value moved
// since the last call (gui_given.c)
#ifndef GUI_GIVEN_H
#define GUI_GIVEN_H
#include "../../../includes/base/bounds/bounds.h"
#include "embed_dispatch_layout.h"

typedef struct GuiGivenCfg GuiGivenCfg;

// The view on display at the last take of a frame, -1 for none, and the rows and the columns of the editor. Then the
// view of the second split that last took a size, -1 for none, with that size.
//
// Then the lines of the map, and whether the map has any. Then the text and the serial of its colors that the names and
// the map came from, and whether the last take read them again. Last, the columns and the rows of the two screens of
// the terminal
typedef struct
{
    int view;
    unsigned int rows;
    unsigned int columns;
    int beside;
    unsigned int beside_rows;
    unsigned int beside_columns;
    int map;
    unsigned long long map_first;
    unsigned long long map_last;
    char colors_key[NAME_MAX_LEN];
    unsigned int colors_serial;
    int recolored;
    unsigned int terminal_columns[2];
    unsigned int terminal_rows[2];
} GuiGiven;

// a view by its place, a size, the lines of the map, or the text `key` with the serial of its colors
struct GuiGivenCfg
{
    int view;
    unsigned int rows;
    unsigned int columns;
    unsigned long long first;
    unsigned long long last;
    const char *key;
    unsigned int serial;
};

const GuiGiven *gui_given_state(void);
// nothing given, as the window begins
void gui_given_clear(void);
// the view `view` on display. Another view has no lines of the map yet
int gui_given_view(const GuiGivenCfg *args);
// the rows and the columns of the editor
int gui_given_size(const GuiGivenCfg *args);
// the view `view` of the second split with its rows and its columns. A `view` of -1 has no size of its own
int gui_given_beside(const GuiGivenCfg *args);
// the lines of the map from `first` to `last`
int gui_given_map(const GuiGivenCfg *args);
// The colors of the text `key` at `serial`. A `key` of EMBED_NULL is no text, whose answer is always 1. The answer goes
// to `recolored` too
int gui_given_colors(const GuiGivenCfg *args);
// the columns and the rows of the screen `view` of the terminal, 0 or 1
int gui_given_terminal(const GuiGivenCfg *args);

typedef struct
{
    const GuiGiven *(*state)(void);
    void (*clear)(void);
    int (*view)(const GuiGivenCfg *args);
    int (*size)(const GuiGivenCfg *args);
    int (*beside)(const GuiGivenCfg *args);
    int (*map)(const GuiGivenCfg *args);
    int (*colors)(const GuiGivenCfg *args);
    int (*terminal)(const GuiGivenCfg *args);
} GuiGivenNs;
EMBED_TABLE_LAYOUT(GuiGivenNs, state, clear, view, size, beside, map, colors, terminal);
EMBED_TABLE_STORAGE GuiGivenNs gui_given EMBED_UNUSED = {
    .state = gui_given_state,
    .clear = gui_given_clear,
    .view = gui_given_view,
    .size = gui_given_size,
    .beside = gui_given_beside,
    .map = gui_given_map,
    .colors = gui_given_colors,
    .terminal = gui_given_terminal,
};

#endif
