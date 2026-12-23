// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool_write.c: the write of an `instance` line by a tool of the Scene (game_tool.h). The read of the keys of
// reddo2d (game_keys.c) gives the words of the line. The write goes from the first word that changes to the last word
// of the line, and it copies each other word. The replace is that of the shapes (game_shape_write.c)
#include "game_inspector.h"
#include "game_live.h"
#include "game_nested.h"
#include "game_replace.h"
#include "game_tool.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of the tail of an `instance` line at most, from its place across to its end. A longer line takes no drag
#define TOOL_LINE_BYTES 1024u
// the bytes that the new values and the new keys add at most
#define TOOL_ADDED_BYTES 256u

// the least change of a value that the write of a number shows
#define TOOL_LEAST 0.0005

// The write of a line. First the instance, its object, and its new values with the bits of those that go in. Then the
// text that goes in, and the span that it replaces
typedef struct
{
    const Reddo2dPlacement *placement;
    const Reddo2dObject *object;
    const double *value;
    unsigned int written;
    char put[TOOL_LINE_BYTES + TOOL_ADDED_BYTES];
    GameReplace replace;
} GameToolEntry;

// a value of a drag: its row among the keys of an `instance` line, and the value of the object that it stands for
typedef struct
{
    unsigned int row;
    unsigned int object;
} GameToolValue;

// the rows of the words by their place: the object, x and y
#define TOOL_PLACES 3u

static const GameToolValue s_values[GAME_TOOL_VALUES] = {
    {1u, REDDO2D_OBJECT_VALUES},
    {2u, REDDO2D_OBJECT_VALUES},
    {TOOL_PLACES + REDDO2D_PLACEMENT_IMAGE_XSCALE, REDDO2D_OBJECT_IMAGE_XSCALE},
    {TOOL_PLACES + REDDO2D_PLACEMENT_IMAGE_YSCALE, REDDO2D_OBJECT_IMAGE_YSCALE},
    {TOOL_PLACES + REDDO2D_PLACEMENT_IMAGE_ANGLE, REDDO2D_OBJECT_IMAGE_ANGLE}};

// the value of `entry` whose word is the first at `at` or after it, GAME_TOOL_VALUES for none
static unsigned int tool_next(const GameToolEntry *entry, const Reddo2dGameKey *keys, unsigned int at)
{
    unsigned int next = GAME_TOOL_VALUES;
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        const Reddo2dGameKey *const key = &keys[s_values[value].row];
        const int goes = (((entry->written >> value) & 1u) != 0u) && (key->at != REDDO2D_NONE) && (key->at >= at);
        next = (goes && ((next == GAME_TOOL_VALUES) || (key->at < keys[s_values[next].row].at))) ? value : next;
    }
    return next;
}

// 1 where the line has no key for the value `value` and needs one, as the object has another value
static int tool_needed(const GameToolEntry *entry, const Reddo2dGameKey *keys, unsigned int value)
{
    if ((((entry->written >> value) & 1u) == 0u) || (keys[s_values[value].row].at != REDDO2D_NONE))
    {
        return 0;
    }
    const double from = (double)entry->object->value[s_values[value].object] / 65536.0;
    return arith_abs(entry->value[value] - from) >= TOOL_LEAST;
}

// The new values laid against the line of the instance, inside the call that reads the text
static void tool_line_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the drag
    GameToolEntry *const entry = (GameToolEntry *)args->context;
    static Reddo2dGameKey s_keys[REDDO2D_GAME_KEYS];
    unsigned int count = 0u;
    // a text of a game is below REDDO2D_FILE_BYTES, as the read of the editor holds it, and fits an unsigned int
    const int reads =
        (args->length <= REDDO2D_FILE_BYTES) && (entry->placement->at < args->length) &&
        (EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = args->text, .length = (unsigned int)args->length,
                    .at = entry->placement->at, .keys_out = s_keys, .keys_count_out = &count) == REDDO2D_READ);
    // a line of another statement stands there after an edit that the editor did not read yet
    if (!reads || (count != (TOOL_PLACES + REDDO2D_PLACEMENT_KEYS)) ||
        (s_keys[s_values[GAME_TOOL_Y].row].at == REDDO2D_NONE))
    {
        return;
    }
    unsigned int end = 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const int given = s_keys[row].at != REDDO2D_NONE;
        const StatementWord word = {args->text + (given ? s_keys[row].at : 0u), s_keys[row].length};
        // the end of a word is inside the text, whose length is an unsigned int
        const unsigned int past =
            given ? (unsigned int)(statement_word_end(args->text + args->length, word) - args->text) : 0u;
        end = (past > end) ? past : end;
    }
    const unsigned int first = s_keys[s_values[GAME_TOOL_X].row].at;
    if ((end - first) > TOOL_LINE_BYTES)
    {
        return;
    }
    VerbaLinea put = mmgr_line_over(entry->put, sizeof(entry->put));
    unsigned int at = first;
    for (unsigned int value = tool_next(entry, s_keys, at); value != GAME_TOOL_VALUES;
         value = tool_next(entry, s_keys, at))
    {
        const Reddo2dGameKey *const key = &s_keys[s_values[value].row];
        mmgr_line_put_n(&put, args->text + at, key->at - at);
        statement_value_put(&put, entry->value[value]);
        at = key->at + key->length;
    }
    mmgr_line_put_n(&put, args->text + at, end - at);
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        if (tool_needed(entry, s_keys, value))
        {
            mmgr_line_ch(&put, ' ');
            mmgr_line_put(&put, s_keys[s_values[value].row].key);
            mmgr_line_ch(&put, ' ');
            statement_value_put(&put, entry->value[value]);
        }
    }
    const unsigned long long length = mmgr_line_finish(&put);
    const char *const line = args->text + entry->placement->at;
    const unsigned long long number = (unsigned long long)entry->placement->line - 1ULL;
    const int same = (length == (unsigned long long)(end - first)) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text + first, .other = entry->put,
                                 .bytes = (embed_word)length) == 0);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = length,
                                   .from_line = number,
                                   .from_column = game_inspector_units(line, first - entry->placement->at),
                                   .to_line = number,
                                   .to_column = game_inspector_units(line, end - entry->placement->at),
                                   .ready = !same};
}

// The variable of each value of a drag, by its GAME_TOOL_* number
static const unsigned int s_variables[GAME_TOOL_VALUES] = {REDDO2D_VARIABLE_X, REDDO2D_VARIABLE_Y,
                                                           REDDO2D_VARIABLE_IMAGE_XSCALE, REDDO2D_VARIABLE_IMAGE_YSCALE,
                                                           REDDO2D_VARIABLE_IMAGE_ANGLE};

// the new values of `args` written into the instance in the world. 1 where the world took one
static int tool_live_written(const GameToolCfg *args)
{
    int taken = 0;
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        const GameLiveCfg live = {.index = args->index, .variable = s_variables[value], .value = args->value[value]};
        const int put = (((args->written >> value) & 1u) != 0u) && game_live_written(&live);
        taken = taken || put;
    }
    return taken;
}

// The values `args->value` of the room as the values of the line into `local`: those inside the parent of the instance.
// A value that does not go in is that of the instance now. 1, or 0 where the parent gives no way back
static int tool_local(const GameToolCfg *args, double local[GAME_TOOL_VALUES])
{
    Reddo2dTransform frame = {0};
    int taken = game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame});
    embed_i32 *const rooms[GAME_TOOL_VALUES] = {&frame.x, &frame.y, &frame.xscale, &frame.yscale, &frame.angle};
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        taken = taken && ((((args->written >> value) & 1u) == 0u) ||
                          (statement_fixed(args->value[value], rooms[value]) == REDDO2D_READ));
    }
    EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &frame);
    Reddo2dTransform inside = {0};
    taken = taken && game_nested_local(&(GameNestedCfg){.index = args->index, .frame = &frame, .local_out = &inside});
    const embed_i32 lines[GAME_TOOL_VALUES] = {inside.x, inside.y, inside.xscale, inside.yscale, inside.angle};
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        local[value] = (double)lines[value] / 65536.0;
    }
    return taken;
}

int game_tool_written(const GameToolCfg *args)
{
    if (game_live_plays(&(GameLiveCfg){.index = args->index}))
    {
        return tool_live_written(args);
    }
    const Reddo2dGame *const game = &args->runner->play.game;
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    // an instance with no parent keeps each value as the drag gives it
    double local[GAME_TOOL_VALUES];
    const int nested = placement->parent != REDDO2D_NONE;
    if (nested && !tool_local(args, local))
    {
        return 0;
    }
    GameToolEntry entry = {.placement = placement,
                           .object = &game->objects[placement->object],
                           .value = nested ? local : args->value,
                           .written = args->written};
    return game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = tool_line_read, .context = &entry, .replace = &entry.replace, .drag = args->drag});
}
