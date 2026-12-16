// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// world_rule.c: the runs of the rules of a world. A rule runs its action where each of its conditions holds. The rules
// of one event of an object are one run of the sorted rules, which the begin found once (world.c). A collision finds
// its run by a binary search, from the object of the instance and each of its parents. An event of the game runs once,
// or once for each instance of the object of its action. The draw of the GUI reads the conditions of a rule and the
// variables of an instance, and changes nothing
#include "world_internal.h"

// the order of the event, the object, the other object and the detail of a rule against those sought
static int rule_order(const Reddo2dRule *rule, const unsigned int *sought)
{
    const unsigned int held[4] = {rule->event, rule->object, rule->other, rule->detail};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (held[at] != sought[at])
        {
            return (held[at] < sought[at]) ? -1 : 1;
        }
    }
    return 0;
}

unsigned int world_rules_bound(const Reddo2dGame *game, unsigned int event, unsigned int object, unsigned int other,
                               unsigned int detail, int after)
{
    const unsigned int sought[4] = {event, object, other, detail};
    unsigned int low = 0u;
    unsigned int high = game->count.rules;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = rule_order(&game->rules[middle], sought);
        const int before = after ? (order <= 0) : (order < 0);
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

// whether the condition `condition` holds for the rows `self` and `other`
static int rule_holds(const Reddo2dWorld *world, const Reddo2dAction *condition, unsigned int self, unsigned int other)
{
    const unsigned int row = (condition->target == REDDO2D_TARGET_SELF) ? self : other;
    if ((condition->target != REDDO2D_TARGET_OBJECT) && (row == REDDO2D_NONE))
    {
        return 0;
    }
    // a count of instances is below REDDO2D_INSTANCES, far below 32768
    const embed_i32 value = (condition->target == REDDO2D_TARGET_OBJECT)
                                ? REDDO2D_FIXED((embed_i32)world->number[condition->object])
                                : world_variable(world, row, condition->variable);
    const embed_i32 sought = condition->value[0];
    return (condition->verb == REDDO2D_VERB_BELOW)   ? (value < sought)
           : (condition->verb == REDDO2D_VERB_ABOVE) ? (value > sought)
                                                     : (value == sought);
}

// The value that the action of the rule `rule` writes: a sprite as its place, or an alarm in steps in 16.16. A time in
// seconds or in milliseconds goes as steps at the speed of the game
static embed_i32 rule_value(const Reddo2dWorld *world, unsigned int rule)
{
    const Reddo2dAction *const action = &world->game->rules[rule].action;
    const embed_i64 speed = (embed_i64)world->game->speed;
    const embed_i64 value = (embed_i64)action->value[0];
    const embed_i64 steps = (action->unit == REDDO2D_UNIT_S)    ? (value * speed)
                            : (action->unit == REDDO2D_UNIT_MS) ? ((value * speed) / 1000)
                                                                : value;
    const int sprite =
        (action->variable == REDDO2D_VARIABLE_SPRITE_INDEX) || (action->variable == REDDO2D_VARIABLE_MASK_INDEX);
    // a place of a sprite is a row of the table of sprites, and REDDO2D_NONE writes as no sprite. Steps past 32 bits
    // stop at the most that 32 bits hold
    return sprite ? (embed_i32)world->rule_sprite[rule] : (embed_i32)((steps > 2147483647) ? 2147483647 : steps);
}

// the action of the rule `rule` on the row `row`
static void rule_put(Reddo2dWorld *world, unsigned int rule, unsigned int row)
{
    const Reddo2dAction *const action = &world->game->rules[rule].action;
    if (action->verb == REDDO2D_VERB_DESTROY)
    {
        world_gone(world, row);
        return;
    }
    const embed_i32 value = rule_value(world, rule);
    // a sum wraps through 32 bits without a fault, as the motion adds
    const embed_i32 added = (embed_i32)((embed_u32)world_variable(world, row, action->variable) + (embed_u32)value);
    world_variable_put(world, row, action->variable, (action->verb == REDDO2D_VERB_ADD) ? added : value);
}

// The speed of the layer of the action `action` of the rule `rule` set or added. An action whose layer the room does
// not hold moves nothing
static void rule_layer_put(Reddo2dWorld *world, unsigned int rule, const Reddo2dAction *action)
{
    const unsigned int layer = world->rule_layer[rule];
    if (layer == REDDO2D_NONE)
    {
        return;
    }
    embed_i32 *const speed =
        (action->variable == REDDO2D_VARIABLE_HSPEED) ? &world->layer_hspeed[layer] : &world->layer_vspeed[layer];
    // a sum wraps through 32 bits without a fault, as the motion adds
    const embed_i32 added = (embed_i32)((embed_u32)*speed + (embed_u32)action->value[0]);
    *speed = (action->verb == REDDO2D_VERB_LAYER_ADD) ? added : action->value[0];
}

// the action of the game of the rule `rule`
static void rule_world_put(Reddo2dWorld *world, unsigned int rule)
{
    const Reddo2dAction *const action = &world->game->rules[rule].action;
    switch (action->verb)
    {
    case REDDO2D_VERB_INSTANCE_CREATE:
        (void)EMBED_CALL(reddo2d_world_created, Reddo2dWorldCfg, .world = world, .object = action->object,
                         .x = action->value[0], .y = action->value[1]);
        break;
    case REDDO2D_VERB_VIEW_FOLLOW:
        world->view_follow = action->object;
        break;
    case REDDO2D_VERB_VIEW_SET:
        world->view_follow = REDDO2D_NONE;
        world->view_x = action->value[0];
        world->view_y = action->value[1];
        break;
    case REDDO2D_VERB_ROOM_GOTO:
        world->room_next = (world->maps != NULL) ? action->object : REDDO2D_NONE;
        break;
    case REDDO2D_VERB_LAYER_SET:
    case REDDO2D_VERB_LAYER_ADD:
        rule_layer_put(world, rule, action);
        break;
    default:
        world->ended = 1u;
        break;
    }
}

// The rule `rule` run for the rows `self` and `other`: its action, where each of its conditions holds. An action of an
// object moves each instance of the object that is in the world
static void rule_run(Reddo2dWorld *world, unsigned int rule, unsigned int self, unsigned int other)
{
    const Reddo2dRule *const held = &world->game->rules[rule];
    for (unsigned int at = 0u; at < held->conditions; at += 1u)
    {
        if (!rule_holds(world, &held->condition[at], self, other))
        {
            return;
        }
    }
    const unsigned int target = held->action.target;
    if (target == REDDO2D_TARGET_GAME)
    {
        rule_world_put(world, rule);
        return;
    }
    if (target != REDDO2D_TARGET_OBJECT)
    {
        const unsigned int row = (target == REDDO2D_TARGET_SELF) ? self : other;
        if (row != REDDO2D_NONE)
        {
            rule_put(world, rule, row);
        }
        return;
    }
    const unsigned int count = world->count;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        if (((world->flags[row] & REDDO2D_ALIVE) != 0u) && world_kin(world, world->object[row], held->action.object))
        {
            rule_put(world, rule, row);
        }
    }
}

void world_kind_run(Reddo2dWorld *world, unsigned int row, unsigned int kind)
{
    const Reddo2dRun run = world->runs[world->object[row]][kind];
    for (unsigned int rule = run.first; rule < run.end; rule += 1u)
    {
        rule_run(world, rule, row, REDDO2D_NONE);
    }
}

void world_tile_run(Reddo2dWorld *world, unsigned int row, embed_u32 touched)
{
    const Reddo2dRun run = world->runs[world->object[row]][world_kind(REDDO2D_EVENT_TILE, 0u)];
    for (unsigned int rule = run.first; rule < run.end; rule += 1u)
    {
        const unsigned int flag = world->rule_flag[rule];
        if ((flag != REDDO2D_NONE) && (((touched >> flag) & 1u) != 0u))
        {
            rule_run(world, rule, row, REDDO2D_NONE);
        }
    }
}

void world_collision_run(Reddo2dWorld *world, unsigned int row, unsigned int other)
{
    const Reddo2dGame *const game = world->game;
    for (unsigned int one = world->object[row]; one != REDDO2D_NONE; one = game->objects[one].parent)
    {
        for (unsigned int two = world->object[other]; two != REDDO2D_NONE; two = game->objects[two].parent)
        {
            const unsigned int first = world_rules_bound(game, REDDO2D_EVENT_COLLISION, one, two, 0u, 0);
            const unsigned int end = world_rules_bound(game, REDDO2D_EVENT_COLLISION, one, two, 0u, 1);
            for (unsigned int rule = first; rule < end; rule += 1u)
            {
                rule_run(world, rule, row, other);
            }
            if (first != end)
            {
                return;
            }
        }
    }
}

unsigned int reddo2d_world_held(const Reddo2dWorldCfg *args)
{
    const Reddo2dRule *const held = &args->world_read->game->rules[args->rule];
    unsigned int holds = 1u;
    for (unsigned int at = 0u; holds && (at < held->conditions); at += 1u)
    {
        holds = rule_holds(args->world_read, &held->condition[at], args->row, REDDO2D_NONE) ? 1u : 0u;
    }
    return holds;
}

embed_i32 reddo2d_world_value(const Reddo2dWorldCfg *args)
{
    return world_variable(args->world_read, args->row, args->variable);
}

// The rule `rule` of an event of the game run once, or once for each instance of its subject in the world
static void rule_game_run(Reddo2dWorld *world, unsigned int rule)
{
    const unsigned int subject = world->game->rules[rule].subject;
    if (subject == REDDO2D_NONE)
    {
        rule_run(world, rule, REDDO2D_NONE, REDDO2D_NONE);
        return;
    }
    const unsigned int count = world->count;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        if (((world->flags[row] & REDDO2D_ALIVE) != 0u) && world_kin(world, world->object[row], subject))
        {
            rule_run(world, rule, row, REDDO2D_NONE);
        }
    }
}

void world_game_run(Reddo2dWorld *world, unsigned int event, const Reddo2dPads *pads)
{
    const Reddo2dGame *const game = world->game;
    embed_u32 buttons[3] = {0u, 0u, 0u};
    for (unsigned int pad = 0u; (pads != NULL) && (pad < GUI_GAMEPADS); pad += 1u)
    {
        buttons[REDDO2D_PRESSED] |= pads->pads[pad].pressed;
        buttons[REDDO2D_RELEASED] |= pads->pads[pad].released;
        buttons[REDDO2D_DOWN] |= pads->pads[pad].down;
    }
    const embed_u64 keys[3] = {world->key_pressed, world->key_released, world->key_down};
    const unsigned int first = world_rules_bound(game, event, REDDO2D_NONE, REDDO2D_NONE, 0u, 0);
    const unsigned int end = world_rules_bound(game, event, REDDO2D_NONE, REDDO2D_NONE, REDDO2D_NONE, 1);
    for (unsigned int rule = first; rule < end; rule += 1u)
    {
        const Reddo2dRule *const held = &game->rules[rule];
        const unsigned int key = world->rule_key[rule];
        const int keyed = (key != REDDO2D_NONE) && (((keys[held->state] >> key) & 1u) != 0u);
        const int pressed = ((buttons[held->state] >> held->detail) & 1u) != 0u;
        const int runs = (event == REDDO2D_EVENT_KEY) ? keyed : ((event == REDDO2D_EVENT_PAD) ? pressed : 1);
        if (runs)
        {
            rule_game_run(world, rule);
        }
    }
}
