// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_live_rows.c: the rows of an instance in the Inspector while the game plays (game_live_rows.h). The rows come in
// the order of the words of the `instance` line (game_keys.c): the object, the place, then each key. A table gives the
// variable of each row, and the words of a value go through the grammar of the statements of a game
#include "game_live_rows.h"
#include "game_live.h"

#include "../../../includes/reddo/reddo2d/statement.h"

// the rows before the keys: the object, x and y
#define LIVE_PLACES 3u
#define LIVE_ROWS (LIVE_PLACES + REDDO2D_PLACEMENT_VALUES)

// The variable of each row past that of the object. A place, a scale and a turn are those inside the parent, as on the
// line. An instance with no parent has its values of the room in them
static const unsigned int s_row_variables[LIVE_ROWS] = {
    [1] = REDDO2D_VARIABLE_LOCAL_X,
    [2] = REDDO2D_VARIABLE_LOCAL_Y,
    [LIVE_PLACES + REDDO2D_PLACEMENT_DEPTH] = REDDO2D_VARIABLE_DEPTH,
    [LIVE_PLACES + REDDO2D_PLACEMENT_VISIBLE] = REDDO2D_VARIABLE_VISIBLE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_SPEED] = REDDO2D_VARIABLE_IMAGE_SPEED,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_XSCALE] = REDDO2D_VARIABLE_LOCAL_XSCALE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_YSCALE] = REDDO2D_VARIABLE_LOCAL_YSCALE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_ANGLE] = REDDO2D_VARIABLE_LOCAL_ANGLE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_ALPHA] = REDDO2D_VARIABLE_IMAGE_ALPHA,
    [LIVE_PLACES + REDDO2D_PLACEMENT_ACTIVE] = REDDO2D_VARIABLE_ACTIVE};

// whether the row `row` takes a truth
static int live_truth(unsigned int row)
{
    return (row == (LIVE_PLACES + REDDO2D_PLACEMENT_VISIBLE)) || (row == (LIVE_PLACES + REDDO2D_PLACEMENT_ACTIVE));
}

int game_live_rows_lives(const GameLiveRowsCfg *args)
{
    return (args->index != REDDO2D_NONE) && (args->row != 0u) && (args->row < LIVE_ROWS) &&
           game_live_plays(&(GameLiveCfg){.index = args->index});
}

void game_live_rows_shown(const GameLiveRowsCfg *args)
{
    Reddo2dPlacement live;
    R2dGameEditorRow *const row = args->row_out;
    if (!game_live_placement(&(GameLiveCfg){.index = args->index, .placement_out = &live}))
    {
        row->value[0] = '\0';
        row->length = 0u;
        row->given = 0u;
        row->refused = 1u;
        return;
    }
    VerbaLinea put = mmgr_line_over(row->value, sizeof(row->value));
    if (live_truth(args->row))
    {
        mmgr_line_put(&put, (live.value[args->row - LIVE_PLACES] != 0) ? "true" : "false");
    }
    else
    {
        const embed_i32 fixed =
            (args->row >= LIVE_PLACES) ? live.value[args->row - LIVE_PLACES] : ((args->row == 1u) ? live.x : live.y);
        statement_value_put(&put, (double)fixed / 65536.0);
    }
    // a number and a truth are far below the bound of a value
    row->length = (unsigned int)mmgr_line_finish(&put);
    row->given = 1u;
    row->refused = 0u;
}

unsigned int game_live_rows_entered(const GameLiveRowsCfg *args)
{
    if (args->field_length == 0u)
    {
        return REDDO2D_WORD_COUNT;
    }
    const StatementWord word = {.text = args->field, .length = args->field_length};
    double value = 0.0;
    const unsigned int answer = live_truth(args->row) ? statement_truth(word, &value) : statement_number(word, &value);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const int written =
        game_live_written(&(GameLiveCfg){.index = args->index, .variable = s_row_variables[args->row], .value = value});
    return written ? REDDO2D_READ : REDDO2D_RANGE;
}
