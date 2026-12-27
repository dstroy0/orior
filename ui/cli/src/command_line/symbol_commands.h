// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbol_commands.h: the commands on the name at the cursor. They go to its declaration, find its references and its
// callers, rename it, and run the quick fixes and the refactorings there (symbol_commands.c)
#ifndef CLI_SYMBOL_COMMANDS_H
#define CLI_SYMBOL_COMMANDS_H
#include "../../../../includes/develop/editor/document.h"
#include "view_commands.h"

// What the commands ask of the window. It takes the view again, or opens the box of the rename at the cursor. It reads
// the References pane again, or opens the menu of the fixes at the cursor
#define CLI_SYMBOL_WISH_SHOWN 1u
#define CLI_SYMBOL_WISH_RENAME 2u
#define CLI_SYMBOL_WISH_REFERENCES 4u
#define CLI_SYMBOL_WISH_ACTIONS 8u

// The peek that a command asks for, under the line `line` of the view `key`. With `one`, it shows the place `place` of
// the file `path` alone. Else it shows the table of the references, with the place in `path` as the chosen one. `name`
// is the function that the callers call, empty for references
typedef struct
{
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    char name[NAME_MAX_LEN];
    unsigned long long line;
    Position place;
    int one;
} CliSymbolPeek;

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_symbol_commands_command(const CliViewCommandsCfg *args);
// what the commands asked of the window since the last call, CLI_SYMBOL_WISH_* together, 0 for nothing
unsigned int cli_symbol_commands_wish_taken(void);
// the peek to open, or EMBED_NULL where there is none. The next call gives EMBED_NULL until a command asks for a peek
// again
const CliSymbolPeek *cli_symbol_commands_peek_taken(void);
// Whether a command waits for its answer: a declaration for the first reading of the tree, or a search or a fix for
// its worker
int cli_symbol_commands_waits(void);
// The answer opened or shown at its end: the declaration, the References pane, a peek, or the menu of the fixes. The
// step also writes the edits of a fix, except where an open text changed since its ask. It drops a declaration, a
// peek and a menu where another view is on display or the cursor moved. 1 where a command no longer waits, and the
// window then takes what it gives
int cli_symbol_commands_step(void);
// The name at `place` of the file `path` renamed to `name` at each reference. 1, or 0. A notice says what came of it
int cli_symbol_commands_renamed(const char *path, const Position *place, const char *name);

#endif
