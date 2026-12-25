// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_layer_rows.c: the calls of game_layer_rows.h, with the steps that only they take
#include "game_layer_rows.h"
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
#include "game_inspector.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the bytes that begin the text of a layer: an element of TMX or an object of TMJ
static const char s_layer_heads[] = "<{";

// the digits of an order
static const char s_digits[] = "0123456789";

static Position layers_place(const char *text, unsigned int byte);
static void layers_span(GameLayerRowsEntry *entry, unsigned int *from, unsigned int *to);
static int layers_held(const char *text, unsigned long long length, unsigned int from, unsigned int to);
static unsigned int layers_copied(char *put, unsigned int at, const char *text, unsigned int from, unsigned int to);

// The line of the byte `byte` of `text`, from 0, and its UTF-16 unit in that line. The walk jumps from each line end
// to the next with chr
static Position layers_place(const char *text, unsigned int byte)
{
    unsigned int start = 0u;
    unsigned long long line = 0ULL;
    const char *end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = byte, .byte = '\n');
    while (end != NULL)
    {
        line += 1ULL;
        // a place inside the text of a map, whose length is an unsigned int
        start = (unsigned int)(end - text) + 1u;
        end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + start, .cap = byte - start, .byte = '\n');
    }
    return (Position){line, game_inspector_units(text + start, byte - start)};
}

// The row `row` of the key `key` of a layer, read from the text of the map at `text`. A value past its bound refuses
// the row, and its value holds the reason
void game_layers_row_read(R2dGameEditorRow *row, const Reddo2dMapKey *key, const char *text)
{
    const int fits = key->length < R2D_GAME_EDITOR_VALUE_BYTES;
    const char *const reason =
        EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_TEXT_LONG, .game = 1u);
    const char *const value = fits ? text + key->at : reason;
    // a reason of reddo2d is far below the bound of a value
    const unsigned int bytes = fits ? (key->given ? key->length : 0u)
                                    : (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = reason,
                                                               .cap = R2D_GAME_EDITOR_VALUE_BYTES - 1u);
    // the place of a key is inside the text of the map, whose line count is far inside an unsigned int
    const unsigned int line = (unsigned int)layers_place(text, key->given ? key->at : key->from).line + 1u;
    *row =
        (R2dGameEditorRow){.key = key->key, .line = line, .given = key->given, .keyed = 1u, .refused = fits ? 0u : 1u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row->value, .src = value, .bytes = bytes);
    row->value[bytes] = '\0';
    row->length = bytes;
}

// The row `row` of the order of the layer at `place`, read from the text of the map at `text`. Its value
// is the place of the layer among its siblings
void game_layers_order_read(R2dGameEditorRow *row, const Reddo2dMapLayerPlace *place, const char *text)
{
    // the place of a layer is inside the text of the map, whose line count is far inside an unsigned int
    const unsigned int line = (unsigned int)layers_place(text, place->from).line + 1u;
    *row = (R2dGameEditorRow){.key = "order", .line = line, .given = 1u, .keyed = 1u};
    VerbaLinea value = mmgr_line_over(row->value, sizeof(row->value));
    mmgr_line_decimal(&value, place->place, 1u);
    // the digits of a place below REDDO2D_MAP_LAYERS
    row->length = (unsigned int)mmgr_line_finish(&value);
}

// The span of the write and the text that goes there, in bytes of the text of the map. A value that the file gives
// takes the field, and an empty field takes out the key. A value that the file does not give goes in as an attribute
// of TMX or a member of TMJ. A color of TMJ goes in between the quotes of a string
static void layers_span(GameLayerRowsEntry *entry, unsigned int *from, unsigned int *to)
{
    const Reddo2dMapKey *const key = entry->key;
    const int empty = entry->field_length == 0u;
    VerbaLinea put = mmgr_line_over(entry->put, sizeof(entry->put));
    *from = (key->given && !empty) ? key->at : key->from;
    *to = key->given ? (empty ? key->to : (key->at + key->length)) : key->from;
    if (!key->given)
    {
        mmgr_line_put(&put, key->json ? "\"" : " ");
        mmgr_line_put(&put, key->key);
        mmgr_line_put(&put, key->json ? "\":" : "=\"");
    }
    if (!empty)
    {
        mmgr_line_put(&put, key->quoted ? "\"" : "");
        mmgr_line_put(&put, entry->field);
        mmgr_line_put(&put, key->quoted ? "\"" : "");
    }
    if (!key->given)
    {
        mmgr_line_put(&put, key->json ? "," : "\"");
    }
    entry->length = mmgr_line_finish(&put);
}

// The write of a key laid against the text of the view of the map. The text must still hold the value of the row at
// its place, else no write follows
void game_layers_entry_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the row
    GameLayerRowsEntry *const entry = (GameLayerRowsEntry *)args->context;
    const Reddo2dMapKey *const key = entry->key;
    const unsigned int end = key->given ? key->to : key->from;
    if ((end > args->length) || (key->given && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text + key->at,
                                                           .other = entry->shown->value, .bytes = key->length) != 0)))
    {
        return;
    }
    unsigned int from = 0u;
    unsigned int to = 0u;
    layers_span(entry, &from, &to);
    entry->from = layers_place(args->text, from);
    entry->to = layers_place(args->text, to);
    entry->ready = 1;
}

// whether the bytes from `from` to the byte before `to` of the `length` bytes at `text` hold the text of a layer
static int layers_held(const char *text, unsigned long long length, unsigned int from, unsigned int to)
{
    // Explicit cast reads the first byte of the layer as the unsigned byte that chr seeks
    return (to <= length) && (from < to) &&
           (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_layer_heads, .cap = sizeof(s_layer_heads) - 1u,
                       .byte = (uint8_t)text[from]) != NULL);
}

// The bytes from `from` to the byte before `to` of `text` put at `at` of the cell `put`. The answer is the place after
static unsigned int layers_copied(char *put, unsigned int at, const char *text, unsigned int from, unsigned int to)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = put + at, .src = text + from, .bytes = to - from);
    return at + (to - from);
}

// The move of a layer laid against the text of the view of the map. A move to a later place puts the run of siblings
// after the layer first, then the text between, then the layer. A move to an earlier place puts the layer first, then
// the text between, then the run of siblings before it. The span keeps its bytes
void game_layers_move_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the move of the layer
    GameLayerRowsMove *const move = (GameLayerRowsMove *)args->context;
    const Reddo2dMapLayerPlace *const moved = move->moved;
    const Reddo2dMapLayerPlace *const beside = move->beside;
    const Reddo2dMapLayerPlace *const target = move->target;
    const unsigned int from = move->later ? moved->from : target->from;
    const unsigned int to = move->later ? target->to : moved->to;
    if (!layers_held(args->text, args->length, moved->from, moved->to) ||
        !layers_held(args->text, args->length, target->from, target->to))
    {
        return;
    }
    move->put = g_platform_guard->temporary_buf_alloc(to - from, g_game_editor_owner);
    if (move->put == NULL)
    {
        return;
    }
    unsigned int at = 0u;
    if (move->later)
    {
        at = layers_copied(move->put, at, args->text, beside->from, target->to);
        at = layers_copied(move->put, at, args->text, moved->to, beside->from);
        at = layers_copied(move->put, at, args->text, moved->from, moved->to);
    }
    else
    {
        at = layers_copied(move->put, at, args->text, moved->from, moved->to);
        at = layers_copied(move->put, at, args->text, beside->to, moved->from);
        at = layers_copied(move->put, at, args->text, target->from, beside->to);
    }
    move->length = at;
    move->from = layers_place(args->text, from);
    move->to = layers_place(args->text, to);
}

// The `field_length` bytes at `field` read as an order into `order`. 1, or 0 for an empty field, a byte that is no
// digit, or more digits than an order has
int game_layers_order_of(const char *field, unsigned int field_length, unsigned int *order)
{
    const size_t digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = field, .cap = field_length, .other = s_digits,
                                     .other_cap = sizeof(s_digits) - 1u);
    if ((field_length == 0u) || (field_length > GAME_LAYER_ROWS_ORDER_DIGITS) || (digits != field_length))
    {
        return 0;
    }
    *order = 0u;
    for (unsigned int at = 0u; at < field_length; at += 1u)
    {
        // a digit of the field, which the span holds to 0 to 9
        *order = (*order * 10u) + (unsigned int)(field[at] - '0');
    }
    return 1;
}

// The replace of the view `key` with the `length` bytes at `text` from `from` to `to`. 1 where the view takes it
int game_layers_replaced(const char *key, const char *text, unsigned long long length, Position from, Position to)
{
    const ViewInput replaced = {
        .type = VIEW_REPLACE, .text = text, .length = length, .from = from, .to = to, .drag = VIEW_DRAG_NONE};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) != 0;
}

unsigned int game_layers_sibling(const Reddo2dMapLayerPlace *places, const unsigned int *after, unsigned int layer,
                                 unsigned int steps, int later)
{
    unsigned int target = layer;
    for (unsigned int step = 0u; (step < steps) && (target != REDDO2D_NONE); step += 1u)
    {
        target = later ? after[target] : places[target].before;
    }
    return target;
}
