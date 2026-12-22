// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_layer_rows.c: the rows of the layers of the map of the room (game_layer_rows.h). The places of the keys and of
// the layers come from the keys of the map (map_keys.c), in bytes of its text. The rows are a static table at
// GAME_LAYER_ROWS_EACH for each of REDDO2D_MAP_LAYERS layers: the order of the layer, then its keys.
//
// The write copies the write of the inspector (game_inspector.c). It finds the line and the UTF-16 unit of each end of
// its span. Then it sends one replace, and the view takes it as one step of the undo. A move of a layer takes its text
// to the place of another layer with the same parent. The text of the span goes into one cell on the temporary tier,
// and the write gives the cell back
#include "game_layer_rows.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_inspector.h"
#include "game_texts.h"
#include "memoria_operor/memoria_operor.h"

// the rows of a layer: its order, then its keys
#define GAME_LAYER_ROWS_EACH (REDDO2D_MAP_KEYS + 1u)

// the rows of the layers of the map
#define GAME_LAYER_ROWS_ROWS (REDDO2D_MAP_LAYERS * GAME_LAYER_ROWS_EACH)

// a key and its value as a write puts them, with quotes or an equals sign, and the 0 at the end
#define GAME_LAYER_ROWS_PUT_BYTES (R2D_GAME_EDITOR_VALUE_BYTES + 64u)

// the most digits of an order, which is below REDDO2D_MAP_LAYERS
#define GAME_LAYER_ROWS_ORDER_DIGITS 2u

_Static_assert(REDDO2D_MAP_LAYERS <= 100u, "an order of a layer fits GAME_LAYER_ROWS_ORDER_DIGITS digits");

// A row of a layer: the row as the window shows it, then its name, the name of the layer and of its key
typedef struct
{
    R2dGameEditorRow shown;
    char name[R2D_GAME_EDITOR_VALUE_BYTES];
} GameLayerRowsRow;

// The rows of the layers, the first row on show and the count of those on show. Then the place of each key and of each
// layer in the text of the map, and the layer after each layer among its siblings. Last, the whole path of the map
typedef struct
{
    GameLayerRowsRow rows[GAME_LAYER_ROWS_ROWS];
    unsigned int first;
    unsigned int count;
    Reddo2dMapKey keys[REDDO2D_MAP_LAYERS * REDDO2D_MAP_KEYS];
    Reddo2dMapLayerPlace places[REDDO2D_MAP_LAYERS];
    unsigned int after[REDDO2D_MAP_LAYERS];
    char path[REDDO2D_MAP_PATH_BYTES];
} GameLayerRows;

// The write of a key, laid against the text of the view of the map inside the call that reads it. First the key and
// the value that the row shows. Then the field, the text that goes in and its bytes. Then the line and the unit of
// each end of the span that the text replaces. Last, whether a write is ready
typedef struct
{
    const Reddo2dMapKey *key;
    const R2dGameEditorRow *shown;
    const char *field;
    unsigned int field_length;
    char put[GAME_LAYER_ROWS_PUT_BYTES];
    unsigned long long length;
    Position from;
    Position to;
    int ready;
} GameLayerRowsEntry;

// The move of a layer, laid against the text of the view of the map inside the call that reads it. First the layer
// that moves, its sibling beside it toward the target, and the target. Then whether it moves to a later place. Then
// the cell of the text of the span and its bytes, and the line and the unit of each end of the span
typedef struct
{
    const Reddo2dMapLayerPlace *moved;
    const Reddo2dMapLayerPlace *beside;
    const Reddo2dMapLayerPlace *target;
    int later;
    char *put;
    unsigned int length;
    Position from;
    Position to;
} GameLayerRowsMove;

static GameLayerRows s_layer_rows;

// the bytes that begin the text of a layer: an element of TMX or an object of TMJ
static const char s_layer_heads[] = "<{";

// the digits of an order
static const char s_digits[] = "0123456789";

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

// The name of the row `row`: the name of the layer `layer`, a blank and the name `key`. A layer of NULL leaves the
// name `key` alone. 1, or 0 past its bound
static int layers_named(GameLayerRowsRow *row, const char *layer, const char *key)
{
    VerbaLinea name = mmgr_line_over(row->name, sizeof(row->name));
    if (layer != NULL)
    {
        mmgr_line_put(&name, layer);
        mmgr_line_ch(&name, ' ');
    }
    mmgr_line_put(&name, key);
    return mmgr_line_finish(&name) != 0u;
}

// The row `row` of the key `key` of the layer named `layer`, read from the text of the map at `text`. A name or a value
// past its bound refuses the row, and its value holds the reason
static void layers_row_read(GameLayerRowsRow *row, const Reddo2dMapKey *key, const char *layer, const char *text)
{
    const int named = layers_named(row, layer, key->key);
    const int fits = named && (key->length < R2D_GAME_EDITOR_VALUE_BYTES);
    const char *const reason =
        EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_TEXT_LONG, .game = 1u);
    const char *const value = fits ? text + key->at : reason;
    // a reason of reddo2d is far below the bound of a value
    const unsigned int bytes = fits ? (key->given ? key->length : 0u)
                                    : (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = reason,
                                                               .cap = R2D_GAME_EDITOR_VALUE_BYTES - 1u);
    // the place of a key is inside the text of the map, whose line count is far inside an unsigned int
    const unsigned int line = (unsigned int)layers_place(text, key->given ? key->at : key->from).line + 1u;
    row->shown = (R2dGameEditorRow){
        .key = named ? row->name : key->key, .line = line, .given = key->given, .keyed = 1u, .refused = fits ? 0u : 1u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row->shown.value, .src = value, .bytes = bytes);
    row->shown.value[bytes] = '\0';
    row->shown.length = bytes;
}

// The row `row` of the order of the layer named `layer` at `place`, read from the text of the map at `text`. Its value
// is the place of the layer among its siblings
static void layers_order_read(GameLayerRowsRow *row, const Reddo2dMapLayerPlace *place, const char *layer,
                              const char *text)
{
    const int named = layers_named(row, layer, "order");
    // the place of a layer is inside the text of the map, whose line count is far inside an unsigned int
    const unsigned int line = (unsigned int)layers_place(text, place->from).line + 1u;
    row->shown = (R2dGameEditorRow){.key = named ? row->name : "order", .line = line, .given = 1u, .keyed = 1u};
    VerbaLinea value = mmgr_line_over(row->shown.value, sizeof(row->shown.value));
    mmgr_line_decimal(&value, place->place, 1u);
    // the digits of a place below REDDO2D_MAP_LAYERS
    row->shown.length = (unsigned int)mmgr_line_finish(&value);
}

void game_layer_rows_read(const GameLayerRowsCfg *args)
{
    s_layer_rows.count = 0u;
    const Reddo2dPlay *const play = args->play_read;
    if ((play == NULL) || (args->room >= play->game.count.maps) ||
        (EMBED_CALL(reddo2d_play.beside, Reddo2dPlayCfg, .path = play->game_path,
                    .name = play->game.maps[args->room].path, .path_out = s_layer_rows.path) != REDDO2D_READ))
    {
        return;
    }
    char *text = NULL;
    unsigned int length = 0u;
    if (EMBED_CALL(reddo2d_play.text_read, Reddo2dPlayCfg, .play_read = play, .path = s_layer_rows.path,
                   .owner = g_game_editor_owner, .text_out = &text, .length_out = &length) != REDDO2D_READ)
    {
        return;
    }
    unsigned int layers = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_map.keys, Reddo2dMapCfg, .text = text, .length = length, .keys_out = s_layer_rows.keys,
                   .places_out = s_layer_rows.places, .layers_out = &layers, .owner = g_game_editor_owner);
    const Reddo2dMap *const map = &play->maps[args->room];
    const unsigned int shown = ((answer == REDDO2D_READ) && (layers == map->layers_count)) ? layers : 0u;
    for (unsigned int layer = 0u; layer < shown; layer += 1u)
    {
        const char *const name = (args->layer == REDDO2D_NONE) ? map->layers[layer].name : NULL;
        GameLayerRowsRow *const rows = &s_layer_rows.rows[layer * GAME_LAYER_ROWS_EACH];
        layers_order_read(&rows[0], &s_layer_rows.places[layer], name, text);
        for (unsigned int key = 0u; key < REDDO2D_MAP_KEYS; key += 1u)
        {
            layers_row_read(&rows[1u + key], &s_layer_rows.keys[(layer * REDDO2D_MAP_KEYS) + key], name, text);
        }
        s_layer_rows.after[layer] = REDDO2D_NONE;
        const unsigned int before = s_layer_rows.places[layer].before;
        if (before != REDDO2D_NONE)
        {
            s_layer_rows.after[before] = layer;
        }
    }
    const int alone = args->layer < shown;
    s_layer_rows.first = alone ? (args->layer * GAME_LAYER_ROWS_EACH) : 0u;
    s_layer_rows.count = (alone ? 1u : ((args->layer == REDDO2D_NONE) ? shown : 0u)) * GAME_LAYER_ROWS_EACH;
    g_platform_guard->buf_release(text, g_game_editor_owner);
}

void game_layer_rows_cleared(const GameLayerRowsCfg *args)
{
    (void)args;
    s_layer_rows.count = 0u;
}

unsigned int game_layer_rows_count(const GameLayerRowsCfg *args)
{
    (void)args;
    return s_layer_rows.count;
}

int game_layer_rows_row(const GameLayerRowsCfg *args)
{
    if (args->index >= s_layer_rows.count)
    {
        return 0;
    }
    *args->row_out = s_layer_rows.rows[s_layer_rows.first + args->index].shown;
    return 1;
}

// The span of the write and the text that goes there, in bytes of the text of the map. A value that the file gives
// takes the field, and an empty field takes out the key. A value that the file does not give goes in as an attribute
// of TMX or a member of TMJ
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
        mmgr_line_put(&put, entry->field);
    }
    if (!key->given)
    {
        mmgr_line_put(&put, key->json ? "," : "\"");
    }
    entry->length = mmgr_line_finish(&put);
}

// The write of a key laid against the text of the view of the map. The text must still hold the value of the row at
// its place, else no write follows
static void layers_entry_read(const EachTextLengthCfg *args)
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
static void layers_move_read(const EachTextLengthCfg *args)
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
static int layers_order_of(const char *field, unsigned int field_length, unsigned int *order)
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
static int layers_replaced(const char *key, const char *text, unsigned long long length, Position from, Position to)
{
    const ViewInput replaced = {
        .type = VIEW_REPLACE, .text = text, .length = length, .from = from, .to = to, .drag = VIEW_DRAG_NONE};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) != 0;
}

// The layer `layer` moved to the place that the field gives among its siblings, in the view `key`. A place past the
// last sibling, or the place where the layer is, writes nothing
static int layers_moved(const char *key, unsigned int layer, const char *field, unsigned int field_length)
{
    unsigned int order = 0u;
    const unsigned int place = s_layer_rows.places[layer].place;
    if (!layers_order_of(field, field_length, &order) || (order == place))
    {
        return 0;
    }
    const int later = order > place;
    const unsigned int steps = later ? (order - place) : (place - order);
    unsigned int target = layer;
    for (unsigned int step = 0u; (step < steps) && (target != REDDO2D_NONE); step += 1u)
    {
        target = later ? s_layer_rows.after[target] : s_layer_rows.places[target].before;
    }
    if (target == REDDO2D_NONE)
    {
        return 0;
    }
    const unsigned int beside = later ? s_layer_rows.after[layer] : s_layer_rows.places[layer].before;
    GameLayerRowsMove move = {.moved = &s_layer_rows.places[layer],
                              .beside = &s_layer_rows.places[beside],
                              .target = &s_layer_rows.places[target],
                              .later = later};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = layers_move_read, .context = &move);
    if (move.put == NULL)
    {
        return 0;
    }
    const int written = layers_replaced(key, move.put, move.length, move.from, move.to);
    g_platform_guard->buf_release(move.put, g_game_editor_owner);
    return written;
}

int game_layer_rows_entered(const GameLayerRowsCfg *args)
{
    if (args->index >= s_layer_rows.count)
    {
        return 0;
    }
    const unsigned int row = s_layer_rows.first + args->index;
    const unsigned int layer = row / GAME_LAYER_ROWS_EACH;
    const unsigned int slot = row % GAME_LAYER_ROWS_EACH;
    const Reddo2dMapKey *const found =
        (slot == 0u) ? NULL : &s_layer_rows.keys[(layer * REDDO2D_MAP_KEYS) + (slot - 1u)];
    if ((found != NULL) && (found->given == 0u) && (args->field_length == 0u))
    {
        return 0;
    }
    char key[GAME_TEXTS_KEY_BYTES];
    if (!game_texts_opened(&(GameTextsCfg){.path = s_layer_rows.path, .key_out = key}))
    {
        return 0;
    }
    if (found == NULL)
    {
        return layers_moved(key, layer, args->field, args->field_length);
    }
    GameLayerRowsEntry entry = {
        .key = found, .shown = &s_layer_rows.rows[row].shown, .field = args->field, .field_length = args->field_length};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = layers_entry_read, .context = &entry);
    return entry.ready ? layers_replaced(key, entry.put, entry.length, entry.from, entry.to) : 0;
}
