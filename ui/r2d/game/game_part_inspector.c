// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part_inspector.c: the Inspector of one instance and of a group
#include "../r2d_text.h"
#include "game_part.h"

// the text of a value that differs between the selected instances
static const char s_mixed[] = "\xE2\x80\x94";

// the words before the value of each head statement that the inspector shows, at its REDDO2D_HEAD_* code
static const char *const s_head_words[REDDO2D_HEAD_GAME] = {
    "blend_style 0",      "blend_style 1", "blend_style 2", "blend_style 3", "hdr_emulation_scale",
    "light_render_scale", "crop_frame",    "grid_snapping", "filter_mode"};

// The rows of the statement on the line `line` that begins at `at` of the `length` bytes at `text`, as a section of the
// kind `kind`. A line whose keys do not read adds no rows, as the read of the game refuses it first
static void inspector_line_read(const GamePart *part, const char *text, unsigned long long length, unsigned int at,
                                unsigned int line, unsigned int kind);
// The rows of the head of the game, from the `length` bytes at `text`. A head statement that a line gives shows the
// rows of its line. A head statement that no line gives shows one row with no head over it, whose write adds its line
// after the statement `game`. Last comes the Current Pixel Ratio of the camera, which takes no edit
static void inspector_head_read(const GamePart *part, const Reddo2dGame *game, const char *text,
                                unsigned long long length);
// the count of the rows: those of the game, then those of the layers
static unsigned int inspector_rows(const GamePart *part);
// 1 where the value of the row `index` differs between the selected instances
static int inspector_mixed(const GamePart *part, unsigned int index);
// The rows of the instance `index` of the game: its line, then its object, its light and its selected point. The light
// has no rows where another selected instance has no light
static void inspector_instance_read(const GamePart *part, const GameInspectorCfg *args);
// a line of the statement `owner` at the place `at`, whose number is `number`, put after the lines
static void group_line_added(const GamePart *part, unsigned int owner, unsigned int at, unsigned int number);
// 1 where a selected instance has the object or the light `owner` of the kind `kind`
static int group_owned(const GamePart *part, const Reddo2dGame *game, unsigned int kind, unsigned int owner);
// the lines of the kind `kind` that the selection has, each one once in the list
static void group_listed(const GamePart *part, const Reddo2dGame *game, unsigned int kind);
// the keys of the kind `kind` whose value differs between the lines that the selection has
static void group_compared(const GamePart *part, const GameInspectorGroupCfg *args, unsigned int kind);
// 1 where the selection has more than one instance, else 0
static int game_inspector_group_several(const GamePart *part, const GameInspectorGroupCfg *args);
// 1 where the instance `index` is one of them, else 0
static int game_inspector_group_has(const GamePart *part, const GameInspectorGroupCfg *args);
// 1 where each selected instance has a line of the kind `kind`, else 0
static int game_inspector_group_shares(const GamePart *part, const GameInspectorGroupCfg *args);
// The selected instances of `game` read, where the instance `index` is the active one. The call compares the lines of
// their objects and of their lights in the `length` bytes at `text`. An `index` of REDDO2D_NONE leaves no group
static void game_inspector_group_read(const GamePart *part, const GameInspectorGroupCfg *args);
// the instance `index` as the inspector shows it into `out`: that of the world in a play, and else that of the text
static int group_placement(const GamePart *part, const Reddo2dGame *game, unsigned int index, Reddo2dPlacement *out);
// 1 where the value of the key `word` of the kind `kind` differs between the selected instances, else 0. The values of
// an instance count as the game reads them. The values of an object and of a light count as their lines write them.
// `index` is the active instance
static int game_inspector_group_mixed(const GamePart *part, const GameInspectorGroupCfg *args);
// 1 where the text has the place of each line
static int inspector_group_fits(const GamePart *part, const EachTextLengthCfg *args);
// the room of the lines, inside the call that reads the text
static void group_measured(const EachTextLengthCfg *given);
// The line `line` of the list onto `out` with its new value. The answer is that of game_inspector_span, and
// REDDO2D_UNKNOWN for a line that the text has no more
static unsigned int group_line_put(const GamePart *part, const EachTextLengthCfg *args,
                                   const GameInspectorGroupCfg *cfg, unsigned int line, VerbaLinea *out);
// The lines built into the cell, inside the call that reads the text
static void group_built(const EachTextLengthCfg *given);
// the row of each placement of the world, and the share of the frame. No runner leaves the table as it is
static void live_read(const GamePart *part);
// the place of the frame between the place `before` a step and the place `after` it
static embed_i32 live_between(const GamePart *part, embed_i32 before, embed_i32 after);
// the value of the variable `variable` of the row `row` of the world
static embed_i32 live_value(const GamePart *part, unsigned int row, unsigned int variable);
// The placement `index` into `placement_out`. While the game plays, its place, its scales, its turn and its other
// values are those of its instance. They are inside its parent, as those of the line are. 1, or 0 where the game has
// no such placement or the world has its instance no more
static int game_live_placement(const GamePart *part, const GameLiveCfg *args);

void game_inspector_edit_ended(const GamePart *part)
{
    part->owns->inspector->editing = R2D_GAME_EDITOR_NONE;
    part->owns->inspector->field_length = 0u;
    part->owns->inspector->field[0] = '\0';
    part->owns->inspector->refused = REDDO2D_READ;
    part->owns->inspector->alone = 0u;
    part->owns->inspector->blank = 0u;
}

static void inspector_line_read(const GamePart *part, const char *text, unsigned long long length, unsigned int at,
                                unsigned int line, unsigned int kind)
{
    unsigned int count = 0u;
    // the read of the game took the text, which is at most REDDO2D_FILE_BYTES
    const unsigned int answer =
        EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = text, .length = (unsigned int)length, .at = at,
                   .keys_out = part->owns->inspector_keys, .keys_count_out = &count);
    if (answer != REDDO2D_READ)
    {
        return;
    }
    const unsigned int first = part->owns->inspector->count;
    GameInspectorWriteCfg place = {
        .text = text, .length = length, .at = at, .keys = part->owns->inspector_keys, .count = count};
    place.end = game_inspector_last(&place);
    for (unsigned int key = 0u; key < count; key += 1u)
    {
        const Reddo2dGameKey *const read = &part->owns->inspector_keys[key];
        const unsigned int given = read->at != REDDO2D_NONE;
        GameInspectorRow *const row = &part->owns->inspector->rows[first + key];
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
    game_part_sections_added(part, &(R2dGameSectionsCfg){.kind = kind,
                                                         .row = first,
                                                         .text = text + at,
                                                         .length = game_inspector_head_bytes(text, length, at, named)});
    part->owns->inspector->count = first + count;
}

static void inspector_head_read(const GamePart *part, const Reddo2dGame *game, const char *text,
                                unsigned long long length)
{
    const Reddo2dHeadPlace *const named = &game->head[REDDO2D_HEAD_GAME];
    if (named->line == 0u)
    {
        return;
    }
    // the place of the statement `game` is inside the text, and the bytes to the end of its line are what it holds
    const unsigned int named_end =
        named->at + (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + named->at,
                                             .cap = length - named->at, .other = s_inspector_gaps + 2, .other_cap = 2u);
    for (unsigned int head = 0u; head < REDDO2D_HEAD_GAME; head += 1u)
    {
        const Reddo2dHeadPlace *const place = &game->head[head];
        if (place->line != 0u)
        {
            inspector_line_read(part, text, length, place->at, place->line, R2D_GAME_SECTION_HEAD + head);
            continue;
        }
        GameInspectorRow *const row = &part->owns->inspector->rows[part->owns->inspector->count];
        *row = (GameInspectorRow){.shown = {.key = s_head_words[head], .line = named->line, .keyed = 1u},
                                  .line_at = named->at,
                                  .at = named_end,
                                  .from = REDDO2D_NONE,
                                  .end = named_end,
                                  .added = 1u,
                                  .kind = R2D_GAME_SECTION_NONE};
        game_part_sections_added(
            part, &(R2dGameSectionsCfg){.kind = R2D_GAME_SECTION_NONE, .row = part->owns->inspector->count});
        part->owns->inspector->count += 1u;
    }
    part->owns->inspector->rows[part->owns->inspector->count] = (GameInspectorRow){
        .shown = {.key = "Current Pixel Ratio", .line = named->line, .kind = R2D_GAME_EDITOR_ROW_VALUE},
        .line_at = named->at,
        .at = named_end,
        .from = REDDO2D_NONE,
        .end = named_end,
        .kind = R2D_GAME_SECTION_NONE};
    game_part_sections_added(part,
                             &(R2dGameSectionsCfg){.kind = R2D_GAME_SECTION_NONE, .row = part->owns->inspector->count});
    part->owns->inspector->count += 1u;
}

static unsigned int inspector_rows(const GamePart *part)
{
    return part->state->inspector->count + game_layer_rows_count(part, &(GameLayerRowsCfg){.index = 0u});
}

int game_inspector_grouped(const GamePart *part, unsigned int index)
{
    return (index < part->state->inspector->count) &&
           (part->state->inspector->rows[index].kind <= R2D_GAME_SECTION_LIGHT) &&
           (part->state->inspector->instance != REDDO2D_NONE) &&
           game_inspector_group_several(part, &(GameInspectorGroupCfg){.game = part->state->inspector->game});
}

static int inspector_mixed(const GamePart *part, unsigned int index)
{
    return game_inspector_grouped(part, index) &&
           game_inspector_group_mixed(part, &(GameInspectorGroupCfg){.game = part->state->inspector->game,
                                                                     .index = part->state->inspector->instance,
                                                                     .kind = part->state->inspector->rows[index].kind,
                                                                     .word = part->state->inspector->rows[index].word});
}

int game_inspector_row(const GamePart *part, unsigned int index, R2dGameEditorRow *row)
{
    if (index < part->state->inspector->count)
    {
        *row = part->state->inspector->rows[index].shown;
        if (row->kind == R2D_GAME_EDITOR_ROW_VALUE)
        {
            VerbaLinea value = mmgr_line_over(row->value, R2D_GAME_EDITOR_VALUE_BYTES);
            mmgr_line_decimal(&value, part->state->inspector->scale, 1u);
            // the digits of a scale are far below the bound of a value
            row->length = (unsigned int)mmgr_line_finish(&value);
        }
        const GameLiveRowsCfg live = {.index = part->state->inspector->instance, .row = index, .row_out = row};
        if (game_live_rows_lives(part, &live))
        {
            game_live_rows_shown(part, &live);
        }
        if (inspector_mixed(part, index))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row->value, .src = s_mixed, .bytes = EMBED_SIZEOF(s_mixed));
            row->length = EMBED_SIZEOF(s_mixed) - 1u;
            row->refused = 0u;
            row->mixed = 1u;
        }
        return 1;
    }
    return game_layer_rows_row(part,
                               &(GameLayerRowsCfg){.index = index - part->state->inspector->count, .row_out = row});
}

static void inspector_instance_read(const GamePart *part, const GameInspectorCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    const Reddo2dObject *const object = &game->objects[placement->object];
    inspector_line_read(part, args->text, args->length, placement->at, placement->line, R2D_GAME_SECTION_INSTANCE);
    part->owns->inspector->instance = args->index;
    inspector_line_read(part, args->text, args->length, object->at, object->line, R2D_GAME_SECTION_OBJECT);
    if ((object->lamp != REDDO2D_NONE) &&
        game_inspector_group_shares(part, &(GameInspectorGroupCfg){.game = game, .kind = R2D_GAME_SECTION_LIGHT}))
    {
        const Reddo2dLight *const light = &game->lights[object->lamp];
        inspector_line_read(part, args->text, args->length, light->at, light->line, R2D_GAME_SECTION_LIGHT);
    }
    if (args->point_line != 0u)
    {
        inspector_line_read(part, args->text, args->length, args->point_at, args->point_line, R2D_GAME_SECTION_POINT);
    }
}

void game_inspector_read(const GamePart *part, const GameInspectorCfg *args)
{
    part->owns->inspector->count = 0u;
    part->owns->inspector->instance = REDDO2D_NONE;
    game_part_sections_cleared(part, &(R2dGameSectionsCfg){.at = 0u});
    game_layer_rows_cleared(part, &(GameLayerRowsCfg){.index = 0u});
    part->owns->inspector->game = args->game;
    const int fits = args->length <= REDDO2D_FILE_BYTES;
    game_inspector_group_read(
        part,
        &(GameInspectorGroupCfg){.game = args->game,
                                 .index = (fits && (args->kind == R2D_GAME_TREE_INSTANCE)) ? args->index : REDDO2D_NONE,
                                 .text = args->text,
                                 .length = args->length});
    if (fits && (args->kind == R2D_GAME_TREE_ROOM))
    {
        inspector_head_read(part, args->game, args->text, args->length);
    }
    if (fits && ((args->kind == R2D_GAME_TREE_ROOM) || (args->kind == R2D_GAME_TREE_LAYER)))
    {
        game_layer_rows_read(
            part, &(GameLayerRowsCfg){.play_read = args->play_read,
                                      .room = args->room,
                                      .first = part->owns->inspector->count,
                                      .layer = (args->kind == R2D_GAME_TREE_LAYER) ? args->index : REDDO2D_NONE});
    }
    if (fits && (args->kind == R2D_GAME_TREE_INSTANCE))
    {
        inspector_instance_read(part, args);
    }
    if (fits && ((args->kind == R2D_GAME_TREE_LIGHT) || (args->kind == R2D_GAME_TREE_CARRIED)))
    {
        const Reddo2dGame *const game = args->game;
        // the index of a carried light is that of its instance, whose object has a light
        const unsigned int lamp = (args->kind == R2D_GAME_TREE_LIGHT)
                                      ? args->index
                                      : game->objects[game->placements[args->index].object].lamp;
        inspector_line_read(part, args->text, args->length, game->lights[lamp].at, game->lights[lamp].line,
                            R2D_GAME_SECTION_LIGHT);
    }
    game_part_sections_ended(part, &(R2dGameSectionsCfg){.row = inspector_rows(part)});
    if ((part->owns->inspector->editing != R2D_GAME_EDITOR_NONE) &&
        (part->owns->inspector->editing >= inspector_rows(part)))
    {
        game_inspector_edit_ended(part);
    }
}

void game_inspector_cleared(const GamePart *part, const GameInspectorCfg *args)
{
    (void)args;
    part->owns->inspector->count = 0u;
    part->owns->inspector->instance = REDDO2D_NONE;
    part->owns->inspector->game = EMBED_NULL;
    game_inspector_group_read(part, &(GameInspectorGroupCfg){.index = REDDO2D_NONE});
    game_part_sections_cleared(part, &(R2dGameSectionsCfg){.at = 0u});
    game_layer_rows_cleared(part, &(GameLayerRowsCfg){.index = 0u});
    game_inspector_edit_ended(part);
}

unsigned int game_inspector_own_row(const GamePart *part, const char *key)
{
    unsigned int row = 0u;
    while ((part->state->inspector->instance != REDDO2D_NONE) && (row < part->state->inspector->count) &&
           (part->state->inspector->rows[row].line_at == part->state->inspector->rows[0].line_at))
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = part->state->inspector->rows[row].shown.key, .other = key,
                       .cap = R2D_GAME_EDITOR_VALUE_BYTES))
        {
            return row;
        }
        row += 1u;
    }
    return R2D_GAME_EDITOR_NONE;
}

void game_inspector_shown(const GamePart *part, const GameInspectorCfg *args)
{
    R2dGameEditorShown *const shown = args->shown_out;
    part->owns->inspector->scale = shown->scale;
    shown->rows = inspector_rows(part);
    shown->editing = part->owns->inspector->editing;
    shown->renaming = ((part->owns->inspector->editing != R2D_GAME_EDITOR_NONE) &&
                       (part->owns->inspector->editing == game_inspector_own_row(part, "name")))
                          ? 1u
                          : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown->field, .src = part->owns->inspector->field,
               .bytes = part->owns->inspector->field_length + 1u);
    shown->field_length = part->owns->inspector->field_length;
    shown->field_refusal =
        (part->owns->inspector->refused == REDDO2D_READ)
            ? EMBED_NULL
            : EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = part->owns->inspector->refused, .game = 1u);
}

void game_inspector_erased(const GamePart *part)
{
    unsigned int length = part->owns->inspector->field_length;
    // Explicit cast reads each byte of the field as the unsigned byte that chr seeks
    while ((length > 0u) &&
           (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_follows, .cap = EMBED_SIZEOF(s_follows) - 1u,
                       .byte = (embed_u8)part->owns->inspector->field[length - 1u]) != EMBED_NULL))
    {
        length -= 1u;
    }
    length -= (length > 0u) ? 1u : 0u;
    part->owns->inspector->field_length = length;
    part->owns->inspector->field[length] = '\0';
    part->owns->inspector->refused = REDDO2D_READ;
    part->owns->inspector->blank = 0u;
}

int game_inspector_takes(const GamePart *part, unsigned int at, int grouped)
{
    return (at == part->state->inspector->instance) ||
           (grouped && game_inspector_group_has(part, &(GameInspectorGroupCfg){.index = at}));
}

int game_inspector_parent(const GamePart *part, const Reddo2dGame *game, int grouped)
{
    unsigned int at = 0u;
    while ((at < game->count.placements) && ((game->placements[at].parent == REDDO2D_NONE) ||
                                             !game_inspector_takes(part, game->placements[at].parent, grouped)))
    {
        at += 1u;
    }
    return at < game->count.placements;
}

static void group_line_added(const GamePart *part, unsigned int owner, unsigned int at, unsigned int number)
{
    part->owns->inspector_group->at[part->owns->inspector_group->lines] = at;
    part->owns->inspector_group->number[part->owns->inspector_group->lines] = number;
    part->owns->inspector_group->owner[part->owns->inspector_group->lines] = owner;
    part->owns->inspector_group->lines += 1u;
}

static int group_owned(const GamePart *part, const Reddo2dGame *game, unsigned int kind, unsigned int owner)
{
    unsigned int at = 0u;
    while ((at < part->state->inspector_group->instances) &&
           ((part->state->inspector_group->marks[at] == 0u) ||
            (((kind == R2D_GAME_SECTION_OBJECT) ? game->placements[at].object : game_group_lamp(game, at)) != owner)))
    {
        at += 1u;
    }
    return at < part->state->inspector_group->instances;
}

static void group_listed(const GamePart *part, const Reddo2dGame *game, unsigned int kind)
{
    part->owns->inspector_group->lines = 0u;
    for (unsigned int at = 0u; (kind == R2D_GAME_SECTION_INSTANCE) && (at < part->owns->inspector_group->instances);
         at += 1u)
    {
        if (part->owns->inspector_group->marks[at] != 0u)
        {
            group_line_added(part, at, game->placements[at].at, game->placements[at].line);
        }
    }
    for (unsigned int at = 0u; (kind == R2D_GAME_SECTION_OBJECT) && (at < game->count.objects); at += 1u)
    {
        if (group_owned(part, game, kind, at))
        {
            group_line_added(part, at, game->objects[at].at, game->objects[at].line);
        }
    }
    for (unsigned int at = 0u; (kind == R2D_GAME_SECTION_LIGHT) && (at < game->count.lights); at += 1u)
    {
        if (group_owned(part, game, kind, at))
        {
            group_line_added(part, at, game->lights[at].at, game->lights[at].line);
        }
    }
}

static void group_compared(const GamePart *part, const GameInspectorGroupCfg *args, unsigned int kind)
{
    group_listed(part, args->game, kind);
    const unsigned int count =
        (part->owns->inspector_group->lines != 0u)
            ? game_group_keyed(args->text, args->length, part->owns->inspector_group->at[0], part->owns->group_keys)
            : 0u;
    for (unsigned int line = 1u; line < part->owns->inspector_group->lines; line += 1u)
    {
        const unsigned int others =
            game_group_keyed(args->text, args->length, part->owns->inspector_group->at[line], part->owns->others);
        for (unsigned int word = 0u; word < count; word += 1u)
        {
            const int alike = (word < others) &&
                              game_group_alike(args->text, &part->owns->group_keys[word], &part->owns->others[word]);
            part->owns->inspector_group->mixed[kind][word] =
                alike ? part->owns->inspector_group->mixed[kind][word] : 1u;
        }
    }
}

static int game_inspector_group_several(const GamePart *part, const GameInspectorGroupCfg *args)
{
    (void)args;
    return part->state->inspector_group->count > 1u;
}

static int game_inspector_group_has(const GamePart *part, const GameInspectorGroupCfg *args)
{
    return (args->index < part->state->inspector_group->instances) &&
           (part->state->inspector_group->marks[args->index] != 0u);
}

static int game_inspector_group_shares(const GamePart *part, const GameInspectorGroupCfg *args)
{
    return (args->kind != R2D_GAME_SECTION_LIGHT) || !group_owned(part, args->game, args->kind, REDDO2D_NONE);
}

static void game_inspector_group_read(const GamePart *part, const GameInspectorGroupCfg *args)
{
    part->owns->inspector_group->count = 0u;
    part->owns->inspector_group->instances = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = part->owns->inspector_group->mixed, .val = 0,
               .bytes = EMBED_SIZEOF(part->owns->inspector_group->mixed));
    if (args->index == REDDO2D_NONE)
    {
        return;
    }
    part->owns->inspector_group->instances = args->game->count.placements;
    game_part_picks_marked(part, &(R2dGamePicksCfg){.count = part->owns->inspector_group->instances,
                                                    .tops_out = part->owns->inspector_group->marks});
    for (unsigned int at = 0u; at < part->owns->inspector_group->instances; at += 1u)
    {
        part->owns->inspector_group->marks[at] = (part->owns->inspector_group->marks[at] == GROUP_CHOSEN) ? 1u : 0u;
        part->owns->inspector_group->count += part->owns->inspector_group->marks[at];
    }
    if (game_inspector_group_several(part, args))
    {
        group_compared(part, args, R2D_GAME_SECTION_OBJECT);
        group_compared(part, args, R2D_GAME_SECTION_LIGHT);
    }
}

static int group_placement(const GamePart *part, const Reddo2dGame *game, unsigned int index, Reddo2dPlacement *out)
{
    const GameLiveCfg live = {.index = index, .placement_out = out};
    if (game_live_plays(part, &live))
    {
        return game_live_placement(part, &live);
    }
    *out = game->placements[index];
    return 1;
}

static int game_inspector_group_mixed(const GamePart *part, const GameInspectorGroupCfg *args)
{
    if (!game_inspector_group_several(part, args) || (args->kind >= GROUP_KINDS))
    {
        return 0;
    }
    if (args->kind != R2D_GAME_SECTION_INSTANCE)
    {
        return part->state->inspector_group->mixed[args->kind][args->word] != 0u;
    }
    Reddo2dPlacement own;
    int mixed = 0;
    const int lives = group_placement(part, args->game, args->index, &own);
    for (unsigned int at = 0u; lives && !mixed && (at < part->state->inspector_group->instances); at += 1u)
    {
        Reddo2dPlacement other;
        mixed = (part->state->inspector_group->marks[at] != 0u) && (at != args->index) &&
                group_placement(part, args->game, at, &other) && game_group_differs(&own, &other, args->word);
    }
    return mixed;
}

static int inspector_group_fits(const GamePart *part, const EachTextLengthCfg *args)
{
    return (args->length <= REDDO2D_FILE_BYTES) &&
           (part->state->inspector_group->at[part->state->inspector_group->lines - 1u] < args->length);
}

static void group_measured(const EachTextLengthCfg *given)
{
    // Explicit cast reads the context as the records with the context of the caller
    const GamePartUse *const held = (const GamePartUse *)given->context;
    const GamePart *const part = held->part;
    EachTextLengthCfg text = *given;
    text.context = held->context;
    const EachTextLengthCfg *const args = &text;
    // Explicit cast reads the context as the write of the lines
    GameInspectorGroupEntry *const entry = (GameInspectorGroupEntry *)args->context;
    if (inspector_group_fits(part, args))
    {
        entry->room =
            (embed_word)(game_group_end(args,
                                        part->state->inspector_group->at[part->state->inspector_group->lines - 1u]) -
                         part->state->inspector_group->at[0]) +
            ((embed_word)part->state->inspector_group->lines * (embed_word)GAME_INSPECTOR_ENTRY_BYTES) + 1u;
    }
}

static unsigned int group_line_put(const GamePart *part, const EachTextLengthCfg *args,
                                   const GameInspectorGroupCfg *cfg, unsigned int line, VerbaLinea *out)
{
    const unsigned int at = part->state->inspector_group->at[line];
    const unsigned int count = game_group_keyed(args->text, args->length, at, part->owns->group_keys);
    const unsigned int end = game_group_end(args, at);
    if (cfg->word >= count)
    {
        mmgr_line_put_n(out, args->text + at, end - at);
        return REDDO2D_UNKNOWN;
    }
    GameInspectorRow row;
    GameInspectorWriteCfg write = {.text = args->text,
                                   .length = args->length,
                                   .at = at,
                                   .keys = part->owns->group_keys,
                                   .count = count,
                                   .word = cfg->word,
                                   .row_out = &row};
    write.end = game_inspector_last(&write);
    game_inspector_placed(&write);
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    char value[GAME_INSPECTOR_ENTRY_BYTES];
    VerbaLinea put = mmgr_line_over(value, EMBED_SIZEOF(value));
    // an instance with the state of its object needs no key
    const int plain =
        cfg->states && ((cfg->game->objects[cfg->game->placements[part->state->inspector_group->owner[line]].object]
                             .value[REDDO2D_OBJECT_ACTIVE] != 0) == (cfg->active != 0));
    write.row = &row;
    write.line = args->text + at;
    write.field = cfg->field;
    write.field_length = plain ? 0u : cfg->field_length;
    write.put = &put;
    write.from_out = &from;
    write.to_out = &to;
    const unsigned int answer = game_inspector_span(&write);
    mmgr_line_put_n(out, args->text + at, from);
    mmgr_line_put_n(out, value, mmgr_line_finish(&put));
    mmgr_line_put_n(out, args->text + at + to, (end - at) - to);
    return answer;
}

static void group_built(const EachTextLengthCfg *given)
{
    // Explicit cast reads the context as the records with the context of the caller
    const GamePartUse *const held = (const GamePartUse *)given->context;
    const GamePart *const part = held->part;
    EachTextLengthCfg text = *given;
    text.context = held->context;
    const EachTextLengthCfg *const args = &text;
    // Explicit cast reads the context as the write of the lines
    GameInspectorGroupEntry *const entry = (GameInspectorGroupEntry *)args->context;
    if (!inspector_group_fits(part, args))
    {
        return;
    }
    const unsigned int last = part->state->inspector_group->lines - 1u;
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    unsigned int from = part->state->inspector_group->at[0];
    for (unsigned int line = 0u; line < part->state->inspector_group->lines; line += 1u)
    {
        mmgr_line_put_n(&out, args->text + from, part->state->inspector_group->at[line] - from);
        const unsigned int answer = group_line_put(part, args, entry->args, line, &out);
        entry->answer = (answer == REDDO2D_UNKNOWN) ? entry->answer : answer;
        from = game_group_end(args, part->state->inspector_group->at[line]);
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    // the same text is no change, and it makes no step of the undo
    const int same = (bytes == (unsigned long long)(from - part->state->inspector_group->at[0])) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text + part->state->inspector_group->at[0],
                                 .other = entry->put, .bytes = (embed_word)bytes) == 0);
    entry->replace =
        (GameReplace){.put = entry->put,
                      .length = bytes,
                      .from_line = (unsigned long long)part->state->inspector_group->number[0] - 1ULL,
                      .to_line = (unsigned long long)part->state->inspector_group->number[last] - 1ULL,
                      .to_column = game_inspector_units(args->text + part->state->inspector_group->at[last],
                                                        from - part->state->inspector_group->at[last]),
                      .ready = (entry->answer == REDDO2D_READ) && (bytes != 0ULL) && !same};
}

unsigned int game_inspector_group_entered(const GamePart *part, const GameInspectorGroupCfg *args)
{
    GameInspectorGroupEntry entry = {.args = args, .answer = REDDO2D_UNKNOWN};
    group_listed(part, args->game, args->kind);
    if (part->state->inspector_group->lines != 0u)
    {
        (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = args->key, .each = group_measured,
                         .context = &(GamePartUse){part, (void *)&entry});
    }
    entry.put =
        (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : EMBED_NULL;
    if (entry.put == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){.key = args->key,
                                                         .each = group_built,
                                                         .context = &(GamePartUse){part, (void *)&entry},
                                                         .replace = &entry.replace,
                                                         .drag = R2D_TEXT_ALONE});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    return (entry.answer != REDDO2D_READ) ? entry.answer : (sent ? REDDO2D_READ : REDDO2D_UNKNOWN);
}

static void live_read(const GamePart *part)
{
    if (part->owns->live->runner == EMBED_NULL)
    {
        return;
    }
    const Reddo2dWorld *const world = &part->owns->live->runner->world;
    // each byte of REDDO2D_NONE is 0xff
    EMBED_CALL(memor.set, MemoriaCfg, .dst = part->owns->live->row, .val = 0xff,
               .bytes = EMBED_SIZEOF(part->owns->live->row));
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        const unsigned int placement = world->placement[row];
        if ((placement != REDDO2D_NONE) && ((world->flags[row] & REDDO2D_ALIVE) != 0u))
        {
            part->owns->live->row[placement] = row;
        }
    }
    part->owns->live->share =
        EMBED_CALL(reddo2d_runner.share, Reddo2dRunnerCfg, .runner_read = part->owns->live->runner);
}

void game_live_begun(const GamePart *part, const GameLiveCfg *args)
{
    part->owns->live->runner = args->runner;
    live_read(part);
}

void game_live_owed(const GamePart *part, const GameLiveCfg *args)
{
    (void)args;
    live_read(part);
}

int game_live_plays(const GamePart *part, const GameLiveCfg *args)
{
    (void)args;
    return (part->state->live->runner != EMBED_NULL) &&
           game_part_editor_playing(part, &(R2dGameEditorCfg){.key = EMBED_NULL});
}

unsigned int game_live_row(const GamePart *part, const GameLiveCfg *args)
{
    if ((part->state->live->runner == EMBED_NULL) ||
        (args->index >= part->state->live->runner->play.game.count.placements))
    {
        return REDDO2D_NONE;
    }
    return part->state->live->row[args->index];
}

static embed_i32 live_between(const GamePart *part, embed_i32 before, embed_i32 after)
{
    return game_live_between(part->state->live->share, before, after);
}

void game_live_lens(const GamePart *part, const GameLiveCfg *args)
{
    if (part->owns->live->runner == EMBED_NULL)
    {
        *args->lens_out = (GameLens){.scale = 1u, .shrink = 1u};
        return;
    }
    const Reddo2dWorld *const world = &part->owns->live->runner->world;
    const Reddo2dGame *const game = &part->owns->live->runner->play.game;
    GameLens lens = {.x = live_between(part, world->view_xprevious, world->view_x),
                     .y = live_between(part, world->view_yprevious, world->view_y),
                     .scale = part->owns->live->runner->scale,
                     .shrink = 1u};
    if (game->view_sized != 0u)
    {
        lens.view[0] = game->view_width;
        lens.view[1] = game->view_height;
        lens.size[0] = live_between(part, world->view_wprevious, world->view_width);
        lens.size[1] = live_between(part, world->view_hprevious, world->view_height);
    }
    *args->lens_out = lens;
}

static embed_i32 live_value(const GamePart *part, unsigned int row, unsigned int variable)
{
    return EMBED_CALL(reddo2d_world.value, Reddo2dWorldCfg, .world_read = &part->owns->live->runner->world, .row = row,
                      .variable = variable);
}

static int game_live_placement(const GamePart *part, const GameLiveCfg *args)
{
    if ((part->owns->live->runner == EMBED_NULL) ||
        (args->index >= part->owns->live->runner->play.game.count.placements))
    {
        return 0;
    }
    Reddo2dPlacement *const placement = args->placement_out;
    *placement = part->owns->live->runner->play.game.placements[args->index];
    if (!game_live_plays(part, args))
    {
        return 1;
    }
    const unsigned int row = game_live_row(part, args);
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    const Reddo2dWorld *const world = &part->owns->live->runner->world;
    placement->x = live_value(part, row, REDDO2D_VARIABLE_LOCAL_X);
    placement->y = live_value(part, row, REDDO2D_VARIABLE_LOCAL_Y);
    embed_i32 *const value = placement->value;
    value[REDDO2D_PLACEMENT_DEPTH] = world->depth[row];
    value[REDDO2D_PLACEMENT_VISIBLE] = ((world->flags[row] & REDDO2D_VISIBLE) != 0u) ? REDDO2D_FIXED(1) : 0;
    value[REDDO2D_PLACEMENT_IMAGE_SPEED] = world->image_speed[row];
    value[REDDO2D_PLACEMENT_IMAGE_XSCALE] = live_value(part, row, REDDO2D_VARIABLE_LOCAL_XSCALE);
    value[REDDO2D_PLACEMENT_IMAGE_YSCALE] = live_value(part, row, REDDO2D_VARIABLE_LOCAL_YSCALE);
    value[REDDO2D_PLACEMENT_IMAGE_ANGLE] = live_value(part, row, REDDO2D_VARIABLE_LOCAL_ANGLE);
    value[REDDO2D_PLACEMENT_IMAGE_ALPHA] = world->image_alpha[row];
    value[REDDO2D_PLACEMENT_ACTIVE] = ((world->flags[row] & REDDO2D_INACTIVE_SELF) == 0u) ? REDDO2D_FIXED(1) : 0;
    return 1;
}

int game_live_rows_lives(const GamePart *part, const GameLiveRowsCfg *args)
{
    return (args->index != REDDO2D_NONE) && (args->row != 0u) && (args->row < LIVE_ROWS) &&
           game_live_plays(part, &(GameLiveCfg){.index = args->index});
}

void game_live_rows_shown(const GamePart *part, const GameLiveRowsCfg *args)
{
    Reddo2dPlacement live;
    R2dGameEditorRow *const row = args->row_out;
    if (!game_live_placement(part, &(GameLiveCfg){.index = args->index, .placement_out = &live}))
    {
        row->value[0] = '\0';
        row->length = 0u;
        row->given = 0u;
        row->refused = 1u;
        return;
    }
    VerbaLinea put = mmgr_line_over(row->value, EMBED_SIZEOF(row->value));
    if (game_live_truth(args->row))
    {
        mmgr_line_put(&put, (live.value[args->row - LIVE_PLACES] != 0) ? "true" : "false");
    }
    else
    {
        const embed_i32 fixed =
            (args->row >= LIVE_PLACES) ? live.value[args->row - LIVE_PLACES] : ((args->row == 1u) ? live.x : live.y);
        statement_value_put(&put, (double)fixed / 65536.0);
    }
    // a number and a truth are far below the bound of a value
    row->length = (unsigned int)mmgr_line_finish(&put);
    row->given = 1u;
    row->refused = 0u;
}

int game_group_edited(const void *given, unsigned int at, GameNestEdit *edit_out)
{
    // Explicit cast reads the context as the records with the context of the caller
    const GamePartUse *const held = (const GamePartUse *)given;
    const GamePart *const part = held->part;
    const void *const context = held->context;
    (void)context;
    double value[GAME_TOOL_VALUES];
    const unsigned int written = game_tool_group_valued(part->owns->tool_group, &part->owns->snap->snap, at, value);
    const Reddo2dTransform *const frame = &part->owns->tool_group->frame[at];
    Reddo2dTransform room = *frame;
    embed_i32 *const rooms[GAME_TOOL_VALUES] = {&room.x, &room.y, &room.xscale, &room.yscale, &room.angle};
    int taken = 1;
    for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
    {
        taken =
            taken && ((((written >> each) & 1u) == 0u) || (statement_fixed(value[each], rooms[each]) == REDDO2D_READ));
    }
    EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &room);
    Reddo2dTransform before = {0};
    Reddo2dTransform now = {0};
    taken = taken && game_nested_local(part, &(GameNestedCfg){.index = at, .frame = frame, .local_out = &before}) &&
            game_nested_local(part, &(GameNestedCfg){.index = at, .frame = &room, .local_out = &now});
    EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &now, .before = &before, .edit_out = edit_out);
    // the bits of five values are inside a byte
    part->owns->tool_group->wrote[at] = (unsigned char)(part->owns->tool_group->wrote[at] | edit_out->written);
    edit_out->written = part->owns->tool_group->wrote[at];
    return taken;
}

// The field put into the world for each instance that the edit goes to. The answer is REDDO2D_READ, or the reason of
// the first instance that does not take it
static unsigned int inspector_played(const GamePart *part, const Reddo2dGame *game, int grouped);
// The field written to the place of its row. A row of an instance that plays goes to the world, and a row of a layer
// goes to its map. The name of an instance goes to each line that has it. Each other row goes to the view `args->key`.
// With `states`, the field is a state of the instances. The answer is REDDO2D_READ, REDDO2D_UNKNOWN where nothing
// changed, or the reason why the field does not go in
static unsigned int inspector_put(const GamePart *part, const GameInspectorCfg *args, int states);
// The field written as inspector_put writes it, with the reason of a refusal for its row. 1 where something changed
static int inspector_written(const GamePart *part, const GameInspectorCfg *args, int states);
// the values of each top put into the world of the game that plays. 1 where the world took one
static int group_played(const GamePart *part, const GameToolCfg *tool);

int game_inspector_renamed(const GamePart *part, const GameInspectorCfg *args)
{
    (void)args;
    const unsigned int row = game_inspector_own_row(part, "name");
    if ((row == R2D_GAME_EDITOR_NONE) || !game_part_editor_row_pressed(part, &(R2dGameEditorCfg){.index = row}))
    {
        return 0;
    }
    // the field has the name of the active instance, where the row of more than one name has a dash
    const R2dGameEditorRow *const own = &part->owns->inspector->rows[row].shown;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = part->owns->inspector->field, .src = own->value,
               .bytes = own->length + 1u);
    part->owns->inspector->field_length = own->length;
    part->owns->inspector->alone = 1u;
    part->owns->inspector->blank = 0u;
    return 1;
}

static unsigned int inspector_played(const GamePart *part, const Reddo2dGame *game, int grouped)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.placements); at += 1u)
    {
        const GameLiveCfg lives = {.index = at};
        // an instance that the world has no more takes no value, and the others do
        if (game_inspector_takes(part, at, grouped) &&
            ((at == part->state->inspector->instance) || (game_live_row(part, &lives) != REDDO2D_NONE)))
        {
            answer =
                game_live_rows_entered(part, &(GameLiveRowsCfg){.index = at,
                                                                .row = part->state->inspector->editing,
                                                                .field = part->state->inspector->field,
                                                                .field_length = part->state->inspector->field_length});
        }
    }
    return answer;
}

static unsigned int inspector_put(const GamePart *part, const GameInspectorCfg *args, int states)
{
    const unsigned int editing = part->owns->inspector->editing;
    const int grouped = (part->owns->inspector->alone == 0u) && game_inspector_grouped(part, editing);
    if (game_live_rows_lives(part, &(GameLiveRowsCfg){.index = part->owns->inspector->instance, .row = editing}))
    {
        return inspector_played(part, args->game, grouped);
    }
    // an instance with no child can lose its name, as it can lose each other key
    if ((editing == game_inspector_own_row(part, "name")) &&
        ((part->owns->inspector->field_length != 0u) || game_inspector_parent(part, args->game, grouped)))
    {
        return game_rename_written(part, &(GameRenameCfg){.game = args->game,
                                                          .key = args->key,
                                                          .name = part->owns->inspector->field,
                                                          .index = part->owns->inspector->instance,
                                                          .every = grouped});
    }
    if (grouped)
    {
        const GameInspectorRow *const row = &part->owns->inspector->rows[editing];
        return game_inspector_group_entered(
            part, &(GameInspectorGroupCfg){.game = args->game,
                                           .kind = row->kind,
                                           .word = row->word,
                                           .key = args->key,
                                           .field = part->owns->inspector->field,
                                           .field_length = part->owns->inspector->field_length,
                                           .states = states,
                                           .active = EMBED_CALL(cellul.eq, CatenaFinitaCfg,
                                                                .src = part->owns->inspector->field, .other = "true",
                                                                .cap = R2D_GAME_EDITOR_VALUE_BYTES)});
    }
    if (editing < part->owns->inspector->count)
    {
        return game_inspector_entered(&(GameInspectorWriteCfg){.row = &part->owns->inspector->rows[editing],
                                                               .key = args->key,
                                                               .field = part->owns->inspector->field,
                                                               .field_length = part->owns->inspector->field_length});
    }
    return game_layer_rows_entered(part, &(GameLayerRowsCfg){.index = editing - part->owns->inspector->count,
                                                             .field = part->owns->inspector->field,
                                                             .field_length = part->owns->inspector->field_length})
               ? REDDO2D_READ
               : REDDO2D_UNKNOWN;
}

static int inspector_written(const GamePart *part, const GameInspectorCfg *args, int states)
{
    const unsigned int answer = inspector_put(part, args, states);
    part->owns->inspector->refused = (answer == REDDO2D_UNKNOWN) ? REDDO2D_READ : answer;
    return answer == REDDO2D_READ;
}

int game_inspector_keyed(const GamePart *part, const GameInspectorCfg *args)
{
    if (part->state->inspector->editing == R2D_GAME_EDITOR_NONE)
    {
        return R2D_GAME_EDITOR_PASSED;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Backspace", .cap = 16u))
    {
        game_inspector_erased(part);
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Escape", .cap = 16u))
    {
        game_inspector_edit_ended(part);
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Enter", .cap = 16u))
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    // the field of a mixed value with no change leaves each value as it is
    const int written = (part->state->inspector->blank == 0u) && inspector_written(part, args, 0);
    if (part->state->inspector->refused != REDDO2D_READ)
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    game_inspector_edit_ended(part);
    return written ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
}

int game_inspector_toggled(const GamePart *part, const GameInspectorCfg *args)
{
    const unsigned int at = game_inspector_own_row(part, "active_self");
    R2dGameEditorRow row;
    if ((at == R2D_GAME_EDITOR_NONE) || !game_inspector_row(part, at, &row) || (row.refused != 0u))
    {
        return 0;
    }
    const GameLiveRowsCfg live = {.index = part->owns->inspector->instance, .row = at, .row_out = &row};
    const Reddo2dPlacement *const placement = &args->game->placements[part->owns->inspector->instance];
    const int lives = game_live_rows_lives(part, &live);
    if (lives)
    {
        // a mixed row has a dash in place of the state of the active instance
        game_live_rows_shown(part, &live);
    }
    const int active = lives ? (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row.value, .other = "true",
                                           .cap = R2D_GAME_EDITOR_VALUE_BYTES) != 0)
                             : (placement->value[REDDO2D_PLACEMENT_ACTIVE] != 0);
    const int plain = args->game->objects[placement->object].value[REDDO2D_OBJECT_ACTIVE] != 0;
    // One instance in the text with the state of its object needs no key. The write of more than one tests that for
    // each
    const int needless = !lives && !game_inspector_grouped(part, at) && (plain != active);
    VerbaLinea put = mmgr_line_over(part->owns->inspector->field, EMBED_SIZEOF(part->owns->inspector->field));
    mmgr_line_put(&put, needless ? "" : (active ? "false" : "true"));
    // the two states are far below the bound of a value
    part->owns->inspector->field_length = (unsigned int)mmgr_line_finish(&put);
    part->owns->inspector->editing = at;
    part->owns->inspector->refused = REDDO2D_READ;
    part->owns->inspector->alone = 0u;
    const int written = inspector_written(part, args, 1);
    game_inspector_edit_ended(part);
    return written;
}

unsigned int game_group_marked(const GamePart *part, const GameToolCfg *args, unsigned char *marks)
{
    const unsigned int count = args->runner->play.game.count.placements;
    game_part_picks_tops(part, &(R2dGamePicksCfg){.index = args->index, .count = count, .tops_out = marks});
    unsigned int tops = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int goes = (marks[at] != 0u) && game_pose_lives(part, &(GamePoseCfg){.index = at}) &&
                         !game_part_tree_barred(part, &(R2dGameTreeCfg){.index = at});
        marks[at] = goes ? 1u : 0u;
        tops += goes ? 1u : 0u;
    }
    return ((tops == 1u) && (marks[args->index] != 0u)) ? 0u : tops;
}

static int group_played(const GamePart *part, const GameToolCfg *tool)
{
    int taken = 0;
    for (unsigned int at = 0u; at < tool->runner->play.game.count.placements; at += 1u)
    {
        if ((part->owns->tool_group->takes[at] != 0u) && game_pose_lives(part, &(GamePoseCfg){.index = at}))
        {
            double value[GAME_TOOL_VALUES];
            GameToolCfg line = *tool;
            line.index = at;
            line.value = value;
            line.written = game_tool_group_valued(part->owns->tool_group, &part->owns->snap->snap, at, value);
            // the bits of five values are inside a byte
            part->owns->tool_group->wrote[at] = (unsigned char)line.written;
            const int put = game_tool_written(part, &line);
            taken = taken || put;
        }
    }
    return taken;
}

int game_group_put(const GamePart *part, const GameToolCfg *tool)
{
    if (!game_tool_group_fits(tool, part->owns->tool_group, &part->owns->snap->snap))
    {
        return 0;
    }
    if (game_live_plays(part, &(GameLiveCfg){.index = tool->index}))
    {
        return group_played(part, tool);
    }
    return EMBED_CALL(game_family_written, GameFamilyCfg, .game = &tool->runner->play.game, .key = tool->key,
                      .marks = part->owns->tool_group->takes, .edited = game_group_edited,
                      .context = &(GamePartUse){part, EMBED_NULL}, .drag = tool->drag) == REDDO2D_READ;
}
