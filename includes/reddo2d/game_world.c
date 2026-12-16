// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_world.c: the values of an action of the game, which names no instance. An action that makes an instance takes
// an object and a place. A follow of the view takes an object, and a move of the view takes a place. A change of room
// takes a map. A speed of a layer takes the name of the layer, which each room finds in its map
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_internal.h"
#include "memoria_operor/memoria_operor.h"

// The name and the speed of an action of a layer, from its star and its one value in pixels. The answer is
// REDDO2D_READ, or a refusal
static unsigned int world_layer_read(const Reddo2dChain *chain, Reddo2dAction *action)
{
    if ((chain->arguments != 1u) || ((chain->unit != REDDO2D_UNIT_NONE) && (chain->unit != REDDO2D_UNIT_PX)))
    {
        return (chain->arguments != 1u) ? REDDO2D_WORD_COUNT : REDDO2D_UNKNOWN;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = action->name, .src = chain->star, .bytes = REDDO2D_CHAIN_BYTES);
    double number = 0.0;
    const unsigned int answer = EMBED_CALL(reddo2d_chain.number, Reddo2dChainCfg, .chain_read = chain, .argument = 0u,
                                           .low = -32768.0, .high = 32767.0, .value_out = &number);
    action->unit = chain->unit;
    return (answer == REDDO2D_READ) ? statement_fixed(number, &action->value[0]) : answer;
}

// The values of an action of the game. The answer is REDDO2D_READ, or a refusal
unsigned int game_world_read(const Reddo2dGame *game, const Reddo2dChain *chain, Reddo2dAction *action)
{
    const unsigned int count = chain->arguments;
    unsigned int first = 0u;
    switch (action->verb)
    {
    case REDDO2D_VERB_INSTANCE_CREATE:
        if ((count != 3u) && (count != 4u))
        {
            return REDDO2D_WORD_COUNT;
        }
        action->object = game_named(game, chain->argument[0], REDDO2D_GAME_OBJECT);
        if ((count == 4u) && !statement_word_is(game_word(chain->argument[1]), "px"))
        {
            return REDDO2D_UNKNOWN;
        }
        first = count - 2u;
        break;
    case REDDO2D_VERB_VIEW_FOLLOW:
    case REDDO2D_VERB_ROOM_GOTO:
        if (count != 1u)
        {
            return REDDO2D_WORD_COUNT;
        }
        action->object = game_named(game, chain->argument[0],
                                    (action->verb == REDDO2D_VERB_ROOM_GOTO) ? REDDO2D_GAME_MAP : REDDO2D_GAME_OBJECT);
        return (action->object != REDDO2D_NONE) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
    case REDDO2D_VERB_LAYER_SET:
    case REDDO2D_VERB_LAYER_ADD:
        return world_layer_read(chain, action);
    case REDDO2D_VERB_VIEW_SET:
        if ((count != 2u) || ((chain->unit != REDDO2D_UNIT_NONE) && (chain->unit != REDDO2D_UNIT_PX)))
        {
            return (count != 2u) ? REDDO2D_WORD_COUNT : REDDO2D_UNKNOWN;
        }
        break;
    default:
        return ((count == 0u) && (chain->unit == REDDO2D_UNIT_NONE)) ? REDDO2D_READ : REDDO2D_WORD_COUNT;
    }
    if ((action->verb == REDDO2D_VERB_INSTANCE_CREATE) && (action->object == REDDO2D_NONE))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < 2u); at += 1u)
    {
        double number = 0.0;
        answer = EMBED_CALL(reddo2d_chain.number, Reddo2dChainCfg, .chain_read = chain, .argument = first + at,
                            .low = -32768.0, .high = 32767.0, .value_out = &number);
        answer = (answer == REDDO2D_READ) ? statement_fixed(number, &action->value[at]) : answer;
    }
    return answer;
}
