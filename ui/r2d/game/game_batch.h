// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_batch.h: the light batches of the frame in the game editor, inside the editor alone (game_editor.h). A batch is
// a run of layers of the room with the same lamps and the same casters, as Unity shows its batches. Each batch gives a
// row, then a row for each lamp that lights it. The row of a lamp holds the kind of its light, and the counts of its
// tiles and of its edges (game_batch.c)
#ifndef R2D_GAME_BATCH_H
#define R2D_GAME_BATCH_H
#include "../../../includes/reddo/reddo2d/runner.h"
#include "game_editor.h"

typedef struct GameBatchCfg GameBatchCfg;

// the batches opened, or closed where they are open. No row stays, and no lamp stays selected
void game_batch_turned(const GameBatchCfg *args);
// 1 where the batches are open, else 0
int game_batch_open(const GameBatchCfg *args);
// no row and no selected lamp. The batches stay open or closed
void game_batch_cleared(const GameBatchCfg *args);
// The rows of the last draw of `runner`, where the batches are open. The selected lamp stays while its row is a row of
// a lamp
void game_batch_read(const GameBatchCfg *args);
// The row `index` into `row_out`. 1, or 0 past the rows
int game_batch_row(const GameBatchCfg *args);
// The row `index` selected where it is a row of a lamp, and else no row. A press on the selected row selects none. 1
// where the selection changed
int game_batch_pressed(const GameBatchCfg *args);
// The rows, the selected row, its tiles and the count of its edges into `shown_out`, in place of those of the
// inspector. While the batches are not open, only the marks of a closed view go in
void game_batch_shown(const GameBatchCfg *args);
// The edge `index` of the selected lamp into `body_out`, in the pixels of the window. It reads the edges that the last
// game_batch_shown found. 1, or 0 where the lamp has no such edge
int game_batch_edge(const GameBatchCfg *args);

struct GameBatchCfg
{
    Reddo2dRunner *runner;
    unsigned int index;
    R2dGameEditorRow *row_out;
    R2dGameEditorBody *body_out;
    R2dGameEditorShown *shown_out;
};

#endif
