// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_copy.c: Cut, Copy, Paste, Duplicate and Delete of an instance (game_copy.h). The clipboard is a static block, as
// that of the keys is (ui/r2d/skeleton/skeleton_editor_clipboard.c). A duplicate takes a block on the temporary tier,
// and the clipboard stays.
//
// A paste goes in as one replace after the last instance, as a new instance does (game_create.c). A parent with no name
// gets one with a second replace of the same drag, and thus one undo takes back both.
//
// Paste keeps each top where it is in the room, and so does Paste as Child (Keep World Transform). Paste as Child (Keep
// Local Transform) keeps the values of its line. A duplicate keeps its parent too
#include "game_copy.h"
#include "game_copy_block.h"
#include "game_inspector.h"
#include "game_nest_line.h"
#include "game_nested.h"
#include "game_picks.h"
#include "game_replace.h"
#include "game_tree.h"

#include "../../../includes/reddo/reddo2d/statement.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the commands, in the order of the menu
#define GAME_COPY_CUT 0u
#define GAME_COPY_COPY 1u
#define GAME_COPY_PASTE 2u
#define GAME_COPY_CHILD_WORLD 3u
#define GAME_COPY_CHILD_LOCAL 4u
#define GAME_COPY_DUPLICATE 5u
#define GAME_COPY_DELETE 6u
#define GAME_COPY_COMMANDS 7u

static const char *const s_copy_commands[GAME_COPY_COMMANDS] = {
    "cut", "copy", "paste", "paste-as-child-world", "paste-as-child-local", "duplicate", "delete"};

// what a top of a block keeps: its place in the room, the values of its line, or its line with its parent
#define COPY_WORLD 0u
#define COPY_LOCAL 1u
#define COPY_LINE 2u

// The write of a command: its call, its block, and the new name of each line. `keeps` is a COPY_* value. `parent` is
// the new parent of the tops, and `over` is the name of that parent. `named` is 1 where its line gets that name.
//
// `first` is the first instance that goes out with Delete. Then comes the cell of the text with its room
typedef struct
{
    const GameCopyCfg *args;
    const GameCopyBlock *block;
    char (*names)[REDDO2D_CHAIN_BYTES];
    unsigned int keeps;
    unsigned int parent;
    char over[REDDO2D_CHAIN_BYTES];
    unsigned int named;
    unsigned int first;
    char *put;
    size_t room;
    GameReplace replace;
} GameCopyEntry;

// the clipboard, which lasts from one copy to the next
static GameCopyBlock s_clipboard;

// the place of each instance among the instances of the new text
static unsigned int s_places[REDDO2D_INSTANCES];

// 1 for each instance that goes out with Delete, or for each one of the new text that a paste selects
static unsigned char s_marks[REDDO2D_INSTANCES];

// the place of the command `name` among the commands, GAME_COPY_COMMANDS where it is none of them
static unsigned int copy_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_COPY_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_copy_commands[at],
                                                    .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

int game_copy_named(const GameCopyCfg *args)
{
    return copy_command(args->name) < GAME_COPY_COMMANDS;
}

int game_copy_offered(const GameCopyCfg *args)
{
    const unsigned int command = copy_command(args->name);
    if ((args->game == NULL) || (command == GAME_COPY_COMMANDS))
    {
        return 0;
    }
    const int pastes = (command >= GAME_COPY_PASTE) && (command <= GAME_COPY_CHILD_LOCAL);
    const int picked = args->index < args->game->count.placements;
    return (picked || (command == GAME_COPY_PASTE)) && (!pastes || (s_clipboard.count != 0u));
}

int game_copy_kept(const GameCopyCfg *args)
{
    return (copy_command(args->name) == GAME_COPY_COPY) && game_copy_offered(args) &&
           EMBED_CALL(game_copy_block_read, GameCopyBlockCfg, .game = args->game, .key = args->key,
                      .index = args->index, .block_out = &s_clipboard);
}

// 1 where `game` has the object `name`
static int copy_object_found(const Reddo2dGame *game, const char *name)
{
    unsigned int at = 0u;
    while ((at < game->count.objects) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = game->objects[at].name,
                                                     .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at < game->count.objects;
}

// 1 where `game` has the object of each line of `block`. A block can come from another game
static int copy_objects_found(const Reddo2dGame *game, const GameCopyBlock *block)
{
    int found = 1;
    for (unsigned int line = 0u; found && (line < block->count); line += 1u)
    {
        Reddo2dGameKey keys[REDDO2D_GAME_KEYS];
        unsigned int count = 0u;
        const int reads =
            EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = block->text, .length = block->length,
                       .at = block->lines[line].at, .keys_out = keys, .keys_count_out = &count) == REDDO2D_READ;
        if (!reads || (count == 0u) || (keys[0].at == REDDO2D_NONE))
        {
            return 0;
        }
        char object[REDDO2D_CHAIN_BYTES];
        VerbaLinea name = mmgr_line_over(object, sizeof(object));
        mmgr_line_put_n(&name, block->text + keys[0].at, keys[0].length);
        found = (mmgr_line_finish(&name) != 0ULL) && copy_object_found(game, object);
    }
    return found;
}

// the bytes of the line of the new parent put onto the room, inside the call that reads the text
static void copy_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const unsigned int at = entry->args->game->placements[entry->parent].at;
    if ((args->length <= REDDO2D_FILE_BYTES) && (at < args->length))
    {
        // the length is REDDO2D_FILE_BYTES at most, as tested
        const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                            .length = (unsigned int)args->length, .at = at);
        entry->room += end - at;
    }
}

// The changes of the line `line` of the block into `edit`. A child gets the new name of its parent. A top gets the new
// parent, and the values that keep it at its place in the room
static void copy_line_edited(const GameCopyEntry *entry, unsigned int line, GameNestEdit *edit)
{
    const GameCopyLine *const from = &entry->block->lines[line];
    const int top = from->up == REDDO2D_NONE;
    edit->name = (entry->names[line][0] != '\0') ? entry->names[line] : NULL;
    edit->parented = (top && (entry->keeps == COPY_LINE)) ? 0u : 1u;
    edit->parent = top ? ((entry->parent != REDDO2D_NONE) ? entry->over : NULL) : entry->names[from->up];
    Reddo2dTransform inside = {0};
    if (top && (entry->keeps == COPY_WORLD) &&
        game_nested_inside(&(GameNestedCfg){.index = entry->parent, .frame = &from->frame, .local_out = &inside}))
    {
        EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &inside, .before = &from->local, .edit_out = edit);
    }
}

// The lines of the block with their changes built into the cell, each after a line end, inside the call that reads the
// text. They go in after the last instance, or after the statement `game` of a file with none
static void copy_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const GameCopyBlock *const block = entry->block;
    const Reddo2dHeadPlace *const head = &game->head[REDDO2D_HEAD_GAME];
    const Reddo2dPlacement *const last =
        (game->count.placements != 0u) ? &game->placements[game->count.placements - 1u] : NULL;
    const unsigned int at = (last != NULL) ? last->at : head->at;
    if ((args->length > REDDO2D_FILE_BYTES) || (at >= args->length))
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    int reads = 1;
    for (unsigned int line = 0u; reads && (line < block->count); line += 1u)
    {
        GameNestEdit edit = {0};
        copy_line_edited(entry, line, &edit);
        mmgr_line_ch(&out, '\n');
        reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .text = block->text, .length = block->length,
                           .at = block->lines[line].at, .edit = &edit, .out = &out);
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    // the length is REDDO2D_FILE_BYTES at most, as tested
    const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                        .length = (unsigned int)args->length, .at = at);
    const unsigned long long line = (unsigned long long)((last != NULL) ? last->line : head->line) - 1ULL;
    const unsigned long long column = game_inspector_units(args->text + at, end - at);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = line,
                                   .from_column = column,
                                   .to_line = line,
                                   .to_column = column,
                                   .ready = reads && (bytes != 0ULL)};
}

// the line of the new parent with its name built into the cell, inside the call that reads the text
static void copy_parent_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const Reddo2dPlacement *const parent = &entry->args->game->placements[entry->parent];
    if ((args->length > REDDO2D_FILE_BYTES) || (parent->at >= args->length))
    {
        return;
    }
    // the length is REDDO2D_FILE_BYTES at most, as tested
    const unsigned int length = (unsigned int)args->length;
    const unsigned int end =
        EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = length, .at = parent->at);
    const GameNestEdit edit = {.name = entry->over};
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    const int reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .text = args->text, .length = length,
                                 .at = parent->at, .edit = &edit, .out = &out);
    const unsigned long long bytes = mmgr_line_finish(&out);
    const unsigned long long line = (unsigned long long)parent->line - 1ULL;
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = line,
                                   .to_line = line,
                                   .to_column = game_inspector_units(args->text + parent->at, end - parent->at),
                                   .ready = reads && (bytes != 0ULL)};
}

// The name of the new parent into the write. 0 where a new name for it passes its bound
static int copy_parent_named(GameCopyEntry *entry)
{
    const Reddo2dGame *const game = entry->args->game;
    if (entry->parent == REDDO2D_NONE)
    {
        return 1;
    }
    const Reddo2dPlacement *const parent = &game->placements[entry->parent];
    entry->named = (parent->name[0] == '\0') ? 1u : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->over, .src = parent->name, .bytes = sizeof(entry->over));
    return (entry->named == 0u) || EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = game,
                                              .base = game->objects[parent->object].name, .name_out = entry->over);
}

// The block of `entry` sent to the view, then the name of its parent. 1 where the view took the lines
static int copy_sent(GameCopyEntry *entry)
{
    int sent = game_replace_sent(&(GameReplaceCfg){.key = entry->args->key,
                                                   .each = copy_built,
                                                   .context = entry,
                                                   .replace = &entry->replace,
                                                   .drag = VIEW_DRAG_BEGUN});
    if (sent && (entry->named != 0u))
    {
        entry->replace.ready = 0;
        sent = game_replace_sent(&(GameReplaceCfg){.key = entry->args->key,
                                                   .each = copy_parent_built,
                                                   .context = entry,
                                                   .replace = &entry->replace,
                                                   .drag = VIEW_DRAG_MOVED});
    }
    return sent;
}

// The states of the rows stay with their instances, and the tops of `block` are the selection. The new instances stand
// after the `count` ones of the game
static void copy_states_put(const GameCopyBlock *block, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_places[at] = at;
        s_marks[at] = 0u;
    }
    for (unsigned int line = 0u; line < block->count; line += 1u)
    {
        s_marks[count + line] = (block->lines[line].up == REDDO2D_NONE) ? 1u : 0u;
    }
    EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_places, .picks = s_marks,
               .count = count + block->count);
}

// The tops of `block` put below `parent`, after its last child. `keeps` is a COPY_* value
static int copy_put(const GameCopyCfg *args, const GameCopyBlock *block, unsigned int parent, unsigned int keeps)
{
    const unsigned int count = args->game->count.placements;
    if ((block->count == 0u) || (block->count > (REDDO2D_INSTANCES - count)) || !copy_objects_found(args->game, block))
    {
        return 0;
    }
    GameCopyEntry entry = {.args = args, .block = block, .keeps = keeps, .parent = parent};
    // the names, then the text. Each line gets a line end and its changes
    const size_t names = (size_t)block->count * REDDO2D_CHAIN_BYTES;
    entry.room = block->length + ((size_t)block->count * ((size_t)GAME_NEST_LINE_ADDED + 1u)) + 1u;
    if (parent != REDDO2D_NONE)
    {
        // the line of a parent that gets a name goes into the same cell
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = copy_measured,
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
    const int sent = copy_parent_named(&entry) &&
                     EMBED_CALL(game_copy_block_named, GameCopyBlockCfg, .game = args->game, .block = block,
                                .names_out = entry.names, .taken = (entry.named != 0u) ? entry.over : NULL) &&
                     copy_sent(&entry);
    g_platform_guard->buf_release(cell, g_game_editor_owner);
    if (!sent)
    {
        return 0;
    }
    copy_states_put(block, count);
    *args->kind_out = R2D_GAME_TREE_INSTANCE;
    *args->index_out = count;
    return 1;
}

// a duplicate of each top, below its own parent. The clipboard stays
static int copy_duplicated(const GameCopyCfg *args)
{
    GameCopyBlock *const block = g_platform_guard->temporary_buf_alloc(sizeof(*block), g_game_editor_owner);
    if (block == NULL)
    {
        return 0;
    }
    const int put = EMBED_CALL(game_copy_block_read, GameCopyBlockCfg, .game = args->game, .key = args->key,
                               .index = args->index, .block_out = block) &&
                    copy_put(args, block, REDDO2D_NONE, COPY_LINE);
    g_platform_guard->buf_release(block, g_game_editor_owner);
    return put;
}

// The span from the first line that goes out to the last one, inside the call that reads the text. The
// lines of the instances that go are not in it, and s_places has REDDO2D_NONE for each of them. With no cell, the call
// measures the span alone
static void copy_deleted_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dPlacement *const first = &game->placements[entry->first];
    const Reddo2dPlacement *last = first;
    if (args->length > REDDO2D_FILE_BYTES)
    {
        return;
    }
    // the length is REDDO2D_FILE_BYTES at most, as tested
    const unsigned int length = (unsigned int)args->length;
    unsigned int bytes = 0u;
    unsigned int from = first->at;
    for (unsigned int at = entry->first; at < game->count.placements; at += 1u)
    {
        const Reddo2dPlacement *const placement = &game->placements[at];
        if ((s_places[at] != REDDO2D_NONE) || (placement->at >= length))
        {
            continue;
        }
        const unsigned int between = placement->at - from;
        if (entry->put != NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->put + bytes, .src = args->text + from, .bytes = between);
        }
        bytes += between;
        const unsigned int end =
            EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = length, .at = placement->at);
        // the line goes with its line end, which the last line of a file can lack
        from = (end < length) ? (end + 1u) : length;
        last = placement;
    }
    entry->room = bytes;
    const int ends = (from > 0u) && (args->text[from - 1u] == '\n');
    entry->replace =
        (GameReplace){.put = (entry->put != NULL) ? entry->put : "",
                      .length = bytes,
                      .from_line = (unsigned long long)first->line - 1ULL,
                      .to_line = (unsigned long long)last->line - (ends ? 0ULL : 1ULL),
                      .to_column = ends ? 0ULL : game_inspector_units(args->text + last->at, from - last->at),
                      .ready = 1};
}

// each top and the instances below it out of the text. The room is the selection after it
static int copy_deleted(const GameCopyCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    GameCopyEntry entry = {.args = args, .first = REDDO2D_NONE};
    r2d_game_picks.tops(&(R2dGamePicksCfg){.index = args->index, .count = count, .tops_out = s_marks});
    unsigned int left = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        const int goes = (s_marks[at] != 0u) || ((up != REDDO2D_NONE) && (s_places[up] == REDDO2D_NONE));
        entry.first = (goes && (entry.first == REDDO2D_NONE)) ? at : entry.first;
        s_places[at] = goes ? REDDO2D_NONE : left;
        left += goes ? 0u : 1u;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = copy_deleted_built,
                     .context = &entry);
    // lines that stand together leave no text between them, and the replace then needs no cell
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if ((entry.room != 0u) && (entry.put == NULL))
    {
        return 0;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){.key = args->key,
                                                         .each = copy_deleted_built,
                                                         .context = &entry,
                                                         .replace = &entry.replace,
                                                         .drag = VIEW_DRAG_BEGUN});
    if (entry.put != NULL)
    {
        g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    }
    if (sent)
    {
        EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_places, .count = left);
        *args->kind_out = R2D_GAME_TREE_ROOM;
        *args->index_out = 0u;
    }
    return sent;
}

int game_copy_written(const GameCopyCfg *args)
{
    if (!game_copy_offered(args))
    {
        return 0;
    }
    const unsigned int count = args->game->count.placements;
    const unsigned int beside = (args->index < count) ? args->game->placements[args->index].parent : REDDO2D_NONE;
    switch (copy_command(args->name))
    {
    case GAME_COPY_CUT:
        return EMBED_CALL(game_copy_block_read, GameCopyBlockCfg, .game = args->game, .key = args->key,
                          .index = args->index, .block_out = &s_clipboard) &&
               copy_deleted(args);
    case GAME_COPY_PASTE:
        return copy_put(args, &s_clipboard, beside, COPY_WORLD);
    case GAME_COPY_CHILD_WORLD:
        return copy_put(args, &s_clipboard, args->index, COPY_WORLD);
    case GAME_COPY_CHILD_LOCAL:
        return copy_put(args, &s_clipboard, args->index, COPY_LOCAL);
    case GAME_COPY_DUPLICATE:
        return copy_duplicated(args);
    case GAME_COPY_DELETE:
        return copy_deleted(args);
    default:
        return 0;
    }
}
