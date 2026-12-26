// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part_live.c: the sections of the Inspector and the live values of an instance
#include "game_part.h"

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

int game_part_live_written(const GamePart *part, const GameLiveCfg *args)
{
    embed_i32 fixed = 0;
    const unsigned int row = game_live_plays(part, args) ? game_live_row(part, args) : REDDO2D_NONE;
    if ((row == REDDO2D_NONE) || (statement_fixed(args->value, &fixed) != REDDO2D_READ))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_world.put, Reddo2dWorldCfg, .world = &part->owns->live->runner->world, .row = row,
               .variable = args->variable, .value = fixed);
    return 1;
}

unsigned int game_live_rows_entered(const GamePart *part, const GameLiveRowsCfg *args)
{
    if (args->field_length == 0u)
    {
        return REDDO2D_WORD_COUNT;
    }
    const StatementWord word = {.text = args->field, .length = args->field_length};
    double value = 0.0;
    const unsigned int answer =
        game_live_truth(args->row) ? statement_truth(word, &value) : statement_number(word, &value);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const int written = game_part_live_written(
        part, &(GameLiveCfg){.index = args->index, .variable = s_row_variables[args->row], .value = value});
    return written ? REDDO2D_READ : REDDO2D_RANGE;
}

void game_part_sections_cleared(const GamePart *part, const R2dGameSectionsCfg *args)
{
    (void)args;
    part->owns->sections->count = 0u;
    part->owns->sections->rows = 0u;
}

void game_part_sections_added(const GamePart *part, const R2dGameSectionsCfg *args)
{
    if (part->owns->sections->count >= R2D_GAME_SECTION_KINDS)
    {
        return;
    }
    GameSection *const section = &part->owns->sections->sections[part->owns->sections->count];
    section->kind = args->kind;
    section->first = args->row;
    section->length = (args->length < R2D_GAME_SECTION_BYTES) ? args->length : (R2D_GAME_SECTION_BYTES - 1u);
    if (section->length != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = section->text, .src = args->text, .bytes = section->length);
    }
    section->text[section->length] = '\0';
    part->owns->sections->count += 1u;
}

void game_part_sections_ended(const GamePart *part, const R2dGameSectionsCfg *args)
{
    part->owns->sections->rows = args->row;
}

void game_part_sections_turned(const GamePart *part, const R2dGameSectionsCfg *args)
{
    if ((args->index >= part->owns->sections->count) ||
        (game_sections_headed(&part->owns->sections->sections[args->index]) == 0u))
    {
        return;
    }
    const GameSectionsView view = game_sections_view(part);
    const unsigned char closed =
        (game_sections_closed(&view, &part->owns->sections->sections[args->index]) == 0u) ? 1u : 0u;
    part->owns->sections->closed[part->owns->sections->sections[args->index].kind] = closed;
    for (unsigned int index = 0u; args->every && (index < part->owns->sections->count); index += 1u)
    {
        if (game_sections_headed(&part->owns->sections->sections[index]) != 0u)
        {
            part->owns->sections->closed[part->owns->sections->sections[index].kind] = closed;
        }
    }
}

int game_part_sections_shows(const GamePart *part, const R2dGameSectionsCfg *args)
{
    const GameSectionsView view = game_sections_view(part);
    return game_sections_shows(&view, args->row);
}
