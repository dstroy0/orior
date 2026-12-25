// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// marks.h: the tree's marked files, a list in order, each a file's path under the tree. The keys Ctrl+1 to Ctrl+9 open
// the first nine. The table is the process's own, at a fixed bound, and it holds the marks of one tree. Each change
// goes into orior's folder under the tree's key as a JSON array of the paths, and the next start reads them back
// (marks.c)
#ifndef CLI_MARKS_H
#define CLI_MARKS_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/state.h"
#include "embed_dispatch_layout.h"

typedef struct CliMarksCfg CliMarksCfg;

// the max marked files of a tree
#define CLI_MARKS_MAX 64u

// The list begun for the tree at `root`, its marks read back from the saved `entries`.
//
// Then `path` marked last where it has no mark, 1, or its mark let go where it has one, 0. Or refused with why, -1,
// where the list is full or the path passes its bound. Then the mark of `path` let go: 1, or 0 where it has none. Then
// its mark moved one place up: 1, or 0 where it has none or is first.
//
// Then the place of `path`'s mark, CLI_MARKS_MAX where it has none. Then the path at the place `at` into `path_out`,
// sized for PATH_MAX_LEN: 1, or 0 past the last. Last, how many marks there are. The list saves each change in
// orior's folder
void cli_marks_begin(const CliMarksCfg *args);
int cli_marks_toggle(const CliMarksCfg *args);
int cli_marks_let_go(const CliMarksCfg *args);
int cli_marks_up(const CliMarksCfg *args);
unsigned int cli_marks_place(const CliMarksCfg *args);
int cli_marks_at(const CliMarksCfg *args);
unsigned int cli_marks_count(void);
struct CliMarksCfg
{
    const char *root;
    const StateEntries *entries;
    const char *path;
    unsigned int at;
    char *path_out;
    VerbaLinea *err_msg;
};

typedef struct
{
    void (*begin)(const CliMarksCfg *args);
    int (*toggle)(const CliMarksCfg *args);
    int (*let_go)(const CliMarksCfg *args);
    int (*up)(const CliMarksCfg *args);
    unsigned int (*place)(const CliMarksCfg *args);
    int (*at)(const CliMarksCfg *args);
} CliMarksNs;
EMBED_TABLE_LAYOUT(CliMarksNs, begin, toggle, let_go, up, place, at);
EMBED_TABLE_STORAGE CliMarksNs cli_marks EMBED_UNUSED = {
    .begin = cli_marks_begin,
    .toggle = cli_marks_toggle,
    .let_go = cli_marks_let_go,
    .up = cli_marks_up,
    .place = cli_marks_place,
    .at = cli_marks_at,
};

#endif
