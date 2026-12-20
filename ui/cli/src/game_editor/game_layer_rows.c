// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_layer_rows.c: the rows of the layers of the map of the room (game_layer_rows.h). The places of the keys come
// from the keys of the map (map_keys.c), in bytes of its text. The rows are a static table at REDDO2D_MAP_KEYS for each
// of REDDO2D_MAP_LAYERS layers.
//
// The write copies the write of the inspector (game_inspector.c). It finds the line and the UTF-16 unit of each end of
// its span. Then it sends one replace, and the view takes it as one step of the undo
#include "game_layer_rows.h"

#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/reddo/reddo2d/answer.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_inspector.h"
#include "game_texts.h"
#include "memoria_operor/memoria_operor.h"

// the rows of the layers: the keys of each layer of the map
#define GAME_LAYER_ROWS_ROWS (REDDO2D_MAP_LAYERS * REDDO2D_MAP_KEYS)

// a key and its value as a write puts them, with quotes or an equals sign, and the 0 at the end
#define GAME_LAYER_ROWS_PUT_BYTES (CLI_GAME_EDITOR_VALUE_BYTES + 64u)

// A row of a layer: the row as the window shows it, then its name, the name of the layer and of its key
typedef struct
{
    CliGameEditorRow shown;
    char name[CLI_GAME_EDITOR_VALUE_BYTES];
} GameLayerRowsRow;

// The rows of the layers and their count. Then the place of each key in the text of the map, and the whole path
// of the map
typedef struct
{
    GameLayerRowsRow rows[GAME_LAYER_ROWS_ROWS];
    unsigned int count;
    Reddo2dMapKey keys[GAME_LAYER_ROWS_ROWS];
    char path[REDDO2D_MAP_PATH_BYTES];
} GameLayerRows;

// The write of a row, laid against the text of the view of the map inside the call that reads it. First the key and
// the value that the row shows. Then the field, the text that goes in and its bytes. Then the line and the unit of
// each end of the span that the text replaces. Last, whether a write is ready
typedef struct
{
    const Reddo2dMapKey *key;
    const CliGameEditorRow *shown;
    const char *field;
    unsigned int field_length;
    char put[GAME_LAYER_ROWS_PUT_BYTES];
    unsigned long long length;
    Position from;
    Position to;
    int ready;
} GameLayerRowsEntry;

static GameLayerRows s_layer_rows;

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

// The row `row` of the key `key` of the layer named `layer`, read from the text of the map at `text`. A name or a value
// past its bound refuses the row, and its value holds the reason
static void layers_row_read(GameLayerRowsRow *row, const Reddo2dMapKey *key, const char *layer, const char *text)
{
    VerbaLinea name = mmgr_line_over(row->name, sizeof(row->name));
    mmgr_line_put(&name, layer);
    mmgr_line_ch(&name, ' ');
    mmgr_line_put(&name, key->key);
    const int named = mmgr_line_finish(&name) != 0u;
    const int fits = named && (key->length < CLI_GAME_EDITOR_VALUE_BYTES);
    const char *const reason =
        EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_TEXT_LONG, .game = 1u);
    const char *const value = fits ? text + key->at : reason;
    // a reason of reddo2d is far below the bound of a value
    const unsigned int bytes = fits ? (key->given ? key->length : 0u)
                                    : (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = reason,
                                                               .cap = CLI_GAME_EDITOR_VALUE_BYTES - 1u);
    // the place of a key is inside the text of the map, whose line count is far inside an unsigned int
    const unsigned int line = (unsigned int)layers_place(text, key->given ? key->at : key->from).line + 1u;
    row->shown = (CliGameEditorRow){
        .key = named ? row->name : key->key, .line = line, .given = key->given, .keyed = 1u, .refused = fits ? 0u : 1u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row->shown.value, .src = value, .bytes = bytes);
    row->shown.value[bytes] = '\0';
    row->shown.length = bytes;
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
                   .layers_out = &layers, .owner = g_game_editor_owner);
    const Reddo2dMap *const map = &play->maps[args->room];
    const unsigned int shown = ((answer == REDDO2D_READ) && (layers == map->layers_count)) ? layers : 0u;
    for (unsigned int row = 0u; row < (shown * REDDO2D_MAP_KEYS); row += 1u)
    {
        layers_row_read(&s_layer_rows.rows[row], &s_layer_rows.keys[row], map->layers[row / REDDO2D_MAP_KEYS].name,
                        text);
    }
    s_layer_rows.count = shown * REDDO2D_MAP_KEYS;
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
    *args->row_out = s_layer_rows.rows[args->index].shown;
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

// The write of a row laid against the text of the view of the map. The text must still hold the value of the row at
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

int game_layer_rows_entered(const GameLayerRowsCfg *args)
{
    if ((args->index >= s_layer_rows.count) ||
        ((s_layer_rows.keys[args->index].given == 0u) && (args->field_length == 0u)))
    {
        return 0;
    }
    char key[GAME_TEXTS_KEY_BYTES];
    if (!game_texts_opened(&(GameTextsCfg){.path = s_layer_rows.path, .key_out = key}))
    {
        return 0;
    }
    GameLayerRowsEntry entry = {.key = &s_layer_rows.keys[args->index],
                                .shown = &s_layer_rows.rows[args->index].shown,
                                .field = args->field,
                                .field_length = args->field_length};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = layers_entry_read, .context = &entry);
    if (!entry.ready)
    {
        return 0;
    }
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = entry.put,
                                .length = entry.length,
                                .from = entry.from,
                                .to = entry.to,
                                .drag = VIEW_DRAG_NONE};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) != 0;
}
