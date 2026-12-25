// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// breakpoints.h: the breakpoints of the tree, each a file's line from 0 with a condition, a hit count and a message,
// each empty for none. The table is the process's own, at a fixed bound, and it holds the breakpoints of one tree. Each
// change goes into orior's folder under the tree's key, and the next start reads them back.
//
// A debug session takes the breakpoints' JSON as its "breakpoints". That is an object with a member for each file's
// path. Under each path go the file's breakpoints in a JSON array, each {"line", "condition", "hits", "log"}
// (breakpoints.c)
#ifndef CLI_BREAKPOINTS_H
#define CLI_BREAKPOINTS_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/state.h"
#include "embed_dispatch_layout.h"

typedef struct CliBreakpointsCfg CliBreakpointsCfg;

// the max breakpoints of a tree, and the max bytes of a condition, a hit count and a message, each with its end
#define CLI_BREAKPOINTS_MAX 1024u
#define CLI_BREAKPOINT_CONDITION 256u
#define CLI_BREAKPOINT_HITS 64u
#define CLI_BREAKPOINT_LOG 256u

// A breakpoint: the file's path under the tree, its line from 0, and its condition, hit count and message
typedef struct
{
    char path[PATH_MAX_LEN];
    unsigned int line;
    char condition[CLI_BREAKPOINT_CONDITION];
    char hits[CLI_BREAKPOINT_HITS];
    char log[CLI_BREAKPOINT_LOG];
} CliBreakpoint;

// The table begun for the tree at `root`, its breakpoints read back from the saved `entries`.
//
// Then the breakpoint at `path`'s `line` turned: put in where none is there, 1, and taken out where one is, 0. Or
// refused with why, -1, where the table is full. Then the breakpoint there set with `condition`, `hits` and `log`,
// put in where none is there: 1, or 0 with why. Then the breakpoint there taken out: 1, or 0 where none is there.
// Last, whether one is there.
//
// The table saves each change in orior's folder. A save that fails gives why into `err_msg`, and the change stays
void cli_breakpoints_begin(const CliBreakpointsCfg *args);
int cli_breakpoints_toggle(const CliBreakpointsCfg *args);
int cli_breakpoints_set(const CliBreakpointsCfg *args);
int cli_breakpoints_remove(const CliBreakpointsCfg *args);
int cli_breakpoints_has(const CliBreakpointsCfg *args);
// The breakpoints written into `out` as their JSON, each file's after its first breakpoint's place. Then the
// breakpoints of `size` bytes of `text`, their JSON, put in place of the table's, and the table saves them. That gives
// 1. It gives 0 with why where the text is no such JSON or passes a bound. The table then stays as it was. Last, how
// many the table holds
void cli_breakpoints_json(const CliBreakpointsCfg *args);
int cli_breakpoints_read(const CliBreakpointsCfg *args);
unsigned int cli_breakpoints_count(void);
struct CliBreakpointsCfg
{
    const char *root;
    const StateEntries *entries;
    const char *path;
    unsigned int line;
    const char *condition;
    const char *hits;
    const char *log;
    const char *text;
    unsigned long long size;
    VerbaLinea *out;
    VerbaLinea *err_msg;
};

typedef struct
{
    void (*begin)(const CliBreakpointsCfg *args);
    int (*toggle)(const CliBreakpointsCfg *args);
    int (*set)(const CliBreakpointsCfg *args);
    int (*remove)(const CliBreakpointsCfg *args);
    int (*has)(const CliBreakpointsCfg *args);
    void (*json)(const CliBreakpointsCfg *args);
    int (*read)(const CliBreakpointsCfg *args);
} CliBreakpointsNs;
EMBED_TABLE_LAYOUT(CliBreakpointsNs, begin, toggle, set, remove, has, json, read);
EMBED_TABLE_STORAGE CliBreakpointsNs cli_breakpoints EMBED_UNUSED = {
    .begin = cli_breakpoints_begin,
    .toggle = cli_breakpoints_toggle,
    .set = cli_breakpoints_set,
    .remove = cli_breakpoints_remove,
    .has = cli_breakpoints_has,
    .json = cli_breakpoints_json,
    .read = cli_breakpoints_read,
};

#endif
