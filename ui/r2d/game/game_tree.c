// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tree.c: the Hierarchy of the game editor (game_tree.h). The rows are one cell at their count, which the tables
// of the game give before the fill. The cell is on the persistent tier, as the frame of the editor is.
// It stays from one read of the game to the next.
//
// The arrows copy those of the tree of a skeleton (ui/r2d/skeleton/skeleton_editor.c). The identity of a row is a
// digest of its kind, its name and the identity of the row over it. That of an instance leaves out the row over it, and
// thus its states stay with a new parent. The name of an instance is the name of no other one. An instance with no name
// has its turn among such instances of its object in its identity, as they show one name.
//
// A read puts the identities of the closed rows into one temporary cell at their count and sorts it once. A binary
// search then finds each new row in it. The rows in each other state go into a cell of the same shape. After a write of
// the editor that moves instances, the places of that write give the states in place of the identities.
//
// An instance with a parent has its row under that of its parent. The instances have the order of the text, and the
// rows have that of the tree. One temporary cell gives the first child and the next sibling of each instance for the
// fill
#include "game_tree.h"
#include "../../../includes/compositor/compositor_internal.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_tree_internal.h"
#include "memoria_operor/memoria_operor.h"

#include "game_nested.h"

// the rows of an instance: its own, and that of the light that its object carries
#define GAME_TREE_INSTANCE_ROWS 2u

// The states of a row that a read keeps by the identity of the row. They are a closed arrow, a hand that is off, and an
// eye that is off. Then come an eye that was off before an isolation, the default parent, a selected instance, and an
// instance that the camera follows
#define GAME_TREE_CLOSED 0u
#define GAME_TREE_OFF 1u
#define GAME_TREE_HIDDEN 2u
#define GAME_TREE_BEFORE 3u
#define GAME_TREE_ADOPTS 4u
#define GAME_TREE_CHOSEN 5u
#define GAME_TREE_FOLLOWED 6u
#define GAME_TREE_STATES 7u

// the selection: its row, its kind and its identity, then its place among the rows of its kind and their count
typedef struct
{
    unsigned int row;
    unsigned int kind;
    unsigned long long id;
    unsigned int place;
    unsigned int count;
} GameTreePick;

// The tree: its rows and their count, and the places of the rows on show with theirs. Both are in the cell of `rows`,
// which has room for `room` of each. The place of the row of each instance is in that cell too. Then comes a byte for
// each layer, each light and each placement, for the draw of the Scene.
//
// Then comes the count of the instances. Then whether the rows show, which a refusal of the game takes away, and
// whether the cell is on the temporary tier.
//
// Then come the selection, and the counts of the layers and the lights. Last, whether an isolation runs, and whether
// the switch of the eyes shows each row
typedef struct
{
    R2dGameTreeRow *rows;
    unsigned int *seen;
    unsigned int *placed;
    unsigned char *hides;
    size_t room;
    unsigned int count;
    unsigned int seen_count;
    unsigned int instances;
    unsigned int shows;
    unsigned int lifted;
    GameTreePick pick;
    unsigned int layers;
    unsigned int lights;
    unsigned int isolating;
    unsigned int opened;
} GameTree;

// the sorted identities of the rows in one state, in one temporary cell, with their count
typedef struct
{
    unsigned long long *ids;
    unsigned int count;
} GameTreeFolds;

static GameTree s_tree;

// The states of the instances by their places in the new text, and the count of those places. They last from a write of
// the editor to its read. The first GAME_TREE_STATES bits are the states of the instance, and the others are those of
// the light that it carries
static unsigned short s_moved[REDDO2D_INSTANCES];
static unsigned int s_moved_count;

// The identity of each instance with a name, by its place in the text, and 0 for one with none. The first table is of
// this read, and the second one is of the last read
static unsigned long long s_named[REDDO2D_INSTANCES];
static unsigned long long s_named_before[REDDO2D_INSTANCES];

// The digest of the name of each instance's object, by the place of the instance in the last text
static unsigned long long s_objects[REDDO2D_INSTANCES];

// 0 or less where the identity `left` comes at or before `right`
static int tree_order(const void *left, const void *right)
{
    // Explicit casts read the elements of the sort as the identities that they are
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one > other) ? 1 : ((one < other) ? -1 : 0);
}

// 1 where `row` is in the state `state`, else 0
static unsigned int tree_stated(const R2dGameTreeRow *row, unsigned int state)
{
    const unsigned int states[GAME_TREE_STATES] = {row->closed, row->off,    row->hidden,  row->before,
                                                   row->adopts, row->chosen, row->followed};
    return states[state];
}

// The identities of the rows in the state `state`, sorted. With no such row or no cell, the count is 0
static GameTreeFolds tree_folds_taken(unsigned int state)
{
    GameTreeFolds folds = {NULL, 0u};
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        count += tree_stated(&s_tree.rows[at], state);
    }
    // the second half of the cell is the room of the sort
    folds.ids = (count != 0u) ? g_platform_guard->temporary_buf_alloc(2u * (size_t)count * sizeof(*folds.ids),
                                                                      g_game_editor_owner)
                              : NULL;
    if (folds.ids == NULL)
    {
        return folds;
    }
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        if (tree_stated(&s_tree.rows[at], state) != 0u)
        {
            folds.ids[folds.count] = s_tree.rows[at].id;
            folds.count += 1u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = folds.ids, .bytes = sizeof(*folds.ids),
                     .scratch = folds.ids + count, .count = (size_t)count, .order = tree_order);
    return folds;
}

// 1 where the sorted identities `folds` hold `id`, else 0
static unsigned int tree_fold_held(const GameTreeFolds *folds, unsigned long long id)
{
    unsigned int low = 0u;
    unsigned int high = folds->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = folds->ids[middle] < id;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return ((low < folds->count) && (folds->ids[low] == id)) ? 1u : 0u;
}

// the states of the row `at` as bits, and 0 where the tree has no such row
static unsigned int tree_bits(unsigned int at)
{
    unsigned int bits = 0u;
    for (unsigned int state = 0u; (at < s_tree.count) && (state < GAME_TREE_STATES); state += 1u)
    {
        bits |= tree_stated(&s_tree.rows[at], state) << state;
    }
    return bits;
}

// The states of each instance kept for the read of a text with `count` instances. The instance `at` goes to the place
// `places[at]`, and to its own place where `places` is NULL
static void tree_states_moved(const unsigned int *places, unsigned int count)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_moved, .val = 0, .bytes = sizeof(s_moved));
    s_moved_count = count;
    for (unsigned int at = 0u; at < s_tree.instances; at += 1u)
    {
        const unsigned int to = (places != NULL) ? places[at] : at;
        if (to == REDDO2D_NONE)
        {
            continue;
        }
        const unsigned int row = s_tree.placed[at];
        const unsigned int light = row + 1u;
        const int carries = (light < s_tree.count) && (s_tree.rows[light].kind == R2D_GAME_TREE_CARRIED);
        // two times GAME_TREE_STATES bits are inside a short
        s_moved[to] = (unsigned short)(tree_bits(row) | ((carries ? tree_bits(light) : 0u) << GAME_TREE_STATES));
    }
}

void r2d_game_tree_moved(const R2dGameTreeCfg *args)
{
    tree_states_moved(args->places, args->count);
    for (unsigned int place = 0u; (args->picks != NULL) && (place < args->count); place += 1u)
    {
        const unsigned int bits = (unsigned int)s_moved[place] & ~(1u << GAME_TREE_CHOSEN);
        // the bits are those of a short
        s_moved[place] = (unsigned short)(bits | ((unsigned int)args->picks[place] << GAME_TREE_CHOSEN));
    }
}

// the states of the instances that a write of the editor moved put on their rows, in place of those by the identities
static void tree_moved_put(void)
{
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const int carried = row->kind == R2D_GAME_TREE_CARRIED;
        if (carried || (row->kind == R2D_GAME_TREE_INSTANCE))
        {
            const unsigned int bits = (unsigned int)s_moved[row->index] >> (carried ? GAME_TREE_STATES : 0u);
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

// The rows on show listed again. A row under a closed row is not on show
static void tree_seen_listed(void)
{
    // the depth of the closed row that hides the rows after it, and a depth past each row for none
    unsigned int hiding = REDDO2D_NONE;
    s_tree.seen_count = 0u;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        const R2dGameTreeRow *const row = &s_tree.rows[at];
        hiding = (row->depth <= hiding) ? REDDO2D_NONE : hiding;
        if (hiding == REDDO2D_NONE)
        {
            s_tree.seen[s_tree.seen_count] = at;
            s_tree.seen_count += 1u;
            hiding = (row->closed != 0u) ? row->depth : REDDO2D_NONE;
        }
    }
}

// 1 where no name of the last text has another place in this one. The places of the instances then keep their states,
// as a change of a name does not move its line. 0 too where the pool has no cell for the sort
static int tree_names_stay(void)
{
    const size_t count = s_tree.instances;
    unsigned long long *const ids =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(2u * count * sizeof(*ids), g_game_editor_owner) : NULL;
    if (ids == NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ids, .src = s_named_before, .bytes = count * sizeof(*ids));
    // the second half of the cell is the room of the sort
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ids, .bytes = sizeof(*ids), .scratch = ids + count, .count = count,
                     .order = tree_order);
    const GameTreeFolds names = {ids, s_tree.instances};
    int stay = 1;
    for (unsigned int at = 0u; stay && (at < s_tree.instances); at += 1u)
    {
        stay = (s_named[at] == 0ULL) || (s_named[at] == s_named_before[at]) || !tree_fold_held(&names, s_named[at]);
    }
    g_platform_guard->buf_release(ids, g_game_editor_owner);
    return stay;
}

// 1 where each instance of `game` has the object of the instance at its place in the last text. A move of a line gives
// its place to another instance, and an instance with no name has only its object to show that. The call keeps the
// objects of `game` for the next read
static int tree_objects_stay(const Reddo2dGame *game)
{
    int stay = 1;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const char *const name = game->objects[game->placements[at].object].name;
        const unsigned long long object =
            EMBED_CALL(compositor_kept_digest, CompositorDigestCfg, .bytes = name,
                       .count = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES));
        stay = stay && (s_objects[at] == object);
        s_objects[at] = object;
    }
    return stay;
}

// The identity of each row, whether rows stand under it, and its states from the sorted rows `folds` of each state.
// Until here the identity of an instance with no name is its turn among those of its object, from 1. It is 0 for each
// other row.
//
// The answer is 1 where the states come from the places of the instances. With `written`, those are the places that a
// write of the editor gave. Else they are the places of the last text, and they count where its names stay and
// `s_moved_count` has the count of the instances
static int tree_folds_put(const GameTreeFolds *folds, int written)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_named_before, .src = s_named, .bytes = sizeof(s_named));
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const int named = (row->kind == R2D_GAME_TREE_INSTANCE) && (row->id == 0ULL);
        // the row over a row comes before it, and thus it has its identity
        const int alone = (row->over == REDDO2D_NONE) || (row->kind == R2D_GAME_TREE_INSTANCE);
        const unsigned long long over = alone ? 0ULL : s_tree.rows[row->over].id;
        row->id = EMBED_CALL(
            compositor_kept_digest, CompositorDigestCfg, .seed = over + row->kind + (row->id << 8u), .bytes = row->name,
            .count = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->name, .cap = REDDO2D_CHAIN_BYTES));
        if (row->kind == R2D_GAME_TREE_INSTANCE)
        {
            s_named[row->index] = named ? row->id : 0ULL;
        }
        row->parent = (((at + 1u) < s_tree.count) && (s_tree.rows[at + 1u].depth > row->depth)) ? 1u : 0u;
        row->closed = row->parent & tree_fold_held(&folds[GAME_TREE_CLOSED], row->id);
        row->off = tree_fold_held(&folds[GAME_TREE_OFF], row->id);
        row->hidden = tree_fold_held(&folds[GAME_TREE_HIDDEN], row->id);
        row->before = tree_fold_held(&folds[GAME_TREE_BEFORE], row->id);
        row->adopts = tree_fold_held(&folds[GAME_TREE_ADOPTS], row->id);
        row->chosen = tree_fold_held(&folds[GAME_TREE_CHOSEN], row->id);
        row->followed = tree_fold_held(&folds[GAME_TREE_FOLLOWED], row->id);
    }
    const int moved = (s_moved_count != 0u) && (s_moved_count == s_tree.instances) && (written || tree_names_stay());
    if (moved)
    {
        tree_moved_put();
    }
    s_moved_count = 0u;
    tree_seen_listed();
    return moved;
}

// the row `row` as a selection, or the room where the tree has no rows
static GameTreePick tree_pick_of(unsigned int row)
{
    GameTreePick pick = {.row = row, .kind = R2D_GAME_TREE_ROOM};
    if (row < s_tree.count)
    {
        pick.kind = s_tree.rows[row].kind;
        pick.id = s_tree.rows[row].id;
    }
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        const unsigned int alike = (s_tree.rows[at].kind == pick.kind) ? 1u : 0u;
        pick.count += alike;
        pick.place += (at < row) ? alike : 0u;
    }
    return pick;
}

// The row of the selection `before` among the rows of this read. It keeps its place among the rows of its kind where
// their count stays. Else it is the first row with its identity, and the room where no row has it
static unsigned int tree_pick_found(const GameTreePick *before)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        count += (s_tree.rows[at].kind == before->kind) ? 1u : 0u;
    }
    const int kept = count == before->count;
    unsigned int left = kept ? before->place : 0u;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        const R2dGameTreeRow *const row = &s_tree.rows[at];
        const int alike = kept ? (row->kind == before->kind) : (row->id == before->id);
        if (alike && (left == 0u))
        {
            return at;
        }
        left -= alike ? 1u : 0u;
    }
    return 0u;
}

// The row of the instance `index`, or with `kind` of R2D_GAME_TREE_CARRIED that of its light. It is the row of the
// instance where it has no light
static unsigned int tree_row_of(unsigned int kind, unsigned int index)
{
    const unsigned int row = s_tree.placed[index];
    const int carries = (kind == R2D_GAME_TREE_CARRIED) && ((row + 1u) < s_tree.count) &&
                        (s_tree.rows[row + 1u].kind == R2D_GAME_TREE_CARRIED);
    return carries ? (row + 1u) : row;
}

// The selected instances after the active row has its new place. Where `several` is 1, each one that the read kept
// stays. Else the active row is the selection alone, as its place and not its name keeps it
static void tree_chosen_kept(int several)
{
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        s_tree.rows[at].chosen = several ? s_tree.rows[at].chosen : 0u;
    }
    if ((s_tree.count != 0u) && (s_tree.pick.kind == R2D_GAME_TREE_INSTANCE))
    {
        s_tree.rows[s_tree.pick.row].chosen = 1u;
    }
}

// `row` put after the last row, with the name `name`
static void tree_added(R2dGameTreeRow row, const char *name)
{
    R2dGameTreeRow *const put = &s_tree.rows[s_tree.count];
    *put = row;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = put->name, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    s_tree.count += 1u;
}

// 1 where an object of `game` carries the light at `light`, else 0
static int tree_carried(const Reddo2dGame *game, unsigned int light)
{
    unsigned int object = 0u;
    while ((object < game->count.objects) && (game->objects[object].lamp != light))
    {
        object += 1u;
    }
    return object < game->count.objects;
}

// The children of each instance of `game` put into `links`, in the order of their lines. The first numbers have the
// first child of each instance, at the place of the instance. As many numbers after them have its next sibling. The
// answer is the first instance with no parent, and its siblings are the others with none
static unsigned int tree_linked(const Reddo2dGame *game, unsigned int *links)
{
    const unsigned int count = game->count.placements;
    unsigned int *const next = links + count;
    // each byte of REDDO2D_NONE is 0xff
    EMBED_CALL(memor.set, MemoriaCfg, .dst = links, .val = 0xff, .bytes = 2u * (size_t)count * sizeof(*links));
    unsigned int first = REDDO2D_NONE;
    // the last instance goes first, and thus each one stands before its later siblings
    for (unsigned int left = count; left > 0u; left -= 1u)
    {
        const unsigned int at = left - 1u;
        const unsigned int up = game->placements[at].parent;
        unsigned int *const head = (up == REDDO2D_NONE) ? &first : &links[up];
        next[at] = *head;
        *head = at;
    }
    return first;
}

// The row of the instance `at` of `game` put after the last row, then that of the light which its object carries. An
// instance with no name shows the name of its object, and `turns` counts such instances of each object
static void tree_instance_added(const Reddo2dGame *game, unsigned int at, unsigned int *turns)
{
    const Reddo2dPlacement *const placement = &game->placements[at];
    const Reddo2dObject *const object = &game->objects[placement->object];
    const int named = placement->name[0] != '\0';
    turns[placement->object] += named ? 0u : 1u;
    const unsigned int turn = named ? 0u : turns[placement->object];
    const unsigned int over = (placement->parent == REDDO2D_NONE) ? 0u : s_tree.placed[placement->parent];
    const unsigned int row = s_tree.count;
    s_tree.placed[at] = row;
    const unsigned int depth = s_tree.rows[over].depth + 1u;
    tree_added((R2dGameTreeRow){.kind = R2D_GAME_TREE_INSTANCE,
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
            (R2dGameTreeRow){
                .kind = R2D_GAME_TREE_CARRIED, .index = at, .line = light->line, .over = row, .depth = depth + 1u},
            light->name);
    }
}

// The rows of the instances of `game`, each one before its children and those before its next sibling. The numbers at
// `links` have room for two of each instance, then for one of each object, all 0. The walk goes from a last sibling up
// to its parent, and it needs no other memory
static void tree_instances_filled(const Reddo2dGame *game, unsigned int *links)
{
    const unsigned int count = game->count.placements;
    unsigned int *const turns = links + (2u * (size_t)count);
    const unsigned int *const next = links + count;
    unsigned int at = tree_linked(game, links);
    s_tree.instances = count;
    while (at != REDDO2D_NONE)
    {
        tree_instance_added(game, at, turns);
        unsigned int after = links[at];
        for (unsigned int up = at; (after == REDDO2D_NONE) && (up != REDDO2D_NONE); up = game->placements[up].parent)
        {
            after = next[up];
        }
        at = after;
    }
}

// The rows of `play` for its room `room`. The room takes the name of its map. Where the game has no map, it takes the
// name in the statement `game`. `links` is as tree_instances_filled takes it
static void tree_filled(const Reddo2dPlay *play, unsigned int room, unsigned int *links)
{
    const Reddo2dGame *const game = &play->game;
    const int mapped = room < game->count.maps;
    tree_added((R2dGameTreeRow){.kind = R2D_GAME_TREE_ROOM,
                                .over = REDDO2D_NONE,
                                .line = mapped ? game->maps[room].line : game->head[REDDO2D_HEAD_GAME].line},
               mapped ? game->maps[room].name : game->name);
    for (unsigned int at = 0u; mapped && (at < play->maps[room].layers_count); at += 1u)
    {
        tree_added((R2dGameTreeRow){.kind = R2D_GAME_TREE_LAYER, .index = at, .depth = 1u},
                   play->maps[room].layers[at].name);
    }
    for (unsigned int at = 0u; at < game->count.lights; at += 1u)
    {
        if (!tree_carried(game, at))
        {
            tree_added(
                (R2dGameTreeRow){.kind = R2D_GAME_TREE_LIGHT, .index = at, .line = game->lights[at].line, .depth = 1u},
                game->lights[at].name);
        }
    }
    tree_instances_filled(game, links);
}

// the bytes of a cell with room for `room` rows, their places and their bytes for the draw
static size_t tree_bytes(size_t room)
{
    return room * (sizeof(*s_tree.rows) + sizeof(*s_tree.seen) + sizeof(*s_tree.placed) + sizeof(*s_tree.hides));
}

// `cell` made the cell of the tree, with room for `room` rows. The places of the rows on show come after the last row
static void tree_cell_put(void *cell, size_t room)
{
    s_tree.rows = cell;
    s_tree.room = room;
    // Explicit cast reads the end of the cell, after the last row, as the places of the rows on show
    s_tree.seen = (unsigned int *)(void *)(s_tree.rows + room);
    s_tree.placed = s_tree.seen + room;
    // and the end of the places of the instances as the bytes for the draw
    s_tree.hides = (unsigned char *)(void *)(s_tree.placed + room);
}

// The cell of the tree copied into `cell` and given back. The tree then reads `cell`
static void tree_cell_moved(void *cell)
{
    R2dGameTreeRow *const before = s_tree.rows;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cell, .src = before, .bytes = tree_bytes(s_tree.room));
    g_platform_guard->buf_release(before, g_game_editor_owner);
    tree_cell_put(cell, s_tree.room);
}

void r2d_game_tree_lifted(const R2dGameTreeCfg *args)
{
    (void)args;
    void *const cell = ((s_tree.rows != NULL) && (s_tree.lifted == 0u))
                           ? g_platform_guard->temporary_buf_alloc(tree_bytes(s_tree.room), g_game_editor_owner)
                           : NULL;
    if (cell != NULL)
    {
        tree_cell_moved(cell);
        s_tree.lifted = 1u;
    }
}

void r2d_game_tree_placed(const R2dGameTreeCfg *args)
{
    if (s_tree.lifted == 0u)
    {
        return;
    }
    // The rows last until the next read of the tree, past this call: the persistent tier
    void *const cell = g_platform_guard->persistent_buf_alloc(tree_bytes(s_tree.room), g_game_editor_owner);
    if (cell == NULL)
    {
        r2d_game_tree_cleared(args);
        return;
    }
    tree_cell_moved(cell);
    s_tree.lifted = 0u;
}

void r2d_game_tree_read(const R2dGameTreeCfg *args)
{
    const Reddo2dPlay *const play = args->play_read;
    const int written = s_moved_count != 0u;
    if (!written)
    {
        tree_states_moved(NULL, s_tree.instances);
    }
    const unsigned int active = (s_tree.count != 0u) ? s_tree.rows[s_tree.pick.row].index : 0u;
    GameTreeFolds folds[GAME_TREE_STATES];
    for (unsigned int state = 0u; state < GAME_TREE_STATES; state += 1u)
    {
        folds[state] = tree_folds_taken(state);
    }
    const GameTree before = s_tree;
    r2d_game_tree_cleared(args);
    s_tree.isolating = before.isolating;
    s_tree.opened = before.opened;
    // the tables of a game come from a text of REDDO2D_FILE_BYTES at most, and their counts are far inside a size
    s_tree.layers = (args->room < play->game.count.maps) ? play->maps[args->room].layers_count : 0u;
    s_tree.lights = play->game.count.lights;
    const size_t count =
        1u + (size_t)s_tree.layers + s_tree.lights + ((size_t)play->game.count.placements * GAME_TREE_INSTANCE_ROWS);
    // The rows last until the next read of the tree, past this call: the persistent tier
    void *const cell = g_platform_guard->persistent_buf_alloc(tree_bytes(count), g_game_editor_owner);
    // a game with no instance and no object still takes one number, as a cell of no byte is no cell
    const size_t numbers =
        ((2u * (size_t)play->game.count.placements) + play->game.count.objects + 1u) * sizeof(unsigned int);
    unsigned int *const links =
        (cell != NULL) ? g_platform_guard->temporary_buf_alloc(numbers, g_game_editor_owner) : NULL;
    if (links != NULL)
    {
        tree_cell_put(cell, count);
        s_tree.shows = 1u;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = links, .val = 0, .bytes = numbers);
        tree_filled(play, args->room, links);
        g_platform_guard->buf_release(links, g_game_editor_owner);
        // The places of a write give each selected instance, whatever its name is now. The editor makes the active one
        // of them active after this read
        const int objects_stay = tree_objects_stay(&play->game);
        s_moved_count = (written || objects_stay) ? s_moved_count : 0u;
        const int moved = tree_folds_put(folds, written);
        // an edit of a parent gives its row another place, and the place of its line stays
        const int lined = moved && !written &&
                          ((before.pick.kind == R2D_GAME_TREE_INSTANCE) || (before.pick.kind == R2D_GAME_TREE_CARRIED));
        s_tree.pick = tree_pick_of(lined ? tree_row_of(before.pick.kind, active) : tree_pick_found(&before.pick));
        if (!moved)
        {
            tree_chosen_kept(folds[GAME_TREE_CHOSEN].count > 1u);
        }
    }
    else if (cell != NULL)
    {
        g_platform_guard->buf_release(cell, g_game_editor_owner);
    }
    // the last cell goes back first
    for (unsigned int left = GAME_TREE_STATES; left > 0u; left -= 1u)
    {
        if (folds[left - 1u].ids != NULL)
        {
            g_platform_guard->buf_release(folds[left - 1u].ids, g_game_editor_owner);
        }
    }
}

void r2d_game_tree_hidden(const R2dGameTreeCfg *args)
{
    (void)args;
    s_tree.shows = 0u;
}

void r2d_game_tree_cleared(const R2dGameTreeCfg *args)
{
    (void)args;
    if (s_tree.rows != NULL)
    {
        g_platform_guard->buf_release(s_tree.rows, g_game_editor_owner);
    }
    s_tree = (GameTree){.rows = NULL};
}

unsigned int r2d_game_tree_seen(const R2dGameTreeCfg *args)
{
    (void)args;
    return (s_tree.shows != 0u) ? s_tree.seen_count : 0u;
}

// 1 where a row under the row `row` has the other state `state`, else 0
static unsigned int tree_mixed(unsigned int row, unsigned int state)
{
    const unsigned int depth = s_tree.rows[row].depth;
    const unsigned int own = tree_stated(&s_tree.rows[row], state);
    unsigned int at = row + 1u;
    while ((at < s_tree.count) && (s_tree.rows[at].depth > depth) && (tree_stated(&s_tree.rows[at], state) == own))
    {
        at += 1u;
    }
    return ((at < s_tree.count) && (s_tree.rows[at].depth > depth)) ? 1u : 0u;
}

int r2d_game_tree_row(const R2dGameTreeCfg *args)
{
    if (args->at >= r2d_game_tree_seen(args))
    {
        return 0;
    }
    const unsigned int row = s_tree.seen[args->at];
    *args->row_out = s_tree.rows[row];
    args->row_out->lit = (row == s_tree.pick.row) ? 1u : 0u;
    args->row_out->mixed = tree_mixed(row, GAME_TREE_OFF);
    args->row_out->hidden_mixed = tree_mixed(row, GAME_TREE_HIDDEN);
    const unsigned int kind = s_tree.rows[row].kind;
    const int placed = (kind == R2D_GAME_TREE_INSTANCE) || (kind == R2D_GAME_TREE_CARRIED);
    args->row_out->dim = (placed && !game_nested_active(&(GameNestedCfg){.index = s_tree.rows[row].index})) ? 1u : 0u;
    return 1;
}

void r2d_game_tree_turned(const R2dGameTreeCfg *args)
{
    if (args->at >= r2d_game_tree_seen(args))
    {
        return;
    }
    const unsigned int turned = s_tree.seen[args->at];
    const unsigned int depth = s_tree.rows[turned].depth;
    const unsigned int closed = s_tree.rows[turned].parent & ((s_tree.rows[turned].closed == 0u) ? 1u : 0u);
    s_tree.rows[turned].closed = closed;
    for (unsigned int at = turned + 1u; args->every && (at < s_tree.count) && (s_tree.rows[at].depth > depth); at += 1u)
    {
        s_tree.rows[at].closed = s_tree.rows[at].parent & closed;
    }
    tree_seen_listed();
}

// The row that `args` names: the selection for a place of REDDO2D_NONE, or the row at that place of those on show. The
// count of the rows where it names none
static unsigned int tree_named(const R2dGameTreeCfg *args)
{
    const unsigned int seen = r2d_game_tree_seen(args);
    if ((seen == 0u) || ((args->at >= seen) && (args->at != REDDO2D_NONE)))
    {
        return s_tree.count;
    }
    return (args->at == REDDO2D_NONE) ? s_tree.pick.row : s_tree.seen[args->at];
}

// 1 where the row `at` is one of those that a change goes to, or is below one of them where `every` is 1. `named` is 1
// for one of those rows. `top` is the depth of the last one of them, or REDDO2D_NONE, and the walk begins with that
static int tree_reached(unsigned int at, int named, int every, unsigned int *top)
{
    const unsigned int depth = s_tree.rows[at].depth;
    *top = (depth <= *top) ? REDDO2D_NONE : *top;
    const int below = every && (*top != REDDO2D_NONE);
    *top = (named && (*top == REDDO2D_NONE)) ? depth : *top;
    return named || below;
}

// The row that `args` names turns its state `state`, and with `every` each row below it takes the new state. Where
// `args` names the selection, each selected row takes that state too
static void tree_state_turned(const R2dGameTreeCfg *args, unsigned int state)
{
    const unsigned int first = tree_named(args);
    if (first >= s_tree.count)
    {
        return;
    }
    const unsigned int on = (tree_stated(&s_tree.rows[first], state) == 0u) ? 1u : 0u;
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const int named = (at == first) || ((args->at == REDDO2D_NONE) && (row->chosen != 0u));
        if (tree_reached(at, named, args->every, &top))
        {
            row->off = (state == GAME_TREE_OFF) ? on : row->off;
            row->hidden = (state == GAME_TREE_HIDDEN) ? on : row->hidden;
        }
    }
}

void r2d_game_tree_handed(const R2dGameTreeCfg *args)
{
    tree_state_turned(args, GAME_TREE_OFF);
}

void r2d_game_tree_eyed(const R2dGameTreeCfg *args)
{
    tree_state_turned(args, GAME_TREE_HIDDEN);
}

int r2d_game_tree_isolated(const R2dGameTreeCfg *args)
{
    (void)args;
    const int begins = s_tree.isolating == 0u;
    if ((s_tree.count == 0u) || (begins && (s_tree.pick.row == 0u)))
    {
        return 0;
    }
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const int named = (at == s_tree.pick.row) || (row->chosen != 0u);
        const unsigned int outside = tree_reached(at, named, 1, &top) ? 0u : 1u;
        const unsigned int before = begins ? row->hidden : 0u;
        row->hidden = begins ? outside : row->before;
        row->before = before;
    }
    s_tree.isolating = begins ? 1u : 0u;
    return 1;
}

void r2d_game_tree_opened(const R2dGameTreeCfg *args)
{
    (void)args;
    s_tree.opened = (s_tree.opened == 0u) ? 1u : 0u;
}

void r2d_game_tree_eyes(const R2dGameTreeCfg *args)
{
    R2dGameTreeEyes eyes = {.isolating = s_tree.isolating, .opened = s_tree.opened};
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        eyes.hidden += s_tree.rows[at].hidden;
    }
    *args->eyes_out = eyes;
}

unsigned int r2d_game_tree_states(const R2dGameTreeCfg *args)
{
    (void)args;
    return s_tree.count;
}

int r2d_game_tree_state(const R2dGameTreeCfg *args)
{
    if (args->at >= s_tree.count)
    {
        return 0;
    }
    const R2dGameTreeRow *const row = &s_tree.rows[args->at];
    const unsigned int hidden = (s_tree.isolating != 0u) ? row->before : row->hidden;
    *args->state_out = (R2dGameTreeState){.id = row->id,
                                          .bits = ((row->closed != 0u) ? R2D_GAME_TREE_STATE_CLOSED : 0u) |
                                                  ((row->off != 0u) ? R2D_GAME_TREE_STATE_OFF : 0u) |
                                                  ((hidden != 0u) ? R2D_GAME_TREE_STATE_HIDDEN : 0u) |
                                                  ((row->adopts != 0u) ? R2D_GAME_TREE_STATE_ADOPTS : 0u)};
    return 1;
}

// the order of the states by their identities
static int tree_state_order(const void *left, const void *right)
{
    // Explicit casts read the elements of the sort as the states that they are
    const unsigned long long one = ((const R2dGameTreeState *)left)->id;
    const unsigned long long other = ((const R2dGameTreeState *)right)->id;
    return (one > other) ? 1 : ((one < other) ? -1 : 0);
}

// the bits of the identity `id` among the `count` sorted `states`, 0 where none has it
static unsigned int tree_state_bits(const R2dGameTreeState *states, unsigned int count, unsigned long long id)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = states[middle].id < id;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return ((low < count) && (states[low].id == id)) ? states[low].bits : 0u;
}

void r2d_game_tree_stated(const R2dGameTreeCfg *args)
{
    if (statement_sorted(args->states, args->count, sizeof(R2dGameTreeState), tree_state_order, g_game_editor_owner) ==
        REDDO2D_NONE)
    {
        return;
    }
    s_tree.isolating = 0u;
    // a text can name more than one default parent, and only the first of them counts
    unsigned int adopts = 1u;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const unsigned int bits = tree_state_bits(args->states, args->count, row->id);
        row->closed = ((row->parent != 0u) && ((bits & R2D_GAME_TREE_STATE_CLOSED) != 0u)) ? 1u : 0u;
        row->off = ((bits & R2D_GAME_TREE_STATE_OFF) != 0u) ? 1u : 0u;
        row->hidden = ((bits & R2D_GAME_TREE_STATE_HIDDEN) != 0u) ? 1u : 0u;
        row->adopts =
            ((row->kind == R2D_GAME_TREE_INSTANCE) && ((bits & R2D_GAME_TREE_STATE_ADOPTS) != 0u)) ? adopts : 0u;
        adopts -= row->adopts;
        row->before = 0u;
    }
    tree_seen_listed();
}

int r2d_game_tree_hides(const R2dGameTreeCfg *args)
{
    if ((s_tree.count == 0u) || (s_tree.opened != 0u))
    {
        return 0;
    }
    // the layers, then the lights, then the placements, each with a row of the cell at least
    unsigned char *const lights = s_tree.hides + s_tree.layers;
    unsigned char *const placements = lights + s_tree.lights;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_tree.hides, .val = 0, .bytes = s_tree.room);
    unsigned int count[R2D_GAME_TREE_CARRIED + 1u] = {0u};
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        const R2dGameTreeRow *const row = &s_tree.rows[at];
        if ((row->hidden == 0u) || (row->kind == R2D_GAME_TREE_ROOM))
        {
            continue;
        }
        const int carried = row->kind == R2D_GAME_TREE_CARRIED;
        unsigned char *const table = (row->kind == R2D_GAME_TREE_LAYER)
                                         ? s_tree.hides
                                         : ((row->kind == R2D_GAME_TREE_LIGHT) ? lights : placements);
        // a bit of REDDO2D_HIDES_* is a byte
        table[row->index] |= (unsigned char)(carried ? REDDO2D_HIDES_LIGHT : REDDO2D_HIDES_SPRITE);
        count[row->kind] += 1u;
    }
    const unsigned int instances = count[R2D_GAME_TREE_INSTANCE] + count[R2D_GAME_TREE_CARRIED];
    args->hidden_out->layers = (count[R2D_GAME_TREE_LAYER] != 0u) ? s_tree.hides : NULL;
    args->hidden_out->lights = (count[R2D_GAME_TREE_LIGHT] != 0u) ? lights : NULL;
    args->hidden_out->placements = (instances != 0u) ? placements : NULL;
    return (count[R2D_GAME_TREE_LAYER] + count[R2D_GAME_TREE_LIGHT] + instances) != 0u;
}

// the row of the instance `index`, or NULL for none
static const R2dGameTreeRow *tree_instance(unsigned int index)
{
    return (index < s_tree.instances) ? &s_tree.rows[s_tree.placed[index]] : NULL;
}

int r2d_game_tree_barred(const R2dGameTreeCfg *args)
{
    const R2dGameTreeRow *const row = tree_instance(args->index);
    return (row != NULL) && (row->off != 0u);
}

int r2d_game_tree_unseen(const R2dGameTreeCfg *args)
{
    const R2dGameTreeRow *const row = (s_tree.opened == 0u) ? tree_instance(args->index) : NULL;
    return (row != NULL) && (row->hidden != 0u);
}

void r2d_game_tree_adopted(const R2dGameTreeCfg *args)
{
    for (unsigned int at = 0u; at < s_tree.instances; at += 1u)
    {
        s_tree.rows[s_tree.placed[at]].adopts = (at == args->index) ? 1u : 0u;
    }
}

unsigned int r2d_game_tree_adopter(const R2dGameTreeCfg *args)
{
    (void)args;
    unsigned int at = 0u;
    while ((at < s_tree.instances) && (s_tree.rows[s_tree.placed[at]].adopts == 0u))
    {
        at += 1u;
    }
    return (at < s_tree.instances) ? at : REDDO2D_NONE;
}

void r2d_game_tree_chosen(const R2dGameTreeCfg *args)
{
    unsigned int row = 0u;
    while ((row < s_tree.count) && ((s_tree.rows[row].kind != args->kind) || (s_tree.rows[row].index != args->index)))
    {
        row += 1u;
    }
    // the room is the first row
    s_tree.pick = tree_pick_of((row < s_tree.count) ? row : 0u);
    tree_chosen_kept(0);
    game_tree_revealed();
}

void game_tree_revealed(void)
{
    unsigned int over = (s_tree.count != 0u) ? s_tree.rows[s_tree.pick.row].over : REDDO2D_NONE;
    while (over != REDDO2D_NONE)
    {
        s_tree.rows[over].closed = 0u;
        over = s_tree.rows[over].over;
    }
    tree_seen_listed();
}

void r2d_game_tree_picked(const R2dGameTreeCfg *args)
{
    *args->row_out = (s_tree.count != 0u) ? s_tree.rows[s_tree.pick.row] : (R2dGameTreeRow){.kind = R2D_GAME_TREE_ROOM};
}

R2dGameTreeRow *game_tree_at(unsigned int row)
{
    return (row < s_tree.count) ? &s_tree.rows[row] : NULL;
}

unsigned int game_tree_shown(unsigned int at)
{
    return (at < r2d_game_tree_seen(&(R2dGameTreeCfg){.at = at})) ? s_tree.seen[at] : REDDO2D_NONE;
}

unsigned int game_tree_active(void)
{
    return s_tree.pick.row;
}

void game_tree_activated(unsigned int row)
{
    s_tree.pick = tree_pick_of(row);
}

void game_tree_followed(const unsigned char *marks)
{
    for (unsigned int at = 0u; at < s_tree.instances; at += 1u)
    {
        s_tree.rows[s_tree.placed[at]].followed = (marks[at] != 0u) ? 1u : 0u;
    }
}

int game_tree_follows(unsigned int index)
{
    const R2dGameTreeRow *const row = tree_instance(index);
    return (row != NULL) && (row->followed != 0u);
}
