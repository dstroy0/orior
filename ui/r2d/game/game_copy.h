// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_copy.h: Cut, Copy, Paste, Duplicate and Delete of an instance, inside the game editor alone (game_editor.h). An
// instance goes with each instance below it, as a GameObject does in the Unity editor. Each call here keeps no state,
// and the state machine is in game_editor.c.
#ifndef R2D_GAME_COPY_H
#define R2D_GAME_COPY_H
#include "game_copy_block.h"
#include "game_editor.h"
#include "game_frames.h"
#include "game_replace.h"

// Cut, Copy, Paste, Duplicate and Delete of an instance, inside the game editor alone (game_editor.h). An
// instance goes with each instance below it, as a GameObject does in the Unity editor.
//
// Copy keeps the lines of those instances. A paste and a duplicate put them after the last instance of the file, and
// thus they are the last children of their parent. Each command that writes text is one step of the undo
// (game_editor.c)

typedef struct GameCopyCfg GameCopyCfg;

struct GameCopyCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int index;
    unsigned int *kind_out;
    unsigned int *index_out;
};

#define GAME_COPY_COMMANDS 7u

// The write of a command: its call, its block, and the new name of each line. `keeps` is a COPY_* value. `parent` is
// the new parent of the tops, and `over` is the name of that parent. `named` is 1 where its line gets that name.
//
// `first` is the first instance that goes out with Delete. Then comes the cell of the text with its room
typedef struct
{
    const GameCopyCfg *args;
    const GameCopyBlock *block;
    char (*names)[REDDO2D_CHAIN_BYTES];
    unsigned int keeps;
    unsigned int parent;
    char over[REDDO2D_CHAIN_BYTES];
    unsigned int named;
    unsigned int first;
    char *put;
    embed_word room;
    GameReplace replace;
    GameFrames frames;
    const unsigned int *places;
} GameCopyEntry;

// the place of the command `name` among the commands, GAME_COPY_COMMANDS where it is none of them
unsigned int game_copy_command(const char *name);

// 1 where `name` is one of the commands, whether it has a use now or not. Else 0
int game_copy_named(const GameCopyCfg *args);

// 1 where `game` has the object of each line of `block`. A block can come from another game
int game_copy_objects_found(const Reddo2dGame *game, const GameCopyBlock *block);

// the bytes of the line of the new parent put onto the room, inside the call that reads the text
void game_copy_measured(const EachTextLengthCfg *args);

// the line of the new parent with its name built into the cell, inside the call that reads the text
void game_copy_parent_built(const EachTextLengthCfg *args);

// The name of the new parent into the write. 0 where a new name for it passes its bound
int game_copy_parent_named(GameCopyEntry *entry);

// what a top of a block keeps: its place in the room, the values of its line, or its line with its parent
#define COPY_WORLD 0u

#define COPY_LINE 2u

// The block of `entry` sent to the view, then the name of its parent. 1 where the view took the lines
int game_copy_sent(GameCopyEntry *entry);

// The span from the first line that goes out to the last one, inside the call that reads the text. The lines of the
// instances that go are not in it, and the places of the entry have REDDO2D_NONE for each of them. With no cell, the
// call measures the span alone
void game_copy_deleted_built(const EachTextLengthCfg *args);

#endif
