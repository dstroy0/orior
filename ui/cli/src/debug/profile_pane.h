// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// profile_pane.h: the Profile pane. It follows one profile run, here or on another machine, and shows its counts as a
// table of functions.
//
// The profiler's sink puts each report on a ring, and the view's thread reads them in order. The last counts stay in
// a movable cell, so that a zoom reads them again. A function's time is the share of the looks whose stack holds it.
// Its own time is the share of the looks that it ran in, at the top of its stack. Its memory is the growth that the
// profiler put to the stacks that hold it.
//
// A zoom chain narrows the table. Zoom to a function puts it at the end of the chain. The table then counts only the
// stacks that hold each function of the chain, each one below the one before it. It shows the functions below the
// last one. Zoom Out takes the last function off the chain, and Show the Whole Run empties it.
//
// The rows are the chain's functions first, one to a depth, then the functions of the table, the most time first. A
// function goes by its name, and by its file and line where two share a name (profile_pane.c)
#ifndef PROFILE_PANE_H
#define PROFILE_PANE_H
#include "embed_dispatch_layout.h"
#include "profile.h"

// The bytes of a function's label, its name, its file and its line with a tab between each, with its end. The max
// functions of a zoom chain. A stack with a label past the bound goes out of the table, and the status line counts it
#define CLI_PROFILE_LABEL 256u
#define CLI_PROFILE_ZOOMS 16u

// a row's types: a notice, a function of the zoom chain, and a function of the table
#define CLI_PROFILE_ROW_NOTICE 0u
#define CLI_PROFILE_ROW_ZOOM 1u
#define CLI_PROFILE_ROW_FUNCTION 2u

// One row: its type and its depth. Its texts with their bytes, in the row's own bytes. That is the function's name, its
// file and line, and its counts. Also the function's file and its line counted from 0, which an Open goes to. Last,
// whether the file is in the tree, a path from the tree's top
typedef struct
{
    unsigned int type;
    unsigned int depth;
    char text[CLI_PROFILE_LABEL];
    unsigned long long text_length;
    char second[CLI_PROFILE_LABEL];
    unsigned long long second_length;
    char third[64];
    unsigned long long third_length;
    char path[CLI_PROFILE_LABEL];
    unsigned int line;
    int placed;
} CliProfilePaneRow;

// The status line in its own bytes, its length, and whether it reports a failure. Also whether a profile runs
typedef struct
{
    const char *text;
    unsigned long long length;
    int failed;
    int running;
} CliProfilePaneStatus;

typedef struct CliProfilePaneCfg CliProfilePaneCfg;

// the pane made empty, with `woken` called on the view's thread's behalf as a report comes
void cli_profile_pane_begin(const CliProfilePaneCfg *args);
// the sink that a profile run reports to
CliJsonSink cli_profile_pane_sink(const CliProfilePaneCfg *args);
// the reports that wait read in order: 1 where the rows or the status line changed
int cli_profile_pane_step(const CliProfilePaneCfg *args);
// `now_ms` where a report waits, else 0
unsigned long long cli_profile_pane_deadline_ms(const CliProfilePaneCfg *args);
// the rows, and the row `at` into `row`: 1, or 0 where there is no such row
unsigned int cli_profile_pane_rows(const CliProfilePaneCfg *args);
int cli_profile_pane_row(const CliProfilePaneCfg *args);
// the status line into `status_out`
void cli_profile_pane_status(const CliProfilePaneCfg *args);
// The file `path` of the tree at `root` profiled, on the machine that `remote` names as `user@host:folder` where it is
// not EMBED_NULL. The table empties and the zoom chain with it. 1, or 0 with why on the status line
int cli_profile_pane_start(const CliProfilePaneCfg *args);
// the profile that runs stopped, with the counts so far kept
void cli_profile_pane_stop(const CliProfilePaneCfg *args);
// The function of the table that `words`, `count` of them, name. That is its name, then its file and line as
// `file:line` where two share the name. Its row into `row` where `row` is not EMBED_NULL. 1, or 0 with why into
// `err_msg`
int cli_profile_pane_function(const CliProfilePaneCfg *args);
// the zoom chain: the named function put at its end, its last function taken off, or every one taken off. 1, or 0
// with why into `err_msg`
int cli_profile_pane_zoom(const CliProfilePaneCfg *args);
int cli_profile_pane_zoom_out(const CliProfilePaneCfg *args);
void cli_profile_pane_whole(const CliProfilePaneCfg *args);
// the row `at`'s menu opened: Open and Zoom to for a function, and Zoom Out and Show the Whole Run. 1 where it opened
int cli_profile_pane_menu(const CliProfilePaneCfg *args);
struct CliProfilePaneCfg
{
    void (*woken)(void);
    const char *root;
    const char *path;
    const char *remote;
    unsigned int at;
    CliProfilePaneRow *row;
    CliProfilePaneStatus *status_out;
    const char *const *words;
    unsigned int count;
    VerbaLinea *err_msg;
    unsigned long long now_ms;
};

typedef struct
{
    void (*begin)(const CliProfilePaneCfg *args);
    CliJsonSink (*sink)(const CliProfilePaneCfg *args);
    int (*step)(const CliProfilePaneCfg *args);
    unsigned long long (*deadline_ms)(const CliProfilePaneCfg *args);
    unsigned int (*rows)(const CliProfilePaneCfg *args);
    int (*row)(const CliProfilePaneCfg *args);
    void (*status)(const CliProfilePaneCfg *args);
    int (*start)(const CliProfilePaneCfg *args);
    void (*stop)(const CliProfilePaneCfg *args);
    int (*function)(const CliProfilePaneCfg *args);
    int (*zoom)(const CliProfilePaneCfg *args);
    int (*zoom_out)(const CliProfilePaneCfg *args);
    void (*whole)(const CliProfilePaneCfg *args);
    int (*menu)(const CliProfilePaneCfg *args);
} CliProfilePaneNs;
EMBED_TABLE_LAYOUT(CliProfilePaneNs, begin, sink, step, deadline_ms, rows, row, status, start, stop, function, zoom,
                   zoom_out, whole, menu);
EMBED_TABLE_STORAGE CliProfilePaneNs cli_profile_pane EMBED_UNUSED = {
    .begin = cli_profile_pane_begin,
    .sink = cli_profile_pane_sink,
    .step = cli_profile_pane_step,
    .deadline_ms = cli_profile_pane_deadline_ms,
    .rows = cli_profile_pane_rows,
    .row = cli_profile_pane_row,
    .status = cli_profile_pane_status,
    .start = cli_profile_pane_start,
    .stop = cli_profile_pane_stop,
    .function = cli_profile_pane_function,
    .zoom = cli_profile_pane_zoom,
    .zoom_out = cli_profile_pane_zoom_out,
    .whole = cli_profile_pane_whole,
    .menu = cli_profile_pane_menu,
};

#endif
