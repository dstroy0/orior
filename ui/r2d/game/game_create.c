// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_create.c: the commands of the menus GameObject and Component (game_create.h). Each command reads its places
// inside the call that reads the text. It then goes to the view as a replace, as the points of a shape do
// (game_shape_write.c). A command with two replaces joins them as one drag, and thus one undo takes back both.
//
// The second replace of a command lies before the first in the text. Thus its places stay right after the first.
//
// Create Empty Child puts its instance at the place of the selection, as its child, and a parent with no name gets one.
// Each other new instance goes below the default parent of the Hierarchy, where it has one, and keeps its place in the
// room.
//
// Create Empty Parent puts its instance before the line of the selection. The new parent has the place of the
// selection, and the selection stands at the place 0, 0 of it.
//
// A light of the menu GameObject is an instance of a new object that carries a new light. Its lines go after the last
// instance of the file. A global light has no instance, and its line goes before the first light. A blend style has one
// global light on a layer, and thus a new one takes the first blend style that has none.
//
// A component goes on the object of the selected instance. A new light is a spot, as a new Light 2D of Unity is. A new
// caster takes the shape of its sprite. An object with no sprite takes the square of a new freeform light
#include "game_create.h"
#include "game_inspector.h"
#include "game_nest_line.h"
#include "game_nested.h"
#include "game_tree.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the commands, in the order of the menus
#define GAME_CREATE_EMPTY 0u
#define GAME_CREATE_CHILD 1u
#define GAME_CREATE_FREEFORM 2u
#define GAME_CREATE_SPRITE 3u
#define GAME_CREATE_SPOT 4u
#define GAME_CREATE_GLOBAL 5u
#define GAME_CREATE_LIGHT 6u
#define GAME_CREATE_CASTER 7u
#define GAME_CREATE_COMPOSITE 8u
#define GAME_CREATE_PARENT 9u
#define GAME_CREATE_COMMANDS 10u

// the bytes of a replace: six names, and the words and the numbers beside them
#define GAME_CREATE_BYTES (8u * REDDO2D_CHAIN_BYTES)

// the most replaces of a command
#define GAME_CREATE_WRITES 2u

// a command: its name, the name of its new object or light, and the kind of its light. Each is NULL for none
typedef struct
{
    const char *command;
    const char *name;
    const char *kind;
} GameCreateRow;

// one replace: the text that goes in and its bytes, then the span that it replaces
typedef struct
{
    char text[GAME_CREATE_BYTES];
    unsigned long long length;
    Position from;
    Position to;
} GameCreateWrite;

// The write of a command: its call and its place among the commands. `near` is the instance whose line the command
// changes: the selection, or the default parent where that takes the new instance. REDDO2D_NONE is no such instance.
// Then come the replaces and their count
typedef struct
{
    const GameCreateCfg *args;
    unsigned int command;
    unsigned int near;
    GameCreateWrite writes[GAME_CREATE_WRITES];
    unsigned int count;
} GameCreateEntry;

static const GameCreateRow s_commands[GAME_CREATE_COMMANDS] = {
    {"create-empty", "game_object", NULL},
    {"create-empty-child", "game_object", NULL},
    {"freeform-light-2d", "freeform_light_2d", "freeform"},
    {"sprite-light-2d", "sprite_light_2d", "sprite"},
    {"spot-light-2d", "spot_light_2d", "spot"},
    {"global-light-2d", "global_light_2d", "global"},
    {"light-2d", NULL, "spot"},
    {"shadow-caster-2d", NULL, NULL},
    {"composite-shadow-caster-2d", NULL, NULL},
    {"create-empty-parent", "game_object", NULL},
};

// the end of the name of a light that an object carries, after the name of the object
static const char s_light_end[] = "_light";

// the corners of the square of a caster with no sprite, in pixels, as those of a new freeform light
static const int s_square[4][2] = {{-50, -50}, {50, -50}, {50, 50}, {-50, 50}};

// the place of the command `name` among the commands, GAME_CREATE_COMMANDS where it is none of them
static unsigned int create_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_CREATE_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_commands[at].command,
                                                      .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

// the object of the selected instance, or NULL where the selection is no instance
static const Reddo2dObject *create_object(const GameCreateCfg *args)
{
    const Reddo2dGame *const game = args->game;
    return (args->selected < game->count.placements) ? &game->objects[game->placements[args->selected].object] : NULL;
}

// the sprite of a new sprite light: that of the selected object, else the first of the objects. NULL for none
static const char *create_sprite(const GameCreateCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const Reddo2dObject *const object = create_object(args);
    if ((object != NULL) && (object->sprite[0] != '\0'))
    {
        return object->sprite;
    }
    unsigned int at = 0u;
    while ((at < game->count.objects) && (game->objects[at].sprite[0] == '\0'))
    {
        at += 1u;
    }
    return (at < game->count.objects) ? game->objects[at].sprite : NULL;
}

// the first blend style that no global light of `game` has, or REDDO2D_STYLES where each has one
static unsigned int create_style(const Reddo2dGame *game)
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
static int create_composite(const Reddo2dGame *game)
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
static int create_names(const Reddo2dGame *game, const char *base, char *name, char *light)
{
    // each turn that fails meets a name of the game, and thus a turn past two times their count gives a free name
    const unsigned int turns = (2u * game->count.names) + 1u;
    for (unsigned int turn = 0u; turn < turns; turn += 1u)
    {
        if (!create_name(base, turn, "", name) || ((light != NULL) && !create_name(name, 0u, s_light_end, light)))
        {
            return 0;
        }
        if (create_free(game, name) && ((light == NULL) || create_free(game, light)))
        {
            return 1;
        }
    }
    return 0;
}

// the place of the end of the line `line`, from 1, that begins at `at` of the `length` bytes at `text`
static Position create_line_end(const char *text, unsigned long long length, unsigned int at, unsigned int line)
{
    const char *const start = text + at;
    const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = start, .cap = length - at, .byte = '\n');
    // the end of a line is inside the text, after its start
    const unsigned long long bytes = (end != NULL) ? (unsigned long long)(end - start) : (length - at);
    return (Position){(unsigned long long)line - 1ULL, game_inspector_units(start, bytes)};
}

// the line `line` over the text of the replace `write`, which goes in at `place` and replaces nothing
static VerbaLinea create_begun(GameCreateWrite *write, Position place)
{
    write->from = place;
    write->to = place;
    return mmgr_line_over(write->text, GAME_CREATE_BYTES);
}

// the text `line` of the next replace of `entry` ended. A text past its bound adds no replace, and the command ends
static void create_ended(GameCreateEntry *entry, VerbaLinea *line)
{
    GameCreateWrite *const write = &entry->writes[entry->count];
    write->length = mmgr_line_finish(line);
    entry->count = (write->length != 0ULL) ? (entry->count + 1u) : 0u;
}

// The line of the instance `near` with the changes `edit` onto `out`, with no line end. 1, or 0 where the text has
// another line there
static int create_line(const GameCreateEntry *entry, const EachTextLengthCfg *args, const GameNestEdit *edit,
                       VerbaLinea *out)
{
    // the read of the game took the text, whose length an unsigned int holds
    return EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = entry->args->game, .text = args->text,
                      .length = (unsigned int)args->length, .index = entry->near, .edit = edit, .out = out);
}

// the text of the next replace of `entry`, which goes in for the whole line of the instance `near`
static VerbaLinea create_line_begun(GameCreateEntry *entry, const EachTextLengthCfg *args)
{
    const Reddo2dPlacement *const placement = &entry->args->game->placements[entry->near];
    GameCreateWrite *const write = &entry->writes[entry->count];
    const VerbaLinea line = create_begun(write, (Position){(unsigned long long)placement->line - 1ULL, 0ULL});
    write->to = create_line_end(args->text, args->length, placement->at, placement->line);
    return line;
}

// The name of the instance `near` as a parent into `name`. An instance with no name gets the one of its object, and
// `named` is then 1. 1, or 0 where the name goes past its bound
static int create_parent_name(const GameCreateEntry *entry, char *name, unsigned int *named)
{
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dPlacement *const placement = &game->placements[entry->near];
    *named = (placement->name[0] == '\0') ? 1u : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = placement->name, .bytes = REDDO2D_CHAIN_BYTES);
    return (*named == 0u) || EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = game,
                                        .base = game->objects[placement->object].name, .name_out = name);
}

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
        // the camera keeps its middle from -32768 to 32767 (game_camera.c), and 16.16 takes that
        Reddo2dTransform frame = {.x = (embed_i32)(args->place_x * 65536LL),
                                  .y = (embed_i32)(args->place_y * 65536LL),
                                  .xscale = REDDO2D_FIXED(1),
                                  .yscale = REDDO2D_FIXED(1)};
        EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &frame);
        Reddo2dTransform local = {0};
        const int goes =
            game_nested_inside(&(GameNestedCfg){.index = entry->near, .frame = &frame, .local_out = &local});
        inside = goes ? local : inside;
    }
    statement_value_put(line, (double)inside.x / 65536.0);
    mmgr_line_ch(line, ' ');
    statement_value_put(line, (double)inside.y / 65536.0);
}

// a new parent of the selected instance, at its place and below its parent
static void create_parent(GameCreateEntry *entry, const EachTextLengthCfg *args)
{
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dPlacement *const placement = &game->placements[entry->args->selected];
    char object[REDDO2D_CHAIN_BYTES];
    char name[REDDO2D_CHAIN_BYTES];
    if (!create_names(game, s_commands[entry->command].name, object, NULL) ||
        !EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = game, .base = object, .name_out = name))
    {
        return;
    }
    VerbaLinea line = create_line_begun(entry, args);
    mmgr_line_put(&line, "object ");
    mmgr_line_put(&line, object);
    mmgr_line_put(&line, "\ninstance ");
    mmgr_line_put(&line, object);
    mmgr_line_ch(&line, ' ');
    statement_value_put(&line, (double)placement->x / 65536.0);
    mmgr_line_ch(&line, ' ');
    statement_value_put(&line, (double)placement->y / 65536.0);
    if (placement->parent != REDDO2D_NONE)
    {
        mmgr_line_put(&line, " parent ");
        statement_name_put(&line, game->placements[placement->parent].name);
    }
    mmgr_line_put(&line, " name ");
    mmgr_line_put(&line, name);
    mmgr_line_ch(&line, '\n');
    const GameNestEdit edit = {.parented = 1u, .parent = name, .written = (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)};
    if (!create_line(entry, args, &edit, &line))
    {
        return;
    }
    create_ended(entry, &line);
    *entry->args->kind_out = R2D_GAME_TREE_INSTANCE;
    *entry->args->index_out = entry->args->selected;
}

// a new instance of a new object, with its light where the command has the kind of one, after the last instance
static void create_instance(GameCreateEntry *entry, const EachTextLengthCfg *args)
{
    const Reddo2dGame *const game = entry->args->game;
    const GameCreateRow *const row = &s_commands[entry->command];
    const Reddo2dHeadPlace *const head = &game->head[REDDO2D_HEAD_GAME];
    const Reddo2dPlacement *const last =
        (game->count.placements != 0u) ? &game->placements[game->count.placements - 1u] : NULL;
    char name[REDDO2D_CHAIN_BYTES];
    char light[REDDO2D_CHAIN_BYTES];
    const int child = entry->near != REDDO2D_NONE;
    char parent[REDDO2D_CHAIN_BYTES];
    unsigned int named = 0u;
    if (!create_names(game, row->name, name, (row->kind != NULL) ? light : NULL) ||
        (child && !create_parent_name(entry, parent, &named)))
    {
        return;
    }
    VerbaLinea line =
        create_begun(&entry->writes[0], create_line_end(args->text, args->length, (last != NULL) ? last->at : head->at,
                                                        (last != NULL) ? last->line : head->line));
    if (row->kind != NULL)
    {
        mmgr_line_put(&line, "\nlight ");
        mmgr_line_put(&line, light);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, row->kind);
    }
    if (entry->command == GAME_CREATE_SPRITE)
    {
        mmgr_line_put(&line, " sprite ");
        mmgr_line_put(&line, create_sprite(entry->args));
    }
    mmgr_line_put(&line, "\nobject ");
    mmgr_line_put(&line, name);
    if (row->kind != NULL)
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
    create_ended(entry, &line);
    if (named != 0u)
    {
        const GameNestEdit edit = {.name = parent};
        VerbaLinea over = create_line_begun(entry, args);
        if (!create_line(entry, args, &edit, &over))
        {
            // the command ends with no text, as one with a text past its bound does
            entry->count = 0u;
            return;
        }
        create_ended(entry, &over);
    }
    *entry->args->kind_out = R2D_GAME_TREE_INSTANCE;
    *entry->args->index_out = game->count.placements;
}

// a new global light before the first light, or after the statement `game` of a file with no light
static void create_global(GameCreateEntry *entry, const EachTextLengthCfg *args)
{
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dHeadPlace *const head = &game->head[REDDO2D_HEAD_GAME];
    const int first = game->count.lights == 0u;
    const unsigned int style = create_style(game);
    char name[REDDO2D_CHAIN_BYTES];
    if (!create_names(game, s_commands[entry->command].name, name, NULL))
    {
        return;
    }
    const Position place = first ? create_line_end(args->text, args->length, head->at, head->line)
                                 : (Position){(unsigned long long)game->lights[0].line - 1ULL, 0ULL};
    VerbaLinea line = create_begun(&entry->writes[0], place);
    mmgr_line_put(&line, first ? "\nlight " : "light ");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, " global");
    if (style != 0u)
    {
        mmgr_line_put(&line, " blend_style ");
        mmgr_line_decimal(&line, style, 1u);
    }
    mmgr_line_put(&line, first ? "" : "\n");
    create_ended(entry, &line);
    *entry->args->kind_out = R2D_GAME_TREE_LIGHT;
    *entry->args->index_out = 0u;
}

// The key `key` of the line of `object` set to `value` in the next replace of `entry`. A value that the line gives
// goes away for it. A key that the line does not give goes after the last word of the line
static void create_key(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object,
                       const char *key, const char *value)
{
    Reddo2dGameKey keys[REDDO2D_GAME_KEYS];
    unsigned int count = 0u;
    // the read of the game took the text, whose length an unsigned int holds. It took the line of the object too, and
    // thus the keys of the line read
    (void)EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = args->text, .length = (unsigned int)args->length,
                     .at = object->at, .keys_out = keys, .keys_count_out = &count);
    const Reddo2dGameKey *given = NULL;
    unsigned int end = object->at;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int valued = keys[at].at != REDDO2D_NONE;
        const int named = valued && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = keys[at].key, .other = key,
                                               .cap = REDDO2D_CHAIN_BYTES);
        given = named ? &keys[at] : given;
        end = (valued && ((keys[at].at + keys[at].length) > end)) ? (keys[at].at + keys[at].length) : end;
    }
    const unsigned int from = (given != NULL) ? given->at : end;
    const char *const start = args->text + object->at;
    const Position place = {(unsigned long long)object->line - 1ULL, game_inspector_units(start, from - object->at)};
    GameCreateWrite *const write = &entry->writes[entry->count];
    VerbaLinea line = create_begun(write, place);
    if (given != NULL)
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
    create_ended(entry, &line);
}

// a new spot on `object`, on a line of its own before that of the object
static void create_light(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object)
{
    char base[REDDO2D_CHAIN_BYTES];
    char light[REDDO2D_CHAIN_BYTES];
    if (!create_name(object->name, 0u, s_light_end, base) || !create_names(entry->args->game, base, light, NULL))
    {
        return;
    }
    create_key(entry, args, object, "light", light);
    VerbaLinea line =
        create_begun(&entry->writes[entry->count], (Position){(unsigned long long)object->line - 1ULL, 0ULL});
    mmgr_line_put(&line, "light ");
    mmgr_line_put(&line, light);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, s_commands[entry->command].kind);
    mmgr_line_ch(&line, '\n');
    create_ended(entry, &line);
}

// `object` made a caster. One with no sprite and no points takes the corners of a square after its line
static void create_caster(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object)
{
    const int sprited = (object->sprite[0] != '\0') || (object->mask[0] != '\0');
    if (!sprited && (object->caster_points == 0u))
    {
        VerbaLinea line = create_begun(&entry->writes[entry->count],
                                       create_line_end(args->text, args->length, object->at, object->line));
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            mmgr_line_put(&line, "\ncaster_point ");
            mmgr_line_put(&line, object->name);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal_signed(&line, s_square[at][0]);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal_signed(&line, s_square[at][1]);
        }
        create_ended(entry, &line);
    }
    create_key(entry, args, object, "shadow_caster", sprited ? "sprite_renderer" : "shape_editor");
}

// the replaces of the command laid against the text, inside the call that reads it
static void create_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCreateEntry *const entry = (GameCreateEntry *)args->context;
    const Reddo2dObject *const object = create_object(entry->args);
    if (entry->command == GAME_CREATE_GLOBAL)
    {
        create_global(entry, args);
    }
    else if (entry->command == GAME_CREATE_PARENT)
    {
        create_parent(entry, args);
    }
    else if (entry->command < GAME_CREATE_GLOBAL)
    {
        create_instance(entry, args);
    }
    else if (entry->command == GAME_CREATE_LIGHT)
    {
        create_light(entry, args, object);
    }
    else if (entry->command == GAME_CREATE_CASTER)
    {
        create_caster(entry, args, object);
    }
    else
    {
        char group[16];
        VerbaLinea line = mmgr_line_over(group, sizeof(group));
        mmgr_line_decimal_signed(&line, (long long)create_composite(entry->args->game) + 1LL);
        (void)mmgr_line_finish(&line);
        create_key(entry, args, object, "composite", group);
    }
}

int game_create_named(const GameCreateCfg *args)
{
    return create_command(args->name) < GAME_CREATE_COMMANDS;
}

int game_create_offered(const GameCreateCfg *args)
{
    const unsigned int command = create_command(args->name);
    if ((args->game == NULL) || (command == GAME_CREATE_COMMANDS))
    {
        return 0;
    }
    if (command == GAME_CREATE_SPRITE)
    {
        return create_sprite(args) != NULL;
    }
    if (command == GAME_CREATE_GLOBAL)
    {
        return create_style(args->game) < REDDO2D_STYLES;
    }
    const Reddo2dObject *const object = create_object(args);
    if ((command == GAME_CREATE_CHILD) || (command == GAME_CREATE_PARENT))
    {
        return object != NULL;
    }
    if ((command < GAME_CREATE_GLOBAL) || (object == NULL))
    {
        return command < GAME_CREATE_GLOBAL;
    }
    const int casts = (object->value[REDDO2D_OBJECT_SHADOW_CASTER] >> REDDO2D_FIXED_SHIFT) != 0;
    if (command == GAME_CREATE_COMPOSITE)
    {
        return casts && (object->value[REDDO2D_OBJECT_COMPOSITE] == 0) &&
               (create_composite(args->game) < REDDO2D_COMPOSITE_MOST);
    }
    return (command == GAME_CREATE_LIGHT) ? (object->light[0] == '\0') : !casts;
}

// the place of each instance among the instances of the new text
static unsigned int s_places[REDDO2D_INSTANCES];

// The states of the rows go to the new places of their instances. A new parent stands before the selection, and any
// other new instance stands after the last one
static void create_moved(const GameCreateCfg *args, unsigned int command)
{
    const unsigned int count = args->game->count.placements;
    const unsigned int place = (command == GAME_CREATE_PARENT) ? args->selected : count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_places[at] = at + ((at >= place) ? 1u : 0u);
    }
    EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_places, .count = count + 1u);
}

// the instance whose line the command `command` changes, or REDDO2D_NONE
static unsigned int create_near(const GameCreateCfg *args, unsigned int command)
{
    const int beside = (command == GAME_CREATE_CHILD) || (command == GAME_CREATE_PARENT);
    // a command past the global light changes an object, and a global light has no instance
    return beside ? args->selected : ((command < GAME_CREATE_GLOBAL) ? args->adopter : REDDO2D_NONE);
}

int game_create_written(const GameCreateCfg *args)
{
    if (!game_create_offered(args))
    {
        return 0;
    }
    *args->kind_out = R2D_GAME_EDITOR_NONE;
    *args->index_out = 0u;
    const unsigned int command = create_command(args->name);
    GameCreateEntry entry = {.args = args, .command = command, .near = create_near(args, command)};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = create_read, .context = &entry);
    int taken = entry.count != 0u;
    for (unsigned int at = 0u; (at < entry.count) && taken; at += 1u)
    {
        const GameCreateWrite *const write = &entry.writes[at];
        const ViewInput replaced = {.type = VIEW_REPLACE,
                                    .text = write->text,
                                    .length = write->length,
                                    .from = write->from,
                                    .to = write->to,
                                    .drag = (at == 0u) ? VIEW_DRAG_BEGUN : VIEW_DRAG_MOVED};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        taken = EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &replaced,
                           .err_msg = &err_msg) != 0;
    }
    if (taken && (entry.near != REDDO2D_NONE))
    {
        create_moved(args, command);
    }
    return taken;
}
