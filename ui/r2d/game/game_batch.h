// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_batch.h: the light batches of the frame, inside the game editor alone (game_editor.h). Two layers side by side
// are in one batch where each lamp and each edge acts on both or on neither (game_batch.c). Each call here keeps no
// state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_BATCH_H
#define R2D_GAME_BATCH_H
#include "../../../includes/graphics/compositor/compositor.h"
#include "game_editor.h"
#include "game_lens.h"

// The light batches of the frame in the game editor, inside the editor alone (game_editor.h). A batch is
// a run of layers of the room with the same lamps and the same casters, as Unity shows its batches. Each batch gives a
// row, then a row for each lamp that lights it. The row of a lamp holds the kind of its light, and the counts of its
// tiles and of its edges (game_editor.c)

typedef struct GameBatchCfg GameBatchCfg;

struct GameBatchCfg
{
    Reddo2dRunner *runner;
    unsigned int index;
    R2dGameEditorRow *row_out;
    R2dGameEditorShown *shown_out;
    const GameLens *lens;
};

// A row: its kind, a R2D_GAME_EDITOR_ROW_* kind, and its batch. For a lamp, its place among the lamps of the surface,
// and its light in the game. Then the counts of its tiles and of its edges
typedef struct
{
    unsigned int kind;
    unsigned int batch;
    unsigned int lamp;
    unsigned int light;
    unsigned int tiles;
    unsigned int edges;
} GameBatchRow;

// The bits of the layers of each batch of the surface `surface` into the REDDO2D_ROOM_LAYERS words of `layers_out`.
// The count of the batches is the answer
unsigned int game_batch_layers(const CompositorSurface *surface, embed_u32 *layers_out);

// the first layer of the batch with the bits `layers`, which are not 0
unsigned int game_batch_first_layer(embed_u32 layers);

// 1 where the batch before or after `batch` among the `batches` batches of `layers` is there and the lamp with the bits
// `lamp_layers` does not light it
int game_batch_lamp_parts(const embed_u32 *layers, unsigned int batches, unsigned int batch, embed_u32 lamp_layers);

// The value of the row of the batch `batch` with the bits `layers` into `value`: its number, then the word of each of
// its layers. The length of the value is the answer
unsigned int game_batch_value(embed_u32 layers, unsigned int batch, char *value);

// The value of the row `row` of a lamp of the light `light` into `value`. The value is the kind of the light, then the
// counts of the tiles and of the edges of the row. The length of the value is the answer
unsigned int game_batch_lamp_value(const Reddo2dLight *light, const GameBatchRow *row, char *value);

// The place `place` of the drawn view on the frame of the lens `lens`, across, or down where `axis` is 1. The place is
// in 16.16 of a pixel. A pixel of the room has `drawn` pixels of the drawn view
int game_batch_framed(const GameLens *lens, unsigned int drawn, long long place, unsigned int axis);

// the rectangle of the tiles `tiles` of the drawn view on the frame of the lens `lens`, with `drawn` as above
CompositorRect game_batch_tiles_framed(const GameLens *lens, unsigned int drawn, const CompositorRect *tiles);

#endif
