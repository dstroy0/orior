// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macro_commands.h: the macro of the keys and the texts that a view takes. The commands record it, play it, retain it
// under a name, bind the name to keys, and forget it (macro_commands.c)
#ifndef CLI_MACRO_COMMANDS_H
#define CLI_MACRO_COMMANDS_H
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/machine/state.h"
#include "view_commands.h"

// the max bytes of a macro, its last zero among them
#define CLI_MACRO_BYTES 8192u

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_macro_commands_command(const CliViewCommandsCfg *args);
// the keys of the retained macros read from the saved `entries`, in place of the keys that the module has
void cli_macro_commands_read(const StateEntries *entries);
// The input `input` that a view took, a key or a text, put on the macro while it records. A macro that is full ends
// there, with a notice
void cli_macro_commands_taken(const ViewInput *input);
// whether the macro records
int cli_macro_commands_records(void);
// the macro recorded last, a line for each input, empty where there is none
const char *cli_macro_commands_text(void);
// the retained macro that the keys `keys` play, or EMBED_NULL where there is none
const char *cli_macro_commands_keyed(const char *keys);
// the retained macros as rows of a menu: a row that plays each, then a line, then a row that forgets each
void cli_macro_commands_rows(void);
// whether a macro played since the last call, and changed the view on display
int cli_macro_commands_played_taken(void);

#endif
