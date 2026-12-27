// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part_rows.c: the rows of the tree as the view shows and changes them
#include "game_part.h"

// The row that `args` names: the selection for a place of REDDO2D_NONE, or the row at that place of those on show. The
// count of the rows where it names none
static unsigned int tree_named(const GamePart *part, const R2dGameTreeCfg *args);
// The row that `args` names turns its state `state`, and with `every` each row below it takes the new state. Where
// `args` names the selection, each selected row takes that state too
static void tree_state_turned(const GamePart *part, const R2dGameTreeCfg *args, unsigned int state);

void game_part_tree_moved(const GamePart *part, const R2dGameTreeCfg *args)
{
    game_tree_states_moved(part, args->places, args->count);
    for (unsigned int place = 0u; (args->picks != EMBED_NULL) && (place < args->count); place += 1u)
    {
        const unsigned int bits = (unsigned int)part->owns->moved[place] & ~(1u << GAME_TREE_CHOSEN);
        // the bits are those of a short
        part->owns->moved[place] = (unsigned short)(bits | ((unsigned int)args->picks[place] << GAME_TREE_CHOSEN));
    }
}

void game_part_tree_lifted(const GamePart *part, const R2dGameTreeCfg *args)
{
    (void)args;
    void *const cell =
        ((part->owns->tree->rows != EMBED_NULL) && (part->owns->tree->lifted == 0u))
            ? g_platform_guard->temporary_buf_alloc(game_tree_bytes(part, part->owns->tree->room), g_game_editor_owner)
            : EMBED_NULL;
    if (cell != EMBED_NULL)
    {
        game_tree_cell_moved(part, cell);
        part->owns->tree->lifted = 1u;
    }
}

void game_part_tree_placed(const GamePart *part, const R2dGameTreeCfg *args)
{
    if (part->owns->tree->lifted == 0u)
    {
        return;
    }
    // The rows last until the next read of the tree, past this call: the persistent tier
    void *const cell =
        g_platform_guard->persistent_buf_alloc(game_tree_bytes(part, part->owns->tree->room), g_game_editor_owner);
    if (cell == EMBED_NULL)
    {
        game_part_tree_cleared(part, args);
        return;
    }
    game_tree_cell_moved(part, cell);
    part->owns->tree->lifted = 0u;
}

void game_part_tree_read(const GamePart *part, const R2dGameTreeCfg *args)
{
    const Reddo2dPlay *const play = args->play_read;
    const int written = (*part->owns->moved_count) != 0u;
    if (!written)
    {
        game_tree_states_moved(part, EMBED_NULL, part->owns->tree->instances);
    }
    const unsigned int active =
        (part->owns->tree->count != 0u) ? part->owns->tree->rows[part->owns->tree->pick.row].index : 0u;
    GameTreeFolds folds[GAME_TREE_STATES];
    for (unsigned int state = 0u; state < GAME_TREE_STATES; state += 1u)
    {
        folds[state] = game_tree_folds_taken(part->owns->tree->rows, part->owns->tree->count, state);
    }
    const GameTree before = (*part->owns->tree);
    game_part_tree_cleared(part, args);
    part->owns->tree->isolating = before.isolating;
    part->owns->tree->opened = before.opened;
    // the tables of a game come from a text of REDDO2D_FILE_BYTES at most, and their counts are far inside a size
    part->owns->tree->layers = (args->room < play->game.count.maps) ? play->maps[args->room].layers_count : 0u;
    part->owns->tree->lights = play->game.count.lights;
    const embed_word count = 1u + (embed_word)part->owns->tree->layers + part->owns->tree->lights +
                             ((embed_word)play->game.count.placements * GAME_TREE_INSTANCE_ROWS);
    // The rows last until the next read of the tree, past this call: the persistent tier
    void *const cell = g_platform_guard->persistent_buf_alloc(game_tree_bytes(part, count), g_game_editor_owner);
    // a game with no instance and no object still takes one number, as a cell of no byte is no cell
    const embed_word numbers =
        ((2u * (embed_word)play->game.count.placements) + play->game.count.objects + 1u) * EMBED_SIZEOF(unsigned int);
    unsigned int *const links =
        (cell != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(numbers, g_game_editor_owner) : EMBED_NULL;
    if (links != EMBED_NULL)
    {
        game_tree_cell_put(part, cell, count);
        part->owns->tree->shows = 1u;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = links, .val = 0, .bytes = numbers);
        game_tree_filled(part, play, args->room, links);
        g_platform_guard->buf_release(links, g_game_editor_owner);
        // The places of a write give each selected instance, whatever its name is now. The editor makes the active one
        // of them active after this read
        const int objects_stay = game_tree_objects_stay(part, &play->game);
        (*part->owns->moved_count) = (written || objects_stay) ? (*part->owns->moved_count) : 0u;
        const int moved = game_tree_folds_put(part, folds, written);
        // an edit of a parent gives its row another place, and the place of its line stays
        const int lined = moved && !written &&
                          ((before.pick.kind == R2D_GAME_TREE_INSTANCE) || (before.pick.kind == R2D_GAME_TREE_CARRIED));
        const unsigned int found =
            lined ? game_tree_row_of(part->owns->tree->rows, part->owns->tree->count, part->owns->tree->placed[active],
                                     before.pick.kind)
                  : game_tree_pick_found(part->owns->tree->rows, part->owns->tree->count, &before.pick);
        part->owns->tree->pick = game_tree_pick_of(part->owns->tree->rows, part->owns->tree->count, found);
        if (!moved)
        {
            game_tree_chosen_kept(part, folds[GAME_TREE_CHOSEN].count > 1u);
        }
    }
    else if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, g_game_editor_owner);
    }
    // the last cell goes back first
    for (unsigned int left = GAME_TREE_STATES; left > 0u; left -= 1u)
    {
        if (folds[left - 1u].ids != EMBED_NULL)
        {
            g_platform_guard->buf_release(folds[left - 1u].ids, g_game_editor_owner);
        }
    }
}

void game_part_tree_hidden(const GamePart *part, const R2dGameTreeCfg *args)
{
    (void)args;
    part->owns->tree->shows = 0u;
}

void game_part_tree_cleared(const GamePart *part, const R2dGameTreeCfg *args)
{
    (void)args;
    if (part->owns->tree->rows != EMBED_NULL)
    {
        g_platform_guard->buf_release(part->owns->tree->rows, g_game_editor_owner);
    }
    (*part->owns->tree) = (GameTree){.rows = EMBED_NULL};
}

unsigned int game_part_tree_seen(const GamePart *part, const R2dGameTreeCfg *args)
{
    (void)args;
    return (part->state->tree->shows != 0u) ? part->state->tree->seen_count : 0u;
}

int game_part_tree_row(const GamePart *part, const R2dGameTreeCfg *args)
{
    if (args->at >= game_part_tree_seen(part, args))
    {
        return 0;
    }
    const unsigned int row = part->state->tree->seen[args->at];
    *args->row_out = part->state->tree->rows[row];
    args->row_out->lit = (row == part->state->tree->pick.row) ? 1u : 0u;
    args->row_out->mixed = game_tree_mixed(part->state->tree->rows, part->state->tree->count, row, GAME_TREE_OFF);
    args->row_out->hidden_mixed =
        game_tree_mixed(part->state->tree->rows, part->state->tree->count, row, GAME_TREE_HIDDEN);
    const unsigned int kind = part->state->tree->rows[row].kind;
    const int placed = (kind == R2D_GAME_TREE_INSTANCE) || (kind == R2D_GAME_TREE_CARRIED);
    args->row_out->dim =
        (placed && !game_part_nested_active(part, &(GameNestedCfg){.index = part->state->tree->rows[row].index})) ? 1u
                                                                                                                  : 0u;
    return 1;
}

void game_part_tree_turned(const GamePart *part, const R2dGameTreeCfg *args)
{
    if (args->at >= game_part_tree_seen(part, args))
    {
        return;
    }
    const unsigned int turned = part->owns->tree->seen[args->at];
    const unsigned int depth = part->owns->tree->rows[turned].depth;
    const unsigned int closed =
        part->owns->tree->rows[turned].parent & ((part->owns->tree->rows[turned].closed == 0u) ? 1u : 0u);
    part->owns->tree->rows[turned].closed = closed;
    for (unsigned int at = turned + 1u;
         args->every && (at < part->owns->tree->count) && (part->owns->tree->rows[at].depth > depth); at += 1u)
    {
        part->owns->tree->rows[at].closed = part->owns->tree->rows[at].parent & closed;
    }
    game_tree_seen_listed(part);
}

static unsigned int tree_named(const GamePart *part, const R2dGameTreeCfg *args)
{
    const unsigned int seen = game_part_tree_seen(part, args);
    if ((seen == 0u) || ((args->at >= seen) && (args->at != REDDO2D_NONE)))
    {
        return part->state->tree->count;
    }
    return (args->at == REDDO2D_NONE) ? part->state->tree->pick.row : part->state->tree->seen[args->at];
}

static void tree_state_turned(const GamePart *part, const R2dGameTreeCfg *args, unsigned int state)
{
    const unsigned int first = tree_named(part, args);
    if (first >= part->owns->tree->count)
    {
        return;
    }
    const unsigned int on = (game_tree_stated(&part->owns->tree->rows[first], state) == 0u) ? 1u : 0u;
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; at < part->owns->tree->count; at += 1u)
    {
        R2dGameTreeRow *const row = &part->owns->tree->rows[at];
        const int named = (at == first) || ((args->at == REDDO2D_NONE) && (row->chosen != 0u));
        if (game_tree_reached(row->depth, named, args->every, &top))
        {
            row->off = (state == GAME_TREE_OFF) ? on : row->off;
            row->hidden = (state == GAME_TREE_HIDDEN) ? on : row->hidden;
        }
    }
}

void game_part_tree_handed(const GamePart *part, const R2dGameTreeCfg *args)
{
    tree_state_turned(part, args, GAME_TREE_OFF);
}

void game_part_tree_eyed(const GamePart *part, const R2dGameTreeCfg *args)
{
    tree_state_turned(part, args, GAME_TREE_HIDDEN);
}

int game_part_tree_isolated(const GamePart *part, const R2dGameTreeCfg *args)
{
    (void)args;
    const int begins = part->owns->tree->isolating == 0u;
    if ((part->owns->tree->count == 0u) || (begins && (part->owns->tree->pick.row == 0u)))
    {
        return 0;
    }
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; at < part->owns->tree->count; at += 1u)
    {
        R2dGameTreeRow *const row = &part->owns->tree->rows[at];
        const int named = (at == part->owns->tree->pick.row) || (row->chosen != 0u);
        const unsigned int outside = game_tree_reached(row->depth, named, 1, &top) ? 0u : 1u;
        const unsigned int before = begins ? row->hidden : 0u;
        row->hidden = begins ? outside : row->before;
        row->before = before;
    }
    part->owns->tree->isolating = begins ? 1u : 0u;
    return 1;
}

void game_part_tree_opened(const GamePart *part, const R2dGameTreeCfg *args)
{
    (void)args;
    part->owns->tree->opened = (part->owns->tree->opened == 0u) ? 1u : 0u;
}

void game_part_tree_eyes(const GamePart *part, const R2dGameTreeCfg *args)
{
    R2dGameTreeEyes eyes = {.isolating = part->state->tree->isolating, .opened = part->state->tree->opened};
    for (unsigned int at = 0u; at < part->state->tree->count; at += 1u)
    {
        eyes.hidden += part->state->tree->rows[at].hidden;
    }
    *args->eyes_out = eyes;
}

unsigned int game_part_tree_states(const GamePart *part, const R2dGameTreeCfg *args)
{
    (void)args;
    return part->state->tree->count;
}

int game_part_tree_state(const GamePart *part, const R2dGameTreeCfg *args)
{
    if (args->at >= part->owns->tree->count)
    {
        return 0;
    }
    const R2dGameTreeRow *const row = &part->owns->tree->rows[args->at];
    const unsigned int hidden = (part->owns->tree->isolating != 0u) ? row->before : row->hidden;
    *args->state_out = (R2dGameTreeState){.id = row->id,
                                          .bits = ((row->closed != 0u) ? R2D_GAME_TREE_STATE_CLOSED : 0u) |
                                                  ((row->off != 0u) ? R2D_GAME_TREE_STATE_OFF : 0u) |
                                                  ((hidden != 0u) ? R2D_GAME_TREE_STATE_HIDDEN : 0u) |
                                                  ((row->adopts != 0u) ? R2D_GAME_TREE_STATE_ADOPTS : 0u)};
    return 1;
}

void game_part_tree_stated(const GamePart *part, const R2dGameTreeCfg *args)
{
    if (statement_sorted(args->states, args->count, EMBED_SIZEOF(R2dGameTreeState), game_tree_state_order,
                         g_game_editor_owner) == REDDO2D_NONE)
    {
        return;
    }
    part->owns->tree->isolating = 0u;
    // a text can name more than one default parent, and only the first of them counts
    unsigned int adopts = 1u;
    for (unsigned int at = 0u; at < part->owns->tree->count; at += 1u)
    {
        R2dGameTreeRow *const row = &part->owns->tree->rows[at];
        const unsigned int bits = game_tree_state_bits(args->states, args->count, row->id);
        row->closed = ((row->parent != 0u) && ((bits & R2D_GAME_TREE_STATE_CLOSED) != 0u)) ? 1u : 0u;
        row->off = ((bits & R2D_GAME_TREE_STATE_OFF) != 0u) ? 1u : 0u;
        row->hidden = ((bits & R2D_GAME_TREE_STATE_HIDDEN) != 0u) ? 1u : 0u;
        row->adopts =
            ((row->kind == R2D_GAME_TREE_INSTANCE) && ((bits & R2D_GAME_TREE_STATE_ADOPTS) != 0u)) ? adopts : 0u;
        adopts -= row->adopts;
        row->before = 0u;
    }
    game_tree_seen_listed(part);
}

int game_part_tree_hides(const GamePart *part, const R2dGameTreeCfg *args)
{
    if ((part->owns->tree->count == 0u) || (part->owns->tree->opened != 0u))
    {
        return 0;
    }
    // the layers, then the lights, then the placements, each with a row of the cell at least
    unsigned char *const lights = part->owns->tree->hides + part->owns->tree->layers;
    unsigned char *const placements = lights + part->owns->tree->lights;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = part->owns->tree->hides, .val = 0, .bytes = part->owns->tree->room);
    unsigned int count[R2D_GAME_TREE_CARRIED + 1u] = {0u};
    for (unsigned int at = 0u; at < part->owns->tree->count; at += 1u)
    {
        const R2dGameTreeRow *const row = &part->owns->tree->rows[at];
        if ((row->hidden == 0u) || (row->kind == R2D_GAME_TREE_ROOM))
        {
            continue;
        }
        const int carried = row->kind == R2D_GAME_TREE_CARRIED;
        unsigned char *const table = (row->kind == R2D_GAME_TREE_LAYER)
                                         ? part->owns->tree->hides
                                         : ((row->kind == R2D_GAME_TREE_LIGHT) ? lights : placements);
        // a bit of REDDO2D_HIDES_* is a byte
        table[row->index] |= (unsigned char)(carried ? REDDO2D_HIDES_LIGHT : REDDO2D_HIDES_SPRITE);
        count[row->kind] += 1u;
    }
    const unsigned int instances = count[R2D_GAME_TREE_INSTANCE] + count[R2D_GAME_TREE_CARRIED];
    args->hidden_out->layers = (count[R2D_GAME_TREE_LAYER] != 0u) ? part->owns->tree->hides : EMBED_NULL;
    args->hidden_out->lights = (count[R2D_GAME_TREE_LIGHT] != 0u) ? lights : EMBED_NULL;
    args->hidden_out->placements = (instances != 0u) ? placements : EMBED_NULL;
    return (count[R2D_GAME_TREE_LAYER] + count[R2D_GAME_TREE_LIGHT] + instances) != 0u;
}

int game_part_tree_barred(const GamePart *part, const R2dGameTreeCfg *args)
{
    const R2dGameTreeRow *const row = game_tree_instance(part, args->index);
    return (row != EMBED_NULL) && (row->off != 0u);
}

int game_part_tree_unseen(const GamePart *part, const R2dGameTreeCfg *args)
{
    const R2dGameTreeRow *const row =
        (part->state->tree->opened == 0u) ? game_tree_instance(part, args->index) : EMBED_NULL;
    return (row != EMBED_NULL) && (row->hidden != 0u);
}

void game_part_tree_adopted(const GamePart *part, const R2dGameTreeCfg *args)
{
    for (unsigned int at = 0u; at < part->state->tree->instances; at += 1u)
    {
        part->state->tree->rows[part->state->tree->placed[at]].adopts = (at == args->index) ? 1u : 0u;
    }
}

unsigned int game_part_tree_adopter(const GamePart *part, const R2dGameTreeCfg *args)
{
    (void)args;
    unsigned int at = 0u;
    while ((at < part->state->tree->instances) && (part->state->tree->rows[part->state->tree->placed[at]].adopts == 0u))
    {
        at += 1u;
    }
    return (at < part->state->tree->instances) ? at : REDDO2D_NONE;
}

void game_part_tree_chosen(const GamePart *part, const R2dGameTreeCfg *args)
{
    unsigned int row = 0u;
    while ((row < part->owns->tree->count) &&
           ((part->owns->tree->rows[row].kind != args->kind) || (part->owns->tree->rows[row].index != args->index)))
    {
        row += 1u;
    }
    // the room is the first row
    part->owns->tree->pick =
        game_tree_pick_of(part->owns->tree->rows, part->owns->tree->count, (row < part->owns->tree->count) ? row : 0u);
    game_tree_chosen_kept(part, 0);
    game_tree_revealed(part);
}

void game_part_tree_picked(const GamePart *part, const R2dGameTreeCfg *args)
{
    *args->row_out = (part->state->tree->count != 0u) ? part->state->tree->rows[part->state->tree->pick.row]
                                                      : (R2dGameTreeRow){.kind = R2D_GAME_TREE_ROOM};
}

unsigned int game_tree_shown(const GamePart *part, unsigned int at)
{
    return (at < game_part_tree_seen(part, &(R2dGameTreeCfg){.at = at})) ? part->state->tree->seen[at] : REDDO2D_NONE;
}
