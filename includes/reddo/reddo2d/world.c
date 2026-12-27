// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world.c: the begin of a world, the start and the end of its instances, its keys and its digest. The begin works
// out once what each step needs from the game. That is the parents of each object as bits, and the rules of each
// kind of each object. Then it is the sprite of each object and of each rule. It is also the keys that the rules name.
// Each find is a binary search of a sorted table.
//
// A row that goes stays in the tables until the end of the step. Then one pass over each table moves each row that
// stays down over the rows that went, with no branch
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "world_internal.h"

// The tables of the rows of a world, each of 4 bytes a row. The flags come last, since the pass over each other table
// reads them
#define WORLD_FIXED_COLUMNS 33u
#define WORLD_COLUMNS (WORLD_FIXED_COLUMNS + REDDO2D_ALARMS + REDDO2D_VARIABLES + 1u)
static void world_columns(Reddo2dWorld *world, embed_u32 **columns)
{
    void *const fixed[WORLD_FIXED_COLUMNS] = {world->object,
                                              world->id,
                                              world->x,
                                              world->y,
                                              world->xprevious,
                                              world->yprevious,
                                              world->hspeed,
                                              world->vspeed,
                                              world->gravity,
                                              world->gravity_direction,
                                              world->gravity_x,
                                              world->gravity_y,
                                              world->friction,
                                              world->sprite,
                                              world->mask,
                                              world->image_index,
                                              world->image_speed,
                                              world->image_xscale,
                                              world->image_yscale,
                                              world->image_alpha,
                                              world->depth,
                                              world->sprite_previous,
                                              world->image_index_previous,
                                              world->blend_sprite,
                                              world->blend_index,
                                              world->blend_ticks,
                                              world->strength,
                                              world->damping,
                                              world->phy_rotation,
                                              world->phy_angular_velocity,
                                              world->inverse_mass,
                                              world->inverse_inertia,
                                              world->ragdoll};
    for (unsigned int at = 0u; at < WORLD_FIXED_COLUMNS; at += 1u)
    {
        columns[at] = (embed_u32 *)fixed[at];
    }
    for (unsigned int at = 0u; at < REDDO2D_ALARMS; at += 1u)
    {
        columns[WORLD_FIXED_COLUMNS + at] = (embed_u32 *)world->alarm[at];
    }
    for (unsigned int at = 0u; at < REDDO2D_VARIABLES; at += 1u)
    {
        columns[WORLD_FIXED_COLUMNS + REDDO2D_ALARMS + at] = (embed_u32 *)world->variable[at];
    }
    columns[WORLD_COLUMNS - 1u] = (embed_u32 *)world->flags;
}

// The tables of the turn of each row. The digest holds them only where the game can turn an instance, and thus they are
// not in world_columns
#define WORLD_TURN_COLUMNS 3u
static void world_turn_columns(Reddo2dWorld *world, embed_u32 **columns)
{
    // explicit casts read the rows as words, as world_columns reads them
    columns[0] = (embed_u32 *)world->image_angle;
    columns[1] = (embed_u32 *)world->turn_cosine;
    columns[2] = (embed_u32 *)world->turn_sine;
}

// the place of the sprite of the terminated `name` among the sprites, REDDO2D_NONE where none has it
static unsigned int world_sprite_found(const Reddo2dWorld *world, const char *name)
{
    unsigned int low = 0u;
    unsigned int high = (name[0] == '\0') ? 0u : world->sprites_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        // a compare gives its sign alone, which an int holds
        const int order = (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = world->sprites[middle].name, .other = name,
                                          .bytes = REDDO2D_CHAIN_BYTES);
        if (order == 0)
        {
            return middle;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return REDDO2D_NONE;
}

// the place of the key of the terminated `name` among the keys of the world, REDDO2D_NONE where none has it
static unsigned int world_key_found(const Reddo2dWorld *world, const char *name)
{
    unsigned int low = 0u;
    unsigned int high = world->keys;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        // a compare gives its sign alone, which an int holds
        const int order = (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = world->key[middle], .other = name,
                                          .bytes = REDDO2D_CHAIN_BYTES);
        if (order == 0)
        {
            return middle;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return REDDO2D_NONE;
}

// The keys of the rules of `key`, in the order of their names with none twice. The rules of each state of a key are a
// sorted run, and one merge of the three runs gives the keys. The answer is REDDO2D_READ, or REDDO2D_TABLE_FULL
static unsigned int world_keys_merged(Reddo2dWorld *world)
{
    const Reddo2dGame *const game = world->game;
    const unsigned int last = world_rules_bound(game, REDDO2D_EVENT_KEY, REDDO2D_NONE, REDDO2D_NONE, 0u, 1);
    unsigned int cursor = world_rules_bound(game, REDDO2D_EVENT_KEY, REDDO2D_NONE, REDDO2D_NONE, 0u, 0);
    unsigned int at[3];
    unsigned int end[3];
    // the rules of a key go by their state, and each run of a state starts where the run before it ends
    for (unsigned int state = 0u; state < 3u; state += 1u)
    {
        at[state] = cursor;
        while ((cursor < last) && (game->rules[cursor].state == state))
        {
            cursor += 1u;
        }
        end[state] = cursor;
    }
    world->keys = 0u;
    for (;;)
    {
        unsigned int least = 3u;
        for (unsigned int state = 0u; state < 3u; state += 1u)
        {
            const int open = at[state] < end[state];
            const int smaller =
                open &&
                ((least == 3u) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = game->rules[at[state]].key,
                                              .other = game->rules[at[least]].key, .bytes = REDDO2D_CHAIN_BYTES) < 0));
            least = smaller ? state : least;
        }
        if (least == 3u)
        {
            return REDDO2D_READ;
        }
        const char *const name = game->rules[at[least]].key;
        at[least] += 1u;
        const int fresh = (world->keys == 0u) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = world->key[world->keys - 1u],
                                                             .other = name, .bytes = REDDO2D_CHAIN_BYTES) != 0);
        if (fresh && (world->keys == REDDO2D_KEYS))
        {
            return REDDO2D_TABLE_FULL;
        }
        if (fresh)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = world->key[world->keys], .src = name,
                       .bytes = REDDO2D_CHAIN_BYTES);
            world->keys += 1u;
        }
    }
}

// The parents of each object as bits, and the rules of each kind of each object. An object with no rule of a kind
// takes the rules of its parent, as GameMaker gives an object the events of its parent
static void world_objects_worked(Reddo2dWorld *world)
{
    const Reddo2dGame *const game = world->game;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = world->kin, .val = 0, .bytes = EMBED_SIZEOF(world->kin));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = world->number, .val = 0, .bytes = EMBED_SIZEOF(world->number));
    for (unsigned int object = 0u; object < game->count.objects; object += 1u)
    {
        const unsigned int parent = game->objects[object].parent;
        if (parent != REDDO2D_NONE)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = world->kin[object], .src = world->kin[parent],
                       .bytes = EMBED_SIZEOF(world->kin[object]));
        }
        world->kin[object][object / 32u] |= 1u << (object % 32u);
        for (unsigned int kind = 0u; kind < REDDO2D_WORLD_KINDS; kind += 1u)
        {
            const unsigned int alarm = (kind >= REDDO2D_EVENT_ALARM) && (kind < (REDDO2D_EVENT_ALARM + REDDO2D_ALARMS));
            const unsigned int event =
                (kind < REDDO2D_EVENT_ALARM) ? kind
                : alarm                      ? REDDO2D_EVENT_ALARM
                        : (kind - REDDO2D_EVENT_ALARM - REDDO2D_ALARMS + REDDO2D_EVENT_ANIMATION_END);
            const unsigned int detail = alarm ? (kind - REDDO2D_EVENT_ALARM) : 0u;
            // a run holds no more than REDDO2D_EVENTS rules, which a short holds
            Reddo2dRun run = {(unsigned short)world_rules_bound(game, event, object, REDDO2D_NONE, detail, 0),
                              (unsigned short)world_rules_bound(game, event, object, REDDO2D_NONE, detail, 1)};
            world->runs[object][kind] =
                ((run.first == run.end) && (parent != REDDO2D_NONE)) ? world->runs[parent][kind] : run;
        }
        world->object_sprite[object] = world_sprite_found(world, game->objects[object].sprite);
        const unsigned int mask_sprite = world_sprite_found(world, game->objects[object].mask);
        world->object_mask[object] = (mask_sprite != REDDO2D_NONE) ? mask_sprite : world->object_sprite[object];
    }
}

unsigned int world_made(Reddo2dWorld *world, unsigned int object, embed_i32 x, embed_i32 y)
{
    if (world->count == REDDO2D_INSTANCES)
    {
        world->refused += 1u;
        return REDDO2D_NONE;
    }
    const unsigned int row = world->count;
    const Reddo2dObject *const kept = &world->game->objects[object];
    const int active = kept->value[REDDO2D_OBJECT_ACTIVE] != 0;
    world->count += 1u;
    world->object[row] = object;
    world->id[row] = world->serial;
    world->serial += 1u;
    world->placement[row] = REDDO2D_NONE;
    world->flags[row] = REDDO2D_ALIVE | ((kept->value[REDDO2D_OBJECT_VISIBLE] != 0) ? REDDO2D_VISIBLE : 0u) |
                        ((kept->value[REDDO2D_OBJECT_SOLID] != 0) ? REDDO2D_SOLID : 0u) |
                        (active ? 0u : (REDDO2D_INACTIVE_SELF | REDDO2D_INACTIVE));
    world->x[row] = x;
    world->y[row] = y;
    world->xprevious[row] = x;
    world->yprevious[row] = y;
    world->hspeed[row] = kept->value[REDDO2D_OBJECT_HSPEED];
    world->vspeed[row] = kept->value[REDDO2D_OBJECT_VSPEED];
    world->gravity_direction[row] = kept->value[REDDO2D_OBJECT_GRAVITY_DIRECTION];
    world_variable_put(world, row, REDDO2D_VARIABLE_GRAVITY, kept->value[REDDO2D_OBJECT_GRAVITY]);
    world->friction[row] = kept->value[REDDO2D_OBJECT_FRICTION];
    world->sprite[row] = world->object_sprite[object];
    world->mask[row] = world->object_mask[object];
    world->image_index[row] = 0;
    world->sprite_previous[row] = world->sprite[row];
    world->image_index_previous[row] = 0;
    world->blend_sprite[row] = world->sprite[row];
    world->blend_index[row] = 0;
    world->blend_ticks[row] = 0;
    world->image_speed[row] = kept->value[REDDO2D_OBJECT_IMAGE_SPEED];
    world->image_xscale[row] = kept->value[REDDO2D_OBJECT_IMAGE_XSCALE];
    world->image_yscale[row] = kept->value[REDDO2D_OBJECT_IMAGE_YSCALE];
    world->image_shear[row] = 0;
    world_variable_put(world, row, REDDO2D_VARIABLE_IMAGE_ANGLE, kept->value[REDDO2D_OBJECT_IMAGE_ANGLE]);
    world_tree_made(world, row);
    world->image_alpha[row] = kept->value[REDDO2D_OBJECT_IMAGE_ALPHA];
    world->depth[row] = kept->value[REDDO2D_OBJECT_DEPTH];
    world->strength[row] = kept->value[REDDO2D_OBJECT_STRENGTH];
    world->damping[row] = kept->value[REDDO2D_OBJECT_DAMPING];
    world->phy_rotation[row] = 0;
    world->phy_angular_velocity[row] = 0;
    world->inverse_mass[row] = 0;
    world->inverse_inertia[row] = 0;
    world->ragdoll[row] = world_ragdoll_taken(world, object);
    for (unsigned int alarm = 0u; alarm < REDDO2D_ALARMS; alarm += 1u)
    {
        world->alarm[alarm][row] = -1;
    }
    for (unsigned int slot = 0u; slot < REDDO2D_VARIABLES; slot += 1u)
    {
        world->variable[slot][row] = (slot < kept->variables) ? world->game->variables[kept->variable[slot]].value : 0;
    }
    for (unsigned int parent = object; parent != REDDO2D_NONE; parent = world->game->objects[parent].parent)
    {
        world->number[parent] += active ? 1u : 0u;
    }
    return row;
}

// The row, which is in the world, gone from it with its destroy event. Its parent has one child less. A row that never
// was active has no destroy event, as an object of Unity has no OnDestroy
static void world_row_gone(Reddo2dWorld *world, unsigned int row)
{
    const int active = REDDO2D_ACTIVE(world->flags[row]);
    world->flags[row] &= ~REDDO2D_ALIVE;
    for (unsigned int parent = world->object[row]; parent != REDDO2D_NONE; parent = world->game->objects[parent].parent)
    {
        world->number[parent] -= active ? 1u : 0u;
    }
    const unsigned int up = world->parent[row];
    if (up != REDDO2D_NONE)
    {
        world->children[up] -= 1u;
    }
    if ((world->flags[row] & REDDO2D_UNCREATED) == 0u)
    {
        world_kind_run(world, row, REDDO2D_EVENT_DESTROY);
    }
}

void world_gone(Reddo2dWorld *world, unsigned int row)
{
    if ((world->flags[row] & REDDO2D_ALIVE) == 0u)
    {
        return;
    }
    world_row_gone(world, row);
    // Each sweep takes the rows whose parent went, until one sweep takes none. A row before its parent goes in the
    // sweep after that of its parent
    unsigned int took = world->children[row];
    while (took != 0u)
    {
        took = 0u;
        for (unsigned int below = 0u; below < world->count; below += 1u)
        {
            const unsigned int up = world->parent[below];
            const int orphan = (up != REDDO2D_NONE) && ((world->flags[up] & REDDO2D_ALIVE) == 0u);
            if (orphan && ((world->flags[below] & REDDO2D_ALIVE) != 0u))
            {
                world_row_gone(world, below);
                took += 1u;
            }
        }
    }
}

unsigned int world_column_kept(embed_u32 *rows, const embed_u32 *flags, unsigned int count)
{
    unsigned int kept = 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const embed_u32 alive = flags[row] & REDDO2D_ALIVE;
        rows[kept] = rows[row];
        kept += alive;
    }
    return kept;
}

void world_compacted(Reddo2dWorld *world)
{
    embed_u32 *turned[WORLD_TURN_COLUMNS];
    world_turn_columns(world, turned);
    embed_u32 *columns[WORLD_COLUMNS];
    world_columns(world, columns);
    world_ragdolls_given(world);
    const embed_u32 *const flags = (const embed_u32 *)world->flags;
    for (unsigned int column = 0u; column < WORLD_TURN_COLUMNS; column += 1u)
    {
        (void)world_column_kept(turned[column], flags, world->count);
    }
    world_tree_compacted(world);
    // the placements are of an editor alone, and thus the digest and world_columns do not have them
    (void)world_column_kept((embed_u32 *)world->placement, flags, world->count);
    // the flags are the last of the columns, and thus each pass before the last reads them whole
    unsigned int kept = 0u;
    for (unsigned int column = 0u; column < WORLD_COLUMNS; column += 1u)
    {
        kept = world_column_kept(columns[column], flags, world->count);
    }
    world->count = kept;
}

// The row of the placement `index` in the world, REDDO2D_NONE where it did not come or went. A parent comes a short way
// before its children in most games, and thus the walk begins at the last row
static unsigned int world_placed_row(const Reddo2dWorld *world, unsigned int index)
{
    for (unsigned int row = world->count; row > 0u; row -= 1u)
    {
        if (world->placement[row - 1u] == index)
        {
            return ((world->flags[row - 1u] & REDDO2D_ALIVE) != 0u) ? (row - 1u) : REDDO2D_NONE;
        }
    }
    return REDDO2D_NONE;
}

// The placement `index` of the game made at the start, with the values that the game gives it. Its create runs after.
// A placement whose parent is not in the world does not come
static void world_placed(Reddo2dWorld *world, unsigned int index)
{
    const Reddo2dPlacement *const placement = &world->game->placements[index];
    const int nested = placement->parent != REDDO2D_NONE;
    const unsigned int up = nested ? world_placed_row(world, placement->parent) : REDDO2D_NONE;
    if (nested && (up == REDDO2D_NONE))
    {
        return;
    }
    const unsigned int row = world_made(world, placement->object, placement->x, placement->y);
    if (row == REDDO2D_NONE)
    {
        return;
    }
    world->placement[row] = index;
    const embed_i32 *const value = placement->value;
    world->flags[row] =
        (world->flags[row] & ~REDDO2D_VISIBLE) | ((value[REDDO2D_PLACEMENT_VISIBLE] != 0) ? REDDO2D_VISIBLE : 0u);
    world_variable_put(world, row, REDDO2D_VARIABLE_DEPTH, value[REDDO2D_PLACEMENT_DEPTH]);
    world_variable_put(world, row, REDDO2D_VARIABLE_IMAGE_SPEED, value[REDDO2D_PLACEMENT_IMAGE_SPEED]);
    world_variable_put(world, row, REDDO2D_VARIABLE_IMAGE_XSCALE, value[REDDO2D_PLACEMENT_IMAGE_XSCALE]);
    world_variable_put(world, row, REDDO2D_VARIABLE_IMAGE_YSCALE, value[REDDO2D_PLACEMENT_IMAGE_YSCALE]);
    world_variable_put(world, row, REDDO2D_VARIABLE_IMAGE_ANGLE, value[REDDO2D_PLACEMENT_IMAGE_ANGLE]);
    world_variable_put(world, row, REDDO2D_VARIABLE_IMAGE_ALPHA, value[REDDO2D_PLACEMENT_IMAGE_ALPHA]);
    world_tree_made(world, row);
    if (up != REDDO2D_NONE)
    {
        world_tree_placed(world, row, up, 1u);
    }
    world_active_put(world, row, value[REDDO2D_PLACEMENT_ACTIVE] != 0);
    world_created_run(world, row);
}

void reddo2d_world_put(const Reddo2dWorldCfg *args)
{
    Reddo2dWorld *const world = args->world;
    const unsigned int row = args->row;
    if (row >= world->count)
    {
        return;
    }
    const embed_i32 x = world->x[row];
    const embed_i32 y = world->y[row];
    world_variable_put(world, row, args->variable, args->value);
    // the digest has the turns from now on, as a turned instance can be in the world
    const int turned =
        (args->variable == REDDO2D_VARIABLE_IMAGE_ANGLE) || (args->variable == REDDO2D_VARIABLE_LOCAL_ANGLE);
    world->turns |= turned ? 1u : 0u;
    const int moved = (world->x[row] != x) || (world->y[row] != y);
    if (moved || (args->variable == REDDO2D_VARIABLE_X) || (args->variable == REDDO2D_VARIABLE_Y))
    {
        world->xprevious[row] = world->x[row];
        world->yprevious[row] = world->y[row];
        world_ragdoll_carried(world, row, (embed_i64)world->x[row] - x, (embed_i64)world->y[row] - y);
    }
    world_tree_followed(world, 1u);
}

unsigned int reddo2d_world_begun(const Reddo2dWorldCfg *args)
{
    Reddo2dWorld *const world = args->world;
    const Reddo2dGame *const game = args->game;
    world->game = game;
    world->sprites = args->sprites;
    world->sprites_count = args->sprites_count;
    world->maps = args->maps;
    world->tiles = args->tiles;
    world->count = 0u;
    world->serial = 0u;
    world->refused = 0u;
    world->view_x = 0;
    world->view_y = 0;
    world->view_xprevious = 0;
    world->view_yprevious = 0;
    world->view_width = REDDO2D_FIXED(game->view_width);
    world->view_height = REDDO2D_FIXED(game->view_height);
    world->view_wprevious = world->view_width;
    world->view_hprevious = world->view_height;
    world->view_follow = REDDO2D_NONE;
    const int sized = (args->room_width != 0u) && (args->room_height != 0u);
    world->room_width = sized ? REDDO2D_FIXED(args->room_width) : world->view_width;
    world->room_height = sized ? REDDO2D_FIXED(args->room_height) : world->view_height;
    world->room = REDDO2D_NONE;
    world->room_next = REDDO2D_NONE;
    world->ended = 0u;
    world->step = 0ULL;
    world->sounds_played = 0u;
    world->key_down = 0u;
    world->key_pressed = 0u;
    world->key_released = 0u;
    world->ragdolls_used = 0u;
    world->ragdolls_limp = 0u;
    world->ragdolls_across = 0u;
    world->ragdolls_down = 0u;
    world_objects_worked(world);
    world->turns = 0u;
    world->nested = 0u;
    for (unsigned int object = 0u; object < game->count.objects; object += 1u)
    {
        world->turns |= (game->objects[object].value[REDDO2D_OBJECT_IMAGE_ANGLE] != 0) ? 1u : 0u;
    }
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        world->turns |= (game->placements[at].value[REDDO2D_PLACEMENT_IMAGE_ANGLE] != 0) ? 1u : 0u;
        world->nested |= (game->placements[at].parent != REDDO2D_NONE) ? 1u : 0u;
    }
    for (unsigned int rule = 0u; rule < game->count.rules; rule += 1u)
    {
        const Reddo2dAction *const action = &game->rules[rule].action;
        const int turned =
            (action->variable == REDDO2D_VARIABLE_IMAGE_ANGLE) || (action->variable == REDDO2D_VARIABLE_LOCAL_ANGLE);
        const int made = (action->verb == REDDO2D_VERB_INSTANCE_CREATE) && (action->place == REDDO2D_PLACE_CHILD);
        world->turns |= turned ? 1u : 0u;
        world->nested |= (made || (action->verb == REDDO2D_VERB_PARENT_SET)) ? 1u : 0u;
        const int sprite =
            (action->variable == REDDO2D_VARIABLE_SPRITE_INDEX) || (action->variable == REDDO2D_VARIABLE_MASK_INDEX);
        world->rule_sprite[rule] = sprite ? world_sprite_found(world, action->name) : REDDO2D_NONE;
    }
    // a parent can turn its children
    world->turns |= world->nested;
    const unsigned int answer = world_keys_merged(world);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    unsigned int line = 0u;
    const int rooms = (args->maps != EMBED_NULL) && (game->count.maps != 0u);
    const unsigned int checked = rooms ? world_rooms_checked(game, args->maps, &line) : REDDO2D_READ;
    if (args->line_out != EMBED_NULL)
    {
        *args->line_out = line;
    }
    if (checked != REDDO2D_READ)
    {
        return checked;
    }
    for (unsigned int rule = 0u; rule < game->count.rules; rule += 1u)
    {
        world->rule_key[rule] = world_key_found(world, game->rules[rule].key);
        world->rule_flag[rule] = REDDO2D_NONE;
    }
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        world_placed(world, at);
    }
    if (rooms)
    {
        world_room_entered(world, 0u);
    }
    world_game_run(world, REDDO2D_EVENT_CREATE, EMBED_NULL);
    world_tree_followed(world, 1u);
    // the first draw shows the size that a create event gave to the view
    world->view_wprevious = world->view_width;
    world->view_hprevious = world->view_height;
    return REDDO2D_READ;
}

void reddo2d_world_keyed(const Reddo2dWorldCfg *args)
{
    Reddo2dWorld *const world = args->world;
    char name[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .val = 0, .bytes = REDDO2D_CHAIN_BYTES);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = args->name, .bytes = length);
    const unsigned int key = (length < REDDO2D_CHAIN_BYTES) ? world_key_found(world, name) : REDDO2D_NONE;
    if (key == REDDO2D_NONE)
    {
        return;
    }
    const embed_u64 bit = (embed_u64)1u << key;
    const embed_u64 was = world->key_down & bit;
    const embed_u64 down = (args->down != 0u) ? bit : 0u;
    world->key_pressed |= down & ~was;
    world->key_released |= was & ~down;
    world->key_down = (world->key_down & ~bit) | down;
}

unsigned int reddo2d_world_created(const Reddo2dWorldCfg *args)
{
    Reddo2dWorld *const world = args->world;
    const unsigned int row = world_made(world, args->object, args->x, args->y);
    if (row != REDDO2D_NONE)
    {
        world_created_run(world, row);
    }
    return row;
}

void reddo2d_world_posed(const Reddo2dWorldCfg *args)
{
    world_ragdolls_posed(args->world);
}

void reddo2d_world_digest(const Reddo2dWorldCfg *args)
{
    // the digest reads the tables and writes none of them
    Reddo2dWorld *const world = (Reddo2dWorld *)args->world_read; // NOSONAR
    embed_u32 *columns[WORLD_COLUMNS];
    world_columns(world, columns);
    Blake3 hash;
    blake3_begun(&hash);
    blake3_taken(&hash, &world->count, EMBED_SIZEOF(world->count));
    for (unsigned int column = 0u; column < WORLD_COLUMNS; column += 1u)
    {
        blake3_taken(&hash, columns[column], (unsigned long long)world->count * EMBED_SIZEOF(embed_u32));
    }
    const embed_i32 view[2] = {world->view_x, world->view_y};
    blake3_taken(&hash, view, EMBED_SIZEOF(view));
    blake3_taken(&hash, world->layer_x, EMBED_SIZEOF(world->layer_x));
    blake3_taken(&hash, world->layer_y, EMBED_SIZEOF(world->layer_y));
    blake3_taken(&hash, &world->room, EMBED_SIZEOF(world->room));
    blake3_taken(&hash, world->ragdolls, EMBED_SIZEOF(world->ragdolls));
    blake3_taken(&hash, &world->ragdolls_limp, EMBED_SIZEOF(world->ragdolls_limp));
    blake3_taken(&hash, &world->ragdolls_across, EMBED_SIZEOF(world->ragdolls_across));
    blake3_taken(&hash, &world->ragdolls_down, EMBED_SIZEOF(world->ragdolls_down));
    blake3_taken(&hash, world->plant_place, EMBED_SIZEOF(world->plant_place));
    blake3_taken(&hash, world->reaches_planted, EMBED_SIZEOF(world->reaches_planted));
    blake3_taken(&hash, world->sound_played, (unsigned long long)world->sounds_played * EMBED_SIZEOF(unsigned int));
    blake3_taken(&hash, &world->step, EMBED_SIZEOF(world->step));
    embed_u32 *turned[WORLD_TURN_COLUMNS];
    world_turn_columns(world, turned);
    for (unsigned int column = 0u; (world->turns != 0u) && (column < WORLD_TURN_COLUMNS); column += 1u)
    {
        blake3_taken(&hash, turned[column], (unsigned long long)world->count * EMBED_SIZEOF(embed_u32));
    }
    world_tree_digest(world, &hash);
    // the size of the view is a state of the world where a rule changes it. Each other game keeps its digest
    const embed_i32 size[2] = {world->view_width, world->view_height};
    blake3_taken(&hash, size, (world->game->view_sized != 0u) ? EMBED_SIZEOF(size) : 0u);
    blake3_digest(&hash, args->digest_out);
}
