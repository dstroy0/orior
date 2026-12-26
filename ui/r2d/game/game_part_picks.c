// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part_picks.c: the selection of the Scene and the texts of the editor
#include "game_part.h"

GameLens game_editor_lens(const GamePart *part)
{
    GameLens view;
    game_live_lens(part, &(GameLiveCfg){.lens_out = &view});
    return (part->state->editor->runner.seen.width != 0u) ? part->state->editor->lens : view;
}

GameShapeCfg game_editor_shape(const GamePart *part, const char *key)
{
    return (GameShapeCfg){.game = (part->owns->editor->running != 0u) ? &part->owns->editor->runner.play.game : NULL,
                          .lens = game_editor_lens(part),
                          .selected = part->owns->editor->selected,
                          .key = key};
}

GameToolCfg game_editor_tool(const GamePart *part, const char *key, int size)
{
    return (GameToolCfg){.runner = &part->owns->editor->runner,
                         .lens = game_editor_lens(part),
                         .index =
                             (part->owns->editor->running != 0u) ? part->owns->editor->selected : R2D_GAME_EDITOR_NONE,
                         .size = size,
                         .key = key};
}

R2dGameTreeRow game_editor_picked(void)
{
    R2dGameTreeRow row;
    EMBED_CALL(r2d_game_tree.picked, R2dGameTreeCfg, .row_out = &row);
    return row;
}

void game_editor_selection_ended(const GamePart *part)
{
    game_tool_released(part, &(GameToolCfg){.runner = NULL});
    game_region_cleared(part, &(R2dGameRegionCfg){.runner = NULL});
    game_shape_cleared(part, &(GameShapeCfg){.game = NULL});
    game_inspector_cleared(part, &(GameInspectorCfg){.game = NULL});
}

unsigned int game_editor_room(unsigned int pixels)
{
    return (pixels != 0u) ? pixels : 1u;
}

unsigned int game_editor_inside(const GamePart *part, unsigned int side)
{
    const unsigned int margins = 2u * part->state->editor->margin;
    return (side > margins) ? (side - margins) : 1u;
}

int game_editor_still(const GamePart *part, int scene)
{
    const Reddo2dRunnerSeen *const now = &part->owns->editor->runner.seen;
    const Reddo2dRunnerSeen *const next = &part->owns->editor->seen;
    return scene ? ((now->x == next->x) && (now->y == next->y) && (now->width == next->width) &&
                    (now->height == next->height) && (now->clear == next->clear))
                 : (now->width == 0u);
}

CompositorRect game_editor_framed(const GameLens *lens, long long x, long long y, long long width, long long height)
{
    const int left = game_lens_across(lens, x);
    const int top = game_lens_down(lens, y);
    return (CompositorRect){left, top, game_lens_across(lens, x + width) - left,
                            game_lens_down(lens, y + height) - top};
}

int game_editor_listed(const GamePart *part)
{
    return game_batch_open(part, &(GameBatchCfg){.runner = NULL}) ||
           game_profile_open(part, &(GameProfileCfg){.runner = NULL});
}

int game_editor_snap_picks(unsigned int command)
{
    return (command == R2D_SNAP_PUSH) || (command == R2D_SNAP_ALIGN) ||
           ((command >= R2D_SNAP_TO_HANDLE) && (command <= R2D_SNAP_TURN_TO_OBJECT));
}

int game_editor_snaps(const GamePart *part)
{
    return (part->state->editor->running != 0u) && !game_editor_listed(part) &&
           (part->state->editor->selected != R2D_GAME_EDITOR_NONE) && (game_editor_picked().off == 0u);
}

GameNestCfg game_editor_nest(const GamePart *part, const char *name)
{
    const int still = (part->owns->editor->running != 0u) && !game_live_plays(part, &(GameLiveCfg){.runner = NULL});
    return (GameNestCfg){.game = still ? &part->owns->editor->runner.play.game : NULL,
                         .key = part->owns->editor->key,
                         .name = name,
                         .index = part->owns->editor->selected,
                         .index_out = &part->owns->editor->made_index};
}

int game_editor_renames(const char *name)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = EDITOR_RENAME, .cap = REDDO2D_CHAIN_BYTES) != 0;
}

GameCopyCfg game_editor_copy(const GamePart *part, const char *name)
{
    return (GameCopyCfg){.game = game_editor_nest(part, name).game,
                         .key = part->owns->editor->key,
                         .name = name,
                         .index = part->owns->editor->selected,
                         .kind_out = &part->owns->editor->made_kind,
                         .index_out = &part->owns->editor->made_index};
}

int game_editor_isolates(const char *name)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = EDITOR_ISOLATE, .cap = REDDO2D_CHAIN_BYTES) !=
           0;
}

GameAlignCfg game_editor_align(const GamePart *part, const char *name)
{
    return (GameAlignCfg){.runner = (part->owns->editor->running != 0u) ? &part->owns->editor->runner : NULL,
                          .key = part->owns->editor->key,
                          .name = name,
                          .index = part->owns->editor->selected};
}

int game_editor_key_is(const char *name, const char *key)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = key, .cap = 16u) != 0;
}

int game_picks_instance(const GamePart *part, unsigned int row)
{
    const R2dGameTreeRow *const read = game_tree_at(part, row);
    return (read != NULL) && (read->kind == R2D_GAME_TREE_INSTANCE);
}

void game_picks_first_activated(const GamePart *part)
{
    unsigned int first = 0u;
    while ((game_tree_at(part, first) != NULL) && (game_tree_at(part, first)->chosen == 0u))
    {
        first += 1u;
    }
    game_tree_activated(part, (game_tree_at(part, first) != NULL) ? first : 0u);
}

void game_picks_turned(const GamePart *part, unsigned int row)
{
    const unsigned int chosen = (game_tree_at(part, row)->chosen == 0u) ? 1u : 0u;
    game_tree_chosen_put(part, row, chosen);
    if (chosen != 0u)
    {
        game_tree_activated(part, row);
    }
    else if (game_tree_active(part) == row)
    {
        game_picks_first_activated(part);
    }
}

unsigned int game_part_picks_row(const GamePart *part, unsigned int index)
{
    const GameTreeRows tree = game_tree_rows(part);
    return game_picks_row(&tree, index);
}
