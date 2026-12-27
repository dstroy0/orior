// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_create.c: the calls of game_create.h, with the steps that only they take
#include "game_create.h"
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
#include "game_frames.h"
#include "game_hierarchy.h"
#include "game_inspector.h"
#include "game_nest_line.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the end of the name of a light that an object carries, after the name of the object
static const char s_light_end[] = "_light";

// the corners of the square of a caster with no sprite, in pixels, as those of a new freeform light
static const int s_square[4][2] = {{-50, -50}, {50, -50}, {50, 50}, {-50, 50}};

static int create_free(const Reddo2dGame *game, const char *name);
static int create_name(const char *base, unsigned int turn, const char *end, char *name);

// the place of the command `name` among the commands, GAME_CREATE_COMMANDS where it is none of them
unsigned int game_create_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_CREATE_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_create_commands[at].command,
                                                      .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

// the object of the selected instance, or EMBED_NULL where the selection is no instance
const Reddo2dObject *game_create_object(const GameCreateCfg *args)
{
    const Reddo2dGame *const game = args->game;
    return (args->selected < game->count.placements) ? &game->objects[game->placements[args->selected].object]
                                                     : EMBED_NULL;
}

// the sprite of a new sprite light: that of the selected object, else the first of the objects. EMBED_NULL for none
const char *game_create_sprite(const GameCreateCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const Reddo2dObject *const object = game_create_object(args);
    if ((object != EMBED_NULL) && (object->sprite[0] != '\0'))
    {
        return object->sprite;
    }
    unsigned int at = 0u;
    while ((at < game->count.objects) && (game->objects[at].sprite[0] == '\0'))
    {
        at += 1u;
    }
    return (at < game->count.objects) ? game->objects[at].sprite : EMBED_NULL;
}

// the first blend style that no global light of `game` has, or REDDO2D_STYLES where each has one
unsigned int game_create_style(const Reddo2dGame *game)
{
    unsigned int taken = 0u;
    for (unsigned int at = 0u; at < game->count.lights; at += 1u)
    {
        const Reddo2dLight *const light = &game->lights[at];
        // a blend style is a whole number from 0 to 3 in 16.16
        const unsigned int style =
            (unsigned int)(light->value[REDDO2D_LIGHT_BLEND_STYLE] >> REDDO2D_FIXED_SHIFT) % REDDO2D_STYLES;
        taken |= (light->kind == REDDO2D_LIGHT_GLOBAL) ? (1u << style) : 0u;
    }
    unsigned int style = 0u;
    while ((style < REDDO2D_STYLES) && ((taken & (1u << style)) != 0u))
    {
        style += 1u;
    }
    return style;
}

// the greatest composite group of the objects of `game`, 0 for none
int game_create_composite(const Reddo2dGame *game)
{
    int greatest = 0;
    for (unsigned int at = 0u; at < game->count.objects; at += 1u)
    {
        const int group = (int)(game->objects[at].value[REDDO2D_OBJECT_COMPOSITE] >> REDDO2D_FIXED_SHIFT);
        greatest = (group > greatest) ? group : greatest;
    }
    return greatest;
}

// whether `name` fits and names nothing in `game`
static int create_free(const Reddo2dGame *game, const char *name)
{
    return EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = game, .name = name) == REDDO2D_NONE;
}

// `base` and `end` as a name into `name`. A number stands between them where `turn` is not 0. 1, or 0 for a name past
// its bound
static int create_name(const char *base, unsigned int turn, const char *end, char *name)
{
    VerbaLinea line = mmgr_line_over(name, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, base);
    if (turn != 0u)
    {
        mmgr_line_ch(&line, '_');
        mmgr_line_decimal(&line, turn, 1u);
    }
    mmgr_line_put(&line, end);
    return mmgr_line_finish(&line) != 0u;
}

// The first name of `base` that `game` does not have, into `name`. With `light`, the name of the light of that object
// goes there, and `game` must not have it either. 1, or 0 where the name goes past its bound
int game_create_names(const Reddo2dGame *game, const char *base, char *name, char *light)
{
    // each turn that fails meets a name of the game, and thus a turn past two times their count gives a free name
    const unsigned int turns = (2u * game->count.names) + 1u;
    for (unsigned int turn = 0u; turn < turns; turn += 1u)
    {
        if (!create_name(base, turn, "", name) || ((light != EMBED_NULL) && !create_name(name, 0u, s_light_end, light)))
        {
            return 0;
        }
        if (create_free(game, name) && ((light == EMBED_NULL) || create_free(game, light)))
        {
            return 1;
        }
    }
    return 0;
}

// the place of the end of the line `line`, from 1, that begins at `at` of the `length` bytes at `text`
Position game_create_line_end(const char *text, unsigned long long length, unsigned int at, unsigned int line)
{
    const char *const start = text + at;
    const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = start, .cap = length - at, .byte = '\n');
    // the end of a line is inside the text, after its start
    const unsigned long long bytes = (end != EMBED_NULL) ? (unsigned long long)(end - start) : (length - at);
    return (Position){(unsigned long long)line - 1ULL, game_inspector_units(start, bytes)};
}

// the line `line` over the text of the replace `write`, which goes in at `place` and replaces nothing
VerbaLinea game_create_begun(GameCreateWrite *write, Position place)
{
    write->from = place;
    write->to = place;
    return mmgr_line_over(write->text, GAME_CREATE_BYTES);
}

// the text `line` of the next replace of `entry` ended. A text past its bound adds no replace, and the command ends
void game_create_ended(GameCreateEntry *entry, VerbaLinea *line)
{
    GameCreateWrite *const write = &entry->writes[entry->count];
    write->length = mmgr_line_finish(line);
    entry->count = (write->length != 0ULL) ? (entry->count + 1u) : 0u;
}

// The line of the instance `near` with the changes `edit` onto `out`, with no line end. 1, or 0 where the text has
// another line there
int game_create_line(const GameCreateEntry *entry, const EachTextLengthCfg *args, const GameNestEdit *edit,
                     VerbaLinea *out)
{
    // the read of the game took the text, whose length an unsigned int holds
    return EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = entry->args->game, .text = args->text,
                      .length = (unsigned int)args->length, .index = entry->near, .edit = edit, .out = out);
}

// the text of the next replace of `entry`, which goes in for the whole line of the instance `near`
VerbaLinea game_create_line_begun(GameCreateEntry *entry, const EachTextLengthCfg *args)
{
    const Reddo2dPlacement *const placement = &entry->args->game->placements[entry->near];
    GameCreateWrite *const write = &entry->writes[entry->count];
    const VerbaLinea line = game_create_begun(write, (Position){(unsigned long long)placement->line - 1ULL, 0ULL});
    write->to = game_create_line_end(args->text, args->length, placement->at, placement->line);
    return line;
}

// The name of the instance `near` as a parent into `name`. An instance with no name gets the one of its object, and
// `named` is then 1. 1, or 0 where the name goes past its bound
int game_create_parent_name(const GameCreateEntry *entry, char *name, unsigned int *named)
{
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dPlacement *const placement = &game->placements[entry->near];
    *named = (placement->name[0] == '\0') ? 1u : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = placement->name, .bytes = REDDO2D_CHAIN_BYTES);
    return (*named == 0u) || EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = game,
                                        .base = game->objects[placement->object].name, .name_out = name);
}

// a new global light before the first light, or after the statement `game` of a file with no light
void game_create_global(GameCreateEntry *entry, const EachTextLengthCfg *args)
{
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dHeadPlace *const head = &game->head[REDDO2D_HEAD_GAME];
    const int first = game->count.lights == 0u;
    const unsigned int style = game_create_style(game);
    char name[REDDO2D_CHAIN_BYTES];
    if (!game_create_names(game, s_create_commands[entry->command].name, name, EMBED_NULL))
    {
        return;
    }
    const Position place = first ? game_create_line_end(args->text, args->length, head->at, head->line)
                                 : (Position){(unsigned long long)game->lights[0].line - 1ULL, 0ULL};
    VerbaLinea line = game_create_begun(&entry->writes[0], place);
    mmgr_line_put(&line, first ? "\nlight " : "light ");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, " global");
    if (style != 0u)
    {
        mmgr_line_put(&line, " blend_style ");
        mmgr_line_decimal(&line, style, 1u);
    }
    mmgr_line_put(&line, first ? "" : "\n");
    game_create_ended(entry, &line);
    *entry->args->kind_out = R2D_GAME_TREE_LIGHT;
    *entry->args->index_out = 0u;
}

// The key `key` of the line of `object` set to `value` in the next replace of `entry`. A value that the line gives
// goes away for it. A key that the line does not give goes after the last word of the line
void game_create_key(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object,
                     const char *key, const char *value)
{
    Reddo2dGameKey keys[REDDO2D_GAME_KEYS];
    unsigned int count = 0u;
    // the read of the game took the text, whose length an unsigned int holds. It took the line of the object too, and
    // thus the keys of the line read
    (void)EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = args->text, .length = (unsigned int)args->length,
                     .at = object->at, .keys_out = keys, .keys_count_out = &count);
    const Reddo2dGameKey *given = EMBED_NULL;
    unsigned int end = object->at;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int valued = keys[at].at != REDDO2D_NONE;
        const int named = valued && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = keys[at].key, .other = key,
                                               .cap = REDDO2D_CHAIN_BYTES);
        given = named ? &keys[at] : given;
        end = (valued && ((keys[at].at + keys[at].length) > end)) ? (keys[at].at + keys[at].length) : end;
    }
    const unsigned int from = (given != EMBED_NULL) ? given->at : end;
    const char *const start = args->text + object->at;
    const Position place = {(unsigned long long)object->line - 1ULL, game_inspector_units(start, from - object->at)};
    GameCreateWrite *const write = &entry->writes[entry->count];
    VerbaLinea line = game_create_begun(write, place);
    if (given != EMBED_NULL)
    {
        write->to.col += game_inspector_units(args->text + given->at, given->length);
    }
    else
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, key);
        mmgr_line_ch(&line, ' ');
    }
    mmgr_line_put(&line, value);
    game_create_ended(entry, &line);
}

// a new spot on `object`, on a line of its own before that of the object
void game_create_light(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object)
{
    char base[REDDO2D_CHAIN_BYTES];
    char light[REDDO2D_CHAIN_BYTES];
    if (!create_name(object->name, 0u, s_light_end, base) ||
        !game_create_names(entry->args->game, base, light, EMBED_NULL))
    {
        return;
    }
    game_create_key(entry, args, object, "light", light);
    VerbaLinea line =
        game_create_begun(&entry->writes[entry->count], (Position){(unsigned long long)object->line - 1ULL, 0ULL});
    mmgr_line_put(&line, "light ");
    mmgr_line_put(&line, light);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, s_create_commands[entry->command].kind);
    mmgr_line_ch(&line, '\n');
    game_create_ended(entry, &line);
}

// `object` made a caster. One with no sprite and no points takes the corners of a square after its line
void game_create_caster(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object)
{
    const int sprited = (object->sprite[0] != '\0') || (object->mask[0] != '\0');
    if (!sprited && (object->caster_points == 0u))
    {
        VerbaLinea line = game_create_begun(&entry->writes[entry->count],
                                            game_create_line_end(args->text, args->length, object->at, object->line));
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            mmgr_line_put(&line, "\ncaster_point ");
            mmgr_line_put(&line, object->name);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal_signed(&line, s_square[at][0]);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal_signed(&line, s_square[at][1]);
        }
        game_create_ended(entry, &line);
    }
    game_create_key(entry, args, object, "shadow_caster", sprited ? "sprite_renderer" : "shape_editor");
}

int game_create_named(const GameCreateCfg *args)
{
    return game_create_command(args->name) < GAME_CREATE_COMMANDS;
}

// the instance whose line the command `command` changes, or REDDO2D_NONE
unsigned int game_create_near(const GameCreateCfg *args, unsigned int command)
{
    // a command past the global light changes an object, and a global light has no instance
    return (command == GAME_CREATE_CHILD) ? args->selected
                                          : ((command < GAME_CREATE_GLOBAL) ? args->adopter : REDDO2D_NONE);
}

#define GAME_CREATE_CASTER 7u

static void create_place_put(const GameCreateEntry *entry, VerbaLinea *line);
static void create_instance(GameCreateEntry *entry, const EachTextLengthCfg *args);

// The place of a new instance as the two numbers of its line onto `line`. A child of the selection stands at the place
// 0, 0 of it. A default parent with no area gives no way back from the room, and its child stands at 0, 0 too
static void create_place_put(const GameCreateEntry *entry, VerbaLinea *line)
{
    const GameCreateCfg *const args = entry->args;
    if (entry->near == REDDO2D_NONE)
    {
        mmgr_line_decimal_signed(line, args->place_x);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal_signed(line, args->place_y);
        return;
    }
    Reddo2dTransform inside = {0};
    if (entry->command != GAME_CREATE_CHILD)
    {
        // the camera keeps its middle from -32768 to 32767 (game_editor.c), and 16.16 takes that
        Reddo2dTransform frame = {.x = (embed_i32)(args->place_x * 65536LL),
                                  .y = (embed_i32)(args->place_y * 65536LL),
                                  .xscale = REDDO2D_FIXED(1),
                                  .yscale = REDDO2D_FIXED(1)};
        EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &frame);
        Reddo2dTransform local = {0};
        const int goes = game_frames_inside(&entry->frames, entry->near, &frame, &local);
        inside = goes ? local : inside;
    }
    statement_value_put(line, (double)inside.x / 65536.0);
    mmgr_line_ch(line, ' ');
    statement_value_put(line, (double)inside.y / 65536.0);
}

// a new instance of a new object, with its light where the command has the kind of one, after the last instance
static void create_instance(GameCreateEntry *entry, const EachTextLengthCfg *args)
{
    const Reddo2dGame *const game = entry->args->game;
    const GameCreateRow *const row = &s_create_commands[entry->command];
    const Reddo2dHeadPlace *const head = &game->head[REDDO2D_HEAD_GAME];
    const Reddo2dPlacement *const last =
        (game->count.placements != 0u) ? &game->placements[game->count.placements - 1u] : EMBED_NULL;
    char name[REDDO2D_CHAIN_BYTES];
    char light[REDDO2D_CHAIN_BYTES];
    const int child = entry->near != REDDO2D_NONE;
    char parent[REDDO2D_CHAIN_BYTES];
    unsigned int named = 0u;
    if (!game_create_names(game, row->name, name, (row->kind != EMBED_NULL) ? light : EMBED_NULL) ||
        (child && !game_create_parent_name(entry, parent, &named)))
    {
        return;
    }
    VerbaLinea line = game_create_begun(
        &entry->writes[0], game_create_line_end(args->text, args->length, (last != EMBED_NULL) ? last->at : head->at,
                                                (last != EMBED_NULL) ? last->line : head->line));
    if (row->kind != EMBED_NULL)
    {
        mmgr_line_put(&line, "\nlight ");
        mmgr_line_put(&line, light);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, row->kind);
    }
    if (entry->command == GAME_CREATE_SPRITE)
    {
        mmgr_line_put(&line, " sprite ");
        mmgr_line_put(&line, game_create_sprite(entry->args));
    }
    mmgr_line_put(&line, "\nobject ");
    mmgr_line_put(&line, name);
    if (row->kind != EMBED_NULL)
    {
        mmgr_line_put(&line, " light ");
        mmgr_line_put(&line, light);
    }
    mmgr_line_put(&line, "\ninstance ");
    mmgr_line_put(&line, name);
    mmgr_line_ch(&line, ' ');
    create_place_put(entry, &line);
    if (child)
    {
        mmgr_line_put(&line, " parent ");
        statement_name_put(&line, parent);
    }
    game_create_ended(entry, &line);
    if (named != 0u)
    {
        const GameNestEdit edit = {.name = parent};
        VerbaLinea over = game_create_line_begun(entry, args);
        if (!game_create_line(entry, args, &edit, &over))
        {
            // the command ends with no text, as one with a text past its bound does
            entry->count = 0u;
            return;
        }
        game_create_ended(entry, &over);
    }
    *entry->args->kind_out = R2D_GAME_TREE_INSTANCE;
    *entry->args->index_out = game->count.placements;
}

// the replaces of the command laid against the text, inside the call that reads it
void game_create_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCreateEntry *const entry = (GameCreateEntry *)args->context;
    const Reddo2dObject *const object = game_create_object(entry->args);
    if (entry->command == GAME_CREATE_GLOBAL)
    {
        game_create_global(entry, args);
    }
    else if (entry->command < GAME_CREATE_GLOBAL)
    {
        create_instance(entry, args);
    }
    else if (entry->command == GAME_CREATE_LIGHT)
    {
        game_create_light(entry, args, object);
    }
    else if (entry->command == GAME_CREATE_CASTER)
    {
        game_create_caster(entry, args, object);
    }
    else
    {
        char group[16];
        VerbaLinea line = mmgr_line_over(group, EMBED_SIZEOF(group));
        mmgr_line_decimal_signed(&line, (long long)game_create_composite(entry->args->game) + 1LL);
        (void)mmgr_line_finish(&line);
        game_create_key(entry, args, object, "composite", group);
    }
}
