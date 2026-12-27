// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part_tree.c: the rows of the tree, its sections and the order of its children
#include "../r2d_text.h"
#include "game_part.h"

// The layer `layer` moved to the place that the field gives among its siblings, in the view `key`. A place past the
// last sibling, or the place where the layer is, writes nothing
static int layers_moved(const GamePart *part, const char *key, unsigned int layer, const char *field,
                        unsigned int field_length);
// the order of the write `args`, or EMBED_NULL where the write has no use
static const GameNestOrder *nest_order(const GamePart *part, const GameNestCfg *args);
// the first child of `parent` from the place `at` on that stays, REDDO2D_NONE for none
static unsigned int nest_child(const GamePart *part, const GameNestCfg *nest, unsigned int parent, unsigned int at);
// The place of a drag that ends on the row `row` of an instance, on its side `side`. The foot of a row whose children
// show is the place before its first child
static void nest_row_placed(const GamePart *part, GameNestCfg *nest, const R2dGameTreeRow *row, unsigned int side);
// The tops of the write marked: those of the selection where the instance `index` is part of it, and else that instance
// alone. With `nested`, an instance with no parent is no top. With `heads`, the instance `index` is the new parent: it
// is no top, and neither is a child that it has. The answer is the count of the tops
static unsigned int game_nest_marked(const GamePart *part, const GameNestCfg *args);
// The first child of `parent` from the place `at` on that no top takes with it, REDDO2D_NONE for none. The tops are
// those of the last call of game_nest_marked
static unsigned int game_nest_child(const GamePart *part, const GameNestCfg *args, unsigned int at);
// the place of each group, from the children that no top takes with it
static void order_grouped(const GamePart *part, const GameNestCfg *args);
// Whether a line of each group moves. A top with a new parent changes its group. A top that stands at another side of
// one of its siblings changes it too
static void order_changed(const GamePart *part, const GameNestCfg *args);
// The lines that move, each put into the list of its place. The last line goes first, and thus a list has the order of
// the text. The answer is the count of those lines
static unsigned int order_listed(const GamePart *part, const Reddo2dGame *game);
// the lines of the list `first` given their places from `place` on. The answer is the place after them
static unsigned int order_list_placed(const GamePart *part, unsigned int first, unsigned int place);
// The order of the write for the marked tops. It is EMBED_NULL where a top would go below itself, or where no line
// moves. The order stays until the next call
static const GameNestOrder *game_nest_ordered(const GamePart *part, const GameNestCfg *args);
// The new name of the instance `at` into `out` of REDDO2D_CHAIN_BYTES. 1, or 0 where it goes past that bound
static int rename_named(const GamePart *part, const GameRenameCfg *args, unsigned int at, char *out);
// the new name in the line of its instance, and in the `parent` of a child
static int rename_edited(const void *given, unsigned int at, GameNestEdit *edit_out);
// The instances that get a name, and the number after each of their names. The numbers begin past those that the other
// names have. The answer is REDDO2D_READ, or REDDO2D_TWICE where another instance has the name
static unsigned int rename_numbered(const GamePart *part, const GameRenameCfg *args);
// the states of the instances that a write of the editor moved put on their rows, in place of those by the identities
static void tree_moved_put(const GamePart *part);
// `row` put after the last row, with the name `name`
static void tree_added(const GamePart *part, R2dGameTreeRow row, const char *name);
// The row of the instance `at` of `game` put after the last row, then that of the light which its object carries. An
// instance with no name shows the name of its object, and `turns` counts such instances of each object
static void tree_instance_added(const GamePart *part, const Reddo2dGame *game, unsigned int at, unsigned int *turns);
// The rows of the instances of `game`, each one before its children and those before its next sibling. The numbers at
// `links` have room for two of each instance, then for one of each object, all 0. The walk goes from a last sibling up
// to its parent, and it needs no other memory
static void tree_instances_filled(const GamePart *part, const Reddo2dGame *game, unsigned int *links);

int game_part_parent_ranged(const GamePart *part, GameCreateParentEntry *entry)
{
    const Reddo2dGame *const game = entry->args->game;
    if ((game == EMBED_NULL) || (entry->args->index >= game->count.placements))
    {
        return 0;
    }
    const unsigned int count = game->count.placements;
    game_part_picks_tops(
        part, &(R2dGamePicksCfg){.index = entry->args->index, .count = count, .tops_out = part->owns->parent_tops});
    return game_parent_ranged(game, part->owns->parent_tops, entry);
}

void game_layer_rows_read(const GamePart *part, const GameLayerRowsCfg *args)
{
    part->owns->layer_rows->count = 0u;
    const Reddo2dPlay *const play = args->play_read;
    if ((play == EMBED_NULL) || (args->room >= play->game.count.maps) ||
        (EMBED_CALL(reddo2d_play.beside, Reddo2dPlayCfg, .path = play->game_path,
                    .name = play->game.maps[args->room].path,
                    .path_out = part->owns->layer_rows->path) != REDDO2D_READ))
    {
        return;
    }
    char *text = EMBED_NULL;
    unsigned int length = 0u;
    if (EMBED_CALL(reddo2d_play.text_read, Reddo2dPlayCfg, .play_read = play, .path = part->owns->layer_rows->path,
                   .owner = g_game_editor_owner, .text_out = &text, .length_out = &length) != REDDO2D_READ)
    {
        return;
    }
    unsigned int layers = 0u;
    const unsigned int answer = EMBED_CALL(
        reddo2d_map.keys, Reddo2dMapCfg, .text = text, .length = length, .keys_out = part->owns->layer_rows->keys,
        .places_out = part->owns->layer_rows->places, .layers_out = &layers, .owner = g_game_editor_owner);
    const Reddo2dMap *const map = &play->maps[args->room];
    const unsigned int shown = ((answer == REDDO2D_READ) && (layers == map->layers_count)) ? layers : 0u;
    for (unsigned int layer = 0u; layer < shown; layer += 1u)
    {
        R2dGameEditorRow *const rows = &part->owns->layer_rows->rows[layer * GAME_LAYER_ROWS_EACH];
        game_layers_order_read(&rows[0], &part->owns->layer_rows->places[layer], text);
        for (unsigned int key = 0u; key < REDDO2D_MAP_KEYS; key += 1u)
        {
            game_layers_row_read(&rows[1u + key], &part->owns->layer_rows->keys[(layer * REDDO2D_MAP_KEYS) + key],
                                 text);
        }
        part->owns->layer_rows->after[layer] = REDDO2D_NONE;
        const unsigned int before = part->owns->layer_rows->places[layer].before;
        if (before != REDDO2D_NONE)
        {
            part->owns->layer_rows->after[before] = layer;
        }
    }
    const int alone = args->layer < shown;
    part->owns->layer_rows->first = alone ? (args->layer * GAME_LAYER_ROWS_EACH) : 0u;
    part->owns->layer_rows->count = (alone ? 1u : ((args->layer == REDDO2D_NONE) ? shown : 0u)) * GAME_LAYER_ROWS_EACH;
    for (unsigned int at = 0u; at < part->owns->layer_rows->count; at += GAME_LAYER_ROWS_EACH)
    {
        const unsigned int layer = (part->owns->layer_rows->first + at) / GAME_LAYER_ROWS_EACH;
        const char *const name = map->layers[layer].name;
        // the name of a layer is far inside an unsigned int
        const unsigned int bytes = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name,
                                                            .cap = EMBED_SIZEOF(map->layers[layer].name));
        game_part_sections_added(
            part, &(R2dGameSectionsCfg){
                      .kind = R2D_GAME_SECTION_LAYER + layer, .row = args->first + at, .text = name, .length = bytes});
    }
    g_platform_guard->buf_release(text, g_game_editor_owner);
}

void game_layer_rows_cleared(const GamePart *part, const GameLayerRowsCfg *args)
{
    (void)args;
    part->owns->layer_rows->count = 0u;
}

unsigned int game_layer_rows_count(const GamePart *part, const GameLayerRowsCfg *args)
{
    (void)args;
    return part->state->layer_rows->count;
}

int game_layer_rows_row(const GamePart *part, const GameLayerRowsCfg *args)
{
    if (args->index >= part->state->layer_rows->count)
    {
        return 0;
    }
    *args->row_out = part->state->layer_rows->rows[part->state->layer_rows->first + args->index];
    return 1;
}

static int layers_moved(const GamePart *part, const char *key, unsigned int layer, const char *field,
                        unsigned int field_length)
{
    unsigned int order = 0u;
    const unsigned int place = part->owns->layer_rows->places[layer].place;
    if (!game_layers_order_of(field, field_length, &order) || (order == place))
    {
        return 0;
    }
    const int later = order > place;
    const unsigned int steps = later ? (order - place) : (place - order);
    const unsigned int target =
        game_layers_sibling(part->owns->layer_rows->places, part->owns->layer_rows->after, layer, steps, later);
    if (target == REDDO2D_NONE)
    {
        return 0;
    }
    const unsigned int beside =
        later ? part->owns->layer_rows->after[layer] : part->owns->layer_rows->places[layer].before;
    GameLayerRowsMove move = {.moved = &part->owns->layer_rows->places[layer],
                              .beside = &part->owns->layer_rows->places[beside],
                              .target = &part->owns->layer_rows->places[target],
                              .later = later};
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = key, .each = game_layers_move_read, .context = &move);
    if (move.put == EMBED_NULL)
    {
        return 0;
    }
    const int written = game_layers_replaced(key, move.put, move.length, move.from, move.to);
    g_platform_guard->buf_release(move.put, g_game_editor_owner);
    return written;
}

int game_layer_rows_entered(const GamePart *part, const GameLayerRowsCfg *args)
{
    if (args->index >= part->owns->layer_rows->count)
    {
        return 0;
    }
    const unsigned int row = part->owns->layer_rows->first + args->index;
    const unsigned int layer = row / GAME_LAYER_ROWS_EACH;
    const unsigned int slot = row % GAME_LAYER_ROWS_EACH;
    const Reddo2dMapKey *const found =
        (slot == 0u) ? EMBED_NULL : &part->owns->layer_rows->keys[(layer * REDDO2D_MAP_KEYS) + (slot - 1u)];
    if ((found != EMBED_NULL) && (found->given == 0u) && (args->field_length == 0u))
    {
        return 0;
    }
    char key[GAME_TEXTS_KEY_BYTES];
    if (!game_texts_opened(
            &(GameTextsCfg){.path = part->owns->layer_rows->path, .root = game_texts_root(part), .key_out = key}))
    {
        return 0;
    }
    if (found == EMBED_NULL)
    {
        return layers_moved(part, key, layer, args->field, args->field_length);
    }
    GameLayerRowsEntry entry = {.key = found,
                                .shown = &part->owns->layer_rows->rows[row],
                                .field = args->field,
                                .field_length = args->field_length};
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = key, .each = game_layers_entry_read, .context = &entry);
    return entry.ready ? game_layers_replaced(key, entry.put, entry.length, entry.from, entry.to) : 0;
}

static const GameNestOrder *nest_order(const GamePart *part, const GameNestCfg *args)
{
    const int has = (args->game != EMBED_NULL) && (args->index < args->game->count.placements);
    return (has && (game_nest_marked(part, args) != 0u)) ? game_nest_ordered(part, args) : EMBED_NULL;
}

int game_nest_placeable(const GamePart *part, const GameNestCfg *args)
{
    return nest_order(part, args) != EMBED_NULL;
}

int game_nest_written(const GamePart *part, const GameNestCfg *args)
{
    GameNestEntry entry = {.args = args, .order = nest_order(part, args), .frames = game_frames_view(part)};
    if (entry.order == EMBED_NULL)
    {
        return 0;
    }
    const Reddo2dGame *const game = args->game;
    if ((args->own == GAME_NEST_OWN_NONE) && (args->parent != REDDO2D_NONE))
    {
        const Reddo2dPlacement *const parent = &game->placements[args->parent];
        entry.named = (parent->name[0] == '\0') ? 1u : 0u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry.name, .src = parent->name, .bytes = EMBED_SIZEOF(entry.name));
        if ((entry.named != 0u) && !EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = game,
                                               .base = game->objects[parent->object].name, .name_out = entry.name))
        {
            return 0;
        }
    }
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = args->key, .each = game_nest_measured, .context = &entry);
    entry.put =
        (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : EMBED_NULL;
    if (entry.put == EMBED_NULL)
    {
        return 0;
    }
    const int taken = game_replace_sent(&(GameReplaceCfg){.key = args->key,
                                                          .each = game_nest_built,
                                                          .context = &entry,
                                                          .replace = &entry.replace,
                                                          .drag = R2D_TEXT_BEGUN});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    if (taken)
    {
        game_part_tree_moved(part, &(R2dGameTreeCfg){.places = entry.order->places, .count = game->count.placements});
        *args->index_out = entry.order->places[args->index];
    }
    return taken;
}

int game_nest_offered(const GamePart *part, const GameNestCfg *args)
{
    if ((args->game == EMBED_NULL) || (args->index >= args->game->count.placements))
    {
        return 0;
    }
    const unsigned int command = game_nest_command(args->name);
    if ((command == GAME_NEST_ADOPTS) || (command == GAME_NEST_ADOPTS_NONE))
    {
        const int adopts = game_part_tree_adopter(part, &(R2dGameTreeCfg){.index = args->index}) == args->index;
        return adopts == (command == GAME_NEST_ADOPTS_NONE);
    }
    const GameNestCfg place = game_nest_command_run(args);
    return (place.heads != 0u) ? game_nest_placeable(part, &place) : (game_nest_marked(part, &place) != 0u);
}

int game_nest_adopted(const GamePart *part, const GameNestCfg *args)
{
    const unsigned int command = game_nest_command(args->name);
    const int adopts = (command == GAME_NEST_ADOPTS) || (command == GAME_NEST_ADOPTS_NONE);
    if (!adopts || !game_nest_offered(part, args))
    {
        return 0;
    }
    game_part_tree_adopted(part,
                           &(R2dGameTreeCfg){.index = (command == GAME_NEST_ADOPTS) ? args->index : REDDO2D_NONE});
    return 1;
}

int game_nest_commanded(const GamePart *part, const GameNestCfg *args)
{
    if (!game_nest_offered(part, args))
    {
        return 0;
    }
    const GameNestCfg place = game_nest_command_run(args);
    return game_nest_written(part, &place);
}

static unsigned int nest_child(const GamePart *part, const GameNestCfg *nest, unsigned int parent, unsigned int at)
{
    GameNestCfg below = *nest;
    below.parent = parent;
    return game_nest_child(part, &below, at);
}

static void nest_row_placed(const GamePart *part, GameNestCfg *nest, const R2dGameTreeRow *row, unsigned int side)
{
    const unsigned int first = nest_child(part, nest, row->index, 0u);
    const int opens = (first != REDDO2D_NONE) && (row->closed == 0u) && (side == R2D_GAME_NEST_PAST);
    const unsigned int up = nest->game->placements[row->index].parent;
    const int inside = opens || (side == R2D_GAME_NEST_ONTO);
    const unsigned int beside = nest_child(part, nest, up, row->index + ((side == R2D_GAME_NEST_PAST) ? 1u : 0u));
    nest->parent = inside ? row->index : up;
    nest->before = opens ? first : (inside ? REDDO2D_NONE : beside);
}

int game_nest_rowed(const GamePart *part, GameNestCfg *nest, const R2dGameNestCfg *drag)
{
    R2dGameTreeRow row = {.kind = R2D_GAME_TREE_ROOM};
    if ((nest->game == EMBED_NULL) || !game_part_tree_row(part, &(R2dGameTreeCfg){.at = drag->from, .row_out = &row}) ||
        (row.kind != R2D_GAME_TREE_INSTANCE))
    {
        return 0;
    }
    nest->index = game_part_picks_has(part, &(R2dGamePicksCfg){.index = row.index}) ? nest->index : row.index;
    nest->parent = REDDO2D_NONE;
    nest->before = REDDO2D_NONE;
    (void)game_nest_marked(part, nest);
    if (!game_part_tree_row(part, &(R2dGameTreeCfg){.at = drag->to, .row_out = &row}))
    {
        return 1;
    }
    switch (row.kind)
    {
    case R2D_GAME_TREE_INSTANCE:
        nest_row_placed(part, nest, &row, drag->side);
        break;
    case R2D_GAME_TREE_CARRIED:
        // the light of an instance stands before its children
        nest->parent = row.index;
        nest->before = (drag->side == R2D_GAME_NEST_ONTO) ? REDDO2D_NONE : nest_child(part, nest, row.index, 0u);
        break;
    case R2D_GAME_TREE_ROOM:
        break;
    default:
        // a layer or a light with no object stands before the instances
        nest->before = nest_child(part, nest, REDDO2D_NONE, 0u);
        break;
    }
    return 1;
}

static unsigned int game_nest_marked(const GamePart *part, const GameNestCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    game_part_picks_tops(part, &(R2dGamePicksCfg){.index = args->index,
                                                  .heads = args->heads != 0u,
                                                  .count = count,
                                                  .tops_out = part->owns->order->top});
    unsigned int tops = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        const int has = (args->heads != 0u) && (up == args->index);
        const int takes = (part->owns->order->top[at] != 0u) && !has && ((args->nested == 0u) || (up != REDDO2D_NONE));
        part->owns->order->top[at] = takes ? 1u : 0u;
        part->owns->order->below[at] =
            (takes || ((up != REDDO2D_NONE) && (part->owns->order->below[up] != 0u))) ? 1u : 0u;
        tops += takes ? 1u : 0u;
    }
    return tops;
}

static unsigned int game_nest_child(const GamePart *part, const GameNestCfg *args, unsigned int at)
{
    const Reddo2dGame *const game = args->game;
    unsigned int child = at;
    while ((child < game->count.placements) &&
           ((game->placements[child].parent != args->parent) || (part->state->order->below[child] != 0u)))
    {
        child += 1u;
    }
    return (child < game->count.placements) ? child : REDDO2D_NONE;
}

static void order_grouped(const GamePart *part, const GameNestCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        part->owns->groups[at] = (OrderGroup){.before = REDDO2D_NONE, .last = at};
    }
    part->owns->groups[ORDER_ROOM] = (OrderGroup){.before = REDDO2D_NONE, .last = REDDO2D_NONE};
    if (args->own == GAME_NEST_OWN_NONE)
    {
        part->owns->groups[game_order_group(args->parent)].before = args->before;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (part->state->order->below[at] != 0u)
        {
            continue;
        }
        OrderGroup *const group = &part->owns->groups[game_order_group(game->placements[at].parent)];
        const int first = (args->own == GAME_NEST_OWN_FIRST) && (group->before == REDDO2D_NONE);
        group->before = first ? at : group->before;
        group->last = at;
        // the lines of the room end after the last instance, a child or not
        part->owns->groups[ORDER_ROOM].last = at;
    }
}

static void order_changed(const GamePart *part, const GameNestCfg *args)
{
    const Reddo2dGame *const game = args->game;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        if (part->state->order->top[at] != 0u)
        {
            const int stays = (args->own != GAME_NEST_OWN_NONE) || (up == args->parent);
            part->owns->goes[at] = game_order_group(stays ? up : args->parent);
            OrderGroup *const group = &part->owns->groups[part->owns->goes[at]];
            group->changes = (!stays || (group->passed != 0u)) ? 1u : group->changes;
            group->seen = stays ? 1u : group->seen;
        }
        else if (part->state->order->below[at] == 0u)
        {
            OrderGroup *const group = &part->owns->groups[game_order_group(up)];
            group->passed = (at == group->before) ? 1u : group->passed;
            group->changes = ((group->passed == 0u) && (group->seen != 0u)) ? 1u : group->changes;
        }
    }
}

static unsigned int order_listed(const GamePart *part, const Reddo2dGame *game)
{
    const unsigned int count = game->count.placements;
    unsigned int lines = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        const int with = (part->owns->order->top[at] == 0u) && (part->owns->order->below[at] != 0u);
        part->owns->goes[at] = with ? part->owns->goes[up] : part->owns->goes[at];
        part->owns->order->moves[at] =
            ((part->owns->order->below[at] != 0u) && (part->owns->groups[part->owns->goes[at]].changes != 0u)) ? 1u
                                                                                                               : 0u;
        part->owns->order->before[at] = REDDO2D_NONE;
        part->owns->order->after[at] = REDDO2D_NONE;
        lines += part->owns->order->moves[at];
    }
    for (unsigned int left = count; left > 0u; left -= 1u)
    {
        const unsigned int at = left - 1u;
        if (part->owns->order->moves[at] != 0u)
        {
            const OrderGroup *const group = &part->owns->groups[part->owns->goes[at]];
            unsigned int *const list = (group->before != REDDO2D_NONE) ? &part->owns->order->before[group->before]
                                                                       : &part->owns->order->after[group->last];
            part->owns->order->next[at] = *list;
            *list = at;
        }
    }
    return lines;
}

static unsigned int order_list_placed(const GamePart *part, unsigned int first, unsigned int place)
{
    unsigned int next = place;
    for (unsigned int at = first; at != REDDO2D_NONE; at = part->owns->order->next[at])
    {
        part->owns->order->places[at] = next;
        next += 1u;
    }
    return next;
}

static const GameNestOrder *game_nest_ordered(const GamePart *part, const GameNestCfg *args)
{
    const unsigned int count = args->game->count.placements;
    const int placed = args->own == GAME_NEST_OWN_NONE;
    const int inside = placed && (args->parent != REDDO2D_NONE) && (part->owns->order->below[args->parent] != 0u);
    if (inside || (placed && (args->before != REDDO2D_NONE) && (part->owns->order->below[args->before] != 0u)))
    {
        return EMBED_NULL;
    }
    order_grouped(part, args);
    order_changed(part, args);
    if (order_listed(part, args->game) == 0u)
    {
        return EMBED_NULL;
    }
    unsigned int place = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        place = order_list_placed(part, part->owns->order->before[at], place);
        if (part->owns->order->moves[at] == 0u)
        {
            part->owns->order->places[at] = place;
            place += 1u;
        }
        place = order_list_placed(part, part->owns->order->after[at], place);
    }
    return part->owns->order;
}

void game_nested_read(const GamePart *part, const GameNestedCfg *args)
{
    part->owns->nested->game = args->game;
    const unsigned int count = (args->game != EMBED_NULL) ? args->game->count.placements : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dPlacement *const placement = &args->game->placements[at];
        const embed_i32 *const value = placement->value;
        Reddo2dTransform local = {.x = placement->x,
                                  .y = placement->y,
                                  .xscale = value[REDDO2D_PLACEMENT_IMAGE_XSCALE],
                                  .yscale = value[REDDO2D_PLACEMENT_IMAGE_YSCALE],
                                  .angle = value[REDDO2D_PLACEMENT_IMAGE_ANGLE]};
        const unsigned int up = placement->parent;
        const int own = value[REDDO2D_PLACEMENT_ACTIVE] != 0;
        if (up == REDDO2D_NONE)
        {
            EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &local);
            part->owns->nested->frame[at] = local;
            part->owns->nested->active[at] = own ? 1u : 0u;
            continue;
        }
        EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &part->owns->nested->frame[up],
                   .local = &local, .out = &part->owns->nested->frame[at]);
        part->owns->nested->active[at] = own ? part->owns->nested->active[up] : 0u;
    }
}

int game_nested_local(const GamePart *part, const GameNestedCfg *args)
{
    const GameFrames frames = game_frames_view(part);
    return game_frames_local(&frames, args->index, args->frame, args->local_out);
}

void game_options_switched(const GamePart *part, const R2dSceneOptionsCfg *args)
{
    if (args->at < R2D_OPTIONS)
    {
        part->owns->options->on[args->at] = !part->owns->options->on[args->at];
    }
}

static int rename_named(const GamePart *part, const GameRenameCfg *args, unsigned int at, char *out)
{
    VerbaLinea line = mmgr_line_over(out, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, args->name);
    if (part->state->rename->number[at] != 0u)
    {
        mmgr_line_ch(&line, '_');
        mmgr_line_decimal(&line, part->state->rename->number[at], 1u);
    }
    return mmgr_line_finish(&line) != 0ULL;
}

static int rename_edited(const void *given, unsigned int at, GameNestEdit *edit_out)
{
    // Explicit cast reads the context as the records with the context of the caller
    const GamePartUse *const held = (const GamePartUse *)given;
    const GamePart *const part = held->part;
    const void *const context = held->context;
    // Explicit cast reads the context as the call of the names
    const GameRenameCfg *const args = (const GameRenameCfg *)context;
    const unsigned int up = args->game->placements[at].parent;
    const int parented = (up != REDDO2D_NONE) && (part->owns->rename->takes[up] != 0u);
    const int named = part->owns->rename->takes[at] != 0u;
    *edit_out = (GameNestEdit){.name = named ? part->owns->rename->own : EMBED_NULL,
                               .parented = parented ? 1u : 0u,
                               .parent = parented ? part->owns->rename->parent : EMBED_NULL};
    return (!named || rename_named(part, args, at, part->owns->rename->own)) &&
           (!parented || rename_named(part, args, up, part->owns->rename->parent));
}

static unsigned int rename_numbered(const GamePart *part, const GameRenameCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    const embed_word letters = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    unsigned long long greatest = 0ULL;
    int twice = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int takes =
            (at == args->index) || (args->every && game_part_picks_has(part, &(R2dGamePicksCfg){.index = at}));
        part->owns->rename->places[at] = at;
        part->owns->rename->takes[at] = takes ? 1u : 0u;
        const char *const own = game->placements[at].name;
        twice = twice || (!takes && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = args->name,
                                               .cap = REDDO2D_CHAIN_BYTES));
        const unsigned long long number = takes ? 0ULL : game_rename_number(own, args->name, letters, count);
        greatest = (number > greatest) ? number : greatest;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int numbered = (part->owns->rename->takes[at] != 0u) && (at != args->index);
        greatest += numbered ? 1ULL : 0ULL;
        // a number is two times the count of the instances at most
        part->owns->rename->number[at] = numbered ? (unsigned int)greatest : 0u;
        const unsigned int up = game->placements[at].parent;
        part->owns->rename->lines[at] =
            ((part->owns->rename->takes[at] != 0u) || ((up != REDDO2D_NONE) && (part->owns->rename->takes[up] != 0u)))
                ? 1u
                : 0u;
    }
    return twice ? REDDO2D_TWICE : REDDO2D_READ;
}

unsigned int game_rename_written(const GamePart *part, const GameRenameCfg *args)
{
    const unsigned int count = args->game->count.placements;
    if (args->name[0] == '\0')
    {
        return REDDO2D_WORD_COUNT;
    }
    if (!args->every && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->game->placements[args->index].name,
                                   .other = args->name, .cap = REDDO2D_CHAIN_BYTES))
    {
        return REDDO2D_READ;
    }
    if (rename_numbered(part, args) != REDDO2D_READ)
    {
        return REDDO2D_TWICE;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((part->owns->rename->takes[at] != 0u) && !rename_named(part, args, at, part->owns->rename->own))
        {
            return REDDO2D_TEXT_LONG;
        }
    }
    const unsigned int answer = EMBED_CALL(game_family_written, GameFamilyCfg, .game = args->game, .key = args->key,
                                           .marks = part->owns->rename->lines, .edited = rename_edited,
                                           .context = &(GamePartUse){part, (void *)args});
    if (answer == REDDO2D_READ)
    {
        game_part_tree_moved(part, &(R2dGameTreeCfg){.places = part->owns->rename->places, .count = count});
    }
    return answer;
}

GameSectionsView game_sections_view(const GamePart *part)
{
    return (GameSectionsView){.sections = part->state->sections->sections,
                              .count = part->state->sections->count,
                              .rows = part->state->sections->rows,
                              .closed = part->state->sections->closed};
}

void game_tree_states_moved(const GamePart *part, const unsigned int *places, unsigned int count)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = part->owns->moved, .val = 0,
               .bytes = ((embed_word)REDDO2D_INSTANCES * EMBED_SIZEOF(unsigned short)));
    (*part->owns->moved_count) = count;
    for (unsigned int at = 0u; at < part->state->tree->instances; at += 1u)
    {
        const unsigned int to = (places != EMBED_NULL) ? places[at] : at;
        if (to == REDDO2D_NONE)
        {
            continue;
        }
        const unsigned int row = part->state->tree->placed[at];
        const unsigned int light = row + 1u;
        const int carries =
            (light < part->state->tree->count) && (part->state->tree->rows[light].kind == R2D_GAME_TREE_CARRIED);
        // two times GAME_TREE_STATES bits are inside a short
        const unsigned int own = game_tree_bits(part->state->tree->rows, part->state->tree->count, row);
        const unsigned int lit =
            carries ? game_tree_bits(part->state->tree->rows, part->state->tree->count, light) : 0u;
        part->owns->moved[to] = (unsigned short)(own | (lit << GAME_TREE_STATES));
    }
}

static void tree_moved_put(const GamePart *part)
{
    for (unsigned int at = 0u; at < part->owns->tree->count; at += 1u)
    {
        R2dGameTreeRow *const row = &part->owns->tree->rows[at];
        const int carried = row->kind == R2D_GAME_TREE_CARRIED;
        if (carried || (row->kind == R2D_GAME_TREE_INSTANCE))
        {
            const unsigned int bits = (unsigned int)part->state->moved[row->index] >> (carried ? GAME_TREE_STATES : 0u);
            row->closed = row->parent & (bits >> GAME_TREE_CLOSED);
            row->off = (bits >> GAME_TREE_OFF) & 1u;
            row->hidden = (bits >> GAME_TREE_HIDDEN) & 1u;
            row->before = (bits >> GAME_TREE_BEFORE) & 1u;
            row->adopts = (bits >> GAME_TREE_ADOPTS) & 1u;
            row->chosen = (bits >> GAME_TREE_CHOSEN) & 1u;
            row->followed = (bits >> GAME_TREE_FOLLOWED) & 1u;
        }
    }
}

void game_tree_seen_listed(const GamePart *part)
{
    // the depth of the closed row that hides the rows after it, and a depth past each row for none
    unsigned int hiding = REDDO2D_NONE;
    part->owns->tree->seen_count = 0u;
    for (unsigned int at = 0u; at < part->owns->tree->count; at += 1u)
    {
        const R2dGameTreeRow *const row = &part->owns->tree->rows[at];
        hiding = (row->depth <= hiding) ? REDDO2D_NONE : hiding;
        if (hiding == REDDO2D_NONE)
        {
            part->owns->tree->seen[part->owns->tree->seen_count] = at;
            part->owns->tree->seen_count += 1u;
            hiding = (row->closed != 0u) ? row->depth : REDDO2D_NONE;
        }
    }
}

int game_tree_objects_stay(const GamePart *part, const Reddo2dGame *game)
{
    int stay = 1;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const char *const name = game->objects[game->placements[at].object].name;
        const unsigned long long object =
            EMBED_CALL(compositor_kept_digest, CompositorDigestCfg, .bytes = name,
                       .count = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES));
        stay = stay && (part->owns->objects[at] == object);
        part->owns->objects[at] = object;
    }
    return stay;
}

int game_tree_folds_put(const GamePart *part, const GameTreeFolds *folds, int written)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = part->owns->named_before, .src = part->owns->named,
               .bytes = ((embed_word)REDDO2D_INSTANCES * EMBED_SIZEOF(unsigned long long)));
    for (unsigned int at = 0u; at < part->owns->tree->count; at += 1u)
    {
        R2dGameTreeRow *const row = &part->owns->tree->rows[at];
        const int named = (row->kind == R2D_GAME_TREE_INSTANCE) && (row->id == 0ULL);
        // the row over a row comes before it, and thus it has its identity
        const int alone = (row->over == REDDO2D_NONE) || (row->kind == R2D_GAME_TREE_INSTANCE);
        const unsigned long long over = alone ? 0ULL : part->owns->tree->rows[row->over].id;
        row->id = EMBED_CALL(
            compositor_kept_digest, CompositorDigestCfg, .seed = over + row->kind + (row->id << 8u), .bytes = row->name,
            .count = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->name, .cap = REDDO2D_CHAIN_BYTES));
        if (row->kind == R2D_GAME_TREE_INSTANCE)
        {
            part->owns->named[row->index] = named ? row->id : 0ULL;
        }
        row->parent =
            (((at + 1u) < part->owns->tree->count) && (part->owns->tree->rows[at + 1u].depth > row->depth)) ? 1u : 0u;
        row->closed = row->parent & game_tree_fold_held(&folds[GAME_TREE_CLOSED], row->id);
        row->off = game_tree_fold_held(&folds[GAME_TREE_OFF], row->id);
        row->hidden = game_tree_fold_held(&folds[GAME_TREE_HIDDEN], row->id);
        row->before = game_tree_fold_held(&folds[GAME_TREE_BEFORE], row->id);
        row->adopts = game_tree_fold_held(&folds[GAME_TREE_ADOPTS], row->id);
        row->chosen = game_tree_fold_held(&folds[GAME_TREE_CHOSEN], row->id);
        row->followed = game_tree_fold_held(&folds[GAME_TREE_FOLLOWED], row->id);
    }
    const int moved =
        ((*part->owns->moved_count) != 0u) && ((*part->owns->moved_count) == part->owns->tree->instances) &&
        (written || game_tree_names_stay(part->owns->named, part->owns->named_before, part->owns->tree->instances));
    if (moved)
    {
        tree_moved_put(part);
    }
    (*part->owns->moved_count) = 0u;
    game_tree_seen_listed(part);
    return moved;
}

void game_tree_chosen_kept(const GamePart *part, int several)
{
    for (unsigned int at = 0u; at < part->owns->tree->count; at += 1u)
    {
        part->owns->tree->rows[at].chosen = several ? part->owns->tree->rows[at].chosen : 0u;
    }
    if ((part->owns->tree->count != 0u) && (part->owns->tree->pick.kind == R2D_GAME_TREE_INSTANCE))
    {
        part->owns->tree->rows[part->owns->tree->pick.row].chosen = 1u;
    }
}

static void tree_added(const GamePart *part, R2dGameTreeRow row, const char *name)
{
    R2dGameTreeRow *const put = &part->owns->tree->rows[part->owns->tree->count];
    *put = row;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = put->name, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    part->owns->tree->count += 1u;
}

static void tree_instance_added(const GamePart *part, const Reddo2dGame *game, unsigned int at, unsigned int *turns)
{
    const Reddo2dPlacement *const placement = &game->placements[at];
    const Reddo2dObject *const object = &game->objects[placement->object];
    const int named = placement->name[0] != '\0';
    turns[placement->object] += named ? 0u : 1u;
    const unsigned int turn = named ? 0u : turns[placement->object];
    const unsigned int over = (placement->parent == REDDO2D_NONE) ? 0u : part->owns->tree->placed[placement->parent];
    const unsigned int row = part->owns->tree->count;
    part->owns->tree->placed[at] = row;
    const unsigned int depth = part->owns->tree->rows[over].depth + 1u;
    tree_added(part,
               (R2dGameTreeRow){.kind = R2D_GAME_TREE_INSTANCE,
                                .index = at,
                                .line = placement->line,
                                .over = over,
                                .depth = depth,
                                .id = turn},
               named ? placement->name : object->name);
    if (object->lamp != REDDO2D_NONE)
    {
        const Reddo2dLight *const light = &game->lights[object->lamp];
        tree_added(
            part,
            (R2dGameTreeRow){
                .kind = R2D_GAME_TREE_CARRIED, .index = at, .line = light->line, .over = row, .depth = depth + 1u},
            light->name);
    }
}

static void tree_instances_filled(const GamePart *part, const Reddo2dGame *game, unsigned int *links)
{
    const unsigned int count = game->count.placements;
    unsigned int *const turns = links + (2u * (embed_word)count);
    const unsigned int *const next = links + count;
    unsigned int at = game_tree_linked(game, links);
    part->owns->tree->instances = count;
    while (at != REDDO2D_NONE)
    {
        tree_instance_added(part, game, at, turns);
        unsigned int after = links[at];
        for (unsigned int up = at; (after == REDDO2D_NONE) && (up != REDDO2D_NONE); up = game->placements[up].parent)
        {
            after = next[up];
        }
        at = after;
    }
}

void game_tree_filled(const GamePart *part, const Reddo2dPlay *play, unsigned int room, unsigned int *links)
{
    const Reddo2dGame *const game = &play->game;
    const int mapped = room < game->count.maps;
    tree_added(part,
               (R2dGameTreeRow){.kind = R2D_GAME_TREE_ROOM,
                                .over = REDDO2D_NONE,
                                .line = mapped ? game->maps[room].line : game->head[REDDO2D_HEAD_GAME].line},
               mapped ? game->maps[room].name : game->name);
    for (unsigned int at = 0u; mapped && (at < play->maps[room].layers_count); at += 1u)
    {
        tree_added(part, (R2dGameTreeRow){.kind = R2D_GAME_TREE_LAYER, .index = at, .depth = 1u},
                   play->maps[room].layers[at].name);
    }
    for (unsigned int at = 0u; at < game->count.lights; at += 1u)
    {
        if (!game_tree_carried(game, at))
        {
            tree_added(
                part,
                (R2dGameTreeRow){.kind = R2D_GAME_TREE_LIGHT, .index = at, .line = game->lights[at].line, .depth = 1u},
                game->lights[at].name);
        }
    }
    tree_instances_filled(part, game, links);
}

embed_word game_tree_bytes(const GamePart *part, embed_word room)
{
    return room * (EMBED_SIZEOF(*part->state->tree->rows) + EMBED_SIZEOF(*part->state->tree->seen) +
                   EMBED_SIZEOF(*part->state->tree->placed) + EMBED_SIZEOF(*part->state->tree->hides));
}

void game_tree_cell_put(const GamePart *part, void *cell, embed_word room)
{
    part->owns->tree->rows = cell;
    part->owns->tree->room = room;
    // Explicit cast reads the end of the cell, after the last row, as the places of the rows on show
    part->owns->tree->seen = (unsigned int *)(void *)(part->owns->tree->rows + room);
    part->owns->tree->placed = part->owns->tree->seen + room;
    // and the end of the places of the instances as the bytes for the draw
    part->owns->tree->hides = (unsigned char *)(void *)(part->owns->tree->placed + room);
}

void game_tree_cell_moved(const GamePart *part, void *cell)
{
    R2dGameTreeRow *const before = part->owns->tree->rows;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cell, .src = before,
               .bytes = game_tree_bytes(part, part->owns->tree->room));
    g_platform_guard->buf_release(before, g_game_editor_owner);
    game_tree_cell_put(part, cell, part->owns->tree->room);
}

const R2dGameTreeRow *game_tree_instance(const GamePart *part, unsigned int index)
{
    return (index < part->owns->tree->instances) ? &part->owns->tree->rows[part->owns->tree->placed[index]]
                                                 : EMBED_NULL;
}

void game_tree_revealed(const GamePart *part)
{
    unsigned int over =
        (part->owns->tree->count != 0u) ? part->owns->tree->rows[part->owns->tree->pick.row].over : REDDO2D_NONE;
    while (over != REDDO2D_NONE)
    {
        part->owns->tree->rows[over].closed = 0u;
        over = part->owns->tree->rows[over].over;
    }
    game_tree_seen_listed(part);
}

GameTreeRows game_tree_rows(const GamePart *part)
{
    return (GameTreeRows){.rows = part->state->tree->rows, .count = part->state->tree->count};
}

const R2dGameTreeRow *game_tree_at(const GamePart *part, unsigned int row)
{
    return (row < part->owns->tree->count) ? &part->owns->tree->rows[row] : EMBED_NULL;
}

void game_tree_chosen_put(const GamePart *part, unsigned int row, unsigned int chosen)
{
    part->owns->tree->rows[row].chosen = chosen;
}

unsigned int game_tree_active(const GamePart *part)
{
    return part->state->tree->pick.row;
}

void game_tree_activated(const GamePart *part, unsigned int row)
{
    part->owns->tree->pick = game_tree_pick_of(part->owns->tree->rows, part->owns->tree->count, row);
}

void game_tree_followed(const GamePart *part, const unsigned char *marks)
{
    for (unsigned int at = 0u; at < part->state->tree->instances; at += 1u)
    {
        part->state->tree->rows[part->state->tree->placed[at]].followed = (marks[at] != 0u) ? 1u : 0u;
    }
}

int game_tree_follows(const GamePart *part, unsigned int index)
{
    const R2dGameTreeRow *const row = game_tree_instance(part, index);
    return (row != EMBED_NULL) && (row->followed != 0u);
}

int game_part_nested_frame(const GamePart *part, const GameNestedCfg *args)
{
    const GameFrames frames = game_frames_view(part);
    return game_frames_frame(&frames, args->index, args->frame_out);
}

int game_part_nested_active(const GamePart *part, const GameNestedCfg *args)
{
    const GameFrames frames = game_frames_view(part);
    return game_frames_active(&frames, args->index);
}
