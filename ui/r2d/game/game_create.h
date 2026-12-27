// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_create.h: the commands of the menus GameObject and Component, inside the game editor alone (game_editor.h). The
// names and the defaults are those of the Unity editor. Each command writes its statements into the text of the view,
// and one undo takes them back (game_create.c). Each call here keeps no state, and the state machine is in
// game_editor.c.
#ifndef R2D_GAME_CREATE_H
#define R2D_GAME_CREATE_H
#include "game_editor.h"
#include "game_frames.h"
#include "game_nest_line.h"

// The commands of the menus GameObject and Component, inside the game editor alone (game_editor.h). The
// names and the defaults are those of the Unity editor. Each command writes its statements into the text of the view,
// and one undo takes them back (game_editor.c)

typedef struct GameCreateCfg GameCreateCfg;

struct GameCreateCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int selected;
    unsigned int adopter;
    long long place_x;
    long long place_y;
    unsigned int *kind_out;
    unsigned int *index_out;
};

#define GAME_CREATE_CHILD 1u

#define GAME_CREATE_GLOBAL 5u

#define GAME_CREATE_COMMANDS 10u

// the bytes of a replace: six names, and the words and the numbers beside them
#define GAME_CREATE_BYTES (8u * REDDO2D_CHAIN_BYTES)

// the most replaces of a command
#define GAME_CREATE_WRITES 2u

// a command: its name, the name of its new object or light, and the kind of its light. Each is EMBED_NULL for none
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
    GameFrames frames;
} GameCreateEntry;

static const GameCreateRow s_create_commands[GAME_CREATE_COMMANDS] = {
    {"create-empty", "game_object", EMBED_NULL},
    {"create-empty-child", "game_object", EMBED_NULL},
    {"freeform-light-2d", "freeform_light_2d", "freeform"},
    {"sprite-light-2d", "sprite_light_2d", "sprite"},
    {"spot-light-2d", "spot_light_2d", "spot"},
    {"global-light-2d", "global_light_2d", "global"},
    {"light-2d", EMBED_NULL, "spot"},
    {"shadow-caster-2d", EMBED_NULL, EMBED_NULL},
    {"composite-shadow-caster-2d", EMBED_NULL, EMBED_NULL},
    {"create-empty-parent", "game_object", EMBED_NULL},
};

// the place of the command `name` among the commands, GAME_CREATE_COMMANDS where it is none of them
unsigned int game_create_command(const char *name);

// the object of the selected instance, or EMBED_NULL where the selection is no instance
const Reddo2dObject *game_create_object(const GameCreateCfg *args);

// the sprite of a new sprite light: that of the selected object, else the first of the objects. EMBED_NULL for none
const char *game_create_sprite(const GameCreateCfg *args);

// the first blend style that no global light of `game` has, or REDDO2D_STYLES where each has one
unsigned int game_create_style(const Reddo2dGame *game);

// the greatest composite group of the objects of `game`, 0 for none
int game_create_composite(const Reddo2dGame *game);

// The first name of `base` that `game` does not have, into `name`. With `light`, the name of the light of that object
// goes there, and `game` must not have it either. 1, or 0 where the name goes past its bound
int game_create_names(const Reddo2dGame *game, const char *base, char *name, char *light);

// the place of the end of the line `line`, from 1, that begins at `at` of the `length` bytes at `text`
Position game_create_line_end(const char *text, unsigned long long length, unsigned int at, unsigned int line);

// the line `line` over the text of the replace `write`, which goes in at `place` and replaces nothing
VerbaLinea game_create_begun(GameCreateWrite *write, Position place);

// the text `line` of the next replace of `entry` ended. A text past its bound adds no replace, and the command ends
void game_create_ended(GameCreateEntry *entry, VerbaLinea *line);

// The line of the instance `near` with the changes `edit` onto `out`, with no line end. 1, or 0 where the text has
// another line there
int game_create_line(const GameCreateEntry *entry, const EachTextLengthCfg *args, const GameNestEdit *edit,
                     VerbaLinea *out);

// the text of the next replace of `entry`, which goes in for the whole line of the instance `near`
VerbaLinea game_create_line_begun(GameCreateEntry *entry, const EachTextLengthCfg *args);

// The name of the instance `near` as a parent into `name`. An instance with no name gets the one of its object, and
// `named` is then 1. 1, or 0 where the name goes past its bound
int game_create_parent_name(const GameCreateEntry *entry, char *name, unsigned int *named);

// a new global light before the first light, or after the statement `game` of a file with no light
void game_create_global(GameCreateEntry *entry, const EachTextLengthCfg *args);

// The key `key` of the line of `object` set to `value` in the next replace of `entry`. A value that the line gives
// goes away for it. A key that the line does not give goes after the last word of the line
void game_create_key(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object,
                     const char *key, const char *value);

// a new spot on `object`, on a line of its own before that of the object
void game_create_light(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object);

// `object` made a caster. One with no sprite and no points takes the corners of a square after its line
void game_create_caster(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object);

// 1 where `name` is one of the commands, whether it has a use now or not. Else 0
int game_create_named(const GameCreateCfg *args);

// the instance whose line the command `command` changes, or REDDO2D_NONE
unsigned int game_create_near(const GameCreateCfg *args, unsigned int command);

#define GAME_CREATE_SPRITE 3u

#define GAME_CREATE_LIGHT 6u

// the replaces of the command laid against the text, inside the call that reads it
void game_create_read(const EachTextLengthCfg *args);

#endif
