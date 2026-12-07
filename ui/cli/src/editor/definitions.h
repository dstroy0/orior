// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// definitions.h: the definitions of the displayed file as rows, as the window's Definitions pane shows them
// (definitions.c).
//
// The first rows are the definition of the file's type. That is a head with the type's name, then a row for each form
// of its oracle table under includes/file_defs, with its gloss. Each row has the file and the line that it opens.
//
// In a file of the bridge's folder, the rows after them are the bridge of the key under the cursor (bridge.h). That is
// a head with Lstar.klq's path, the key, and each pair of the key with its verdict. Each note of a pair goes under it.
// Then a head for the maps, with the name that each .klm gives the key. Last, a head for the rulesets, with each
// ruleset's entry of the key.
//
// The rows are records of a fixed size, with their text inline. A text past its bound, or rows past
// CLI_DEFINITIONS_ROWS, give one row of the refusal and its reason in place of the rows
#ifndef CLI_DEFINITIONS_H
#define CLI_DEFINITIONS_H
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliDefinitionsCfg CliDefinitionsCfg;

// the kinds of row: a head, a form of the type, the key, a pair, and a note of a pair. Then a name that a .klm gives
// the key, a ruleset's entry, and the refusal
#define CLI_DEFINITIONS_HEAD 0u
#define CLI_DEFINITIONS_FORM 1u
#define CLI_DEFINITIONS_KEY 2u
#define CLI_DEFINITIONS_PAIR 3u
#define CLI_DEFINITIONS_NOTE 4u
#define CLI_DEFINITIONS_MAP 5u
#define CLI_DEFINITIONS_RULESET 6u
#define CLI_DEFINITIONS_REFUSED 7u

// the max rows, the bytes of a row's two texts with their end, and the bytes of its path with its end
#define CLI_DEFINITIONS_ROWS 512u
#define CLI_DEFINITIONS_TEXT 160u
#define CLI_DEFINITIONS_PATH 160u

// One row: its kind and its depth under the row it belongs to. Then its text and the quieter text after it, each
// empty where it has none. Last, the file it opens, from the tree's top, empty for none, and the line, counted from 0
typedef struct
{
    unsigned int kind;
    unsigned int depth;
    char text[CLI_DEFINITIONS_TEXT];
    char aside[CLI_DEFINITIONS_TEXT];
    char path[CLI_DEFINITIONS_PATH];
    unsigned long long line;
} CliDefinitionsRow;

// The rows of the view under `key`, the file at `path` in the tree at `root`, for the word under its cursor. The call
// keeps the rows where the path and the word are the rows' own, unless `again` is 1. 1 where the rows changed. A NULL
// key or path gives no rows
int cli_definitions_read(const CliDefinitionsCfg *args);
// how many rows there are; and the row `at` into `row`: 1, or 0 past the last
unsigned int cli_definitions_rows(const CliDefinitionsCfg *args);
int cli_definitions_row(const CliDefinitionsCfg *args);
// the word that the rows are for, the empty text for none
const char *cli_definitions_word(const CliDefinitionsCfg *args);

struct CliDefinitionsCfg
{
    const char *root;
    const char *key;
    const char *path;
    int again;
    unsigned int at;
    CliDefinitionsRow *row;
};

typedef struct
{
    int (*read)(const CliDefinitionsCfg *args);
    unsigned int (*rows)(const CliDefinitionsCfg *args);
    int (*row)(const CliDefinitionsCfg *args);
    const char *(*word)(const CliDefinitionsCfg *args);
} CliDefinitionsNs;
EMBED_TABLE_LAYOUT(CliDefinitionsNs, read, rows, row, word);
EMBED_TABLE_STORAGE CliDefinitionsNs cli_definitions EMBED_UNUSED = {
    .read = cli_definitions_read,
    .rows = cli_definitions_rows,
    .row = cli_definitions_row,
    .word = cli_definitions_word,
};

#endif
