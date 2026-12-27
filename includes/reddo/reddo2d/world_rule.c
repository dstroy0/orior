// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_rule.c: the runs of the rules of a world. A rule runs its action where each of its conditions holds. The rules
// of one event of an object are one run of the sorted rules, which the begin found once (world.c). A collision finds
// its run by a binary search, from the object of the instance and each of its parents. An event of the game runs once,
// or once for each instance of the object of its action. The draw of the GUI reads the conditions of a rule and the
// variables of an instance, and changes nothing
#include "memoria_operor/memoria_operor.h"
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

// Whether an action on the object `object` reaches the row `row`. It reaches each active instance of the object, and of
// each object that descends from it. A write of `active_self` reaches those that are not active too, as
// instance_activate_object of GameMaker does
static int rule_reaches(const Reddo2dWorld *world, const Reddo2dAction *action, unsigned int object, unsigned int row)
{
    const int writes = (action->variable == REDDO2D_VARIABLE_ACTIVE) &&
                       ((action->verb == REDDO2D_VERB_SET) || (action->verb == REDDO2D_VERB_ADD) ||
                        (action->verb == REDDO2D_VERB_MULTIPLY));
    const embed_u32 flags = world->flags[row];
    return (writes ? ((flags & REDDO2D_ALIVE) != 0u) : REDDO2D_ACTIVE(flags)) &&
           world_kin(world, world->object[row], object);
}

// The first active row of `world` whose object is `object` or descends from it, REDDO2D_NONE where none
static unsigned int rule_first(const Reddo2dWorld *world, unsigned int object)
{
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        if (REDDO2D_ACTIVE(world->flags[row]) && world_kin(world, world->object[row], object))
        {
            return row;
        }
    }
    return REDDO2D_NONE;
}

// The row of the source `source` of the object `object`, for the rows `self` and `other` of the event. A number has no
// row, and REDDO2D_NONE is the answer
static unsigned int rule_source_row(const Reddo2dWorld *world, unsigned int source, unsigned int object,
                                    unsigned int self, unsigned int other)
{
    return (source == REDDO2D_SOURCE_SELF)     ? self
           : (source == REDDO2D_SOURCE_OTHER)  ? other
           : (source == REDDO2D_SOURCE_OBJECT) ? rule_first(world, object)
                                               : REDDO2D_NONE;
}

int world_sourced(const Reddo2dWorld *world, const Reddo2dAction *action, unsigned int self, unsigned int other,
                  embed_i32 *value)
{
    const unsigned int source = action->source;
    const unsigned int row = rule_source_row(world, source, action->source_object, self, other);
    *value = (row != REDDO2D_NONE) ? world_variable(world, row, action->source_variable) : action->value[0];
    return (source == REDDO2D_SOURCE_NUMBER) || (row != REDDO2D_NONE);
}

// The impulse of the action `action` on `self`, at the place of `other`. Each value comes from its source, and a
// source with no instance gives no impulse
static void rule_impulse_put(Reddo2dWorld *world, const Reddo2dAction *action, unsigned int self, unsigned int other)
{
    embed_i32 across = 0;
    const int first = world_sourced(world, action, self, other, &across);
    const unsigned int source = action->second_source;
    const unsigned int row = rule_source_row(world, source, action->second_object, self, other);
    const embed_i32 down =
        (row != REDDO2D_NONE) ? world_variable(world, row, action->second_variable) : action->value[1];
    if (first && ((source == REDDO2D_SOURCE_NUMBER) || (row != REDDO2D_NONE)))
    {
        world_ragdoll_pushed(world, self, other, across, down);
    }
}

// whether the condition `condition` holds for the rows `self` and `other`. A source with no instance holds nothing
static int rule_holds(const Reddo2dWorld *world, const Reddo2dAction *condition, unsigned int self, unsigned int other)
{
    const unsigned int row = (condition->target == REDDO2D_TARGET_SELF) ? self : other;
    embed_i32 sought = 0;
    if (((condition->target != REDDO2D_TARGET_OBJECT) && (row == REDDO2D_NONE)) ||
        !world_sourced(world, condition, self, other, &sought))
    {
        return 0;
    }
    // a count of instances is below REDDO2D_INSTANCES, far below 32768
    const embed_i32 value = (condition->target == REDDO2D_TARGET_OBJECT)
                                ? REDDO2D_FIXED((embed_i32)world->number[condition->object])
                                : world_variable(world, row, condition->variable);
    return (condition->verb == REDDO2D_VERB_BELOW)   ? (value < sought)
           : (condition->verb == REDDO2D_VERB_ABOVE) ? (value > sought)
                                                     : (value == sought);
}

// The value that the action of the rule `rule` writes from its value `number`. A sprite goes as its place, and an
// alarm goes in steps in 16.16. A time in seconds or in milliseconds goes as steps at the speed of the game
static embed_i32 rule_value(const Reddo2dWorld *world, unsigned int rule, embed_i32 number)
{
    const Reddo2dAction *const action = &world->game->rules[rule].action;
    const embed_i64 speed = (embed_i64)world->game->speed;
    const embed_i64 value = (embed_i64)number;
    const embed_i64 steps = (action->unit == REDDO2D_UNIT_S)    ? (value * speed)
                            : (action->unit == REDDO2D_UNIT_MS) ? ((value * speed) / 1000)
                                                                : value;
    const int sprite =
        (action->variable == REDDO2D_VARIABLE_SPRITE_INDEX) || (action->variable == REDDO2D_VARIABLE_MASK_INDEX);
    // a place of a sprite is a row of the table of sprites, and REDDO2D_NONE writes as no sprite. Steps past 32 bits
    // stop at the most that 32 bits hold
    return sprite ? (embed_i32)world->rule_sprite[rule] : (embed_i32)((steps > 2147483647) ? 2147483647 : steps);
}

// The action of the rule `rule` on the row `row`, with the value `number` of its source. A multiply takes the product
// in 16.16, cut to the range of 32 bits
static void rule_put(Reddo2dWorld *world, unsigned int rule, unsigned int row, embed_i32 number)
{
    const Reddo2dAction *const action = &world->game->rules[rule].action;
    if (action->verb == REDDO2D_VERB_PARENT_SET)
    {
        // the number is a row of the world, and -1 is REDDO2D_NONE
        world_tree_parented(world, row, (unsigned int)number, action->place == REDDO2D_PLACE_CHILD);
        return;
    }
    if (action->verb == REDDO2D_VERB_DESTROY)
    {
        world_gone(world, row);
        return;
    }
    const embed_i32 value = rule_value(world, rule, number);
    const embed_i32 held = world_variable(world, row, action->variable);
    // A sum wraps through 32 bits without a fault, as the motion adds. A turn past 16.16 loses whole turns instead, and
    // thus the picture does not jump
    const embed_i64 sum = (embed_i64)held + (embed_i64)value;
    const int past = (sum > 2147483647LL) || (sum < -2147483648LL);
    const int unwound = past && ((action->variable == REDDO2D_VARIABLE_IMAGE_ANGLE) ||
                                 (action->variable == REDDO2D_VARIABLE_LOCAL_ANGLE));
    // the rest of whole turns is inside 360 degrees, and any other sum keeps its low 32 bits
    const embed_i32 added =
        unwound ? (embed_i32)(sum % REDDO2D_FIXED(360)) : (embed_i32)((embed_u32)held + (embed_u32)value);
    const embed_i64 product = ((embed_i64)held * (embed_i64)value) / 65536;
    const embed_i64 kept =
        (product < -2147483647LL) ? -2147483647LL : ((product > 2147483647LL) ? 2147483647LL : product);
    // the product keeps inside 32 bits
    const embed_i32 multiplied = (embed_i32)kept;
    world_variable_put(world, row, action->variable,
                       (action->verb == REDDO2D_VERB_ADD)        ? added
                       : (action->verb == REDDO2D_VERB_MULTIPLY) ? multiplied
                                                                 : value);
}

// The place of the action `action` into `place`, from the place of the row `self` where the action is relative. A
// relative place takes the scale of `self` and then its turn
static void rule_placed(const Reddo2dWorld *world, const Reddo2dAction *action, unsigned int self, embed_i32 *place)
{
    if (action->place != REDDO2D_PLACE_RELATIVE)
    {
        place[0] = action->value[0];
        place[1] = action->value[1];
        return;
    }
    embed_i32 way[2] = {0, 0};
    world_way(world, self, action->value[0], action->value[1], way);
    // each sum wraps through 32 bits without a fault, as the motion adds
    place[0] = (embed_i32)((embed_u32)world->x[self] + (embed_u32)way[0]);
    place[1] = (embed_i32)((embed_u32)world->y[self] + (embed_u32)way[1]);
}

// The middle of the overlap of the masks of the rows `self` and `other` into `place`. Boxes that do not overlap give
// the middle of the gap between them
static void rule_contact(const Reddo2dWorld *world, unsigned int self, unsigned int other, embed_i32 *place)
{
    const PhysicsBox one = world_box(world, self, world->x[self], world->y[self]);
    const PhysicsBox two = world_box(world, other, world->x[other], world->y[other]);
    const embed_i32 left = (one.left > two.left) ? one.left : two.left;
    const embed_i32 right = (one.right < two.right) ? one.right : two.right;
    const embed_i32 top = (one.top > two.top) ? one.top : two.top;
    const embed_i32 bottom = (one.bottom < two.bottom) ? one.bottom : two.bottom;
    // the edges of two boxes of the room lie inside 32767 pixels, and their sum fits 64 bits
    place[0] = (embed_i32)(((embed_i64)left + (embed_i64)right) / 2);
    place[1] = (embed_i32)(((embed_i64)top + (embed_i64)bottom) / 2);
}

// The instance of the action `action` made, at the place of rule_placed, at the end of a limb of `self`, or at the
// contact of `self` and `other`. A limb that `self` does not have puts the instance at the place of `self`. The new
// instance takes the scale and the turn of `self` where its place comes from `self`.
//
// A child goes into `self` with the values of its object as its local values. A `self` that is not in the world gets no
// child
static void rule_created(Reddo2dWorld *world, const Reddo2dAction *action, unsigned int self, unsigned int other)
{
    const int from_self = action->place != REDDO2D_PLACE_ROOM;
    const int contact = action->place == REDDO2D_PLACE_CONTACT;
    const int child = action->place == REDDO2D_PLACE_CHILD;
    if ((from_self && (self == REDDO2D_NONE)) || (contact && (other == REDDO2D_NONE)) ||
        (child && ((world->flags[self] & REDDO2D_ALIVE) == 0u)))
    {
        return;
    }
    embed_i32 place[2] = {0, 0};
    switch (action->place)
    {
    case REDDO2D_PLACE_BONE:
        place[0] = world->x[self];
        place[1] = world->y[self];
        (void)world_ragdoll_end(world, self, action->name, place);
        break;
    case REDDO2D_PLACE_CONTACT:
        rule_contact(world, self, other, place);
        break;
    default:
        rule_placed(world, action, self, place);
        break;
    }
    const unsigned int row = world_made(world, action->object, place[0], place[1]);
    if (row == REDDO2D_NONE)
    {
        return;
    }
    if (child)
    {
        world_tree_placed(world, row, self, 0u);
    }
    else if (from_self)
    {
        world_variable_put(world, row, REDDO2D_VARIABLE_IMAGE_XSCALE, world->image_xscale[self]);
        world_variable_put(world, row, REDDO2D_VARIABLE_IMAGE_YSCALE, world->image_yscale[self]);
        world_variable_put(world, row, REDDO2D_VARIABLE_IMAGE_ANGLE, world->image_angle[self]);
    }
    world_created_run(world, row);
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

// the side `side` of a view in 16.16, kept from 1 pixel to the most of a view
static embed_i32 rule_view_kept(embed_i64 side)
{
    const embed_i64 least = REDDO2D_FIXED(1);
    const embed_i64 most = REDDO2D_FIXED(REDDO2D_VIEW_MOST);
    // the kept side holds in 16.16
    return (embed_i32)((side < least) ? least : ((side > most) ? most : side));
}

// the action of the game of the rule `rule`, with `self` and `other` the rows of its event
static void rule_world_put(Reddo2dWorld *world, unsigned int rule, unsigned int self, unsigned int other)
{
    const Reddo2dAction *const action = &world->game->rules[rule].action;
    switch (action->verb)
    {
    case REDDO2D_VERB_INSTANCE_CREATE:
        rule_created(world, action, self, other);
        break;
    case REDDO2D_VERB_VIEW_FOLLOW:
        world->view_follow = action->object;
        break;
    case REDDO2D_VERB_VIEW_SET:
        world->view_follow = REDDO2D_NONE;
        world->view_x = action->value[0];
        world->view_y = action->value[1];
        break;
    case REDDO2D_VERB_VIEW_SIZE_SET:
        world->view_width = action->value[0];
        world->view_height = action->value[1];
        break;
    case REDDO2D_VERB_VIEW_SIZE_ADD:
        world->view_width = rule_view_kept((embed_i64)world->view_width + action->value[0]);
        world->view_height = rule_view_kept((embed_i64)world->view_height + action->value[1]);
        break;
    case REDDO2D_VERB_PHYSICS_APPLY_IMPULSE:
        rule_impulse_put(world, action, self, other);
        break;
    case REDDO2D_VERB_SKELETON_BONE_STATE_SET:
        if (self != REDDO2D_NONE)
        {
            embed_i32 place[2] = {0, 0};
            rule_placed(world, action, self, place);
            world_ragdoll_reach_set(world, self, action->name, place[0], place[1]);
        }
        break;
    case REDDO2D_VERB_ROOM_GOTO:
        world->room_next = (world->maps != EMBED_NULL) ? action->object : REDDO2D_NONE;
        break;
    case REDDO2D_VERB_AUDIO_PLAY_SOUND:
        // a sound past the most of one step does not play, as the sound does not move the world
        if (world->sounds_played < REDDO2D_SOUNDS_PLAYED)
        {
            world->sound_played[world->sounds_played] = REDDO2D_GAME_INDEX(action->object);
            world->sounds_played += 1u;
        }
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

// The number that the action `action` takes from its source for the rows `self` and `other`, into `number`. The number
// of a `parent.set` is the row of the parent, and -1 for none. The answer is 1, or 0 for a source with no instance
static int rule_number(const Reddo2dWorld *world, const Reddo2dAction *action, unsigned int self, unsigned int other,
                       embed_i32 *number)
{
    if (action->verb != REDDO2D_VERB_PARENT_SET)
    {
        return world_sourced(world, action, self, other, number);
    }
    const unsigned int up = rule_source_row(world, action->source, action->source_object, self, other);
    // a row is below REDDO2D_INSTANCES, and REDDO2D_NONE goes as -1
    *number = (embed_i32)up;
    return (action->source == REDDO2D_SOURCE_NUMBER) || (up != REDDO2D_NONE);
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
        rule_world_put(world, rule, self, other);
        return;
    }
    // the value of the source comes once, before the action moves any instance
    embed_i32 number = 0;
    if (!rule_number(world, &held->action, self, other, &number))
    {
        return;
    }
    if (target != REDDO2D_TARGET_OBJECT)
    {
        const unsigned int row = (target == REDDO2D_TARGET_SELF) ? self : other;
        if (row != REDDO2D_NONE)
        {
            rule_put(world, rule, row, number);
        }
        return;
    }
    const unsigned int count = world->count;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        if (rule_reaches(world, &held->action, held->action.object, row))
        {
            rule_put(world, rule, row, number);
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

unsigned int reddo2d_world_sourced(const Reddo2dWorldCfg *args)
{
    return world_sourced(args->world_read, &args->world_read->game->rules[args->rule].action, args->row, REDDO2D_NONE,
                         args->value_out)
               ? 1u
               : 0u;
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
        if (rule_reaches(world, &world->game->rules[rule].action, subject, row))
        {
            rule_run(world, rule, row, REDDO2D_NONE);
        }
    }
}

void world_game_run(Reddo2dWorld *world, unsigned int event, const Reddo2dPads *pads)
{
    const Reddo2dGame *const game = world->game;
    // the buttons of each pad in its states, and last those of any pad
    embed_u32 buttons[GAMEPADS + 1u][3];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = buttons, .val = 0, .bytes = EMBED_SIZEOF(buttons));
    for (unsigned int pad = 0u; (pads != EMBED_NULL) && (pad < GAMEPADS); pad += 1u)
    {
        buttons[pad][REDDO2D_PRESSED] = pads->pads[pad].pressed;
        buttons[pad][REDDO2D_RELEASED] = pads->pads[pad].released;
        buttons[pad][REDDO2D_DOWN] = pads->pads[pad].down;
        buttons[GAMEPADS][REDDO2D_PRESSED] |= pads->pads[pad].pressed;
        buttons[GAMEPADS][REDDO2D_RELEASED] |= pads->pads[pad].released;
        buttons[GAMEPADS][REDDO2D_DOWN] |= pads->pads[pad].down;
    }
    const embed_u64 keys[3] = {world->key_pressed, world->key_released, world->key_down};
    const unsigned int first = world_rules_bound(game, event, REDDO2D_NONE, REDDO2D_NONE, 0u, 0);
    const unsigned int end = world_rules_bound(game, event, REDDO2D_NONE, REDDO2D_NONE, REDDO2D_NONE, 1);
    for (unsigned int rule = first; rule < end; rule += 1u)
    {
        const Reddo2dRule *const held = &game->rules[rule];
        const unsigned int key = world->rule_key[rule];
        const int keyed = (key != REDDO2D_NONE) && (((keys[held->state] >> key) & 1u) != 0u);
        const unsigned int pad = (held->pad < GAMEPADS) ? held->pad : GAMEPADS;
        const int pressed = ((buttons[pad][held->state] >> held->detail) & 1u) != 0u;
        const int runs = (event == REDDO2D_EVENT_KEY) ? keyed : ((event == REDDO2D_EVENT_PAD) ? pressed : 1);
        if (runs)
        {
            rule_game_run(world, rule);
        }
    }
}
