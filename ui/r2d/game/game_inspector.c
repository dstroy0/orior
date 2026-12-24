// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector.c: the inspector of the game editor (game_inspector.h, game_editor.h). The keys of each line come from
// the read of the keys of reddo2d (game_keys.c). The rows are a static table at a bound that the build proves.
//
// The write of an edit is in game_inspector_write.c. The rows of a selection of more than one instance come from
// game_inspector_group.c
#include "game_inspector.h"
#include "game_batch.h"
#include "game_profile.h"

#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_inspector_group.h"
#include "game_inspector_write.h"
#include "game_layer_rows.h"
#include "game_live.h"
#include "game_live_rows.h"
#include "game_rename.h"
#include "game_sections.h"
#include "memoria_operor/memoria_operor.h"

// The inspector: its rows and their count, then the row of the edit, R2D_GAME_EDITOR_NONE for none. Last, the field of
// the edit and its bytes, and the answer of reddo2d that the field last refused with, REDDO2D_READ for none. Then the
// instance whose line has the first rows, REDDO2D_NONE for none, and the whole scale of the last frame. `alone` is 1
// for an edit that goes to the active instance alone. `blank` is 1 while the field of a mixed value has no change yet.
// Last, the game of the last read
typedef struct
{
    GameInspectorRow rows[R2D_GAME_EDITOR_ROWS];
    unsigned int count;
    unsigned int editing;
    char field[R2D_GAME_EDITOR_VALUE_BYTES];
    unsigned int field_length;
    unsigned int refused;
    unsigned int instance;
    unsigned int scale;
    unsigned int alone;
    unsigned int blank;
    const Reddo2dGame *game;
} GameInspector;

// the bytes that follow the first byte of a character in UTF-8, 0x80 to 0xBF
static const char s_follows[] = "\x80\x81\x82\x83\x84\x85\x86\x87\x88\x89\x8A\x8B\x8C\x8D\x8E\x8F"
                                "\x90\x91\x92\x93\x94\x95\x96\x97\x98\x99\x9A\x9B\x9C\x9D\x9E\x9F"
                                "\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7\xA8\xA9\xAA\xAB\xAC\xAD\xAE\xAF"
                                "\xB0\xB1\xB2\xB3\xB4\xB5\xB6\xB7\xB8\xB9\xBA\xBB\xBC\xBD\xBE\xBF";

// the text of a value that differs between the selected instances
static const char s_mixed[] = "\xE2\x80\x94";

// the bytes that part the words of a line, and those that end it
static const char s_gaps[] = " \t\r\n";

_Static_assert(REDDO2D_STYLES == 4u, "the words of the head rows name four blend styles");
_Static_assert(R2D_GAME_EDITOR_ROWS >= ((REDDO2D_HEAD_GAME * REDDO2D_GAME_KEYS) + 1u),
               "the rows hold each head statement and the Current Pixel Ratio");
_Static_assert(R2D_GAME_EDITOR_ROWS >= (4u * REDDO2D_GAME_KEYS), "the rows hold the four lines of a selection");

// the words before the value of each head statement that the inspector shows, at its REDDO2D_HEAD_* code
static const char *const s_head_words[REDDO2D_HEAD_GAME] = {
    "blend_style 0",      "blend_style 1", "blend_style 2", "blend_style 3", "hdr_emulation_scale",
    "light_render_scale", "crop_frame",    "grid_snapping", "filter_mode"};

static GameInspector s_inspector = {.editing = R2D_GAME_EDITOR_NONE, .instance = REDDO2D_NONE};
static Reddo2dGameKey s_keys[REDDO2D_GAME_KEYS];

// The UTF-16 units of the `bytes` bytes of UTF-8 at `text`. Each first byte of a character is one unit. A character of
// four bytes takes two units, and the three bytes that follow its first byte mark it
unsigned long long game_inspector_units(const char *text, unsigned long long bytes)
{
    unsigned long long units = 0ULL;
    unsigned long long at = 0ULL;
    while (at < bytes)
    {
        const unsigned long long firsts =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at, .cap = bytes - at, .other = s_follows,
                       .other_cap = sizeof(s_follows) - 1u);
        units += firsts;
        at += firsts;
        const unsigned long long follows = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = bytes - at,
                                                      .other = s_follows, .other_cap = sizeof(s_follows) - 1u);
        units += (follows == 3ULL) ? 1ULL : 0ULL;
        at += follows;
    }
    return units;
}

// the edit ended, and the field emptied
static void inspector_edit_ended(void)
{
    s_inspector.editing = R2D_GAME_EDITOR_NONE;
    s_inspector.field_length = 0u;
    s_inspector.field[0] = '\0';
    s_inspector.refused = REDDO2D_READ;
    s_inspector.alone = 0u;
    s_inspector.blank = 0u;
}

// The bytes of the head of the section of the line that begins at `at` of the `length` bytes at `text`. They are the
// first word of the line, and its second word too where `named` is not 0. The gaps between the words stay
static unsigned int inspector_head_bytes(const char *text, unsigned long long length, unsigned int at, int named)
{
    const char *const line = text + at;
    const unsigned long long room = length - at;
    unsigned long long bytes = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = room, .other = s_gaps,
                                          .other_cap = sizeof(s_gaps) - 1u);
    if (named)
    {
        bytes += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = line + bytes, .cap = room - bytes, .other = s_gaps,
                            .other_cap = 2u);
        bytes += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line + bytes, .cap = room - bytes, .other = s_gaps,
                            .other_cap = sizeof(s_gaps) - 1u);
    }
    // a line is inside the text of a game, whose length is an unsigned int
    return (unsigned int)bytes;
}

// The rows of the statement on the line `line` that begins at `at` of the `length` bytes at `text`, as a section of the
// kind `kind`. A line whose keys do not read adds no rows, as the read of the game refuses it first
static void inspector_line_read(const char *text, unsigned long long length, unsigned int at, unsigned int line,
                                unsigned int kind)
{
    unsigned int count = 0u;
    // the read of the game took the text, which is at most REDDO2D_FILE_BYTES
    const unsigned int answer =
        EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = text, .length = (unsigned int)length, .at = at,
                   .keys_out = s_keys, .keys_count_out = &count);
    if (answer != REDDO2D_READ)
    {
        return;
    }
    const unsigned int first = s_inspector.count;
    GameInspectorWriteCfg place = {.text = text, .length = length, .at = at, .keys = s_keys, .count = count};
    place.end = game_inspector_last(&place);
    for (unsigned int key = 0u; key < count; key += 1u)
    {
        const Reddo2dGameKey *const read = &s_keys[key];
        const unsigned int given = read->at != REDDO2D_NONE;
        GameInspectorRow *const row = &s_inspector.rows[first + key];
        const unsigned int fits = read->length < R2D_GAME_EDITOR_VALUE_BYTES;
        place.word = key;
        place.row_out = row;
        game_inspector_placed(&place);
        row->kind = kind;
        row->shown.line = line;
        row->shown.refused = (given && !fits) ? 1u : 0u;
        const char *const value = (given && fits) ? text + read->at
                                                  : ((given) ? EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg,
                                                                          .answer = REDDO2D_TEXT_LONG, .game = 1u)
                                                             : "");
        // a reason of reddo2d is far below the bound of a value
        const unsigned int bytes = (given && fits) ? read->length
                                                   : (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value,
                                                                              .cap = R2D_GAME_EDITOR_VALUE_BYTES - 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row->shown.value, .src = value, .bytes = bytes);
        row->shown.value[bytes] = '\0';
        row->shown.length = bytes;
    }
    // the second word of a head statement past the blend styles is its value, and that of each other statement is its
    // name
    const int named = (kind < (R2D_GAME_SECTION_HEAD + REDDO2D_HEAD_HDR)) || (kind >= R2D_GAME_SECTION_LAYER);
    EMBED_CALL(r2d_game_sections.added, R2dGameSectionsCfg, .kind = kind, .row = first, .text = text + at,
               .length = inspector_head_bytes(text, length, at, named));
    s_inspector.count = first + count;
}

// The rows of the head of the game, from the `length` bytes at `text`. A head statement that a line gives shows the
// rows of its line. A head statement that no line gives shows one row with no head over it, whose write adds its line
// after the statement `game`. Last comes the Current Pixel Ratio of the camera, which takes no edit
static void inspector_head_read(const Reddo2dGame *game, const char *text, unsigned long long length)
{
    const Reddo2dHeadPlace *const named = &game->head[REDDO2D_HEAD_GAME];
    if (named->line == 0u)
    {
        return;
    }
    // the place of the statement `game` is inside the text, and the bytes to the end of its line are what it holds
    const unsigned int named_end =
        named->at + (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + named->at,
                                             .cap = length - named->at, .other = s_gaps + 2, .other_cap = 2u);
    for (unsigned int head = 0u; head < REDDO2D_HEAD_GAME; head += 1u)
    {
        const Reddo2dHeadPlace *const place = &game->head[head];
        if (place->line != 0u)
        {
            inspector_line_read(text, length, place->at, place->line, R2D_GAME_SECTION_HEAD + head);
            continue;
        }
        GameInspectorRow *const row = &s_inspector.rows[s_inspector.count];
        *row = (GameInspectorRow){.shown = {.key = s_head_words[head], .line = named->line, .keyed = 1u},
                                  .line_at = named->at,
                                  .at = named_end,
                                  .from = REDDO2D_NONE,
                                  .end = named_end,
                                  .added = 1u,
                                  .kind = R2D_GAME_SECTION_NONE};
        EMBED_CALL(r2d_game_sections.added, R2dGameSectionsCfg, .kind = R2D_GAME_SECTION_NONE,
                   .row = s_inspector.count);
        s_inspector.count += 1u;
    }
    s_inspector.rows[s_inspector.count] = (GameInspectorRow){
        .shown = {.key = "Current Pixel Ratio", .line = named->line, .kind = R2D_GAME_EDITOR_ROW_VALUE},
        .line_at = named->at,
        .at = named_end,
        .from = REDDO2D_NONE,
        .end = named_end,
        .kind = R2D_GAME_SECTION_NONE};
    EMBED_CALL(r2d_game_sections.added, R2dGameSectionsCfg, .kind = R2D_GAME_SECTION_NONE, .row = s_inspector.count);
    s_inspector.count += 1u;
}

// the count of the rows: those of the game, then those of the layers
static unsigned int inspector_rows(void)
{
    return s_inspector.count + game_layer_rows_count(&(GameLayerRowsCfg){.index = 0u});
}

// 1 where an edit of the row `index` goes to each selected instance. The row is one of an instance, of its object or of
// its light, and the selection has more than one instance
static int inspector_grouped(unsigned int index)
{
    return (index < s_inspector.count) && (s_inspector.rows[index].kind <= R2D_GAME_SECTION_LIGHT) &&
           (s_inspector.instance != REDDO2D_NONE) &&
           game_inspector_group_several(&(GameInspectorGroupCfg){.game = s_inspector.game});
}

// 1 where the value of the row `index` differs between the selected instances
static int inspector_mixed(unsigned int index)
{
    return inspector_grouped(index) &&
           game_inspector_group_mixed(&(GameInspectorGroupCfg){.game = s_inspector.game,
                                                               .index = s_inspector.instance,
                                                               .kind = s_inspector.rows[index].kind,
                                                               .word = s_inspector.rows[index].word});
}

// The row `index` into `row`. The row of the Current Pixel Ratio takes the whole scale of the last frame. The value of
// a row that differs between the selected instances is a dash. 1, or 0 past the rows
static int inspector_row(unsigned int index, R2dGameEditorRow *row)
{
    if (index < s_inspector.count)
    {
        *row = s_inspector.rows[index].shown;
        if (row->kind == R2D_GAME_EDITOR_ROW_VALUE)
        {
            VerbaLinea value = mmgr_line_over(row->value, R2D_GAME_EDITOR_VALUE_BYTES);
            mmgr_line_decimal(&value, s_inspector.scale, 1u);
            // the digits of a scale are far below the bound of a value
            row->length = (unsigned int)mmgr_line_finish(&value);
        }
        const GameLiveRowsCfg live = {.index = s_inspector.instance, .row = index, .row_out = row};
        if (game_live_rows_lives(&live))
        {
            game_live_rows_shown(&live);
        }
        if (inspector_mixed(index))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row->value, .src = s_mixed, .bytes = sizeof(s_mixed));
            row->length = sizeof(s_mixed) - 1u;
            row->refused = 0u;
            row->mixed = 1u;
        }
        return 1;
    }
    return game_layer_rows_row(&(GameLayerRowsCfg){.index = index - s_inspector.count, .row_out = row});
}

// The rows of the instance `index` of the game: its line, then its object, its light and its selected point. The light
// has no rows where another selected instance has no light
static void inspector_instance_read(const GameInspectorCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    const Reddo2dObject *const object = &game->objects[placement->object];
    inspector_line_read(args->text, args->length, placement->at, placement->line, R2D_GAME_SECTION_INSTANCE);
    s_inspector.instance = args->index;
    inspector_line_read(args->text, args->length, object->at, object->line, R2D_GAME_SECTION_OBJECT);
    if ((object->lamp != REDDO2D_NONE) &&
        game_inspector_group_shares(&(GameInspectorGroupCfg){.game = game, .kind = R2D_GAME_SECTION_LIGHT}))
    {
        const Reddo2dLight *const light = &game->lights[object->lamp];
        inspector_line_read(args->text, args->length, light->at, light->line, R2D_GAME_SECTION_LIGHT);
    }
    if (args->point_line != 0u)
    {
        inspector_line_read(args->text, args->length, args->point_at, args->point_line, R2D_GAME_SECTION_POINT);
    }
}

void game_inspector_read(const GameInspectorCfg *args)
{
    s_inspector.count = 0u;
    s_inspector.instance = REDDO2D_NONE;
    EMBED_CALL(r2d_game_sections.cleared, R2dGameSectionsCfg, .at = 0u);
    game_layer_rows_cleared(&(GameLayerRowsCfg){.index = 0u});
    s_inspector.game = args->game;
    const int fits = args->length <= REDDO2D_FILE_BYTES;
    game_inspector_group_read(
        &(GameInspectorGroupCfg){.game = args->game,
                                 .index = (fits && (args->kind == R2D_GAME_TREE_INSTANCE)) ? args->index : REDDO2D_NONE,
                                 .text = args->text,
                                 .length = args->length});
    if (fits && (args->kind == R2D_GAME_TREE_ROOM))
    {
        inspector_head_read(args->game, args->text, args->length);
    }
    if (fits && ((args->kind == R2D_GAME_TREE_ROOM) || (args->kind == R2D_GAME_TREE_LAYER)))
    {
        game_layer_rows_read(
            &(GameLayerRowsCfg){.play_read = args->play_read,
                                .room = args->room,
                                .first = s_inspector.count,
                                .layer = (args->kind == R2D_GAME_TREE_LAYER) ? args->index : REDDO2D_NONE});
    }
    if (fits && (args->kind == R2D_GAME_TREE_INSTANCE))
    {
        inspector_instance_read(args);
    }
    if (fits && ((args->kind == R2D_GAME_TREE_LIGHT) || (args->kind == R2D_GAME_TREE_CARRIED)))
    {
        const Reddo2dGame *const game = args->game;
        // the index of a carried light is that of its instance, whose object has a light
        const unsigned int lamp = (args->kind == R2D_GAME_TREE_LIGHT)
                                      ? args->index
                                      : game->objects[game->placements[args->index].object].lamp;
        inspector_line_read(args->text, args->length, game->lights[lamp].at, game->lights[lamp].line,
                            R2D_GAME_SECTION_LIGHT);
    }
    EMBED_CALL(r2d_game_sections.ended, R2dGameSectionsCfg, .row = inspector_rows());
    if ((s_inspector.editing != R2D_GAME_EDITOR_NONE) && (s_inspector.editing >= inspector_rows()))
    {
        inspector_edit_ended();
    }
}

void r2d_game_editor_folded(const R2dGameEditorCfg *args)
{
    EMBED_CALL(r2d_game_sections.turned, R2dGameSectionsCfg, .index = args->index, .every = args->every);
    if ((s_inspector.editing != R2D_GAME_EDITOR_NONE) &&
        !EMBED_CALL(r2d_game_sections.shows, R2dGameSectionsCfg, .row = s_inspector.editing))
    {
        inspector_edit_ended();
    }
}

void game_inspector_cleared(const GameInspectorCfg *args)
{
    (void)args;
    s_inspector.count = 0u;
    s_inspector.instance = REDDO2D_NONE;
    s_inspector.game = NULL;
    game_inspector_group_read(&(GameInspectorGroupCfg){.index = REDDO2D_NONE});
    EMBED_CALL(r2d_game_sections.cleared, R2dGameSectionsCfg, .at = 0u);
    game_layer_rows_cleared(&(GameLayerRowsCfg){.index = 0u});
    inspector_edit_ended();
}

// The row of the key `key` in the line of the selected instance, R2D_GAME_EDITOR_NONE for none. The line of the
// instance has the first rows
static unsigned int inspector_own_row(const char *key)
{
    unsigned int row = 0u;
    while ((s_inspector.instance != REDDO2D_NONE) && (row < s_inspector.count) &&
           (s_inspector.rows[row].line_at == s_inspector.rows[0].line_at))
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_inspector.rows[row].shown.key, .other = key,
                       .cap = R2D_GAME_EDITOR_VALUE_BYTES))
        {
            return row;
        }
        row += 1u;
    }
    return R2D_GAME_EDITOR_NONE;
}

int game_inspector_renamed(const GameInspectorCfg *args)
{
    (void)args;
    const unsigned int row = inspector_own_row("name");
    if ((row == R2D_GAME_EDITOR_NONE) || !EMBED_CALL(r2d_game_editor_row_pressed, R2dGameEditorCfg, .index = row))
    {
        return 0;
    }
    // the field has the name of the active instance, where the row of more than one name has a dash
    const R2dGameEditorRow *const own = &s_inspector.rows[row].shown;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_inspector.field, .src = own->value, .bytes = own->length + 1u);
    s_inspector.field_length = own->length;
    s_inspector.alone = 1u;
    s_inspector.blank = 0u;
    return 1;
}

void game_inspector_shown(const GameInspectorCfg *args)
{
    R2dGameEditorShown *const shown = args->shown_out;
    s_inspector.scale = shown->scale;
    shown->rows = inspector_rows();
    shown->editing = s_inspector.editing;
    shown->renaming =
        ((s_inspector.editing != R2D_GAME_EDITOR_NONE) && (s_inspector.editing == inspector_own_row("name"))) ? 1u : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown->field, .src = s_inspector.field,
               .bytes = s_inspector.field_length + 1u);
    shown->field_length = s_inspector.field_length;
    shown->field_refusal =
        (s_inspector.refused == REDDO2D_READ)
            ? NULL
            : EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = s_inspector.refused, .game = 1u);
}

int r2d_game_editor_inspected(const R2dGameEditorCfg *args)
{
    const GameProfileCfg profile = {.index = args->index, .row_out = args->row_out};
    if (game_profile_open(&profile))
    {
        return game_profile_row(&profile);
    }
    const GameBatchCfg batch = {.index = args->index, .row_out = args->row_out};
    return game_batch_open(&batch) ? game_batch_row(&batch) : inspector_row(args->index, args->row_out);
}

int r2d_game_editor_row_pressed(const R2dGameEditorCfg *args)
{
    const GameProfileCfg profile = {.index = args->index};
    if (game_profile_open(&profile))
    {
        return game_profile_pressed(&profile);
    }
    const GameBatchCfg batch = {.index = args->index};
    if (game_batch_open(&batch))
    {
        return game_batch_pressed(&batch);
    }
    R2dGameEditorRow row;
    if (!inspector_row(args->index, &row) || (row.refused != 0u) || (row.kind == R2D_GAME_EDITOR_ROW_VALUE))
    {
        return 0;
    }
    // the field of a mixed value begins empty, and it writes nothing until the reader changes it
    row.length = (row.mixed != 0u) ? 0u : row.length;
    row.value[row.length] = '\0';
    s_inspector.editing = args->index;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_inspector.field, .src = row.value, .bytes = row.length + 1u);
    s_inspector.field_length = row.length;
    s_inspector.refused = REDDO2D_READ;
    s_inspector.alone = 0u;
    s_inspector.blank = row.mixed;
    return 1;
}

int r2d_game_editor_typed(const R2dGameEditorCfg *args)
{
    if (s_inspector.editing == R2D_GAME_EDITOR_NONE)
    {
        return 0;
    }
    const unsigned long long room = R2D_GAME_EDITOR_VALUE_BYTES - 1u - s_inspector.field_length;
    // a text takes a blank, the first of the gaps, and its write puts it in quotes
    R2dGameEditorRow row = {.spaced = 0u};
    const unsigned int blank = (inspector_row(s_inspector.editing, &row) && (row.spaced != 0u)) ? 1u : 0u;
    const int parted = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->text, .cap = args->length,
                                  .other = s_gaps + blank, .other_cap = sizeof(s_gaps) - 1u - blank) != args->length;
    s_inspector.refused = (args->length > room) ? REDDO2D_TEXT_LONG : (parted ? REDDO2D_WORD_COUNT : REDDO2D_READ);
    if (s_inspector.refused != REDDO2D_READ)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_inspector.field + s_inspector.field_length, .src = args->text,
               .bytes = args->length);
    // the room of the field is below R2D_GAME_EDITOR_VALUE_BYTES
    s_inspector.field_length += (unsigned int)args->length;
    s_inspector.field[s_inspector.field_length] = '\0';
    s_inspector.blank = 0u;
    return 1;
}

// The last character of the field taken out. Each step back over a byte that follows the first byte of a character is
// a step of the decode of UTF-8
static void inspector_erased(void)
{
    unsigned int length = s_inspector.field_length;
    // Explicit cast reads each byte of the field as the unsigned byte that chr seeks
    while ((length > 0u) && (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_follows, .cap = sizeof(s_follows) - 1u,
                                        .byte = (uint8_t)s_inspector.field[length - 1u]) != NULL))
    {
        length -= 1u;
    }
    length -= (length > 0u) ? 1u : 0u;
    s_inspector.field_length = length;
    s_inspector.field[length] = '\0';
    s_inspector.refused = REDDO2D_READ;
    s_inspector.blank = 0u;
}

// 1 where an edit goes to the instance `at` too: it is the instance of the rows, or with `grouped` a selected one
static int inspector_takes(unsigned int at, int grouped)
{
    return (at == s_inspector.instance) || (grouped && game_inspector_group_has(&(GameInspectorGroupCfg){.index = at}));
}

// 1 where an instance that the edit goes to has a child in `game`
static int inspector_parent(const Reddo2dGame *game, int grouped)
{
    unsigned int at = 0u;
    while ((at < game->count.placements) &&
           ((game->placements[at].parent == REDDO2D_NONE) || !inspector_takes(game->placements[at].parent, grouped)))
    {
        at += 1u;
    }
    return at < game->count.placements;
}

// The field put into the world for each instance that the edit goes to. The answer is REDDO2D_READ, or the reason of
// the first instance that does not take it
static unsigned int inspector_played(const Reddo2dGame *game, int grouped)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.placements); at += 1u)
    {
        const GameLiveCfg lives = {.index = at};
        // an instance that the world has no more takes no value, and the others do
        if (inspector_takes(at, grouped) && ((at == s_inspector.instance) || (game_live_row(&lives) != REDDO2D_NONE)))
        {
            answer = game_live_rows_entered(&(GameLiveRowsCfg){.index = at,
                                                               .row = s_inspector.editing,
                                                               .field = s_inspector.field,
                                                               .field_length = s_inspector.field_length});
        }
    }
    return answer;
}

// The field written to the place of its row. A row of an instance that plays goes to the world, and a row of a layer
// goes to its map. The name of an instance goes to each line that has it. Each other row goes to the view `args->key`.
// With `states`, the field is a state of the instances. The answer is REDDO2D_READ, REDDO2D_UNKNOWN where nothing
// changed, or the reason why the field does not go in
static unsigned int inspector_put(const GameInspectorCfg *args, int states)
{
    const unsigned int editing = s_inspector.editing;
    const int grouped = (s_inspector.alone == 0u) && inspector_grouped(editing);
    if (game_live_rows_lives(&(GameLiveRowsCfg){.index = s_inspector.instance, .row = editing}))
    {
        return inspector_played(args->game, grouped);
    }
    // an instance with no child can lose its name, as it can lose each other key
    if ((editing == inspector_own_row("name")) &&
        ((s_inspector.field_length != 0u) || inspector_parent(args->game, grouped)))
    {
        return EMBED_CALL(game_rename_written, GameRenameCfg, .game = args->game, .key = args->key,
                          .name = s_inspector.field, .index = s_inspector.instance, .every = grouped);
    }
    if (grouped)
    {
        const GameInspectorRow *const row = &s_inspector.rows[editing];
        return game_inspector_group_entered(
            &(GameInspectorGroupCfg){.game = args->game,
                                     .kind = row->kind,
                                     .word = row->word,
                                     .key = args->key,
                                     .field = s_inspector.field,
                                     .field_length = s_inspector.field_length,
                                     .states = states,
                                     .active = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_inspector.field,
                                                          .other = "true", .cap = R2D_GAME_EDITOR_VALUE_BYTES)});
    }
    if (editing < s_inspector.count)
    {
        return game_inspector_entered(&(GameInspectorWriteCfg){.row = &s_inspector.rows[editing],
                                                               .key = args->key,
                                                               .field = s_inspector.field,
                                                               .field_length = s_inspector.field_length});
    }
    return game_layer_rows_entered(&(GameLayerRowsCfg){.index = editing - s_inspector.count,
                                                       .field = s_inspector.field,
                                                       .field_length = s_inspector.field_length})
               ? REDDO2D_READ
               : REDDO2D_UNKNOWN;
}

// The field written as inspector_put writes it, with the reason of a refusal for its row. 1 where something changed
static int inspector_written(const GameInspectorCfg *args, int states)
{
    const unsigned int answer = inspector_put(args, states);
    s_inspector.refused = (answer == REDDO2D_UNKNOWN) ? REDDO2D_READ : answer;
    return answer == REDDO2D_READ;
}

int game_inspector_keyed(const GameInspectorCfg *args)
{
    if (s_inspector.editing == R2D_GAME_EDITOR_NONE)
    {
        return R2D_GAME_EDITOR_PASSED;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Backspace", .cap = 16u))
    {
        inspector_erased();
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Escape", .cap = 16u))
    {
        inspector_edit_ended();
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Enter", .cap = 16u))
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    // the field of a mixed value with no change leaves each value as it is
    const int written = (s_inspector.blank == 0u) && inspector_written(args, 0);
    if (s_inspector.refused != REDDO2D_READ)
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    inspector_edit_ended();
    return written ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
}

int game_inspector_toggled(const GameInspectorCfg *args)
{
    const unsigned int at = inspector_own_row("active_self");
    R2dGameEditorRow row;
    if ((at == R2D_GAME_EDITOR_NONE) || !inspector_row(at, &row) || (row.refused != 0u))
    {
        return 0;
    }
    const GameLiveRowsCfg live = {.index = s_inspector.instance, .row = at, .row_out = &row};
    const Reddo2dPlacement *const placement = &args->game->placements[s_inspector.instance];
    const int lives = game_live_rows_lives(&live);
    if (lives)
    {
        // a mixed row has a dash in place of the state of the active instance
        game_live_rows_shown(&live);
    }
    const int active = lives ? (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row.value, .other = "true",
                                           .cap = R2D_GAME_EDITOR_VALUE_BYTES) != 0)
                             : (placement->value[REDDO2D_PLACEMENT_ACTIVE] != 0);
    const int plain = args->game->objects[placement->object].value[REDDO2D_OBJECT_ACTIVE] != 0;
    // One instance in the text with the state of its object needs no key. The write of more than one tests that for
    // each
    const int needless = !lives && !inspector_grouped(at) && (plain != active);
    VerbaLinea put = mmgr_line_over(s_inspector.field, sizeof(s_inspector.field));
    mmgr_line_put(&put, needless ? "" : (active ? "false" : "true"));
    // the two states are far below the bound of a value
    s_inspector.field_length = (unsigned int)mmgr_line_finish(&put);
    s_inspector.editing = at;
    s_inspector.refused = REDDO2D_READ;
    s_inspector.alone = 0u;
    const int written = inspector_written(args, 1);
    inspector_edit_ended();
    return written;
}
