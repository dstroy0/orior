// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_layer_rows.h: the rows of the layers of the map of the room in the inspector of the game editor, which
// game_inspector.c alone reaches (game_layer_rows.c). Each layer shows its offset, its parallax, its opacity, whether
// it is visible, and its tint, as the file of the map gives them. A write goes into the view of the map as one step of
// the undo. Each call here keeps no state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_LAYER_ROWS_H
#define R2D_GAME_LAYER_ROWS_H
#include "game_editor.h"

// The rows of the layers of the map of the room in the inspector of the game editor, which
// game_editor.c alone reaches (game_editor.c). Each layer shows its offset, its parallax, its opacity, whether
// it is visible, and its tint, as the file of the map gives them. A write goes into the view of the map as one step of
// the undo

typedef struct GameLayerRowsCfg GameLayerRowsCfg;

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

// a key and its value as a write puts them, with quotes or an equals sign, and the 0 at the end
#define GAME_LAYER_ROWS_PUT_BYTES (R2D_GAME_EDITOR_VALUE_BYTES + 64u)

// the most digits of an order, which is below REDDO2D_MAP_LAYERS
#define GAME_LAYER_ROWS_ORDER_DIGITS 2u

// The write of a key, laid against the text of the view of the map inside the call that reads it. First the key and
// the value that the row shows. Then the field, the text that goes in and its bytes. Then the line and the unit of
// each end of the span that the text replaces. Last, whether a write is ready
typedef struct
{
    const Reddo2dMapKey *key;
    const R2dGameEditorRow *shown;
    const char *field;
    unsigned int field_length;
    char put[GAME_LAYER_ROWS_PUT_BYTES];
    unsigned long long length;
    Position from;
    Position to;
    int ready;
} GameLayerRowsEntry;

// The move of a layer, laid against the text of the view of the map inside the call that reads it. First the layer
// that moves, its sibling beside it toward the target, and the target. Then whether it moves to a later place. Then
// the cell of the text of the span and its bytes, and the line and the unit of each end of the span
typedef struct
{
    const Reddo2dMapLayerPlace *moved;
    const Reddo2dMapLayerPlace *beside;
    const Reddo2dMapLayerPlace *target;
    int later;
    char *put;
    unsigned int length;
    Position from;
    Position to;
} GameLayerRowsMove;

// The row `row` of the key `key` of a layer, read from the text of the map at `text`. A value past its bound refuses
// the row, and its value holds the reason
void game_layers_row_read(R2dGameEditorRow *row, const Reddo2dMapKey *key, const char *text);

// The row `row` of the order of the layer at `place`, read from the text of the map at `text`. Its value
// is the place of the layer among its siblings
void game_layers_order_read(R2dGameEditorRow *row, const Reddo2dMapLayerPlace *place, const char *text);

// The write of a key laid against the text of the view of the map. The text must still hold the value of the row at
// its place, else no write follows
void game_layers_entry_read(const EachTextLengthCfg *args);

// The move of a layer laid against the text of the view of the map. A move to a later place puts the run of siblings
// after the layer first, then the text between, then the layer. A move to an earlier place puts the layer first, then
// the text between, then the run of siblings before it. The span keeps its bytes
void game_layers_move_read(const EachTextLengthCfg *args);

// The `field_length` bytes at `field` read as an order into `order`. 1, or 0 for an empty field, a byte that is no
// digit, or more digits than an order has
int game_layers_order_of(const char *field, unsigned int field_length, unsigned int *order);

// The layer `steps` siblings from the layer `layer`, later where `later` is 1, else earlier. `places` gives the sibling
// before each layer and `after` the sibling after it. REDDO2D_NONE where the siblings end first
unsigned int game_layers_sibling(const Reddo2dMapLayerPlace *places, const unsigned int *after, unsigned int layer,
                                 unsigned int steps, int later);

// The replace of the view `key` with the `length` bytes at `text` from `from` to `to`. 1 where the view takes it
int game_layers_replaced(const char *key, const char *text, unsigned long long length, Position from, Position to);

#endif
