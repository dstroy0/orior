// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_rename.c: a new name of an instance (game_rename.h). The name goes into the line of the instance and into the
// `parent` of each of its children, as one write (game_family.h)
#include "game_rename.h"
#include "game_family.h"
#include "game_tree.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the place of each instance among the instances of the new text, which is its own
static unsigned int s_places[REDDO2D_INSTANCES];

// 1 where the instance `at` has the new name
static int rename_has(const GameRenameCfg *args, unsigned int at)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->game->placements[at].name, .other = args->name,
                      .cap = REDDO2D_CHAIN_BYTES);
}

// the new name in the line of the instance, and in the `parent` of a child
static int rename_edited(const void *context, unsigned int at, GameNestEdit *edit_out)
{
    // Explicit cast reads the context as the call of the name
    const GameRenameCfg *const args = (const GameRenameCfg *)context;
    *edit_out =
        (at == args->index) ? (GameNestEdit){.name = args->name} : (GameNestEdit){.parented = 1u, .parent = args->name};
    return 1;
}

unsigned int game_rename_written(const GameRenameCfg *args)
{
    const unsigned int count = args->game->count.placements;
    if (args->name[0] == '\0')
    {
        return REDDO2D_WORD_COUNT;
    }
    if (rename_has(args, args->index))
    {
        return REDDO2D_READ;
    }
    int twice = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        twice = twice || rename_has(args, at);
        s_places[at] = at;
    }
    if (twice)
    {
        return REDDO2D_TWICE;
    }
    const unsigned int answer = EMBED_CALL(game_family_written, GameFamilyCfg, .game = args->game, .key = args->key,
                                           .index = args->index, .edited = rename_edited, .context = args);
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_places, .count = count);
    }
    return answer;
}
