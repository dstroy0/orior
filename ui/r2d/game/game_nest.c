// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nest.c: the parent of an instance by hand (game_nest.h). The lines of the instance and of each instance below it
// go together to one place, in their order. Each other line keeps its order, and thus each parent stays before its
// children. The span from the first to the last line that changes goes to the view as one replace. The points of a
// shape go in the same way (game_shape_write.c).
//
// One temporary cell takes the text of the span at its size. The first read of the text gives that size, and the
// second read fills the cell
#include "game_nest.h"
#include "game_inspector.h"
#include "game_nest_line.h"
#include "game_nested.h"
#include "game_replace.h"
#include "game_tree.h"

#include "../../../includes/arith/arith.h"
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
#define GAME_NEST_COMMANDS 5u

static const char *const s_nest_commands[GAME_NEST_COMMANDS] = {
    "clear-parent", "set-as-first-sibling", "set-as-last-sibling", "set-as-default-parent", "clear-default-parent"};

// the least change of a value that the write of a number shows
#define NEST_LEAST 0.0005

// The write of a place. `after` is the instance whose line the block goes after, and REDDO2D_NONE where it goes before
// the line of `args->before`. `name` is the name of the new parent, and `named` is 1 where its line gets that name.
//
// Then come the changes of the line of the instance, the span of the text, and its cell with the bytes of it
typedef struct
{
    const GameNestCfg *args;
    unsigned int after;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int named;
    GameNestEdit edit;
    unsigned int from;
    unsigned int to;
    char *put;
    size_t room;
    GameReplace replace;
} GameNestEntry;

// 1 for the instance that moves and for each one below it, by the place of the instance
static unsigned char s_below[REDDO2D_INSTANCES];

// the place of each instance among the instances of the new text
static unsigned int s_places[REDDO2D_INSTANCES];

// the instances from `index` down marked. A parent stands before its children, and thus one pass finds each of them
static void nest_marked(const Reddo2dGame *game, unsigned int index)
{
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        s_below[at] = ((at == index) || ((up != REDDO2D_NONE) && (s_below[up] != 0u))) ? 1u : 0u;
    }
}

// the first child of `parent` from the place `at` on that the block does not hold, REDDO2D_NONE for none
static unsigned int nest_child(const Reddo2dGame *game, unsigned int parent, unsigned int at)
{
    unsigned int child = at;
    while ((child < game->count.placements) && ((game->placements[child].parent != parent) || (s_below[child] != 0u)))
    {
        child += 1u;
    }
    return (child < game->count.placements) ? child : REDDO2D_NONE;
}

// The instance whose line the block goes after: the last child of `parent`, or the parent where it has no other child.
// At the top, it is the last instance that the block does not hold
static unsigned int nest_after(const Reddo2dGame *game, unsigned int parent)
{
    unsigned int after = parent;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const int counts = (parent == REDDO2D_NONE) || (game->placements[at].parent == parent);
        after = (counts && (s_below[at] == 0u)) ? at : after;
    }
    return after;
}

int game_nest_placeable(const GameNestCfg *args)
{
    const Reddo2dGame *const game = args->game;
    if ((game == NULL) || (args->index >= game->count.placements))
    {
        return 0;
    }
    nest_marked(game, args->index);
    if ((args->parent != REDDO2D_NONE) && (s_below[args->parent] != 0u))
    {
        return 0;
    }
    const int stays = (game->placements[args->index].parent == args->parent) &&
                      (nest_child(game, args->parent, args->index) == args->before);
    return !stays && (args->before != args->index);
}

// The changes of the line of the instance into `edit`. They are the name of its new parent, and the values that keep it
// where it is in the room. A value goes in only where it changes
static void nest_edited(GameNestEntry *entry)
{
    const GameNestCfg *const args = entry->args;
    const Reddo2dPlacement *const placement = &args->game->placements[args->index];
    entry->edit.parented = (placement->parent != args->parent) ? 1u : 0u;
    entry->edit.parent = (args->parent != REDDO2D_NONE) ? entry->name : NULL;
    Reddo2dTransform frame = {0};
    Reddo2dTransform inside = {0};
    const int moves =
        (entry->edit.parented != 0u) &&
        game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame}) &&
        game_nested_inside(&(GameNestedCfg){.index = args->parent, .frame = &frame, .local_out = &inside});
    if (!moves)
    {
        return;
    }
    const embed_i32 now[GAME_TOOL_VALUES] = {inside.x, inside.y, inside.xscale, inside.yscale, inside.angle};
    const embed_i32 before[GAME_TOOL_VALUES] = {
        placement->x, placement->y, placement->value[REDDO2D_PLACEMENT_IMAGE_XSCALE],
        placement->value[REDDO2D_PLACEMENT_IMAGE_YSCALE], placement->value[REDDO2D_PLACEMENT_IMAGE_ANGLE]};
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        entry->edit.value[value] = (double)now[value] / 65536.0;
        const double change = entry->edit.value[value] - ((double)before[value] / 65536.0);
        entry->edit.written |= (arith_abs(change) >= NEST_LEAST) ? (1u << value) : 0u;
    }
}

// The span of the text at `text` that changes, and the room of the text that goes in for it. Inside the call that reads
// the text
static void nest_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the place
    GameNestEntry *const entry = (GameNestEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dPlacement *const last = &game->placements[game->count.placements - 1u];
    if ((args->length > REDDO2D_FILE_BYTES) || (last->at >= args->length))
    {
        return;
    }
    entry->from = REDDO2D_NONE;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const int target = (at == entry->after) || (at == entry->args->before);
        const int named = (entry->named != 0u) && (at == entry->args->parent);
        if ((s_below[at] != 0u) || target || named)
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
    // the lines keep their bytes, and two of them get more. A line end can go in for the block
    entry->room = (size_t)(entry->to - entry->from) + (2u * (size_t)GAME_NEST_LINE_ADDED) + 2u;
}

// The line of the instance `at` onto `out`, with the changes where it is the instance that moves. 1, or 0 where the
// text has another line there
static int nest_line_put(const GameNestEntry *entry, const EachTextLengthCfg *args, unsigned int at, VerbaLinea *out)
{
    const GameNestEdit none = {0};
    return EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = entry->args->game, .text = args->text,
                      // the length is REDDO2D_FILE_BYTES at most, as nest_measured tested
                      .length = (unsigned int)args->length, .index = at,
                      .edit = (at == entry->args->index) ? &entry->edit : &none, .out = out);
}

// The lines of the block onto `out`, each after a line end where `led` is 1, and else before one. 1, or 0 where the
// text has another line at the place of one
static int nest_block_put(const GameNestEntry *entry, const EachTextLengthCfg *args, int led, VerbaLinea *out)
{
    int reads = 1;
    for (unsigned int at = entry->args->index; reads && (at < entry->args->game->count.placements); at += 1u)
    {
        if (s_below[at] != 0u)
        {
            mmgr_line_put(out, led ? "\n" : "");
            reads = nest_line_put(entry, args, at, out);
            mmgr_line_put(out, led ? "" : "\n");
        }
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
        if (s_below[place] != 0u)
        {
            // the line goes out with the line end before it
            mmgr_line_put_n(&out, args->text + at, (begin - 1u) - at);
            at = end;
        }
        if (place == entry->args->before)
        {
            mmgr_line_put_n(&out, args->text + at, begin - at);
            reads = nest_block_put(entry, args, 0, &out);
            at = begin;
        }
        if ((entry->named != 0u) && (place == entry->args->parent))
        {
            mmgr_line_put_n(&out, args->text + at, begin - at);
            const GameNestEdit named = {.name = entry->name};
            reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = game, .text = args->text, .length = length,
                               .index = place, .edit = &named, .out = &out);
            at = end;
        }
        if (reads && (place == entry->after))
        {
            mmgr_line_put_n(&out, args->text + at, end - at);
            reads = nest_block_put(entry, args, 1, &out);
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

// The place of the instance among the instances of the new text. The states of the rows go to the new places too
static unsigned int nest_place(const GameNestEntry *entry)
{
    // the block goes past each line up to `after`, or past each line before that of `before`
    const unsigned int past = (entry->after != REDDO2D_NONE) ? (entry->after + 1u) : entry->args->before;
    unsigned int place = 0u;
    for (unsigned int at = 0u; at < past; at += 1u)
    {
        place += (s_below[at] == 0u) ? 1u : 0u;
    }
    const unsigned int count = entry->args->game->count.placements;
    unsigned int block = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        block += s_below[at];
    }
    unsigned int inside = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int beside = at - inside;
        s_places[at] = (s_below[at] != 0u) ? (place + inside) : (beside + ((beside >= place) ? block : 0u));
        inside += s_below[at];
    }
    EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_places, .count = count);
    return place;
}

int game_nest_written(const GameNestCfg *args)
{
    if (!game_nest_placeable(args))
    {
        return 0;
    }
    const Reddo2dGame *const game = args->game;
    GameNestEntry entry = {.args = args,
                           .after = (args->before != REDDO2D_NONE) ? REDDO2D_NONE : nest_after(game, args->parent)};
    if (args->parent != REDDO2D_NONE)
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
    nest_edited(&entry);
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
        *args->index_out = nest_place(&entry);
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

// The place that the command of `args` gives to its instance, which has a parent
static GameNestCfg nest_commanded(const GameNestCfg *args)
{
    GameNestCfg place = *args;
    const unsigned int command = nest_command(args->name);
    nest_marked(args->game, args->index);
    place.parent = (command == GAME_NEST_CLEAR) ? REDDO2D_NONE : args->game->placements[args->index].parent;
    place.before = (command == GAME_NEST_FIRST) ? nest_child(args->game, place.parent, 0u) : REDDO2D_NONE;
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
    return args->game->placements[args->index].parent != REDDO2D_NONE;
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

// The place of a drag that ends on the row `row` of an instance, on its side `side`. The foot of a row whose children
// show is the place before its first child
static void nest_row_placed(GameNestCfg *nest, const R2dGameTreeRow *row, unsigned int side)
{
    const Reddo2dGame *const game = nest->game;
    const unsigned int first = nest_child(game, row->index, 0u);
    const int opens = (first != REDDO2D_NONE) && (row->closed == 0u) && (side == R2D_GAME_NEST_PAST);
    const unsigned int up = game->placements[row->index].parent;
    const int inside = opens || (side == R2D_GAME_NEST_ONTO);
    const unsigned int beside = (side == R2D_GAME_NEST_PAST) ? nest_child(game, up, row->index + 1u) : row->index;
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
    nest->index = row.index;
    nest->parent = REDDO2D_NONE;
    nest->before = REDDO2D_NONE;
    nest_marked(nest->game, row.index);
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
        nest->before = (drag->side == R2D_GAME_NEST_ONTO) ? REDDO2D_NONE : nest_child(nest->game, row.index, 0u);
        break;
    case R2D_GAME_TREE_ROOM:
        break;
    default:
        // a layer or a light with no object stands before the instances
        nest->before = nest_child(nest->game, REDDO2D_NONE, 0u);
        break;
    }
    return 1;
}
