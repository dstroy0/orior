// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part_copy.c: the copies, the new instances, the texts and the kept state
#include "game_part.h"

// the bytes that part the folders of a path
static const char s_separators[] = "/\\";

// The states of the rows stay with their instances, and the tops of `block` are the selection. The new instances stand
// after the `count` ones of the game
static void copy_states_put(const GamePart *part, const GameCopyBlock *block, unsigned int count);
// The states of the rows stay with their instances. The new instance stands after the last one
static void create_moved(const GamePart *part, const GameCreateCfg *args);
// a new parent of the selection, with a new object for it
static int create_parent(const GamePart *part, const GameCreateCfg *args, unsigned int command);
// 1 where the tops for the instance `index` of `game` have one parent, or none of them has one. Else 0
static int game_create_parent_offered(const GamePart *part, const GameCreateParentCfg *args);
// The new parent written into the text of the view `key`, with the name `object` for its object. The place of its
// instance among the instances goes into `index_out`. 1 where the view took the text, as one step of the undo
static int game_create_parent_written(const GamePart *part, const GameCreateParentCfg *args);
// A line of the state that is no row, put back. A line of another word or of other numbers changes nothing
static void state_line_read(const GamePart *part, StatementLine line);

int game_copy_offered(const GamePart *part, const GameCopyCfg *args)
{
    const unsigned int command = game_copy_command(args->name);
    if ((args->game == NULL) || (command == GAME_COPY_COMMANDS))
    {
        return 0;
    }
    const int pastes = (command >= GAME_COPY_PASTE) && (command <= GAME_COPY_CHILD_LOCAL);
    const int picked = args->index < args->game->count.placements;
    return (picked || (command == GAME_COPY_PASTE)) && (!pastes || (part->state->clipboard->count != 0u));
}

static void copy_states_put(const GamePart *part, const GameCopyBlock *block, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        part->owns->copy_places[at] = at;
        part->owns->copy_marks[at] = 0u;
    }
    for (unsigned int line = 0u; line < block->count; line += 1u)
    {
        part->owns->copy_marks[count + line] = (block->lines[line].up == REDDO2D_NONE) ? 1u : 0u;
    }
    game_part_tree_moved(part, &(R2dGameTreeCfg){.places = part->owns->copy_places,
                                                 .picks = part->owns->copy_marks,
                                                 .count = count + block->count});
}

int game_copy_put(const GamePart *part, const GameCopyCfg *args, const GameCopyBlock *block, unsigned int parent,
                  unsigned int keeps)
{
    const unsigned int count = args->game->count.placements;
    if ((block->count == 0u) || (block->count > (REDDO2D_INSTANCES - count)) ||
        !game_copy_objects_found(args->game, block))
    {
        return 0;
    }
    GameCopyEntry entry = {
        .args = args, .block = block, .keeps = keeps, .parent = parent, .frames = game_frames_view(part)};
    // the names, then the text. Each line gets a line end and its changes
    const size_t names = (size_t)block->count * REDDO2D_CHAIN_BYTES;
    entry.room = block->length + ((size_t)block->count * ((size_t)GAME_NEST_LINE_ADDED + 1u)) + 1u;
    if (parent != REDDO2D_NONE)
    {
        // the line of a parent that gets a name goes into the same cell
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = game_copy_measured,
                         .context = &entry);
    }
    char *const cell = g_platform_guard->temporary_buf_alloc(names + entry.room, g_game_editor_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // Explicit cast reads the head of the cell as the names of the lines, which have no alignment
    entry.names = (char (*)[REDDO2D_CHAIN_BYTES])cell;
    entry.put = cell + names;
    const int sent = game_copy_parent_named(&entry) &&
                     EMBED_CALL(game_copy_block_named, GameCopyBlockCfg, .game = args->game, .block = block,
                                .names_out = entry.names, .taken = (entry.named != 0u) ? entry.over : NULL) &&
                     game_copy_sent(&entry);
    g_platform_guard->buf_release(cell, g_game_editor_owner);
    if (!sent)
    {
        return 0;
    }
    copy_states_put(part, block, count);
    *args->kind_out = R2D_GAME_TREE_INSTANCE;
    *args->index_out = count;
    return 1;
}

int game_copy_deleted(const GamePart *part, const GameCopyCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    GameCopyEntry entry = {.args = args, .first = REDDO2D_NONE, .places = part->owns->copy_places};
    game_part_picks_tops(part,
                         &(R2dGamePicksCfg){.index = args->index, .count = count, .tops_out = part->owns->copy_marks});
    unsigned int left = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        const int goes = (part->owns->copy_marks[at] != 0u) ||
                         ((up != REDDO2D_NONE) && (part->owns->copy_places[up] == REDDO2D_NONE));
        entry.first = (goes && (entry.first == REDDO2D_NONE)) ? at : entry.first;
        part->owns->copy_places[at] = goes ? REDDO2D_NONE : left;
        left += goes ? 0u : 1u;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = game_copy_deleted_built,
                     .context = &entry);
    // lines that stand together leave no text between them, and the replace then needs no cell
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if ((entry.room != 0u) && (entry.put == NULL))
    {
        return 0;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){.key = args->key,
                                                         .each = game_copy_deleted_built,
                                                         .context = &entry,
                                                         .replace = &entry.replace,
                                                         .drag = VIEW_DRAG_BEGUN});
    if (entry.put != NULL)
    {
        g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    }
    if (sent)
    {
        game_part_tree_moved(part, &(R2dGameTreeCfg){.places = part->owns->copy_places, .count = left});
        *args->kind_out = R2D_GAME_TREE_ROOM;
        *args->index_out = 0u;
    }
    return sent;
}

int game_create_offered(const GamePart *part, const GameCreateCfg *args)
{
    const unsigned int command = game_create_command(args->name);
    if ((args->game == NULL) || (command == GAME_CREATE_COMMANDS))
    {
        return 0;
    }
    if (command == GAME_CREATE_SPRITE)
    {
        return game_create_sprite(args) != NULL;
    }
    if (command == GAME_CREATE_GLOBAL)
    {
        return game_create_style(args->game) < REDDO2D_STYLES;
    }
    if (command == GAME_CREATE_PARENT)
    {
        return game_create_parent_offered(part, &(GameCreateParentCfg){.game = args->game, .index = args->selected});
    }
    const Reddo2dObject *const object = game_create_object(args);
    if (command == GAME_CREATE_CHILD)
    {
        return object != NULL;
    }
    if ((command < GAME_CREATE_GLOBAL) || (object == NULL))
    {
        return command < GAME_CREATE_GLOBAL;
    }
    const int casts = (object->value[REDDO2D_OBJECT_SHADOW_CASTER] >> REDDO2D_FIXED_SHIFT) != 0;
    if (command == GAME_CREATE_COMPOSITE)
    {
        return casts && (object->value[REDDO2D_OBJECT_COMPOSITE] == 0) &&
               (game_create_composite(args->game) < REDDO2D_COMPOSITE_MOST);
    }
    return (command == GAME_CREATE_LIGHT) ? (object->light[0] == '\0') : !casts;
}

static void create_moved(const GamePart *part, const GameCreateCfg *args)
{
    const unsigned int count = args->game->count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        part->owns->create_places[at] = at;
    }
    game_part_tree_moved(part, &(R2dGameTreeCfg){.places = part->owns->create_places, .count = count + 1u});
}

static int create_parent(const GamePart *part, const GameCreateCfg *args, unsigned int command)
{
    char object[REDDO2D_CHAIN_BYTES];
    const int written = game_create_names(args->game, s_create_commands[command].name, object, NULL) &&
                        game_create_parent_written(part, &(GameCreateParentCfg){.game = args->game,
                                                                                .key = args->key,
                                                                                .object = object,
                                                                                .index = args->selected,
                                                                                .index_out = args->index_out});
    *args->kind_out = written ? R2D_GAME_TREE_INSTANCE : *args->kind_out;
    return written;
}

int game_create_written(const GamePart *part, const GameCreateCfg *args)
{
    if (!game_create_offered(part, args))
    {
        return 0;
    }
    *args->kind_out = R2D_GAME_EDITOR_NONE;
    *args->index_out = 0u;
    const unsigned int command = game_create_command(args->name);
    if (command == GAME_CREATE_PARENT)
    {
        return create_parent(part, args, command);
    }
    GameCreateEntry entry = {
        .args = args, .command = command, .near = game_create_near(args, command), .frames = game_frames_view(part)};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = game_create_read,
                     .context = &entry);
    int taken = entry.count != 0u;
    for (unsigned int at = 0u; (at < entry.count) && taken; at += 1u)
    {
        const GameCreateWrite *const write = &entry.writes[at];
        const ViewInput replaced = {.type = VIEW_REPLACE,
                                    .text = write->text,
                                    .length = write->length,
                                    .from = write->from,
                                    .to = write->to,
                                    .drag = (at == 0u) ? VIEW_DRAG_BEGUN : VIEW_DRAG_MOVED};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        taken = EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &replaced,
                           .err_msg = &err_msg) != 0;
    }
    if (taken && (entry.near != REDDO2D_NONE))
    {
        create_moved(part, args);
    }
    return taken;
}

static int game_create_parent_offered(const GamePart *part, const GameCreateParentCfg *args)
{
    GameCreateParentEntry entry = {.args = args};
    return game_part_parent_ranged(part, &entry);
}

static int game_create_parent_written(const GamePart *part, const GameCreateParentCfg *args)
{
    GameCreateParentEntry entry = {.args = args, .marked = part->owns->parent_tops};
    if (!game_part_parent_ranged(part, &entry) || !EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = args->game,
                                                              .base = args->object, .name_out = entry.name))
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = game_parent_measured,
                     .context = &entry);
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if (entry.put == NULL)
    {
        return 0;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){.key = args->key,
                                                         .each = game_parent_built,
                                                         .context = &entry,
                                                         .replace = &entry.replace,
                                                         .drag = VIEW_DRAG_BEGUN});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    if (!sent)
    {
        return 0;
    }
    const unsigned int count = args->game->count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        part->owns->parent_places[at] = at + ((at >= entry.first) ? 1u : 0u);
    }
    game_part_tree_moved(part, &(R2dGameTreeCfg){.places = part->owns->parent_places, .count = count + 1u});
    *args->index_out = entry.first;
    return 1;
}

static void state_line_read(const GamePart *part, StatementLine line)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    double value[R2D_SNAP_OPEN + R2D_SNAP_VALUES] = {0.0};
    if ((statement_words_split(line.text, line.length, words, &count) != REDDO2D_READ) || (count == 0u))
    {
        return;
    }
    if (statement_word_is(words[0], STATE_TOOL) && game_state_numbers(words, count, value, 3u))
    {
        game_state_tool_read(value);
    }
    else if (statement_word_is(words[0], STATE_CAMERA) && game_state_numbers(words, count, value, 3u))
    {
        game_camera_placed(part, &(GameCameraCfg){.place = value});
    }
    else if (statement_word_is(words[0], STATE_SNAP) &&
             game_state_numbers(words, count, value, R2D_SNAP_OPEN + R2D_SNAP_VALUES))
    {
        game_state_snap_read(value);
    }
    else if (statement_word_is(words[0], STATE_OPTIONS) && (count <= (R2D_OPTIONS + 1u)) &&
             game_state_numbers(words, count, value, count - 1u))
    {
        // a line with fewer numbers leaves each switch past them as it is
        for (unsigned int at = 0u; at < (count - 1u); at += 1u)
        {
            if ((value[at] > 0.0) != (game_part_scene_options_on(part, &(R2dSceneOptionsCfg){.at = at}) != 0))
            {
                game_options_switched(part, &(R2dSceneOptionsCfg){.at = at});
            }
        }
    }
    else if (statement_word_is(words[0], STATE_EYES) && game_state_numbers(words, count, value, 1u))
    {
        R2dGameTreeEyes eyes;
        game_part_tree_eyes(part, &(R2dGameTreeCfg){.eyes_out = &eyes});
        if ((value[0] > 0.0) != (eyes.opened != 0u))
        {
            game_part_tree_opened(part, &(R2dGameTreeCfg){.at = 0u});
        }
    }
}

void game_state_read(const GamePart *part, const R2dSceneStateCfg *args)
{
    unsigned int rows = 0u;
    for (unsigned int at = 0u; at < args->length;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        at = line.next;
        if (statement_begins(line, STATE_ROW))
        {
            rows += 1u;
        }
        else
        {
            state_line_read(part, line);
        }
    }
    R2dGameTreeState *const states =
        (rows != 0u)
            ? g_platform_guard->temporary_buf_alloc((size_t)rows * sizeof(R2dGameTreeState), g_game_editor_owner)
            : NULL;
    if (states == NULL)
    {
        return;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->length;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        at = line.next;
        count += (statement_begins(line, STATE_ROW) && game_state_row_read(line, &states[count])) ? 1u : 0u;
    }
    game_part_tree_stated(part, &(R2dGameTreeCfg){.states = states, .count = count});
    g_platform_guard->buf_release(states, g_game_editor_owner);
}

void game_texts_begun(const GamePart *part, const GameTextsCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &part->owns->texts->kept, .val = 0,
               .bytes = sizeof(part->owns->texts->kept));
    part->owns->texts->refused[0] = '\0';
    part->owns->texts->rooted = 0u;
    char full[PATH_MAX_LEN];
    const size_t head = sizeof(VIEW_KEY_HEAD) - 1u;
    const size_t key_bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->key, .cap = GAME_TEXTS_KEY_BYTES);
    if ((key_bytes <= head) || !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                           .path = args->path, .full = full, .capacity = sizeof(full)))
    {
        return;
    }
    const char *const relative = args->key + head;
    const size_t relative_bytes = key_bytes - head;
    const size_t full_bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = full, .cap = sizeof(full));
    if (full_bytes <= relative_bytes + 1u)
    {
        return;
    }
    // the top ends at the separator before the path of the game from the top
    const size_t top = full_bytes - relative_bytes - 1u;
    // Explicit cast reads the byte before the path of the game as the unsigned byte that chr seeks
    const int parted =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_separators, .cap = 2u, .byte = (uint8_t)full[top]) != NULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = part->owns->texts->root, .src = full, .bytes = top);
    part->owns->texts->root[top] = '\0';
    char found[PATH_MAX_LEN];
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .path = full, .root = part->owns->texts->root,
               .relative_out = found);
    part->owns->texts->rooted =
        (parted && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = found, .other = relative, .cap = sizeof(found))) ? 1u
                                                                                                                  : 0u;
}

const char *game_texts_root(const GamePart *part)
{
    return (part->state->texts->rooted != 0u) ? part->state->texts->root : NULL;
}

void game_texts_kept(const GamePart *part, const GameTextsCfg *args)
{
    part->owns->texts->refused[0] = '\0';
    if (args->path != NULL)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = part->owns->texts->refused, .src = args->path,
                   .cap = PATH_MAX_LEN);
    }
    game_texts_serials(&(GameTextsCfg){.root = game_texts_root(part),
                                       .refused = part->owns->texts->refused,
                                       .play_read = args->play_read},
                       &part->owns->texts->kept);
}

int game_texts_changed(const GamePart *part, const GameTextsCfg *args)
{
    GameTextsSerials now;
    game_texts_serials(&(GameTextsCfg){.root = game_texts_root(part),
                                       .refused = part->owns->texts->refused,
                                       .play_read = args->play_read},
                       &now);
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = &now, .other = &part->owns->texts->kept, .bytes = sizeof(now)) != 0;
}

// a duplicate of each top, below its own parent. The clipboard stays
static int copy_duplicated(const GamePart *part, const GameCopyCfg *args);
// the Transform of the instance `index` in the room and the values of its line put into `line`. 0 where the editor has
// no Transform for it
static int block_top_read(const GamePart *part, const Reddo2dGame *game, unsigned int index, GameCopyLine *line);
// the lines of the block copied from the text, inside the call that reads the text
static void block_copied(const EachTextLengthCfg *given);
// The tops for the instance `index` of `game` (r2d_game_picks_tops) and each instance below them in the text of the
// view `key` read into `block_out`. 1, or 0 where the lines pass the room of a block or the text has other lines there.
// The block is then empty
static int game_copy_block_read(const GamePart *part, const GameCopyBlockCfg *args);

int game_copy_kept(const GamePart *part, const GameCopyCfg *args)
{
    return (game_copy_command(args->name) == GAME_COPY_COPY) && game_copy_offered(part, args) &&
           game_copy_block_read(part, &(GameCopyBlockCfg){.game = args->game,
                                                          .key = args->key,
                                                          .index = args->index,
                                                          .block_out = part->owns->clipboard});
}

static int copy_duplicated(const GamePart *part, const GameCopyCfg *args)
{
    GameCopyBlock *const block = g_platform_guard->temporary_buf_alloc(sizeof(*block), g_game_editor_owner);
    if (block == NULL)
    {
        return 0;
    }
    const int put =
        game_copy_block_read(
            part,
            &(GameCopyBlockCfg){.game = args->game, .key = args->key, .index = args->index, .block_out = block}) &&
        game_copy_put(part, args, block, REDDO2D_NONE, COPY_LINE);
    g_platform_guard->buf_release(block, g_game_editor_owner);
    return put;
}

int game_copy_written(const GamePart *part, const GameCopyCfg *args)
{
    if (!game_copy_offered(part, args))
    {
        return 0;
    }
    const unsigned int count = args->game->count.placements;
    const unsigned int beside = (args->index < count) ? args->game->placements[args->index].parent : REDDO2D_NONE;
    switch (game_copy_command(args->name))
    {
    case GAME_COPY_CUT:
        return game_copy_block_read(part, &(GameCopyBlockCfg){.game = args->game,
                                                              .key = args->key,
                                                              .index = args->index,
                                                              .block_out = part->owns->clipboard}) &&
               game_copy_deleted(part, args);
    case GAME_COPY_PASTE:
        return game_copy_put(part, args, part->owns->clipboard, beside, COPY_WORLD);
    case GAME_COPY_CHILD_WORLD:
        return game_copy_put(part, args, part->owns->clipboard, args->index, COPY_WORLD);
    case GAME_COPY_CHILD_LOCAL:
        return game_copy_put(part, args, part->owns->clipboard, args->index, COPY_LOCAL);
    case GAME_COPY_DUPLICATE:
        return copy_duplicated(part, args);
    case GAME_COPY_DELETE:
        return game_copy_deleted(part, args);
    default:
        return 0;
    }
}

static int block_top_read(const GamePart *part, const Reddo2dGame *game, unsigned int index, GameCopyLine *line)
{
    const Reddo2dPlacement *const placement = &game->placements[index];
    line->local = (Reddo2dTransform){.x = placement->x,
                                     .y = placement->y,
                                     .xscale = placement->value[REDDO2D_PLACEMENT_IMAGE_XSCALE],
                                     .yscale = placement->value[REDDO2D_PLACEMENT_IMAGE_YSCALE],
                                     .angle = placement->value[REDDO2D_PLACEMENT_IMAGE_ANGLE]};
    return game_part_nested_frame(part, &(GameNestedCfg){.index = index, .frame_out = &line->frame});
}

static void block_copied(const EachTextLengthCfg *given)
{
    // Explicit cast reads the context as the records with the context of the caller
    const GamePartUse *const held = (const GamePartUse *)given->context;
    const GamePart *const part = held->part;
    EachTextLengthCfg text = *given;
    text.context = held->context;
    const EachTextLengthCfg *const args = &text;
    // Explicit cast reads the context as the call of the block
    const GameCopyBlockCfg *const cfg = (const GameCopyBlockCfg *)args->context;
    const Reddo2dGame *const game = cfg->game;
    GameCopyBlock *const block = cfg->block_out;
    if (args->length > REDDO2D_FILE_BYTES)
    {
        return;
    }
    unsigned int count = 0u;
    unsigned int length = 0u;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const Reddo2dPlacement *const placement = &game->placements[at];
        const int top = part->state->block_tops[at] != 0u;
        const unsigned int up =
            (!top && (placement->parent != REDDO2D_NONE)) ? part->owns->line[placement->parent] : REDDO2D_NONE;
        const int below = top || (up != REDDO2D_NONE);
        part->owns->line[at] = below ? count : REDDO2D_NONE;
        if (!below)
        {
            continue;
        }
        if (placement->at >= args->length)
        {
            return;
        }
        // the length is REDDO2D_FILE_BYTES at most, as tested
        const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                            .length = (unsigned int)args->length, .at = placement->at);
        const unsigned int bytes = end - placement->at;
        if (bytes >= (GAME_COPY_BYTES - length))
        {
            return;
        }
        GameCopyLine *const line = &block->lines[count];
        if (top && !block_top_read(part, game, at, line))
        {
            return;
        }
        line->at = length;
        line->up = up;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line->name, .src = placement->name, .bytes = sizeof(line->name));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = block->text + length, .src = args->text + placement->at,
                   .bytes = bytes);
        block->text[length + bytes] = '\n';
        length += bytes + 1u;
        count += 1u;
    }
    block->count = count;
    block->length = length;
}

static int game_copy_block_read(const GamePart *part, const GameCopyBlockCfg *args)
{
    GameCopyBlock *const block = args->block_out;
    block->count = 0u;
    if ((args->game == NULL) || (args->index >= args->game->count.placements))
    {
        return 0;
    }
    game_part_picks_tops(part, &(R2dGamePicksCfg){.index = args->index,
                                                  .count = args->game->count.placements,
                                                  .tops_out = part->owns->block_tops});
    // Explicit cast gives the call of the block to the read of the text, which gives it back as it is
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = block_copied,
                     .context = &(GamePartUse){part, (void *)args});
    return block->count != 0u;
}

void game_state_written(const GamePart *part, const R2dSceneStateCfg *args)
{
    VerbaLinea *const out = args->out;
    mmgr_line_put(out, STATE_TOOL);
    game_state_put(out, (double)game_part_scene_tool_picked(part, &(R2dSceneToolCfg){.tool = 0u}));
    game_state_put(out, (double)game_part_scene_tool_centered(part, &(R2dSceneToolCfg){.tool = 0u}));
    game_state_put(out, (double)game_part_scene_tool_global(part, &(R2dSceneToolCfg){.tool = 0u}));
    mmgr_line_put(out, "\n");
    long long x = 0LL;
    long long y = 0LL;
    int zoom = 0;
    if (game_part_camera_place(part, &(GameCameraCfg){.x_out = &x, .y_out = &y, .zoom_out = &zoom}))
    {
        // a place of a room in 16.16 has 32 bits, which a double holds
        mmgr_line_put(out, STATE_CAMERA);
        game_state_put(out, (double)x);
        game_state_put(out, (double)y);
        game_state_put(out, (double)zoom);
        mmgr_line_put(out, "\n");
    }
    game_state_snap_put(out);
    mmgr_line_put(out, STATE_OPTIONS);
    for (unsigned int at = 0u; at < R2D_OPTIONS; at += 1u)
    {
        game_state_put(out, (double)game_part_scene_options_on(part, &(R2dSceneOptionsCfg){.at = at}));
    }
    mmgr_line_put(out, "\n");
    R2dGameTreeEyes eyes;
    game_part_tree_eyes(part, &(R2dGameTreeCfg){.eyes_out = &eyes});
    mmgr_line_put(out, STATE_EYES);
    game_state_put(out, (double)eyes.opened);
    mmgr_line_put(out, "\n");
    R2dGameTreeState state;
    for (unsigned int row = 0u; game_part_tree_state(part, &(R2dGameTreeCfg){.at = row, .state_out = &state}) != 0;
         row += 1u)
    {
        if (state.bits != 0u)
        {
            mmgr_line_put(out, STATE_ROW " ");
            mmgr_line_decimal(out, state.bits, 1u);
            mmgr_line_put(out, " ");
            mmgr_line_hex(out, state.id, 1u);
            mmgr_line_put(out, "\n");
        }
    }
}
