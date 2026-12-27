// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_rule.c: the rules of a game, each one line of an event. A line splits into chains at the blanks outside the
// brackets. The first chain is the event, the last is the action, and the chains between are the conditions. The
// event reads link by link. Each condition and the action read through chain.c, against the sorted names of the game
// and the rows of the verbs below
#include "../../window/gamepad.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_internal.h"
#include "memoria_operor/memoria_operor.h"

// the blanks between two chains, and the bytes that end the links of a chain
static const char s_blanks[] = " \t\r";
static const char s_links_end[] = " \t\r(";

// The code of the verb that sets an alarm. The read gives it as REDDO2D_VERB_SET with an alarm for its variable
#define GAME_VERB_ALARM 32u

// The codes of the verbs of a layer, from GAME_VERB_LAYER: hspeed.add, hspeed.set, vspeed.add and vspeed.set. The
// read gives each as REDDO2D_VERB_LAYER_ADD or REDDO2D_VERB_LAYER_SET, with hspeed or vspeed for its variable
#define GAME_VERB_LAYER 33u
#define GAME_LAYER_VERBS 4u

// The rows of the verbs, in the order of their bytes, which the check of the rows holds
#define GAME_VERBS 25u
static const Reddo2dVerbRow s_verbs[GAME_VERBS] = {{"*.above", REDDO2D_VERB_ABOVE},
                                                   {"*.add", REDDO2D_VERB_ADD},
                                                   {"*.below", REDDO2D_VERB_BELOW},
                                                   {"*.equal", REDDO2D_VERB_EQUAL},
                                                   {"*.multiply", REDDO2D_VERB_MULTIPLY},
                                                   {"*.set", REDDO2D_VERB_SET},
                                                   {"alarm.*.set", GAME_VERB_ALARM},
                                                   {"audio_play_sound", REDDO2D_VERB_AUDIO_PLAY_SOUND},
                                                   {"destroy", REDDO2D_VERB_DESTROY},
                                                   {"draw_healthbar", REDDO2D_VERB_DRAW_HEALTHBAR},
                                                   {"draw_text", REDDO2D_VERB_DRAW_TEXT},
                                                   {"game.end", REDDO2D_VERB_GAME_END},
                                                   {"instance.create", REDDO2D_VERB_INSTANCE_CREATE},
                                                   {"layer.*.hspeed.add", GAME_VERB_LAYER},
                                                   {"layer.*.hspeed.set", GAME_VERB_LAYER + 1u},
                                                   {"layer.*.vspeed.add", GAME_VERB_LAYER + 2u},
                                                   {"layer.*.vspeed.set", GAME_VERB_LAYER + 3u},
                                                   {"parent.set", REDDO2D_VERB_PARENT_SET},
                                                   {"physics_apply_impulse", REDDO2D_VERB_PHYSICS_APPLY_IMPULSE},
                                                   {"room.goto", REDDO2D_VERB_ROOM_GOTO},
                                                   {"skeleton_bone_state_set", REDDO2D_VERB_SKELETON_BONE_STATE_SET},
                                                   {"view.follow", REDDO2D_VERB_VIEW_FOLLOW},
                                                   {"view.set", REDDO2D_VERB_VIEW_SET},
                                                   {"view.size.add", REDDO2D_VERB_VIEW_SIZE_ADD},
                                                   {"view.size.set", REDDO2D_VERB_VIEW_SIZE_SET}};

// The variables that the world keeps, each in the order of its code
static const char *const s_kept[] = {"x",
                                     "y",
                                     "hspeed",
                                     "vspeed",
                                     "speed",
                                     "direction",
                                     "gravity",
                                     "gravity_direction",
                                     "friction",
                                     "image_index",
                                     "image_speed",
                                     "image_xscale",
                                     "image_yscale",
                                     "image_alpha",
                                     "depth",
                                     "visible",
                                     "sprite_index",
                                     "mask_index",
                                     "number",
                                     "strength",
                                     "damping",
                                     "phy_mass",
                                     "phy_rotation",
                                     "phy_angular_velocity",
                                     "image_angle",
                                     "local_x",
                                     "local_y",
                                     "local_xscale",
                                     "local_yscale",
                                     "local_angle",
                                     "active_self"};
static const StatementWords s_kept_words = {s_kept, (unsigned int)(EMBED_SIZEOF(s_kept) / EMBED_SIZEOF(s_kept[0]))};
_Static_assert((EMBED_SIZEOF(s_kept) / EMBED_SIZEOF(s_kept[0])) <= REDDO2D_VARIABLE_ALARM,
               "the codes of the variables that the world keeps must stay below the codes of the alarms");

// the events, each in the order of its code, and the states of a key or a button
static const char *const s_events[] = {"create",       "destroy",      "step", "alarm",
                                       "collision",    "key",          "pad",  "animation_end",
                                       "outside_room", "outside_view", "tile", "draw_gui"};
static const StatementWords s_event_words = {s_events,
                                             (unsigned int)(EMBED_SIZEOF(s_events) / EMBED_SIZEOF(s_events[0]))};
static const char *const s_states[] = {"pressed", "released", "down"};
static const StatementWords s_state_words = {s_states, 3u};

// The units that a variable takes: none, a place in pixels, a turn, or a time
#define GAME_UNITS_NONE 0u
#define GAME_UNITS_PLACE 1u
#define GAME_UNITS_TURN 2u
#define GAME_UNITS_TIME 3u

unsigned int game_variable_kept(StatementWord word)
{
    unsigned int code = REDDO2D_NONE;
    return (statement_code(word, &s_kept_words, &code) == REDDO2D_READ) ? code : REDDO2D_NONE;
}

int game_verbs_sorted(void)
{
    return EMBED_CALL(reddo2d_chain.verbs_sorted, Reddo2dChainCfg, .verbs = s_verbs, .verbs_count = GAME_VERBS);
}

// the terminated text as a word
StatementWord game_word(const char *text)
{
    // a name is far below 2^32 bytes, which REDDO2D_CHAIN_BYTES bounds
    return (StatementWord){
        text, (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = REDDO2D_CHAIN_BYTES)};
}

// the place of the thing of the kind `kind` that the terminated `name` names, REDDO2D_NONE where none
unsigned int game_named(const Reddo2dGame *game, const char *name, unsigned int kind)
{
    const unsigned int place = EMBED_CALL(reddo2d_chain.found, Reddo2dChainCfg, .names = game->names,
                                          .names_count = game->count.names, .name = name);
    return ((place != REDDO2D_NONE) && (REDDO2D_GAME_KIND(place) == kind)) ? REDDO2D_GAME_INDEX(place) : REDDO2D_NONE;
}

// The chains of the `length` bytes at `text` into `chains`, `room` at most, and their count into `count`. A chain runs
// to a blank, or to the bracket that closes its words. The answer is REDDO2D_READ, or REDDO2D_WORD_COUNT
static unsigned int game_chains_split(const char *text, unsigned int length, StatementWord *chains, unsigned int room,
                                      unsigned int *count)
{
    *count = 0u;
    unsigned int at = 0u;
    for (;;)
    {
        // a span is no longer than the line, which is below REDDO2D_STATEMENT bytes
        at += (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = length - at,
                                       .other = s_blanks);
        if (at >= length)
        {
            return REDDO2D_READ;
        }
        if (*count == room)
        {
            return REDDO2D_WORD_COUNT;
        }
        unsigned int end = at + (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at,
                                                         .cap = length - at, .other = s_links_end);
        if ((end < length) && (text[end] == '('))
        {
            const char *const close =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + end, .cap = length - end, .byte = ')');
            if (close == EMBED_NULL)
            {
                return REDDO2D_WORD_COUNT;
            }
            // the bracket lies inside the line
            end = (unsigned int)(close - text) + 1u;
        }
        chains[*count] = (StatementWord){text + at, end - at};
        *count += 1u;
        at = end;
    }
}

// The key or the button and its state from the terminated `rest`, `<name>.<state>`. A button can come after the
// number of one pad, from 0 to 7, and a dot. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN
static unsigned int game_pressed_read(Reddo2dRule *rule, const char *text)
{
    const int one = (rule->event == REDDO2D_EVENT_PAD) && (text[0] >= '0') && (text[0] < (char)('0' + GAMEPADS)) &&
                    (text[1] == '.');
    // a digit below the count of the pads is the pad
    rule->pad = one ? (unsigned int)(text[0] - '0') : REDDO2D_NONE;
    const char *const rest = one ? (text + 2) : text;
    const StatementWord whole = game_word(rest);
    const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = rest, .cap = whole.length, .byte = '.');
    if ((dot == EMBED_NULL) || (dot == rest))
    {
        return REDDO2D_UNKNOWN;
    }
    // the dot lies inside the rest
    const unsigned int name = (unsigned int)(dot - rest);
    if (statement_code((StatementWord){dot + 1, whole.length - name - 1u}, &s_state_words, &rule->state) !=
        REDDO2D_READ)
    {
        return REDDO2D_UNKNOWN;
    }
    if (rule->event == REDDO2D_EVENT_KEY)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rule->key, .src = rest, .bytes = name);
        return REDDO2D_READ;
    }
    rule->detail = EMBED_CALL(gamepad.button, GamepadCfg, .text = rest, .length = name);
    return (rule->detail < GAMEPAD_BUTTONS) ? REDDO2D_READ : REDDO2D_UNKNOWN;
}

// The two objects of a collision from the terminated `rest`: the object of the longest front, then the other. The
// answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN
static unsigned int game_collision_read(const Reddo2dGame *game, Reddo2dRule *rule, const char *rest)
{
    const unsigned int place = EMBED_CALL(reddo2d_chain.parent, Reddo2dChainCfg, .names = game->names,
                                          .names_count = game->count.names, .name = rest);
    if ((place == REDDO2D_NONE) || (REDDO2D_GAME_KIND(place) != REDDO2D_GAME_OBJECT))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    rule->object = REDDO2D_GAME_INDEX(place);
    const unsigned int front = game_word(game->objects[rule->object].name).length;
    rule->other = (rest[front] == '.') ? game_named(game, rest + front + 1u, REDDO2D_GAME_OBJECT) : REDDO2D_NONE;
    return (rule->other != REDDO2D_NONE) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
}

// The object and the flag of a tile event from the terminated `rest`: the object of the longest front, then the name of
// the flag. The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN, or REDDO2D_UNKNOWN for no flag
static unsigned int game_tile_read(const Reddo2dGame *game, Reddo2dRule *rule, const char *rest)
{
    if (game_named(game, rest, REDDO2D_GAME_OBJECT) != REDDO2D_NONE)
    {
        return REDDO2D_UNKNOWN;
    }
    const unsigned int place = EMBED_CALL(reddo2d_chain.parent, Reddo2dChainCfg, .names = game->names,
                                          .names_count = game->count.names, .name = rest);
    if ((place == REDDO2D_NONE) || (REDDO2D_GAME_KIND(place) != REDDO2D_GAME_OBJECT))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    rule->object = REDDO2D_GAME_INDEX(place);
    const unsigned int front = game_word(game->objects[rule->object].name).length;
    if (rest[front] != '.')
    {
        return REDDO2D_UNKNOWN;
    }
    const StatementWord flag = game_word(rest + front + 1u);
    if (flag.length == 0u)
    {
        return REDDO2D_UNKNOWN;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rule->key, .src = flag.text, .bytes = flag.length);
    return REDDO2D_READ;
}

// The event of the chain `chain` into `rule`. The answer is REDDO2D_READ, or a refusal
static unsigned int game_event_read(const Reddo2dGame *game, Reddo2dRule *rule, StatementWord chain)
{
    char event[REDDO2D_CHAIN_BYTES];
    if (statement_name_set(event, chain) != REDDO2D_READ)
    {
        return REDDO2D_TEXT_LONG;
    }
    const char *const dot = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = event, .cap = chain.length, .byte = '.');
    // the dot, where found, lies inside the event
    const unsigned int word = (dot != EMBED_NULL) ? (unsigned int)(dot - event) : chain.length;
    if (statement_code((StatementWord){event, word}, &s_event_words, &rule->event) != REDDO2D_READ)
    {
        return REDDO2D_UNKNOWN;
    }
    const char *const rest = (dot != EMBED_NULL) ? (dot + 1) : (event + chain.length);
    const int alone = rest[0] == '\0';
    switch (rule->event)
    {
    case REDDO2D_EVENT_CREATE:
    case REDDO2D_EVENT_STEP:
    case REDDO2D_EVENT_DRAW_GUI:
        rule->object = alone ? REDDO2D_NONE : game_named(game, rest, REDDO2D_GAME_OBJECT);
        return (alone || (rule->object != REDDO2D_NONE)) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
    case REDDO2D_EVENT_ALARM:
        if ((rest[0] < '0') || (rest[0] > '7') || (rest[1] != '.'))
        {
            return REDDO2D_UNKNOWN;
        }
        // a digit from 0 to 7 is the alarm
        rule->detail = (unsigned int)(rest[0] - '0');
        rule->object = game_named(game, rest + 2, REDDO2D_GAME_OBJECT);
        return (rule->object != REDDO2D_NONE) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
    case REDDO2D_EVENT_COLLISION:
        return game_collision_read(game, rule, rest);
    case REDDO2D_EVENT_TILE:
        return game_tile_read(game, rule, rest);
    case REDDO2D_EVENT_KEY:
    case REDDO2D_EVENT_PAD:
        return game_pressed_read(rule, rest);
    default:
        rule->object = game_named(game, rest, REDDO2D_GAME_OBJECT);
        return (rule->object != REDDO2D_NONE) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
    }
}

// The units that the variable `variable` takes
static unsigned int game_variable_units(unsigned int variable)
{
    const int place = (variable <= REDDO2D_VARIABLE_SPEED) || (variable == REDDO2D_VARIABLE_GRAVITY) ||
                      (variable == REDDO2D_VARIABLE_FRICTION) || (variable == REDDO2D_VARIABLE_LOCAL_X) ||
                      (variable == REDDO2D_VARIABLE_LOCAL_Y);
    const int turn = (variable == REDDO2D_VARIABLE_DIRECTION) || (variable == REDDO2D_VARIABLE_GRAVITY_DIRECTION) ||
                     (variable == REDDO2D_VARIABLE_IMAGE_ANGLE) || (variable == REDDO2D_VARIABLE_LOCAL_ANGLE);
    const int time = (variable >= REDDO2D_VARIABLE_ALARM) && (variable < REDDO2D_VARIABLE_OWN);
    return place ? GAME_UNITS_PLACE : (turn ? GAME_UNITS_TURN : (time ? GAME_UNITS_TIME : GAME_UNITS_NONE));
}

unsigned int game_variable_found(const Reddo2dGame *game, unsigned int object, const char *star, unsigned int *variable)
{
    *variable = game_variable_kept(game_word(star));
    if (*variable != REDDO2D_NONE)
    {
        return REDDO2D_READ;
    }
    const Reddo2dObject *const owner = &game->objects[object];
    for (unsigned int slot = 0u; slot < owner->variables; slot += 1u)
    {
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = game->variables[owner->variable[slot]].name, .other = star,
                       .bytes = REDDO2D_CHAIN_BYTES) == 0)
        {
            *variable = REDDO2D_VARIABLE_OWN + slot;
            return REDDO2D_READ;
        }
    }
    return REDDO2D_NAME_UNKNOWN;
}

// The value of a verb of a variable. It is one number in the units of the variable, or a variable of a source. It is a
// sprite for `sprite_index` and `mask_index`. A multiply takes a number or a source with no unit. The answer is
// REDDO2D_READ, or a refusal
static unsigned int game_value_read(const Reddo2dGame *game, const Reddo2dRule *rule, const Reddo2dChain *chain,
                                    Reddo2dAction *action)
{
    const int sprite =
        (action->variable == REDDO2D_VARIABLE_SPRITE_INDEX) || (action->variable == REDDO2D_VARIABLE_MASK_INDEX);
    if ((chain->arguments != 1u) || (sprite && (action->verb != REDDO2D_VERB_SET)))
    {
        return (chain->arguments != 1u) ? REDDO2D_WORD_COUNT : REDDO2D_UNKNOWN;
    }
    if (sprite)
    {
        const unsigned int place = EMBED_CALL(reddo2d_chain.parent, Reddo2dChainCfg, .names = game->names,
                                              .names_count = game->count.names, .name = chain->argument[0]);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = action->name, .src = chain->argument[0], .bytes = REDDO2D_CHAIN_BYTES);
        return ((place != REDDO2D_NONE) && (REDDO2D_GAME_KIND(place) == REDDO2D_GAME_ATLAS)) ? REDDO2D_READ
                                                                                             : REDDO2D_NAME_UNKNOWN;
    }
    const unsigned int sourced = game_source_read(game, rule, chain->argument[0], action);
    if (sourced != REDDO2D_NONE)
    {
        return (chain->unit == REDDO2D_UNIT_NONE) ? sourced : REDDO2D_UNKNOWN;
    }
    const unsigned int units =
        (action->verb == REDDO2D_VERB_MULTIPLY) ? GAME_UNITS_NONE : game_variable_units(action->variable);
    const unsigned int unit = chain->unit;
    const int fits = (unit == REDDO2D_UNIT_NONE) || ((units == GAME_UNITS_PLACE) && (unit == REDDO2D_UNIT_PX)) ||
                     ((units == GAME_UNITS_TURN) && ((unit == REDDO2D_UNIT_DEG) || (unit == REDDO2D_UNIT_RAD))) ||
                     ((units == GAME_UNITS_TIME) && ((unit == REDDO2D_UNIT_S) || (unit == REDDO2D_UNIT_MS)));
    if (!fits)
    {
        return REDDO2D_UNKNOWN;
    }
    double number = 0.0;
    unsigned int answer =
        ((action->variable == REDDO2D_VARIABLE_VISIBLE) || (action->variable == REDDO2D_VARIABLE_ACTIVE))
            ? statement_truth(game_word(chain->argument[0]), &number)
            : REDDO2D_NUMBER;
    answer = (answer == REDDO2D_READ) ? answer
                                      : EMBED_CALL(reddo2d_chain.number, Reddo2dChainCfg, .chain_read = chain,
                                                   .argument = 0u, .low = (units == GAME_UNITS_TIME) ? 0.0 : -32768.0,
                                                   .high = 32767.0, .value_out = &number);
    // a turn in radians goes as degrees
    number = (unit == REDDO2D_UNIT_RAD) ? (number * (180.0 / 3.14159265358979323846)) : number;
    action->unit = unit;
    return (answer == REDDO2D_READ) ? statement_fixed(number, &action->value[0]) : answer;
}

// Who the chain of the name `name` moves, into `action`. In an event of the game, the object of the action becomes
// the subject of the rule. The answer is REDDO2D_READ, or a refusal
static unsigned int game_target_read(Reddo2dRule *rule, unsigned int name, int condition, Reddo2dAction *action)
{
    const unsigned int kind = (name == REDDO2D_NONE) ? 0u : REDDO2D_GAME_KIND(name);
    const unsigned int index = REDDO2D_GAME_INDEX(name);
    if ((name != REDDO2D_NONE) && (kind != REDDO2D_GAME_OBJECT) && (kind != REDDO2D_GAME_TARGET))
    {
        return REDDO2D_UNKNOWN;
    }
    if ((kind == REDDO2D_GAME_OBJECT) && (rule->object == REDDO2D_NONE) && !condition)
    {
        rule->subject = index;
    }
    const unsigned int self = (rule->object != REDDO2D_NONE) ? rule->object : rule->subject;
    const int collision = rule->event == REDDO2D_EVENT_COLLISION;
    action->target = (name == REDDO2D_NONE)                  ? REDDO2D_TARGET_GAME
                     : (kind == REDDO2D_GAME_TARGET)         ? index
                     : (index == self)                       ? REDDO2D_TARGET_SELF
                     : (collision && (index == rule->other)) ? REDDO2D_TARGET_OTHER
                                                             : REDDO2D_TARGET_OBJECT;
    action->object = (action->target == REDDO2D_TARGET_SELF)     ? self
                     : (action->target == REDDO2D_TARGET_OTHER)  ? rule->other
                     : (action->target == REDDO2D_TARGET_OBJECT) ? index
                                                                 : REDDO2D_NONE;
    const int lost = ((action->target == REDDO2D_TARGET_SELF) && (self == REDDO2D_NONE)) ||
                     ((action->target == REDDO2D_TARGET_OTHER) && !collision);
    return lost ? REDDO2D_NAME_UNKNOWN : REDDO2D_READ;
}

// An action, or a condition where `condition` is 1, from the chain `text` into `action`. The answer is REDDO2D_READ,
// or a refusal
static unsigned int game_action_read(const Reddo2dGame *game, Reddo2dRule *rule, StatementWord text, int condition,
                                     Reddo2dAction *action)
{
    Reddo2dChain chain;
    unsigned int answer =
        EMBED_CALL(reddo2d_chain.read, Reddo2dChainCfg, .text = text.text, .length = text.length, .names = game->names,
                   .names_count = game->count.names, .verbs = s_verbs, .verbs_count = GAME_VERBS, .chain_out = &chain);
    answer = (answer == REDDO2D_READ) ? game_target_read(rule, chain.name, condition, action) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const int alarm = chain.verb == GAME_VERB_ALARM;
    // a verb below GAME_VERB_LAYER wraps past the verbs of a layer
    const unsigned int layer = chain.verb - GAME_VERB_LAYER;
    const unsigned int layer_verb = ((layer & 1u) != 0u) ? REDDO2D_VERB_LAYER_SET : REDDO2D_VERB_LAYER_ADD;
    action->verb = alarm ? REDDO2D_VERB_SET : ((layer < GAME_LAYER_VERBS) ? layer_verb : chain.verb);
    action->variable = (layer < 2u) ? REDDO2D_VARIABLE_HSPEED : REDDO2D_VARIABLE_VSPEED;
    const int world = REDDO2D_VERB_OF_GAME(action->verb);
    const int asks = (action->verb >= REDDO2D_VERB_BELOW) && (action->verb <= REDDO2D_VERB_EQUAL);
    // the draw of the GUI changes nothing in the world, and a text or a bar draws in that event alone
    const int drawn = (rule->event == REDDO2D_EVENT_DRAW_GUI) && !condition;
    const int draws = (action->verb == REDDO2D_VERB_DRAW_TEXT) || (action->verb == REDDO2D_VERB_DRAW_HEALTHBAR);
    if ((world != (action->target == REDDO2D_TARGET_GAME)) || (condition != asks) || (world && condition) ||
        (drawn != draws))
    {
        return REDDO2D_UNKNOWN;
    }
    if (drawn)
    {
        return (action->verb == REDDO2D_VERB_DRAW_TEXT) ? game_text_read(game, rule, &chain, action)
                                                        : game_healthbar_read(game, rule, &chain, action);
    }
    if (world)
    {
        return game_world_read(game, rule, &chain, action);
    }
    if (action->verb == REDDO2D_VERB_DESTROY)
    {
        return (chain.arguments == 0u) ? REDDO2D_READ : REDDO2D_WORD_COUNT;
    }
    if (action->verb == REDDO2D_VERB_PARENT_SET)
    {
        return game_parent_read(game, rule, &chain, action);
    }
    if (alarm)
    {
        const int digit = (chain.star[0] >= '0') && (chain.star[0] <= '7') && (chain.star[1] == '\0');
        // a digit from 0 to 7 is the alarm
        action->variable = REDDO2D_VARIABLE_ALARM + (digit ? (unsigned int)(chain.star[0] - '0') : 0u);
        answer = digit ? REDDO2D_READ : REDDO2D_UNKNOWN;
    }
    else
    {
        answer = game_variable_found(game, action->object, chain.star, &action->variable);
    }
    // the count of the instances is a condition of an object alone, and a condition of an object asks for its count
    const int number = action->variable == REDDO2D_VARIABLE_NUMBER;
    answer = ((answer == REDDO2D_READ) && (number != (action->target == REDDO2D_TARGET_OBJECT && condition)))
                 ? REDDO2D_UNKNOWN
                 : answer;
    return (answer == REDDO2D_READ) ? game_value_read(game, rule, &chain, action) : answer;
}

unsigned int game_rule_read(const Reddo2dGame *game, const char *text, unsigned int length, unsigned int at,
                            Reddo2dRule *rule)
{
    const StatementLine line = statement_line(text, length, at);
    StatementWord chains[REDDO2D_CONDITIONS + 2u];
    unsigned int count = 0u;
    unsigned int answer = game_chains_split(line.text, line.length, chains, REDDO2D_CONDITIONS + 2u, &count);
    if ((answer != REDDO2D_READ) || (count < 2u))
    {
        return (answer != REDDO2D_READ) ? answer : REDDO2D_WORD_COUNT;
    }
    rule->object = REDDO2D_NONE;
    rule->other = REDDO2D_NONE;
    rule->subject = REDDO2D_NONE;
    rule->pad = REDDO2D_NONE;
    answer = game_event_read(game, rule, chains[0]);
    answer = (answer == REDDO2D_READ) ? game_action_read(game, rule, chains[count - 1u], 0, &rule->action) : answer;
    rule->conditions = count - 2u;
    for (unsigned int each = 0u; (answer == REDDO2D_READ) && (each < rule->conditions); each += 1u)
    {
        answer = game_action_read(game, rule, chains[each + 1u], 1, &rule->condition[each]);
    }
    return answer;
}
