// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_shape_write.c: the calls of game_shape_write.h, with the steps that only they take
#include "game_shape_write.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "../r2d_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "game_inspector.h"
#include "game_lens.h"
#include "game_replace.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the bytes of a new line of a point: its statement and its owner, its place, and the gaps
#define GAME_SHAPE_LINE_BYTES ((2u * REDDO2D_CHAIN_BYTES) + R2D_GAME_EDITOR_LINE_BYTES)

// A change of the text, laid against a line inside the call that reads the text. First the place of the line, and the
// place of a point in whole pixels of the game. Then the text that goes in, and the span that it replaces
typedef struct
{
    unsigned int at;
    long long x;
    long long y;
    char put[GAME_SHAPE_LINE_BYTES];
    GameReplace replace;
} GameShapeEntry;

// the bytes that part the words of a line
static const char s_shape_gaps[] = " \t\r";

static embed_word shape_gap(const char *text, embed_word bytes);
static embed_word shape_word(const char *text, embed_word bytes);
static embed_word shape_line_bytes(const char *text, embed_word bytes);
static GameShapeEntry shape_entry(const GameShapeCfg *args);
static int shape_sent(const char *key, GameShapeEntry *entry, void (*each)(const EachTextLengthCfg *args),
                      unsigned int drag);
static void shape_place_read(const EachTextLengthCfg *args);
static void shape_add_read(const EachTextLengthCfg *args);
static void shape_cut_read(const EachTextLengthCfg *args);

// the bytes of the run of gaps at the start of the `bytes` bytes at `text`
static embed_word shape_gap(const char *text, embed_word bytes)
{
    return EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = bytes, .other = s_shape_gaps,
                      .other_cap = EMBED_SIZEOF(s_shape_gaps) - 1u);
}

// the bytes of the word at the start of the `bytes` bytes at `text`
static embed_word shape_word(const char *text, embed_word bytes)
{
    return EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = bytes, .other = s_shape_gaps,
                      .other_cap = EMBED_SIZEOF(s_shape_gaps) - 1u);
}

// the bytes of the line at the start of the `bytes` bytes at `text`, without its end
static embed_word shape_line_bytes(const char *text, embed_word bytes)
{
    const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = bytes, .byte = '\n');
    // the end of a line is inside the text, after its start
    return (end != EMBED_NULL) ? (embed_word)(end - text) : bytes;
}

// The change of `args` laid against its line: the place of the line in the text, and its new place in whole pixels
static GameShapeEntry shape_entry(const GameShapeCfg *args)
{
    return (GameShapeEntry){.at = args->at,
                            .x = args->place_x + game_lens_whole(&args->lens, args->x),
                            .y = args->place_y + game_lens_whole(&args->lens, args->y),
                            .replace = {.from_line = (unsigned long long)args->line - 1ULL,
                                        .to_line = (unsigned long long)args->line - 1ULL}};
}

// the change `entry` read against the text of the view `key` by `each`, then sent as one replace with the drag `drag`
static int shape_sent(const char *key, GameShapeEntry *entry, void (*each)(const EachTextLengthCfg *args),
                      unsigned int drag)
{
    entry->replace.put = entry->put;
    return game_replace_sent(
        &(GameReplaceCfg){.key = key, .each = each, .context = entry, .replace = &entry->replace, .drag = drag});
}

// The new place of a point laid against its line, inside the call that reads the text. The line holds
// its statement and its owner, then x and y. The span from x to y takes the new place
static void shape_place_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the change of the drag
    GameShapeEntry *const entry = (GameShapeEntry *)args->context;
    if (entry->at >= args->length)
    {
        return;
    }
    const char *const line = args->text + entry->at;
    const embed_word bytes = shape_line_bytes(line, (embed_word)(args->length - entry->at));
    embed_word at = shape_word(line, bytes);
    at += shape_gap(line + at, bytes - at);
    at += shape_word(line + at, bytes - at);
    at += shape_gap(line + at, bytes - at);
    const embed_word from = at;
    at += shape_word(line + at, bytes - at);
    at += shape_gap(line + at, bytes - at);
    at += shape_word(line + at, bytes - at);
    VerbaLinea put = mmgr_line_over(entry->put, GAME_SHAPE_LINE_BYTES);
    mmgr_line_decimal_signed(&put, entry->x);
    mmgr_line_ch(&put, ' ');
    mmgr_line_decimal_signed(&put, entry->y);
    entry->replace.length = mmgr_line_finish(&put);
    entry->replace.from_column = game_inspector_units(line, from);
    entry->replace.to_column = game_inspector_units(line, at);
    entry->replace.ready = ((at - from) != entry->replace.length) ||
                           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line + from, .other = entry->put,
                                       .bytes = (embed_word)entry->replace.length) != 0);
}

// The new line of a point after the line of the change, inside the call that reads the text. It takes the statement and
// the owner of that line, then the place of the change. It goes at the end of that line
static void shape_add_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the change of the press
    GameShapeEntry *const entry = (GameShapeEntry *)args->context;
    if (entry->at >= args->length)
    {
        return;
    }
    const char *const line = args->text + entry->at;
    const embed_word bytes = shape_line_bytes(line, (embed_word)(args->length - entry->at));
    embed_word names = shape_word(line, bytes);
    names += shape_gap(line + names, bytes - names);
    names += shape_word(line + names, bytes - names);
    VerbaLinea put = mmgr_line_over(entry->put, GAME_SHAPE_LINE_BYTES);
    mmgr_line_ch(&put, '\n');
    mmgr_line_put_n(&put, line, names);
    mmgr_line_ch(&put, ' ');
    mmgr_line_decimal_signed(&put, entry->x);
    mmgr_line_ch(&put, ' ');
    mmgr_line_decimal_signed(&put, entry->y);
    entry->replace.length = mmgr_line_finish(&put);
    entry->replace.from_column = game_inspector_units(line, bytes);
    entry->replace.to_column = entry->replace.from_column;
    entry->replace.ready = 1;
}

// The line of a point taken out, inside the call that reads the text. A line with an end takes its end with it. The
// last line of a text with no end takes the end of the line before it
static void shape_cut_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the change of the key
    GameShapeEntry *const entry = (GameShapeEntry *)args->context;
    if ((entry->at >= args->length) || (entry->at == 0u))
    {
        return;
    }
    const char *const line = args->text + entry->at;
    const embed_word rest = (embed_word)(args->length - entry->at);
    const embed_word bytes = shape_line_bytes(line, rest);
    entry->replace.length = 0ULL;
    entry->replace.from_column = 0ULL;
    entry->replace.to_column = 0ULL;
    entry->replace.ready = 1;
    if (bytes < rest)
    {
        entry->replace.to_line = entry->replace.from_line + 1ULL;
        return;
    }
    const char *const before =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = args->text, .cap = entry->at - 1u, .byte = '\n');
    // the end of the line before lies inside the text, before the line
    const embed_word start = (before != EMBED_NULL) ? ((embed_word)(before - args->text) + 1u) : 0u;
    entry->replace.from_line -= 1ULL;
    entry->replace.from_column = game_inspector_units(args->text + start, (entry->at - 1u) - start);
    entry->replace.to_column = game_inspector_units(line, bytes);
}

int game_shape_placed(const GameShapeCfg *args)
{
    GameShapeEntry entry = shape_entry(args);
    return (args->line != 0u) && shape_sent(args->key, &entry, shape_place_read, args->drag);
}

int game_shape_added(const GameShapeCfg *args)
{
    GameShapeEntry entry = shape_entry(args);
    return (args->line != 0u) && shape_sent(args->key, &entry, shape_add_read, R2D_TEXT_ALONE);
}

int game_shape_cut(const GameShapeCfg *args)
{
    GameShapeEntry entry = shape_entry(args);
    return (args->line != 0u) && shape_sent(args->key, &entry, shape_cut_read, R2D_TEXT_ALONE);
}
