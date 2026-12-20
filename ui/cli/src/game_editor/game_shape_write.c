// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_shape_write.c: the changes of the text that the shapes and the instance drag give (game_shape.h). Each change
// reads its line inside the call that reads the text, then goes to the view as one replace. The replace copies the
// write of the inspector (game_inspector.c)
#include "game_inspector.h"
#include "game_shape.h"

#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a new line of a point: its statement and its owner, its place, and the gaps
#define GAME_SHAPE_LINE_BYTES ((2u * REDDO2D_CHAIN_BYTES) + CLI_GAME_EDITOR_LINE_BYTES)

// A change of the text, laid against a line inside the call that reads the text. First the place of the line, and the
// place of a point in whole pixels of the game. Then the text that goes in and its bytes. Then the span that the text
// replaces, in lines from 0 and UTF-16 units. Last, whether the change is ready
typedef struct
{
    unsigned int at;
    long long x;
    long long y;
    char put[GAME_SHAPE_LINE_BYTES];
    unsigned long long length;
    unsigned long long from_line;
    unsigned long long from_column;
    unsigned long long to_line;
    unsigned long long to_column;
    int ready;
} GameShapeEntry;

// the bytes that part the words of a line
static const char s_gaps[] = " \t\r";

// the bytes of the run of gaps at the start of the `bytes` bytes at `text`
static size_t shape_gap(const char *text, size_t bytes)
{
    return EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = bytes, .other = s_gaps,
                      .other_cap = sizeof(s_gaps) - 1u);
}

// the bytes of the word at the start of the `bytes` bytes at `text`
static size_t shape_word(const char *text, size_t bytes)
{
    return EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = bytes, .other = s_gaps,
                      .other_cap = sizeof(s_gaps) - 1u);
}

// the bytes of the line at the start of the `bytes` bytes at `text`, without its end
static size_t shape_line_bytes(const char *text, size_t bytes)
{
    const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = bytes, .byte = '\n');
    // the end of a line is inside the text, after its start
    return (end != NULL) ? (size_t)(end - text) : bytes;
}

// `pixels` of the window in whole pixels of the game at the scale `scale`, rounded down
static long long shape_in_game(int pixels, unsigned int scale)
{
    const long long whole_scale = (scale != 0u) ? (long long)scale : 1LL;
    const long long whole = pixels / whole_scale;
    return ((pixels < 0) && ((whole * whole_scale) != pixels)) ? (whole - 1LL) : whole;
}

// The change of `args` laid against its line: the place of the line in the text, and its new place in whole pixels
static GameShapeEntry shape_entry(const GameShapeCfg *args)
{
    return (GameShapeEntry){.at = args->at,
                            .x = args->place_x + shape_in_game(args->x, args->scale),
                            .y = args->place_y + shape_in_game(args->y, args->scale),
                            .from_line = (unsigned long long)args->line - 1ULL,
                            .to_line = (unsigned long long)args->line - 1ULL};
}

// the change `entry` read against the text of the view `key` by `each`, then sent as one replace with the drag `drag`
static int shape_sent(const char *key, GameShapeEntry *entry, void (*each)(const EachTextLengthCfg *args),
                      unsigned int drag)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = each, .context = entry);
    if (!entry->ready)
    {
        return 0;
    }
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = entry->put,
                                .length = entry->length,
                                .from = {entry->from_line, entry->from_column},
                                .to = {entry->to_line, entry->to_column},
                                .drag = drag};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) != 0;
}

// The new place of a point or an instance laid against its line, inside the call that reads the text. The line holds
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
    const size_t bytes = shape_line_bytes(line, (size_t)(args->length - entry->at));
    size_t at = shape_word(line, bytes);
    at += shape_gap(line + at, bytes - at);
    at += shape_word(line + at, bytes - at);
    at += shape_gap(line + at, bytes - at);
    const size_t from = at;
    at += shape_word(line + at, bytes - at);
    at += shape_gap(line + at, bytes - at);
    at += shape_word(line + at, bytes - at);
    VerbaLinea put = mmgr_line_over(entry->put, GAME_SHAPE_LINE_BYTES);
    mmgr_line_decimal_signed(&put, entry->x);
    mmgr_line_ch(&put, ' ');
    mmgr_line_decimal_signed(&put, entry->y);
    entry->length = mmgr_line_finish(&put);
    entry->from_column = game_inspector_units(line, from);
    entry->to_column = game_inspector_units(line, at);
    entry->ready =
        ((at - from) != entry->length) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line + from, .other = entry->put,
                                                      .bytes = (embed_word)entry->length) != 0);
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
    const size_t bytes = shape_line_bytes(line, (size_t)(args->length - entry->at));
    size_t names = shape_word(line, bytes);
    names += shape_gap(line + names, bytes - names);
    names += shape_word(line + names, bytes - names);
    VerbaLinea put = mmgr_line_over(entry->put, GAME_SHAPE_LINE_BYTES);
    mmgr_line_ch(&put, '\n');
    mmgr_line_put_n(&put, line, names);
    mmgr_line_ch(&put, ' ');
    mmgr_line_decimal_signed(&put, entry->x);
    mmgr_line_ch(&put, ' ');
    mmgr_line_decimal_signed(&put, entry->y);
    entry->length = mmgr_line_finish(&put);
    entry->from_column = game_inspector_units(line, bytes);
    entry->to_column = entry->from_column;
    entry->ready = 1;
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
    const size_t rest = (size_t)(args->length - entry->at);
    const size_t bytes = shape_line_bytes(line, rest);
    entry->length = 0ULL;
    entry->from_column = 0ULL;
    entry->to_column = 0ULL;
    entry->ready = 1;
    if (bytes < rest)
    {
        entry->to_line = entry->from_line + 1ULL;
        return;
    }
    const char *const before =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = args->text, .cap = entry->at - 1u, .byte = '\n');
    // the end of the line before lies inside the text, before the line
    const size_t start = (before != NULL) ? ((size_t)(before - args->text) + 1u) : 0u;
    entry->from_line -= 1ULL;
    entry->from_column = game_inspector_units(args->text + start, (entry->at - 1u) - start);
    entry->to_column = game_inspector_units(line, bytes);
}

int game_shape_placed(const GameShapeCfg *args)
{
    GameShapeEntry entry = shape_entry(args);
    return (args->line != 0u) && shape_sent(args->key, &entry, shape_place_read, args->drag);
}

int game_shape_added(const GameShapeCfg *args)
{
    GameShapeEntry entry = shape_entry(args);
    return (args->line != 0u) && shape_sent(args->key, &entry, shape_add_read, VIEW_DRAG_NONE);
}

int game_shape_cut(const GameShapeCfg *args)
{
    GameShapeEntry entry = shape_entry(args);
    return (args->line != 0u) && shape_sent(args->key, &entry, shape_cut_read, VIEW_DRAG_NONE);
}
