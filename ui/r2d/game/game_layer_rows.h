// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_layer_rows.h: the rows of the layers of the map of the room in the inspector of the game editor, which
// game_inspector.c alone reaches (game_layer_rows.c). Each layer shows its offset, its parallax, its opacity, whether
// it is visible, and its tint, as the file of the map gives them. A write goes into the view of the map as one step of
// the undo
#ifndef R2D_GAME_LAYER_ROWS_H
#define R2D_GAME_LAYER_ROWS_H
#include "../../../includes/reddo/reddo2d/play.h"
#include "game_editor.h"

typedef struct GameLayerRowsCfg GameLayerRowsCfg;

// The rows of the layers of the map of the room `room` of `play_read`: the order of each layer and its
// REDDO2D_MAP_KEYS keys. Where `layer` is not REDDO2D_NONE, the rows are those of that layer alone.
// Each layer is a section of the inspector from its first row (game_sections.h). The text of the map comes from its
// view where one is open, else from the disk. A play with no map, or a text that does not read, leaves no rows. `first`
// is the row of the inspector of the first of them
void game_layer_rows_read(const GameLayerRowsCfg *args);
// the rows gone
void game_layer_rows_cleared(const GameLayerRowsCfg *args);
// the count of the rows
unsigned int game_layer_rows_count(const GameLayerRowsCfg *args);
// The row `index` into `row_out`. 1, or 0 past the rows
int game_layer_rows_row(const GameLayerRowsCfg *args);
// The `field_length` bytes of `field` written as the value of the row `index`, into the view of the map. The write
// opens the view where none is open. An empty field takes out a key that the file gives, and the layer takes its
// default. 1 where the view took the write, else 0
int game_layer_rows_entered(const GameLayerRowsCfg *args);

struct GameLayerRowsCfg
{
    const Reddo2dPlay *play_read;
    unsigned int room;
    unsigned int layer;
    unsigned int first;
    unsigned int index;
    R2dGameEditorRow *row_out;
    const char *field;
    unsigned int field_length;
};

#endif
