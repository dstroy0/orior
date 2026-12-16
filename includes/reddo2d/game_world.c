// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_world.c: the values of an action of the game, which names no instance. An action that makes an instance takes
// an object and a place. A follow of the view takes an object, and a move of the view takes a place. A change of room
// takes a map. A speed of a layer takes the name of the layer, which each room finds in its map. A text takes a word or
// a variable of `self`, and a place in the view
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

// the front of the value of a text that names a variable of `self`
static const char s_self[] = "self.";

unsigned int game_text_read(const Reddo2dGame *game, const Reddo2dRule *rule, const Reddo2dChain *chain,
                            Reddo2dAction *action)
{
    const unsigned int count = chain->arguments;
    if ((chain->unit != REDDO2D_UNIT_NONE) || ((count != 3u) && (count != 4u)))
    {
        return (chain->unit != REDDO2D_UNIT_NONE) ? REDDO2D_UNKNOWN : REDDO2D_WORD_COUNT;
    }
    if ((count == 4u) && !statement_word_is(game_word(chain->argument[1]), "px"))
    {
        return REDDO2D_UNKNOWN;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = action->name, .src = chain->argument[0], .bytes = REDDO2D_CHAIN_BYTES);
    action->variable = REDDO2D_NONE;
    unsigned int answer = (game->font_line != 0u) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
    if ((answer == REDDO2D_READ) &&
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = action->name, .cap = REDDO2D_CHAIN_BYTES, .other = s_self))
    {
        // a variable of `self` is a variable of the object of the event, and a count or a sprite is no number to draw.
        // The name of the variable goes into a name of its own, whole, as the search compares whole names
        char star[REDDO2D_CHAIN_BYTES] = {0};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = star, .src = action->name + sizeof(s_self) - 1u,
                   .bytes = REDDO2D_CHAIN_BYTES - (sizeof(s_self) - 1u));
        answer = (rule->object != REDDO2D_NONE) ? game_variable_found(game, rule->object, star, &action->variable)
                                                : REDDO2D_NAME_UNKNOWN;
        const unsigned int variable = action->variable;
        answer = ((answer == REDDO2D_READ) &&
                  ((variable == REDDO2D_VARIABLE_NUMBER) || (variable == REDDO2D_VARIABLE_SPRITE_INDEX) ||
                   (variable == REDDO2D_VARIABLE_MASK_INDEX)))
                     ? REDDO2D_UNKNOWN
                     : answer;
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < 2u); at += 1u)
    {
        double number = 0.0;
        answer = EMBED_CALL(reddo2d_chain.number, Reddo2dChainCfg, .chain_read = chain, .argument = count - 2u + at,
                            .low = -32768.0, .high = 32767.0, .value_out = &number);
        answer = (answer == REDDO2D_READ) ? statement_fixed(number, &action->value[at]) : answer;
        // a text draws at whole pixels, where the atlas holds each glyph. The mask takes the fraction off the bits
        action->value[at] = (embed_i32)((embed_u32)action->value[at] & 0xffff0000u);
    }
    return answer;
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
