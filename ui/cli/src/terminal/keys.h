// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// keys.h: what a key sends a shell, as an xterm sends it. That is the cursor keys, plain or in the application mode,
// with the modifiers in their parameter. Also Enter, Backspace, Tab, Escape, Insert, Delete, the page keys and F1 to
// F12, with an escape before them for Alt. Control with a character, or with one of @ [ \ ] ^ _, sends its control
// character. Alt with a character or a sign sends its escape and the character. A character or a sign alone is
// text, which reaches the shell as the reader types it (keys.c)
#ifndef CLI_TERMINAL_KEYS_H
#define CLI_TERMINAL_KEYS_H
#include "embed_dispatch_layout.h"
#include "verba_scribo/verba_linea.h"

typedef struct CliTerminalKeyCfg CliTerminalKeyCfg;

// the modifier keys down on a key, as bits
#define CLI_TERMINAL_MOD_SHIFT 1u
#define CLI_TERMINAL_MOD_CONTROL 2u
#define CLI_TERMINAL_MOD_ALT 4u

// the bytes that the key `name` sends a shell, put after `out`. The window names the key in `name_size` bytes, with the
// modifier bits `mods` down (CLI_TERMINAL_MOD_*). Where `application_cursor` is 1, the cursor keys go as the
// application mode sends them. 1, or 0 for a key that the terminal leaves alone
int cli_terminal_key_bytes(const CliTerminalKeyCfg *args);
struct CliTerminalKeyCfg
{
    const char *name;
    unsigned int name_size;
    unsigned int mods;
    int application_cursor;
    VerbaLinea *out;
};

typedef struct
{
    int (*bytes)(const CliTerminalKeyCfg *args);
} CliTerminalKeyNs;
EMBED_TABLE_LAYOUT(CliTerminalKeyNs, bytes);
EMBED_TABLE_STORAGE CliTerminalKeyNs cli_terminal_key EMBED_UNUSED = {
    .bytes = cli_terminal_key_bytes,
};

#endif
