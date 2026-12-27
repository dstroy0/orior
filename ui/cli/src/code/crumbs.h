// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// crumbs.h: the crumbs of the displayed file, as the status bar sets them out. They are each folder of its path from
// the tree's top, and the file. Then each declaration of the outline that the cursor's line is inside, outermost first.
//
// The rows are indices into one cell, with their texts after them. The call reads them when the displayed file changes,
// and again when the cursor's line leaves the lines that the innermost declaration's crumb answers for. The outline's
// rows are in the order of their lines. Thus a binary search finds the declaration that a line is in.
//
// Beside a crumb are the menus' own rows: a folder's entries, or the declarations at a declaration's depth under the
// one it is in. The setting is on until the reader sets it off, and orior's folder keeps it under CLI_CRUMBS_KEY
// (cli_crumbs.c).
#ifndef CRUMBS_H
#define CRUMBS_H
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/state.h"
#include "embed_dispatch_layout.h"

typedef struct CliCrumbsCfg CliCrumbsCfg;

// a crumb's type: a folder, the file, or a declaration. Also the max crumbs that a file shows, and the key of the saved
// setting
#define CLI_CRUMB_FOLDER 0u
#define CLI_CRUMB_FILE 1u
#define CLI_CRUMB_SYMBOL 2u
#define CLI_CRUMBS_MAX 64u
#define CLI_CRUMBS_KEY "breadcrumbs"

// A crumb: its type, and its text copied out of the crumbs' cell, `length` bytes. Also how deep it is: a folder's place
// in the path, or a declaration's depth in the outline
typedef struct
{
    unsigned int type;
    char text[PATH_MAX_LEN];
    unsigned long long length;
    unsigned int depth;
} CliCrumbRow;

// the setting read back from `entries`, on where the store holds none
void cli_crumbs_begin(const CliCrumbsCfg *args);
// the crumbs of the file at `path`, displayed under `key`, with the cursor at the line `line`. They are the folders and
// the file always, and the declarations of the outline where `key` is not EMBED_NULL. None where `path` is EMBED_NULL
// or the setting is off
void cli_crumbs_read(const CliCrumbsCfg *args);
// how many crumbs are; and the crumb `at` into `row`: 1, or 0 past the last
unsigned int cli_crumbs_rows(const CliCrumbsCfg *args);
int cli_crumbs_row(const CliCrumbsCfg *args);
// what is beside the crumb `at`, built as the menus' own rows. Their texts are in a cell of the crumbs' own that stays
// until the next menu. For a folder, they are its entries and the file's folder's in the tree at `root`, each of which
// runs file-open with its path. For a declaration, they are the declarations beside it, each of which runs symbol-go
// with its line from 0. 1, or 0 where there is no row
int cli_crumbs_menu(const CliCrumbsCfg *args);
// the place symbol-go's word `text` reads as, a line, into `place_out`: 1, or 0 where the word is no line
int cli_crumbs_go(const CliCrumbsCfg *args);
// whether the crumbs show; and the setting put `on` and saved in orior's folder, the crumbs read again as it turns on
int cli_crumbs_displayed(const CliCrumbsCfg *args);
void cli_crumbs_displayed_set(const CliCrumbsCfg *args);
struct CliCrumbsCfg
{
    const char *key;
    const char *path;
    const char *root;
    unsigned long long line;
    unsigned int at;
    CliCrumbRow *row;
    int on;
    const char *text;
    Position *place_out;
    const StateEntries *entries;
};

typedef struct
{
    void (*begin)(const CliCrumbsCfg *args);
    void (*read)(const CliCrumbsCfg *args);
    unsigned int (*rows)(const CliCrumbsCfg *args);
    int (*row)(const CliCrumbsCfg *args);
    int (*menu)(const CliCrumbsCfg *args);
    int (*go)(const CliCrumbsCfg *args);
    int (*displayed)(const CliCrumbsCfg *args);
    void (*displayed_set)(const CliCrumbsCfg *args);
} CliCrumbsNs;
EMBED_TABLE_LAYOUT(CliCrumbsNs, begin, read, rows, row, menu, go, displayed, displayed_set);
EMBED_TABLE_STORAGE CliCrumbsNs cli_crumbs EMBED_UNUSED = {
    .begin = cli_crumbs_begin,
    .read = cli_crumbs_read,
    .rows = cli_crumbs_rows,
    .row = cli_crumbs_row,
    .menu = cli_crumbs_menu,
    .go = cli_crumbs_go,
    .displayed = cli_crumbs_displayed,
    .displayed_set = cli_crumbs_displayed_set,
};

#endif
