// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nest.c: the parent of an instance by hand (game_nest.h). The lines of each top and of the instances below it go
// to their new place, as game_nest_order.c gives it. The span from the first to the last line that changes goes to the
// view as one replace. The points of a shape go in the same way (game_shape_write.c).
//
// One temporary cell takes the text of the span at its size. The first read of the text gives that size, and the
// second read fills the cell
#include "game_nest.h"
#include "game_inspector.h"
#include "game_nest_line.h"
#include "game_nest_order.h"
#include "game_nested.h"
#include "game_picks.h"
#include "game_replace.h"
#include "game_tree.h"

#include "../../../includes/reddo/reddo2d/statement.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the commands, in the order of the menu
#define GAME_NEST_CLEAR 0u
#define GAME_NEST_FIRST 1u
#define GAME_NEST_LAST 2u
// the commands of the default parent, which write no text
#define GAME_NEST_ADOPTS 3u
#define GAME_NEST_ADOPTS_NONE 4u
// the active instance made the parent of each other selected one
#define GAME_NEST_HEADS 5u
#define GAME_NEST_COMMANDS 6u

static const char *const s_nest_commands[GAME_NEST_COMMANDS] = {"clear-parent",         "set-as-first-sibling",
                                                                "set-as-last-sibling",  "set-as-default-parent",
                                                                "clear-default-parent", "make-parent"};

// The write of a place, with its order. `name` is the name of the new parent, and `named` is 1 where its line gets that
// name. Then come the span of the text, and its cell with the bytes of it
typedef struct
{
    const GameNestCfg *args;
    const GameNestOrder *order;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int named;
    unsigned int from;
    unsigned int to;
    char *put;
    size_t room;
    GameReplace replace;
} GameNestEntry;

// the order of the write `args`, or NULL where the write has no use
static const GameNestOrder *nest_order(const GameNestCfg *args)
{
    const int has = (args->game != NULL) && (args->index < args->game->count.placements);
    return (has && (game_nest_marked(args) != 0u)) ? game_nest_ordered(args) : NULL;
}

int game_nest_placeable(const GameNestCfg *args)
{
    return nest_order(args) != NULL;
}

// The changes of the line of the instance `at` into `edit`. A top with a new parent takes the name of that parent. It
// also takes the values that keep the instance where it is in the room. A value goes in only where it changes
static void nest_edited(const GameNestEntry *entry, unsigned int at, GameNestEdit *edit)
{
    const GameNestCfg *const args = entry->args;
    const Reddo2dPlacement *const placement = &args->game->placements[at];
    const int stays = (args->own != GAME_NEST_OWN_NONE) || (placement->parent == args->parent);
    if ((entry->order->top[at] == 0u) || stays)
    {
        return;
    }
    edit->parented = 1u;
    edit->parent = (args->parent != REDDO2D_NONE) ? entry->name : NULL;
    Reddo2dTransform frame = {0};
    Reddo2dTransform inside = {0};
    if (!game_nested_frame(&(GameNestedCfg){.index = at, .frame_out = &frame}) ||
        !game_nested_inside(&(GameNestedCfg){.index = args->parent, .frame = &frame, .local_out = &inside}))
    {
        return;
    }
    const Reddo2dTransform before = {.x = placement->x,
                                     .y = placement->y,
                                     .xscale = placement->value[REDDO2D_PLACEMENT_IMAGE_XSCALE],
                                     .yscale = placement->value[REDDO2D_PLACEMENT_IMAGE_YSCALE],
                                     .angle = placement->value[REDDO2D_PLACEMENT_IMAGE_ANGLE]};
    EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &inside, .before = &before, .edit_out = edit);
}

// The span of the text at `text` that changes, and the room of the text that goes in for it. Inside the call that reads
// the text
static void nest_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the place
    GameNestEntry *const entry = (GameNestEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const GameNestOrder *const order = entry->order;
    const Reddo2dPlacement *const last = &game->placements[game->count.placements - 1u];
    // two more for the first line end and the end of the text
    size_t added = GAME_NEST_LINE_ADDED + 2u;
    if ((args->length > REDDO2D_FILE_BYTES) || (last->at >= args->length))
    {
        return;
    }
    entry->from = REDDO2D_NONE;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const int target = (order->before[at] != REDDO2D_NONE) || (order->after[at] != REDDO2D_NONE);
        const int named = (entry->named != 0u) && (at == entry->args->parent);
        added += (order->top[at] != 0u) ? (size_t)GAME_NEST_LINE_ADDED : 0u;
        if ((order->moves[at] != 0u) || target || named)
        {
            const unsigned int begin = game->placements[at].at;
            // the length is REDDO2D_FILE_BYTES at most, as tested
            const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                                .length = (unsigned int)args->length, .at = begin);
            entry->from = (entry->from == REDDO2D_NONE) ? begin : entry->from;
            entry->to = end;
        }
    }
    // a block of the last line starts at the line end before it
    entry->from -= 1u;
    // the lines keep their bytes, and those of the tops and of the new parent get more
    entry->room = (size_t)(entry->to - entry->from) + added;
}

// The lines of the list `first` onto `out`, each after a line end where `led` is 1, and else before one. Each top has
// its changes. 1, or 0 where the text has another line at the place of one
static int nest_block_put(const GameNestEntry *entry, const EachTextLengthCfg *args, unsigned int first, int led,
                          VerbaLinea *out)
{
    int reads = 1;
    for (unsigned int at = first; reads && (at != REDDO2D_NONE); at = entry->order->next[at])
    {
        GameNestEdit edit = {0};
        nest_edited(entry, at, &edit);
        mmgr_line_put(out, led ? "\n" : "");
        reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = entry->args->game, .text = args->text,
                           // the length is REDDO2D_FILE_BYTES at most, as nest_measured tested
                           .length = (unsigned int)args->length, .index = at, .edit = &edit, .out = out);
        mmgr_line_put(out, led ? "" : "\n");
    }
    return reads;
}

// the place `at` of the text as a line and a column of the view, from the line of the instance `near`
static Position nest_position(const Reddo2dGame *game, const char *text, unsigned int near, unsigned int at)
{
    const Reddo2dPlacement *const placement = &game->placements[near];
    return (Position){(unsigned long long)placement->line - 1ULL,
                      game_inspector_units(text + placement->at, at - placement->at)};
}

// The text of the span built into the cell of the write, inside the call that reads the text
static void nest_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the place
    GameNestEntry *const entry = (GameNestEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const GameNestOrder *const order = entry->order;
    // the length is REDDO2D_FILE_BYTES at most, as nest_measured tested
    const unsigned int length = (unsigned int)args->length;
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    unsigned int at = entry->from;
    int reads = 1;
    unsigned int first = REDDO2D_NONE;
    unsigned int last = 0u;
    for (unsigned int place = 0u; reads && (place < game->count.placements); place += 1u)
    {
        const unsigned int begin = game->placements[place].at;
        if ((begin < entry->from) || (begin > entry->to))
        {
            continue;
        }
        first = (first == REDDO2D_NONE) ? place : first;
        last = place;
        const unsigned int end =
            EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = length, .at = begin);
        if (order->moves[place] != 0u)
        {
            // the line goes out with the line end before it
            mmgr_line_put_n(&out, args->text + at, (begin - 1u) - at);
            at = end;
        }
        if (order->before[place] != REDDO2D_NONE)
        {
            mmgr_line_put_n(&out, args->text + at, begin - at);
            reads = nest_block_put(entry, args, order->before[place], 0, &out);
            at = begin;
        }
        if (reads && (entry->named != 0u) && (place == entry->args->parent))
        {
            mmgr_line_put_n(&out, args->text + at, begin - at);
            const GameNestEdit named = {.name = entry->name};
            reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = game, .text = args->text, .length = length,
                               .index = place, .edit = &named, .out = &out);
            at = end;
        }
        if (reads && (order->after[place] != REDDO2D_NONE))
        {
            mmgr_line_put_n(&out, args->text + at, end - at);
            reads = nest_block_put(entry, args, order->after[place], 1, &out);
            at = end;
        }
    }
    mmgr_line_put_n(&out, args->text + at, entry->to - at);
    const unsigned long long bytes = mmgr_line_finish(&out);
    if (!reads || (bytes == 0ULL))
    {
        return;
    }
    // the span begins at the line end before its first line, and the text that goes in begins with that line end
    const Position from = nest_position(game, args->text, first, entry->from + 1u);
    const Position to = nest_position(game, args->text, last, entry->to);
    entry->replace = (GameReplace){.put = entry->put + 1,
                                   .length = bytes - 1ULL,
                                   .from_line = from.line,
                                   .from_column = from.col,
                                   .to_line = to.line,
                                   .to_column = to.col,
                                   .ready = 1};
}

int game_nest_written(const GameNestCfg *args)
{
    GameNestEntry entry = {.args = args, .order = nest_order(args)};
    if (entry.order == NULL)
    {
        return 0;
    }
    const Reddo2dGame *const game = args->game;
    if ((args->own == GAME_NEST_OWN_NONE) && (args->parent != REDDO2D_NONE))
    {
        const Reddo2dPlacement *const parent = &game->placements[args->parent];
        entry.named = (parent->name[0] == '\0') ? 1u : 0u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry.name, .src = parent->name, .bytes = sizeof(entry.name));
        if ((entry.named != 0u) && !EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = game,
                                               .base = game->objects[parent->object].name, .name_out = entry.name))
        {
            return 0;
        }
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = nest_measured,
                     .context = &entry);
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if (entry.put == NULL)
    {
        return 0;
    }
    const int taken = game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = nest_built, .context = &entry, .replace = &entry.replace, .drag = VIEW_DRAG_BEGUN});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    if (taken)
    {
        EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = entry.order->places, .count = game->count.placements);
        *args->index_out = entry.order->places[args->index];
    }
    return taken;
}

// the place of the command `name` among the commands, GAME_NEST_COMMANDS where it is none of them
static unsigned int nest_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_NEST_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_nest_commands[at],
                                                    .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

// The places that the command of `args` gives. Make Parent takes each other selected instance, and each other command
// takes the tops with a parent
static GameNestCfg nest_commanded(const GameNestCfg *args)
{
    GameNestCfg place = *args;
    const unsigned int command = nest_command(args->name);
    place.heads = (command == GAME_NEST_HEADS) ? 1u : 0u;
    place.nested = 1u - place.heads;
    place.parent = (place.heads != 0u) ? args->index : REDDO2D_NONE;
    place.before = REDDO2D_NONE;
    place.own = (command == GAME_NEST_FIRST) ? GAME_NEST_OWN_FIRST
                                             : ((command == GAME_NEST_LAST) ? GAME_NEST_OWN_LAST : GAME_NEST_OWN_NONE);
    return place;
}

int game_nest_named(const GameNestCfg *args)
{
    return nest_command(args->name) < GAME_NEST_COMMANDS;
}

int game_nest_offered(const GameNestCfg *args)
{
    if ((args->game == NULL) || (args->index >= args->game->count.placements))
    {
        return 0;
    }
    const unsigned int command = nest_command(args->name);
    if ((command == GAME_NEST_ADOPTS) || (command == GAME_NEST_ADOPTS_NONE))
    {
        const int adopts = EMBED_CALL(r2d_game_tree.adopter, R2dGameTreeCfg, .index = args->index) == args->index;
        return adopts == (command == GAME_NEST_ADOPTS_NONE);
    }
    const GameNestCfg place = nest_commanded(args);
    return (place.heads != 0u) ? game_nest_placeable(&place) : (game_nest_marked(&place) != 0u);
}

int game_nest_adopted(const GameNestCfg *args)
{
    const unsigned int command = nest_command(args->name);
    const int adopts = (command == GAME_NEST_ADOPTS) || (command == GAME_NEST_ADOPTS_NONE);
    if (!adopts || !game_nest_offered(args))
    {
        return 0;
    }
    EMBED_CALL(r2d_game_tree.adopted, R2dGameTreeCfg,
               .index = (command == GAME_NEST_ADOPTS) ? args->index : REDDO2D_NONE);
    return 1;
}

int game_nest_commanded(const GameNestCfg *args)
{
    if (!game_nest_offered(args))
    {
        return 0;
    }
    const GameNestCfg place = nest_commanded(args);
    return game_nest_written(&place);
}

// the first child of `parent` from the place `at` on that stays, REDDO2D_NONE for none
static unsigned int nest_child(const GameNestCfg *nest, unsigned int parent, unsigned int at)
{
    GameNestCfg below = *nest;
    below.parent = parent;
    return game_nest_child(&below, at);
}

// The place of a drag that ends on the row `row` of an instance, on its side `side`. The foot of a row whose children
// show is the place before its first child
static void nest_row_placed(GameNestCfg *nest, const R2dGameTreeRow *row, unsigned int side)
{
    const unsigned int first = nest_child(nest, row->index, 0u);
    const int opens = (first != REDDO2D_NONE) && (row->closed == 0u) && (side == R2D_GAME_NEST_PAST);
    const unsigned int up = nest->game->placements[row->index].parent;
    const int inside = opens || (side == R2D_GAME_NEST_ONTO);
    const unsigned int beside = nest_child(nest, up, row->index + ((side == R2D_GAME_NEST_PAST) ? 1u : 0u));
    nest->parent = inside ? row->index : up;
    nest->before = opens ? first : (inside ? REDDO2D_NONE : beside);
}

int game_nest_rowed(GameNestCfg *nest, const R2dGameNestCfg *drag)
{
    R2dGameTreeRow row = {.kind = R2D_GAME_TREE_ROOM};
    if ((nest->game == NULL) || !EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = drag->from, .row_out = &row) ||
        (row.kind != R2D_GAME_TREE_INSTANCE))
    {
        return 0;
    }
    nest->index = r2d_game_picks.has(&(R2dGamePicksCfg){.index = row.index}) ? nest->index : row.index;
    nest->parent = REDDO2D_NONE;
    nest->before = REDDO2D_NONE;
    (void)game_nest_marked(nest);
    if (!EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = drag->to, .row_out = &row))
    {
        return 1;
    }
    switch (row.kind)
    {
    case R2D_GAME_TREE_INSTANCE:
        nest_row_placed(nest, &row, drag->side);
        break;
    case R2D_GAME_TREE_CARRIED:
        // the light of an instance stands before its children
        nest->parent = row.index;
        nest->before = (drag->side == R2D_GAME_NEST_ONTO) ? REDDO2D_NONE : nest_child(nest, row.index, 0u);
        break;
    case R2D_GAME_TREE_ROOM:
        break;
    default:
        // a layer or a light with no object stands before the instances
        nest->before = nest_child(nest, REDDO2D_NONE, 0u);
        break;
    }
    return 1;
}
