// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// merge_view.h: a file that a merge left in conflict, read from the marks that git writes in it. Git writes <<<<<<<
// before the open branch's lines. It writes ||||||| before the lines that both came from, where it writes them at all.
// Then ======= goes before the lines that the merge brought in, and >>>>>>> after them. A conflict that git did not
// close stays as text.
//
// The view shows three columns: the open branch's text, the result, and the merge's text. Each stretch that the three
// share sits level across them. Each conflict has a head row with git's name for each side, and its lines under it.
//
// The reader takes a conflict's result from Yours, from Theirs, or from Both, one after the other. Or the reader
// writes it in Edit, at the end of its text. Once none stays open, Mark Resolved writes the result and stages the
// file. The window's thread alone calls these, and the state is the process's own (merge_view.c)
#ifndef CLI_MERGE_VIEW_H
#define CLI_MERGE_VIEW_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliMergeCfg CliMergeCfg;

// The bounds: the parts of a file, the stretches and the conflicts together. Then the bytes of the file that the view
// reads. Then the bytes of every result that the reader writes, and the bytes of a side's name
#define CLI_MERGE_PARTS 1024u
#define CLI_MERGE_FILE (8u << 20u)
#define CLI_MERGE_WRITTEN_BYTES (256u << 10u)
#define CLI_MERGE_NAME 128u

// How the reader settles a conflict: open, from Yours, from Theirs, from Both, or written in Edit
#define CLI_MERGE_OPEN 0u
#define CLI_MERGE_YOURS 1u
#define CLI_MERGE_THEIRS 2u
#define CLI_MERGE_BOTH 3u
#define CLI_MERGE_WRITTEN 4u

// The kinds of a row: a line that the three share, a conflict's head, and a line of a conflict. Then the line of a
// column that holds no line on its row
#define CLI_MERGE_ROW_SHARED 0u
#define CLI_MERGE_ROW_HEAD 1u
#define CLI_MERGE_ROW_LINE 2u
#define CLI_MERGE_NONE 0xffffffffu

// the work of git that ended: the search for a file in conflict, or the stage of a file that the reader resolved
#define CLI_MERGE_ENDED_FIND 1u
#define CLI_MERGE_ENDED_STAGE 2u

// A row of the view. For each column: its text and length, and its line's number from 0, CLI_MERGE_NONE where the
// column holds no line on the row. A head row has git's name for each side in place of a line. Also the row's
// conflict, how the reader settled it, and whether the reader writes it now
typedef struct
{
    unsigned int kind;
    unsigned int conflict;
    unsigned int choice;
    int writing;
    const char *text[3];
    unsigned long long length[3];
    unsigned int line[3];
} CliMergeRow;

// The file `path` of the tree at `root` opened, or with `path` EMBED_NULL the first file that git holds in conflict. 1,
// or 0 with why where the file cannot open or holds no conflict
int cli_merge_open(const CliMergeCfg *args);
// The same, with no wait for git on the thread of the window. A file that `path` names opens at once, and `open_out` is
// then 1. With no path, a worker looks for the file, and `ended` opens it. 1, or 0 with why
int cli_merge_begin(const CliMergeCfg *args);
// 1 once as a work of git ended for the tree at `root`, with which one into `ended_out` and its file into `path_out`.
// `done_out` is 1 where the view is open on the file, or where git staged it, else 0 with why. Then 1 while a work goes
// on, or its end waits for that call
int cli_merge_ended(const CliMergeCfg *args);
int cli_merge_working(const CliMergeCfg *args);
// the view closed, and its text let go
void cli_merge_close(const CliMergeCfg *args);
// the file's path under its tree into `path_out`, sized for PATH_MAX_LEN: 1, or 0 where no view is open
int cli_merge_path(const CliMergeCfg *args);
// how many rows the view has, and the row `at` into `row_out`: 1, or 0 past them
unsigned int cli_merge_rows(const CliMergeCfg *args);
int cli_merge_row(const CliMergeCfg *args);
// how many conflicts the file has, how many stay open, and the row of the head of the conflict `at`
unsigned int cli_merge_conflicts(const CliMergeCfg *args);
unsigned int cli_merge_open_count(const CliMergeCfg *args);
unsigned int cli_merge_head(const CliMergeCfg *args);
// The conflict `at` settled as `choice`. CLI_MERGE_WRITTEN begins the reader's text with the result as it is, or both
// sides where it is open. Then the text typed at its end, and the key `name`: Backspace takes the last character, and
// Enter begins a line. 1 where the key was the text's. Then the text done, and the conflict keeps it
void cli_merge_take(const CliMergeCfg *args);
void cli_merge_type(const CliMergeCfg *args);
int cli_merge_key(const CliMergeCfg *args);
void cli_merge_done(const CliMergeCfg *args);
// the conflict that the reader writes now, CLI_MERGE_NONE for none
unsigned int cli_merge_writing(const CliMergeCfg *args);
// The result written to the file, with its line ends as the file had them. A worker then stages the file as resolved,
// and `ended` gives the end of that. 1, or 0 with why where a conflict stays open or the file refuses
int cli_merge_resolve(const CliMergeCfg *args);

struct CliMergeCfg
{
    const char *root;
    const char *path;
    char *path_out;
    VerbaLinea *err_msg;
    unsigned int at;
    unsigned int choice;
    CliMergeRow *row_out;
    const char *name;
    const char *text;
    unsigned long long length;
    int *open_out;
    unsigned int *ended_out;
    int *done_out;
};

typedef struct
{
    int (*open)(const CliMergeCfg *args);
    int (*begin)(const CliMergeCfg *args);
    int (*ended)(const CliMergeCfg *args);
    int (*working)(const CliMergeCfg *args);
    void (*close)(const CliMergeCfg *args);
    int (*path)(const CliMergeCfg *args);
    unsigned int (*rows)(const CliMergeCfg *args);
    int (*row)(const CliMergeCfg *args);
    unsigned int (*conflicts)(const CliMergeCfg *args);
    unsigned int (*open_count)(const CliMergeCfg *args);
    unsigned int (*head)(const CliMergeCfg *args);
    void (*take)(const CliMergeCfg *args);
    void (*type)(const CliMergeCfg *args);
    int (*key)(const CliMergeCfg *args);
    void (*done)(const CliMergeCfg *args);
    unsigned int (*writing)(const CliMergeCfg *args);
    int (*resolve)(const CliMergeCfg *args);
} CliMergeNs;
EMBED_TABLE_LAYOUT(CliMergeNs, open, begin, ended, working, close, path, rows, row, conflicts, open_count, head, take,
                   type, key, done, writing, resolve);
EMBED_TABLE_STORAGE CliMergeNs cli_merge EMBED_UNUSED = {
    .open = cli_merge_open,
    .begin = cli_merge_begin,
    .ended = cli_merge_ended,
    .working = cli_merge_working,
    .close = cli_merge_close,
    .path = cli_merge_path,
    .rows = cli_merge_rows,
    .row = cli_merge_row,
    .conflicts = cli_merge_conflicts,
    .open_count = cli_merge_open_count,
    .head = cli_merge_head,
    .take = cli_merge_take,
    .type = cli_merge_type,
    .key = cli_merge_key,
    .done = cli_merge_done,
    .writing = cli_merge_writing,
    .resolve = cli_merge_resolve,
};

#endif
