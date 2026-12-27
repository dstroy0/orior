// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_world.c: the values of an action of the game, which names no instance. An action that makes an instance takes
// an object and a place, which can be from the place of `self`. A follow of the view takes an object, and a move of
// the view takes a place. A change of room takes a map. A speed of a layer takes the name of the layer, which each
// room finds in its map. An impulse takes a speed across and down, and the event of its rule must have `self`.
//
// A text takes a word or a variable, and a place in the view. A health bar takes an amount or a variable, and its
// corners in the view. The source of a value from a variable is here too. So is the parent that an action gives to an
// instance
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

// The `places` whole places in the view of a draw of the GUI from the words of `chain` after its first, into `out`. A
// `px` can come before them. The answer is REDDO2D_READ, or a refusal
static unsigned int world_places_read(const Reddo2dChain *chain, unsigned int places, embed_i32 *out)
{
    const unsigned int count = chain->arguments;
    if ((chain->unit != REDDO2D_UNIT_NONE) || ((count != places + 1u) && (count != places + 2u)))
    {
        return (chain->unit != REDDO2D_UNIT_NONE) ? REDDO2D_UNKNOWN : REDDO2D_WORD_COUNT;
    }
    if ((count == places + 2u) && !statement_word_is(game_word(chain->argument[1]), "px"))
    {
        return REDDO2D_UNKNOWN;
    }
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < places); at += 1u)
    {
        double number = 0.0;
        answer = EMBED_CALL(reddo2d_chain.number, Reddo2dChainCfg, .chain_read = chain, .argument = count - places + at,
                            .low = -32768.0, .high = 32767.0, .value_out = &number);
        answer = (answer == REDDO2D_READ) ? statement_fixed(number, &out[at]) : answer;
        // a draw of the GUI is at whole pixels. The mask takes the fraction off the bits
        out[at] = (embed_i32)((embed_u32)out[at] & 0xffff0000u);
    }
    return answer;
}

unsigned int game_text_read(const Reddo2dGame *game, const Reddo2dRule *rule, const Reddo2dChain *chain,
                            Reddo2dAction *action)
{
    unsigned int answer = world_places_read(chain, 2u, action->value);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = action->name, .src = chain->argument[0], .bytes = REDDO2D_CHAIN_BYTES);
    action->variable = REDDO2D_NONE;
    answer = (game->font_line != 0u) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
    const unsigned int sourced =
        (answer == REDDO2D_READ) ? game_source_read(game, rule, action->name, action) : REDDO2D_NONE;
    // a text of a variable draws its figures, and a text of no variable draws its word
    action->variable = (sourced == REDDO2D_READ) ? action->source_variable : REDDO2D_NONE;
    return (sourced == REDDO2D_NONE) ? answer : sourced;
}

unsigned int game_healthbar_read(const Reddo2dGame *game, const Reddo2dRule *rule, const Reddo2dChain *chain,
                                 Reddo2dAction *action)
{
    unsigned int answer = world_places_read(chain, 4u, action->box);
    const unsigned int sourced =
        (answer == REDDO2D_READ) ? game_source_read(game, rule, chain->argument[0], action) : REDDO2D_NONE;
    if ((answer != REDDO2D_READ) || (sourced != REDDO2D_NONE))
    {
        return (answer != REDDO2D_READ) ? answer : sourced;
    }
    double number = 0.0;
    answer = EMBED_CALL(reddo2d_chain.number, Reddo2dChainCfg, .chain_read = chain, .argument = 0u, .low = 0.0,
                        .high = 100.0, .value_out = &number);
    return (answer == REDDO2D_READ) ? statement_fixed(number, &action->value[0]) : answer;
}

// The words of a place after a name: `<name> [relative | child] [px] <x> <y>`. A relative place is from the place of
// `self`, and a place of a child is inside `self`. The event of the rule `rule` must then have `self`. The answer is
// REDDO2D_READ, or a refusal
static unsigned int world_place_read(const Reddo2dRule *rule, const Reddo2dChain *chain, Reddo2dAction *action)
{
    const unsigned int count = chain->arguments;
    if ((count < 3u) || (count > 5u))
    {
        return REDDO2D_WORD_COUNT;
    }
    const int relative = statement_word_is(game_word(chain->argument[1]), "relative");
    const int child = statement_word_is(game_word(chain->argument[1]), "child");
    action->place = relative ? REDDO2D_PLACE_RELATIVE : (child ? REDDO2D_PLACE_CHILD : REDDO2D_PLACE_ROOM);
    // the words between the object and the place are `relative` or `child`, then `px`, each where the line gives it
    const unsigned int from_self = (relative || child) ? 1u : 0u;
    const unsigned int between = count - 3u;
    const unsigned int px = 1u + from_self;
    const int fits = (between == from_self) ||
                     ((between == (from_self + 1u)) && statement_word_is(game_word(chain->argument[px]), "px"));
    const int self = (rule->object != REDDO2D_NONE) || (rule->subject != REDDO2D_NONE);
    return (!fits || ((from_self != 0u) && !self)) ? REDDO2D_UNKNOWN : REDDO2D_READ;
}

// The object and the place of an instance that an action makes: `<object> [relative] [px] <x> <y>`, `<object> bone
// <bone>` or `<object> contact`. A bone needs an event with an instance, and a contact needs a collision. The answer is
// REDDO2D_READ, or a refusal
static unsigned int world_create_read(const Reddo2dGame *game, const Reddo2dRule *rule, const Reddo2dChain *chain,
                                      Reddo2dAction *action)
{
    action->object = game_named(game, chain->argument[0], REDDO2D_GAME_OBJECT);
    const unsigned int count = chain->arguments;
    const int bone = (count == 3u) && statement_word_is(game_word(chain->argument[1]), "bone");
    const int contact = (count == 2u) && statement_word_is(game_word(chain->argument[1]), "contact");
    const int self = (rule->object != REDDO2D_NONE) || (rule->subject != REDDO2D_NONE);
    unsigned int answer = REDDO2D_READ;
    if (bone || contact)
    {
        action->place = bone ? REDDO2D_PLACE_BONE : REDDO2D_PLACE_CONTACT;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = action->name, .src = chain->argument[bone ? 2u : 1u],
                   .bytes = REDDO2D_CHAIN_BYTES);
        const int fits = bone ? self : (rule->event == REDDO2D_EVENT_COLLISION);
        answer = fits ? REDDO2D_READ : REDDO2D_UNKNOWN;
    }
    else
    {
        answer = world_place_read(rule, chain, action);
    }
    return ((answer == REDDO2D_READ) && (action->object == REDDO2D_NONE)) ? REDDO2D_NAME_UNKNOWN : answer;
}

// The bone and the place of a target of `skeleton_bone_state_set`: `<bone> [relative] [px] <x> <y>`. The bone is the
// target of an `ik` of the sprite of `self`, which the event of the rule `rule` must have. The world finds it by its
// chain. The answer is REDDO2D_READ, or a refusal
static unsigned int world_bone_read(const Reddo2dRule *rule, const Reddo2dChain *chain, Reddo2dAction *action)
{
    const unsigned int answer = world_place_read(rule, chain, action);
    const int self = (rule->object != REDDO2D_NONE) || (rule->subject != REDDO2D_NONE);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = action->name, .src = chain->argument[0], .bytes = REDDO2D_CHAIN_BYTES);
    const int fits = self && (action->place != REDDO2D_PLACE_CHILD);
    return ((answer == REDDO2D_READ) && !fits) ? REDDO2D_UNKNOWN : answer;
}

// The two values of an impulse of the rule `rule`, from the chain `chain` into `action`. Each is a number, or a
// variable as a source gives it. Numbers can have px before them, and a value from a variable has no unit. An impulse
// moves `self`, which the event of the rule must have. The answer is REDDO2D_READ, or a refusal
static unsigned int world_impulse_read(const Reddo2dGame *game, const Reddo2dRule *rule, const Reddo2dChain *chain,
                                       Reddo2dAction *action)
{
    if (chain->arguments != 2u)
    {
        return REDDO2D_WORD_COUNT;
    }
    if ((rule->object == REDDO2D_NONE) && (rule->subject == REDDO2D_NONE))
    {
        return REDDO2D_UNKNOWN;
    }
    Reddo2dAction second = {0};
    const unsigned int first_answer = game_source_read(game, rule, chain->argument[0], action);
    const unsigned int second_answer = game_source_read(game, rule, chain->argument[1], &second);
    action->second_source = second.source;
    action->second_object = second.source_object;
    action->second_variable = second.source_variable;
    const int sourced = (action->source != REDDO2D_SOURCE_NUMBER) || (second.source != REDDO2D_SOURCE_NUMBER);
    const unsigned int unit = chain->unit;
    unsigned int answer = (first_answer != REDDO2D_NONE) ? first_answer : REDDO2D_READ;
    answer = ((answer == REDDO2D_READ) && (second_answer != REDDO2D_NONE)) ? second_answer : answer;
    answer = ((answer == REDDO2D_READ) && (unit != REDDO2D_UNIT_NONE) && (sourced || (unit != REDDO2D_UNIT_PX)))
                 ? REDDO2D_UNKNOWN
                 : answer;
    const unsigned int sources[2] = {action->source, second.source};
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < 2u); at += 1u)
    {
        double number = 0.0;
        answer = (sources[at] != REDDO2D_SOURCE_NUMBER)
                     ? REDDO2D_READ
                     : EMBED_CALL(reddo2d_chain.number, Reddo2dChainCfg, .chain_read = chain, .argument = at,
                                  .low = -32768.0, .high = 32767.0, .value_out = &number);
        answer = ((answer == REDDO2D_READ) && (sources[at] == REDDO2D_SOURCE_NUMBER))
                     ? statement_fixed(number, &action->value[at])
                     : answer;
    }
    return answer;
}

unsigned int game_parent_read(const Reddo2dGame *game, const Reddo2dRule *rule, const Reddo2dChain *chain,
                              Reddo2dAction *action)
{
    const unsigned int count = chain->arguments;
    if ((count != 1u) && (count != 2u))
    {
        return REDDO2D_WORD_COUNT;
    }
    const int local = (count == 2u) && statement_word_is(game_word(chain->argument[1]), "local");
    if ((chain->unit != REDDO2D_UNIT_NONE) || ((count == 2u) && !local))
    {
        return REDDO2D_UNKNOWN;
    }
    action->place = local ? REDDO2D_PLACE_CHILD : REDDO2D_PLACE_ROOM;
    action->source = REDDO2D_SOURCE_NUMBER;
    const StatementWord who = game_word(chain->argument[0]);
    if (statement_word_is(who, "none"))
    {
        return REDDO2D_READ;
    }
    const int self = statement_word_is(who, "self");
    const int other = statement_word_is(who, "other");
    const unsigned int whose = (rule->object != REDDO2D_NONE) ? rule->object : rule->subject;
    action->source = self ? REDDO2D_SOURCE_SELF : (other ? REDDO2D_SOURCE_OTHER : REDDO2D_SOURCE_OBJECT);
    action->source_object =
        self ? whose : (other ? rule->other : game_named(game, chain->argument[0], REDDO2D_GAME_OBJECT));
    // a rule has an other object in a collision alone
    return (action->source_object == REDDO2D_NONE) ? REDDO2D_NAME_UNKNOWN : REDDO2D_READ;
}

// The values of an action of the game of the rule `rule`. The answer is REDDO2D_READ, or a refusal
unsigned int game_world_read(const Reddo2dGame *game, const Reddo2dRule *rule, const Reddo2dChain *chain,
                             Reddo2dAction *action)
{
    const unsigned int count = chain->arguments;
    unsigned int first = 0u;
    unsigned int answer = REDDO2D_READ;
    // a size of a view has the range of the statement `view`, and each other pair of numbers is a place of the room
    const int sized = action->verb == REDDO2D_VERB_VIEW_SIZE_SET;
    const int grown = action->verb == REDDO2D_VERB_VIEW_SIZE_ADD;
    const double low = sized ? 1.0 : (grown ? -(double)REDDO2D_VIEW_MOST : -32768.0);
    const double high = (sized || grown) ? (double)REDDO2D_VIEW_MOST : 32767.0;
    switch (action->verb)
    {
    case REDDO2D_VERB_INSTANCE_CREATE:
        answer = world_create_read(game, rule, chain, action);
        // a place at a bone or at the contact has no numbers
        if ((answer != REDDO2D_READ) || (action->place == REDDO2D_PLACE_BONE) ||
            (action->place == REDDO2D_PLACE_CONTACT))
        {
            return answer;
        }
        first = count - 2u;
        break;
    case REDDO2D_VERB_SKELETON_BONE_STATE_SET:
        answer = world_bone_read(rule, chain, action);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        first = count - 2u;
        break;
    case REDDO2D_VERB_VIEW_FOLLOW:
    case REDDO2D_VERB_ROOM_GOTO:
    case REDDO2D_VERB_AUDIO_PLAY_SOUND:
        if (count != 1u)
        {
            return REDDO2D_WORD_COUNT;
        }
        action->object = game_named(game, chain->argument[0],
                                    (action->verb == REDDO2D_VERB_ROOM_GOTO)          ? REDDO2D_GAME_MAP
                                    : (action->verb == REDDO2D_VERB_AUDIO_PLAY_SOUND) ? REDDO2D_GAME_SOUND
                                                                                      : REDDO2D_GAME_OBJECT);
        return (action->object != REDDO2D_NONE) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
    case REDDO2D_VERB_LAYER_SET:
    case REDDO2D_VERB_LAYER_ADD:
        return world_layer_read(chain, action);
    case REDDO2D_VERB_PHYSICS_APPLY_IMPULSE:
        return world_impulse_read(game, rule, chain, action);
    case REDDO2D_VERB_VIEW_SET:
    case REDDO2D_VERB_VIEW_SIZE_SET:
    case REDDO2D_VERB_VIEW_SIZE_ADD:
        if ((count != 2u) || ((chain->unit != REDDO2D_UNIT_NONE) && (chain->unit != REDDO2D_UNIT_PX)))
        {
            return (count != 2u) ? REDDO2D_WORD_COUNT : REDDO2D_UNKNOWN;
        }
        break;
    default:
        return ((count == 0u) && (chain->unit == REDDO2D_UNIT_NONE)) ? REDDO2D_READ : REDDO2D_WORD_COUNT;
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < 2u); at += 1u)
    {
        double number = 0.0;
        answer = EMBED_CALL(reddo2d_chain.number, Reddo2dChainCfg, .chain_read = chain, .argument = first + at,
                            .low = low, .high = high, .value_out = &number);
        answer = (answer == REDDO2D_READ) ? statement_fixed(number, &action->value[at]) : answer;
    }
    return answer;
}

// the fronts of a value that names a variable of `self` or of `other`
static const char s_self_front[] = "self.";
static const char s_other_front[] = "other.";

unsigned int game_source_read(const Reddo2dGame *game, const Reddo2dRule *rule, const char *word, Reddo2dAction *action)
{
    const int self =
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = word, .cap = REDDO2D_CHAIN_BYTES, .other = s_self_front);
    const int other =
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = word, .cap = REDDO2D_CHAIN_BYTES, .other = s_other_front);
    const unsigned int place = EMBED_CALL(reddo2d_chain.parent, Reddo2dChainCfg, .names = game->names,
                                          .names_count = game->count.names, .name = word);
    const unsigned int object = (place != REDDO2D_NONE) && (REDDO2D_GAME_KIND(place) == REDDO2D_GAME_OBJECT)
                                    ? REDDO2D_GAME_INDEX(place)
                                    : REDDO2D_NONE;
    const unsigned int front = (object != REDDO2D_NONE) ? game_word(game->objects[object].name).length : 0u;
    const int named = (object != REDDO2D_NONE) && (word[front] == '.');
    if (!self && !other && !named)
    {
        action->source = REDDO2D_SOURCE_NUMBER;
        return REDDO2D_NONE;
    }
    const unsigned int whose = (rule->object != REDDO2D_NONE) ? rule->object : rule->subject;
    action->source = self ? REDDO2D_SOURCE_SELF : (other ? REDDO2D_SOURCE_OTHER : REDDO2D_SOURCE_OBJECT);
    action->source_object = self ? whose : (other ? rule->other : object);
    const int lost = (action->source_object == REDDO2D_NONE) || (other && (rule->event != REDDO2D_EVENT_COLLISION));
    if (lost)
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    // the name of the variable goes into a name of its own, whole, as the search compares whole names
    const embed_word skip =
        self ? (EMBED_SIZEOF(s_self_front) - 1u) : (other ? (EMBED_SIZEOF(s_other_front) - 1u) : (front + 1u));
    char star[REDDO2D_CHAIN_BYTES] = {0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = star, .src = word + skip, .bytes = REDDO2D_CHAIN_BYTES - skip);
    const unsigned int answer = game_variable_found(game, action->source_object, star, &action->source_variable);
    // a count or a sprite is no number that a value takes
    const unsigned int variable = action->source_variable;
    return ((answer == REDDO2D_READ) &&
            ((variable == REDDO2D_VARIABLE_NUMBER) || (variable == REDDO2D_VARIABLE_SPRITE_INDEX) ||
             (variable == REDDO2D_VARIABLE_MASK_INDEX)))
               ? REDDO2D_UNKNOWN
               : answer;
}
