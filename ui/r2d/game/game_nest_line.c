// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nest_line.c: the calls of game_nest_line.h, with the steps that only they take
#include "game_nest_line.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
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
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the rows of the words by their place: the object, x and y. The keys come after them
#define NEST_PLACES 3u

#define NEST_PARENT (NEST_PLACES + REDDO2D_PLACEMENT_PARENT)

#define NEST_NAME (NEST_PLACES + REDDO2D_PLACEMENT_NAME)

// the changes of a line: its values, then its parent and its name
#define NEST_CHANGE_PARENT GAME_TOOL_VALUES

#define NEST_CHANGE_NAME (GAME_TOOL_VALUES + 1u)

#define NEST_CHANGES (GAME_TOOL_VALUES + 2u)

// the least change of a value that the write of a number shows
#define NEST_LEAST 0.0005

// the row of each value of GAME_TOOL_* among the words of the line, then those of the parent and the name
static const unsigned int s_rows[NEST_CHANGES] = {1u,
                                                  2u,
                                                  NEST_PLACES + REDDO2D_PLACEMENT_IMAGE_XSCALE,
                                                  NEST_PLACES + REDDO2D_PLACEMENT_IMAGE_YSCALE,
                                                  NEST_PLACES + REDDO2D_PLACEMENT_IMAGE_ANGLE,
                                                  NEST_PARENT,
                                                  NEST_NAME};

// a change of a word that the line has: its place among the changes, and the span of the text that it replaces
typedef struct
{
    unsigned int change;
    unsigned int from;
    unsigned int to;
} NestSpan;

static int nest_changes(const GameNestEdit *edit, unsigned int change);
static NestSpan nest_span(const GameNestLineCfg *args, const Reddo2dGameKey *key, unsigned int change);
static void nest_value_put(const GameNestLineCfg *args, unsigned int change);
static unsigned int nest_spans(const GameNestLineCfg *args, const Reddo2dGameKey *keys, NestSpan *spans);
static unsigned int nest_last(const GameNestLineCfg *args, const Reddo2dGameKey *keys, unsigned int count);
static void nest_key_put(VerbaLinea *out, const char *key);

// 1 where `edit` has the change `change`
static int nest_changes(const GameNestEdit *edit, unsigned int change)
{
    const int named = (change == NEST_CHANGE_NAME) ? (edit->name != NULL) : (edit->parented != 0u);
    return (change < GAME_TOOL_VALUES) ? (int)((edit->written >> change) & 1u) : named;
}

// The span of the word of the key `key` for the change `change`. A parent that goes out of the line takes its key with
// it, from the blank before the key
static NestSpan nest_span(const GameNestLineCfg *args, const Reddo2dGameKey *key, unsigned int change)
{
    const StatementWord word = {args->text + key->at, key->length};
    // each place is inside the text, whose length is an unsigned int
    NestSpan span = {.change = change,
                     .from = (unsigned int)(statement_word_from(args->text, word) - args->text),
                     .to = (unsigned int)(statement_word_end(args->text + args->length, word) - args->text)};
    // the key stands after other words of the line, and a blank is before it
    const int out = (change == NEST_CHANGE_PARENT) && (args->edit->parent == NULL);
    span.from = out ? (key->from - 1u) : span.from;
    return span;
}

// the value, the parent or the name of the change `change` onto the line
static void nest_value_put(const GameNestLineCfg *args, unsigned int change)
{
    if (change < GAME_TOOL_VALUES)
    {
        statement_value_put(args->out, args->edit->value[change]);
    }
    else if (change == NEST_CHANGE_NAME)
    {
        statement_name_put(args->out, args->edit->name);
    }
    else if (args->edit->parent != NULL)
    {
        statement_name_put(args->out, args->edit->parent);
    }
}

// The spans of the changes whose words the line has into `spans`, in the order of the text. The answer is their count
static unsigned int nest_spans(const GameNestLineCfg *args, const Reddo2dGameKey *keys, NestSpan *spans)
{
    unsigned int count = 0u;
    unsigned int past = 0u;
    for (unsigned int turn = 0u; turn < NEST_CHANGES; turn += 1u)
    {
        unsigned int next = NEST_CHANGES;
        for (unsigned int change = 0u; change < NEST_CHANGES; change += 1u)
        {
            const Reddo2dGameKey *const key = &keys[s_rows[change]];
            const int goes = nest_changes(args->edit, change) && (key->at != REDDO2D_NONE) && (key->at > past);
            next = (goes && ((next == NEST_CHANGES) || (key->at < keys[s_rows[next]].at))) ? change : next;
        }
        if (next != NEST_CHANGES)
        {
            spans[count] = nest_span(args, &keys[s_rows[next]], next);
            count += 1u;
            past = keys[s_rows[next]].at;
        }
    }
    return count;
}

// the place past the last word of the line whose words are the `count` keys at `keys`
static unsigned int nest_last(const GameNestLineCfg *args, const Reddo2dGameKey *keys, unsigned int count)
{
    unsigned int last = 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const int given = keys[row].at != REDDO2D_NONE;
        const StatementWord word = {args->text + (given ? keys[row].at : 0u), keys[row].length};
        // the end of a word is inside the text, whose length is an unsigned int
        const unsigned int past =
            given ? (unsigned int)(statement_word_end(args->text + args->length, word) - args->text) : 0u;
        last = (past > last) ? past : last;
    }
    return last;
}

// the key `key` with the blanks round it onto `out`
static void nest_key_put(VerbaLinea *out, const char *key)
{
    mmgr_line_ch(out, ' ');
    mmgr_line_put(out, key);
    mmgr_line_ch(out, ' ');
}

unsigned int game_nest_line_end(const GameNestLineCfg *args)
{
    const char *const start = args->text + args->at;
    const char *const end =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = start, .cap = args->length - args->at, .byte = '\n');
    // the end is inside the text, whose length is an unsigned int
    return (end != NULL) ? (unsigned int)(end - args->text) : args->length;
}

int game_nest_line_put(const GameNestLineCfg *args)
{
    const unsigned int begin = (args->game != NULL) ? args->game->placements[args->index].at : args->at;
    Reddo2dGameKey keys[REDDO2D_GAME_KEYS];
    unsigned int count = 0u;
    const int reads = (begin < args->length) &&
                      (EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = args->text, .length = args->length,
                                  .at = begin, .keys_out = keys, .keys_count_out = &count) == REDDO2D_READ);
    // a line of another statement stands there after an edit that the editor did not read yet
    if (!reads || (count != (NEST_PLACES + REDDO2D_PLACEMENT_KEYS)) || (keys[s_rows[GAME_TOOL_Y]].at == REDDO2D_NONE))
    {
        return 0;
    }
    NestSpan spans[NEST_CHANGES];
    const unsigned int spans_count = nest_spans(args, keys, spans);
    unsigned int at = begin;
    for (unsigned int span = 0u; span < spans_count; span += 1u)
    {
        mmgr_line_put_n(args->out, args->text + at, spans[span].from - at);
        nest_value_put(args, spans[span].change);
        at = spans[span].to;
    }
    const unsigned int last = nest_last(args, keys, count);
    mmgr_line_put_n(args->out, args->text + at, last - at);
    if ((args->edit->name != NULL) && (keys[NEST_NAME].at == REDDO2D_NONE))
    {
        nest_key_put(args->out, keys[NEST_NAME].key);
        statement_name_put(args->out, args->edit->name);
    }
    if ((args->edit->parented != 0u) && (args->edit->parent != NULL) && (keys[NEST_PARENT].at == REDDO2D_NONE))
    {
        nest_key_put(args->out, keys[NEST_PARENT].key);
        statement_name_put(args->out, args->edit->parent);
    }
    // the place across and the place down are words of each line
    for (unsigned int value = GAME_TOOL_XSCALE; value < GAME_TOOL_VALUES; value += 1u)
    {
        if (nest_changes(args->edit, value) && (keys[s_rows[value]].at == REDDO2D_NONE))
        {
            nest_key_put(args->out, keys[s_rows[value]].key);
            nest_value_put(args, value);
        }
    }
    const unsigned int end =
        EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = args->length, .at = begin);
    mmgr_line_put_n(args->out, args->text + last, end - last);
    return 1;
}

void game_nest_line_moved(const GameNestLineCfg *args)
{
    const Reddo2dTransform *const now = args->now;
    const Reddo2dTransform *const before = args->before;
    const embed_i32 values[GAME_TOOL_VALUES] = {now->x, now->y, now->xscale, now->yscale, now->angle};
    const embed_i32 old[GAME_TOOL_VALUES] = {before->x, before->y, before->xscale, before->yscale, before->angle};
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        args->edit_out->value[value] = (double)values[value] / 65536.0;
        const double change = args->edit_out->value[value] - ((double)old[value] / 65536.0);
        args->edit_out->written |= (arith_abs(change) >= NEST_LEAST) ? (1u << value) : 0u;
    }
}

int game_nest_line_named(const GameNestLineCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->base, .cap = REDDO2D_CHAIN_BYTES);
    const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = args->base, .cap = length, .byte = '.');
    const char *const link = (dot != NULL) ? (dot + 1) : args->base;
    const size_t letters = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = link, .cap = REDDO2D_CHAIN_BYTES);
    // The greatest number after the link and a `_` among the names of the instances, and whether one has the link
    // alone. A number past the count of the instances cannot be in the way of a number up to that count
    unsigned long long greatest = 0ULL;
    int free = 1;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const char *const name = game->placements[at].name;
        const int begins =
            EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = link, .bytes = (embed_word)letters) == 0;
        free = free && !(begins && (name[letters] == '\0'));
        if (begins && (name[letters] == '_'))
        {
            unsigned long long end = 0ULL;
            const unsigned long long size =
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
            const unsigned long long number = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = name,
                                                         .at = letters + 1u, .size = size, .end = &end);
            const int counts = (end == size) && (number <= game->count.placements);
            greatest = (counts && (number > greatest)) ? number : greatest;
        }
    }
    VerbaLinea line = mmgr_line_over(args->name_out, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, link);
    if (!free)
    {
        mmgr_line_ch(&line, '_');
        mmgr_line_decimal(&line, greatest + 1ULL, 1u);
    }
    return mmgr_line_finish(&line) != 0u;
}
