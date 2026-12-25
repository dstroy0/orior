// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bookmarks.h: the tree's bookmarked lines, a list in order, each a file's path under the tree and its line from 0.
// Ctrl+F11 turns the bookmark of the cursor's line, and Ctrl+Shift+F11 lists them. The table is the process's own, at
// a fixed bound, and it holds the bookmarks of one tree. Each change goes into orior's folder under the tree's key as a
// JSON array of "path:line" texts, each line from 1. The next start reads them back (bookmarks.c)
#ifndef CLI_BOOKMARKS_H
#define CLI_BOOKMARKS_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/state.h"
#include "embed_dispatch_layout.h"

typedef struct CliBookmarksCfg CliBookmarksCfg;

// the max bookmarks of a tree
#define CLI_BOOKMARKS_MAX 256u

// A bookmark: the file's path under the tree, and its line from 0
typedef struct
{
    char path[PATH_MAX_LEN];
    unsigned int line;
} CliBookmark;

// The list begun for the tree at `root`, its bookmarks read back from the saved `entries`.
//
// Then the bookmark of `path`'s `line` turned: put in last where none is there, 1, and let go where one is, 0. Or
// refused with why, -1, where the list is full or the path passes its bound. A bookmark let go leaves the rest in
// order. Then whether one is there.
//
// Then the bookmark at the place `at` into `path_out`, sized for PATH_MAX_LEN, and `line_out`: 1, or 0 past the
// last. Last, how many bookmarks there are. The list saves each change in orior's folder
void cli_bookmarks_begin(const CliBookmarksCfg *args);
int cli_bookmarks_toggle(const CliBookmarksCfg *args);
int cli_bookmarks_has(const CliBookmarksCfg *args);
int cli_bookmarks_at(const CliBookmarksCfg *args);
unsigned int cli_bookmarks_count(void);
struct CliBookmarksCfg
{
    const char *root;
    const StateEntries *entries;
    const char *path;
    unsigned int line;
    unsigned int at;
    char *path_out;
    unsigned int *line_out;
    VerbaLinea *err_msg;
};

typedef struct
{
    void (*begin)(const CliBookmarksCfg *args);
    int (*toggle)(const CliBookmarksCfg *args);
    int (*has)(const CliBookmarksCfg *args);
    int (*at)(const CliBookmarksCfg *args);
} CliBookmarksNs;
EMBED_TABLE_LAYOUT(CliBookmarksNs, begin, toggle, has, at);
EMBED_TABLE_STORAGE CliBookmarksNs cli_bookmarks EMBED_UNUSED = {
    .begin = cli_bookmarks_begin,
    .toggle = cli_bookmarks_toggle,
    .has = cli_bookmarks_has,
    .at = cli_bookmarks_at,
};

#endif
