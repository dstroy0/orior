// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector_group.c: the lines that the selected instances share in the inspector (game_inspector_group.h). Two
// instances of one object have one line of it, and thus the module lists each line once, in the order of the text.
//
// The write copies that of a family (game_family.c). The span from the first line to the last one goes to the view as
// one replace, and the text between the lines stays. The first read of the text gives the size of the cell, and the
// second read fills it
#include "game_inspector_group.h"
#include "game_editor.h"
#include "game_inspector.h"
#include "game_inspector_write.h"
#include "game_live.h"
#include "game_nest_line.h"
#include "game_picks.h"
#include "game_replace.h"
#include "game_sections.h"

#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "memoria_operor/memoria_operor.h"

// the kinds of a line that instances can share
#define GROUP_KINDS 3u

// the words of an `instance` line before its keys: the object, x and y
#define GROUP_PLACES 3u

// the mark of a selected instance, as r2d_game_picks.marked gives it
#define GROUP_CHOSEN 1u

_Static_assert(REDDO2D_INSTANCES >= REDDO2D_OBJECTS, "the list of the lines holds each object");
_Static_assert(REDDO2D_INSTANCES >= REDDO2D_LIGHTS, "the list of the lines holds each light");

// The group. First a mark for each selected instance, the count of the instances, and that of the selected ones. Then a
// byte for each key of an object and of a light whose value differs.
//
// Last the lines of one kind in the order of the text. A line has its place, its number, and the object, the light or
// the instance that it is of
typedef struct
{
    unsigned char marks[REDDO2D_INSTANCES];
    unsigned int instances;
    unsigned int count;
    unsigned char mixed[GROUP_KINDS][REDDO2D_GAME_KEYS];
    unsigned int at[REDDO2D_INSTANCES];
    unsigned int number[REDDO2D_INSTANCES];
    unsigned int owner[REDDO2D_INSTANCES];
    unsigned int lines;
} GameInspectorGroup;

static GameInspectorGroup s_group;
static Reddo2dGameKey s_keys[REDDO2D_GAME_KEYS];
static Reddo2dGameKey s_others[REDDO2D_GAME_KEYS];

// The write of the lines. First the call, then the cell of the text that goes in and its size. Then the answer, and the
// replace
typedef struct
{
    const GameInspectorGroupCfg *args;
    char *put;
    size_t room;
    unsigned int answer;
    GameReplace replace;
} GameInspectorGroupEntry;

// a line of the statement `owner` at the place `at`, whose number is `number`, put after the lines
static void group_line_added(unsigned int owner, unsigned int at, unsigned int number)
{
    s_group.at[s_group.lines] = at;
    s_group.number[s_group.lines] = number;
    s_group.owner[s_group.lines] = owner;
    s_group.lines += 1u;
}

// the light of the object of the instance `at`, REDDO2D_NONE for none
static unsigned int group_lamp(const Reddo2dGame *game, unsigned int at)
{
    return game->objects[game->placements[at].object].lamp;
}

// 1 where a selected instance has the object or the light `owner` of the kind `kind`
static int group_owned(const Reddo2dGame *game, unsigned int kind, unsigned int owner)
{
    unsigned int at = 0u;
    while ((at < s_group.instances) &&
           ((s_group.marks[at] == 0u) ||
            (((kind == R2D_GAME_SECTION_OBJECT) ? game->placements[at].object : group_lamp(game, at)) != owner)))
    {
        at += 1u;
    }
    return at < s_group.instances;
}

// the lines of the kind `kind` that the selection has, each one once in the list
static void group_listed(const Reddo2dGame *game, unsigned int kind)
{
    s_group.lines = 0u;
    for (unsigned int at = 0u; (kind == R2D_GAME_SECTION_INSTANCE) && (at < s_group.instances); at += 1u)
    {
        if (s_group.marks[at] != 0u)
        {
            group_line_added(at, game->placements[at].at, game->placements[at].line);
        }
    }
    for (unsigned int at = 0u; (kind == R2D_GAME_SECTION_OBJECT) && (at < game->count.objects); at += 1u)
    {
        if (group_owned(game, kind, at))
        {
            group_line_added(at, game->objects[at].at, game->objects[at].line);
        }
    }
    for (unsigned int at = 0u; (kind == R2D_GAME_SECTION_LIGHT) && (at < game->count.lights); at += 1u)
    {
        if (group_owned(game, kind, at))
        {
            group_line_added(at, game->lights[at].at, game->lights[at].line);
        }
    }
}

// The keys of the line at `at` of the `length` bytes at `text` into `keys`. The answer is the count of them, 0 where
// the line does not read
static unsigned int group_keyed(const char *text, unsigned long long length, unsigned int at, Reddo2dGameKey *keys)
{
    unsigned int count = 0u;
    // the read of the game took the text, which is at most REDDO2D_FILE_BYTES
    const int reads = (at < length) && (length <= REDDO2D_FILE_BYTES) &&
                      (EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = text, .length = (unsigned int)length,
                                  .at = at, .keys_out = keys, .keys_count_out = &count) == REDDO2D_READ);
    return reads ? count : 0u;
}

// 1 where two keys of the text `text` have one value: both lines give the same bytes, or neither of them gives one
static int group_alike(const char *text, const Reddo2dGameKey *one, const Reddo2dGameKey *other)
{
    const int given = one->at != REDDO2D_NONE;
    return (given == (other->at != REDDO2D_NONE)) &&
           (!given || ((one->length == other->length) &&
                       (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + one->at, .other = text + other->at,
                                   .bytes = (embed_word)one->length) == 0)));
}

// the keys of the kind `kind` whose value differs between the lines that the selection has
static void group_compared(const GameInspectorGroupCfg *args, unsigned int kind)
{
    group_listed(args->game, kind);
    const unsigned int count =
        (s_group.lines != 0u) ? group_keyed(args->text, args->length, s_group.at[0], s_keys) : 0u;
    for (unsigned int line = 1u; line < s_group.lines; line += 1u)
    {
        const unsigned int others = group_keyed(args->text, args->length, s_group.at[line], s_others);
        for (unsigned int word = 0u; word < count; word += 1u)
        {
            const int alike = (word < others) && group_alike(args->text, &s_keys[word], &s_others[word]);
            s_group.mixed[kind][word] = alike ? s_group.mixed[kind][word] : 1u;
        }
    }
}

int game_inspector_group_several(const GameInspectorGroupCfg *args)
{
    (void)args;
    return s_group.count > 1u;
}

int game_inspector_group_has(const GameInspectorGroupCfg *args)
{
    return (args->index < s_group.instances) && (s_group.marks[args->index] != 0u);
}

int game_inspector_group_shares(const GameInspectorGroupCfg *args)
{
    return (args->kind != R2D_GAME_SECTION_LIGHT) || !group_owned(args->game, args->kind, REDDO2D_NONE);
}

void game_inspector_group_read(const GameInspectorGroupCfg *args)
{
    s_group.count = 0u;
    s_group.instances = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_group.mixed, .val = 0, .bytes = sizeof(s_group.mixed));
    if (args->index == REDDO2D_NONE)
    {
        return;
    }
    s_group.instances = args->game->count.placements;
    r2d_game_picks.marked(&(R2dGamePicksCfg){.count = s_group.instances, .tops_out = s_group.marks});
    for (unsigned int at = 0u; at < s_group.instances; at += 1u)
    {
        s_group.marks[at] = (s_group.marks[at] == GROUP_CHOSEN) ? 1u : 0u;
        s_group.count += s_group.marks[at];
    }
    if (game_inspector_group_several(args))
    {
        group_compared(args, R2D_GAME_SECTION_OBJECT);
        group_compared(args, R2D_GAME_SECTION_LIGHT);
    }
}

// the instance `index` as the inspector shows it into `out`: that of the world in a play, and else that of the text
static int group_placement(const Reddo2dGame *game, unsigned int index, Reddo2dPlacement *out)
{
    const GameLiveCfg live = {.index = index, .placement_out = out};
    if (game_live_plays(&live))
    {
        return game_live_placement(&live);
    }
    *out = game->placements[index];
    return 1;
}

// 1 where the value `word` of the instances `one` and `other` differs
static int group_differs(const Reddo2dPlacement *one, const Reddo2dPlacement *other, unsigned int word)
{
    if (word < GROUP_PLACES)
    {
        const int apart[GROUP_PLACES] = {one->object != other->object, one->x != other->x, one->y != other->y};
        return apart[word];
    }
    const unsigned int key = word - GROUP_PLACES;
    if (key < REDDO2D_PLACEMENT_VALUES)
    {
        return one->value[key] != other->value[key];
    }
    // two instances have one name only where neither has a name
    return (key == REDDO2D_PLACEMENT_NAME) ? ((one->name[0] != '\0') || (other->name[0] != '\0'))
                                           : (one->parent != other->parent);
}

int game_inspector_group_mixed(const GameInspectorGroupCfg *args)
{
    if (!game_inspector_group_several(args) || (args->kind >= GROUP_KINDS))
    {
        return 0;
    }
    if (args->kind != R2D_GAME_SECTION_INSTANCE)
    {
        return s_group.mixed[args->kind][args->word] != 0u;
    }
    Reddo2dPlacement own;
    int mixed = 0;
    const int lives = group_placement(args->game, args->index, &own);
    for (unsigned int at = 0u; lives && !mixed && (at < s_group.instances); at += 1u)
    {
        Reddo2dPlacement other;
        mixed = (s_group.marks[at] != 0u) && (at != args->index) && group_placement(args->game, at, &other) &&
                group_differs(&own, &other, args->word);
    }
    return mixed;
}

// the end of the line that begins at `at`
static unsigned int group_end(const EachTextLengthCfg *args, unsigned int at)
{
    // the length is REDDO2D_FILE_BYTES at most, as group_fits tested
    return EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = (unsigned int)args->length,
                      .at = at);
}

// 1 where the text has the place of each line
static int group_fits(const EachTextLengthCfg *args)
{
    return (args->length <= REDDO2D_FILE_BYTES) && (s_group.at[s_group.lines - 1u] < args->length);
}

// the room of the lines, inside the call that reads the text
static void group_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the lines
    GameInspectorGroupEntry *const entry = (GameInspectorGroupEntry *)args->context;
    if (group_fits(args))
    {
        entry->room = (size_t)(group_end(args, s_group.at[s_group.lines - 1u]) - s_group.at[0]) +
                      ((size_t)s_group.lines * (size_t)GAME_INSPECTOR_ENTRY_BYTES) + 1u;
    }
}

// The line `line` of the list onto `out` with its new value. The answer is that of game_inspector_span, and
// REDDO2D_UNKNOWN for a line that the text has no more
static unsigned int group_line_put(const EachTextLengthCfg *args, const GameInspectorGroupCfg *cfg, unsigned int line,
                                   VerbaLinea *out)
{
    const unsigned int at = s_group.at[line];
    const unsigned int count = group_keyed(args->text, args->length, at, s_keys);
    const unsigned int end = group_end(args, at);
    if (cfg->word >= count)
    {
        mmgr_line_put_n(out, args->text + at, end - at);
        return REDDO2D_UNKNOWN;
    }
    GameInspectorRow row;
    GameInspectorWriteCfg write = {.text = args->text,
                                   .length = args->length,
                                   .at = at,
                                   .keys = s_keys,
                                   .count = count,
                                   .word = cfg->word,
                                   .row_out = &row};
    write.end = game_inspector_last(&write);
    game_inspector_placed(&write);
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    char value[GAME_INSPECTOR_ENTRY_BYTES];
    VerbaLinea put = mmgr_line_over(value, sizeof(value));
    // an instance with the state of its object needs no key
    const int plain =
        cfg->states &&
        ((cfg->game->objects[cfg->game->placements[s_group.owner[line]].object].value[REDDO2D_OBJECT_ACTIVE] != 0) ==
         (cfg->active != 0));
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

// The lines built into the cell, inside the call that reads the text
static void group_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the lines
    GameInspectorGroupEntry *const entry = (GameInspectorGroupEntry *)args->context;
    if (!group_fits(args))
    {
        return;
    }
    const unsigned int last = s_group.lines - 1u;
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    unsigned int from = s_group.at[0];
    for (unsigned int line = 0u; line < s_group.lines; line += 1u)
    {
        mmgr_line_put_n(&out, args->text + from, s_group.at[line] - from);
        const unsigned int answer = group_line_put(args, entry->args, line, &out);
        entry->answer = (answer == REDDO2D_UNKNOWN) ? entry->answer : answer;
        from = group_end(args, s_group.at[line]);
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    // the same text is no change, and it makes no step of the undo
    const int same = (bytes == (unsigned long long)(from - s_group.at[0])) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text + s_group.at[0], .other = entry->put,
                                 .bytes = (embed_word)bytes) == 0);
    entry->replace =
        (GameReplace){.put = entry->put,
                      .length = bytes,
                      .from_line = (unsigned long long)s_group.number[0] - 1ULL,
                      .to_line = (unsigned long long)s_group.number[last] - 1ULL,
                      .to_column = game_inspector_units(args->text + s_group.at[last], from - s_group.at[last]),
                      .ready = (entry->answer == REDDO2D_READ) && (bytes != 0ULL) && !same};
}

unsigned int game_inspector_group_entered(const GameInspectorGroupCfg *args)
{
    GameInspectorGroupEntry entry = {.args = args, .answer = REDDO2D_UNKNOWN};
    group_listed(args->game, args->kind);
    if (s_group.lines != 0u)
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = group_measured,
                         .context = &entry);
    }
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if (entry.put == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = group_built, .context = &entry, .replace = &entry.replace, .drag = VIEW_DRAG_NONE});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    return (entry.answer != REDDO2D_READ) ? entry.answer : (sent ? REDDO2D_READ : REDDO2D_UNKNOWN);
}
