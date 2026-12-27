// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// diff_view.h: two texts of a file side by side, as the window draws them over the editor. The older is on the left and
// the newer on the right, with each line and its number. The lines that the two share are level with each other, and a
// changed line sits on both sides. A line put in is on the right, across from a gap on the left, and a line taken out
// is the other way round.
//
// The two texts come from one of these sources:
//
// - the displayed view's text against the file as the last commit has it.
// - a commit's text against the file as it is.
// - two commits' texts, the older first.
// - a commit's first parent's text against the commit's.
// - a text from the clipboard against the file.
// - two files of the tree.
// - a Local History snapshot against the file.
//
// The option from the setting `diff-space` sets white space aside for the compare. Each run of it is one space, and
// there is none at a line's ends. The option `diff-structure` is never on in this view.
//
// The rows are in one cell. Each holds the two lines' numbers into the two texts' lines, which are in one cell of units
// with their starts. The changes' first rows are in order, and a step is a binary search over them. This file writes
// every sentence that the bar and the body show (diff_view.c).
#ifndef DIFF_VIEW_H
#define DIFF_VIEW_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/state.h"
#include "embed_dispatch_layout.h"
#include "structure.h"

typedef struct CliDiffViewSourceErrMsgCfg CliDiffViewSourceErrMsgCfg;
typedef struct CliDiffViewOptionOnCfg CliDiffViewOptionOnCfg;
typedef struct CliDiffViewAtRowLengthCfg CliDiffViewAtRowLengthCfg;

// the sources the two texts come from
#define CLI_DIFF_VIEW_HEAD 0u
#define CLI_DIFF_VIEW_COMMIT 1u
#define CLI_DIFF_VIEW_COMMITS 2u
#define CLI_DIFF_VIEW_PARENT 3u
#define CLI_DIFF_VIEW_CLIPBOARD 4u
#define CLI_DIFF_VIEW_FILES 5u
#define CLI_DIFF_VIEW_SNAPSHOT 6u

// the bytes of a sentence of the view that a caller copies out, its zero among them: the longest, the sides' sentence
#define CLI_DIFF_VIEW_TEXT_MAX ((2u * PATH_MAX_LEN) + (2u * NAME_MAX_LEN) + 64u)

// the two options: white space set aside, and the comparison by structure
#define CLI_DIFF_VIEW_SPACE 0u
#define CLI_DIFF_VIEW_STRUCTURE 1u

// The bar's texts: the file's label, the sentence that sets the two sides apart, and each option's box's words. Then
// the file's path under its tree where the view shows its changes against its last commit, else nothing
#define CLI_DIFF_VIEW_BAR_LABEL 0u
#define CLI_DIFF_VIEW_BAR_SIDES 1u
#define CLI_DIFF_VIEW_BAR_SPACE 2u
#define CLI_DIFF_VIEW_BAR_STRUCTURE 3u
#define CLI_DIFF_VIEW_BAR_PATH 4u

// what a row is: the same on both sides, or changed, from the list in structure.h. Also a line put in on the right
// alone, and one taken out of the left alone, the two after the last of that list
#define CLI_DIFF_VIEW_ADDED ((unsigned int)CLI_RENAMED + 1u)
#define CLI_DIFF_VIEW_REMOVED ((unsigned int)CLI_RENAMED + 2u)

// the max units of a row's line on one side
#define CLI_DIFF_VIEW_ROW_UNITS 2048u

// A row: what it is. On each side, whether a line is there, and the line's number from 0. Also its units, copied into
// the row's own units, with how many, cut to CLI_DIFF_VIEW_ROW_UNITS. Last, the first of its token marks and how many,
// and how many review comments are under it, each none in this view
typedef struct
{
    unsigned int type;
    int has_left;
    unsigned int left_line;
    const unsigned short *left_units;
    unsigned long long left_count;
    int has_right;
    unsigned int right_line;
    const unsigned short *right_units;
    unsigned long long right_count;
    unsigned int marks_first;
    unsigned int marks_count;
    unsigned int comments;
    unsigned short left_units_copied[CLI_DIFF_VIEW_ROW_UNITS];
    unsigned short right_units_copied[CLI_DIFF_VIEW_ROW_UNITS];
} CliDiffViewRow;

// A token mark: the side it is on, 1 for the right, its first unit and the unit after its last, and what it is
typedef struct
{
    int right;
    unsigned int from;
    unsigned int to;
    unsigned int type;
} CliDiffViewMark;

// the view opened from `source` for the tree at `root`. It shows the file at `path`, or the displayed view's file where
// `path` is EMBED_NULL. Its text is the open view's where one is open on it, else the file's own. `other_path` is the
// second file, `id` a commit and `other_id` a second. `size` bytes of `text` are the clipboard's, and `at_ms` is the
// snapshot's milliseconds. 1, or 0 with why in `err_msg`, with the old view closed either way
int cli_diff_view_open(const CliDiffViewSourceErrMsgCfg *args);
// The same, with no wait for git on the thread of the window, which alone calls these three. A worker reads what the
// source needs of git, and `ended` then opens the view. A source that needs no git opens at once. 1 with `open_out` 1
// where the view is open, or 0 where a worker reads. 0 with why where the view cannot open.
//
// `ended` is 1 once, as the read of the last ask ended for the tree at `root`. `open_out` is then 1 where the view is
// open, or 0 with why in `err_msg`. `reading` is 1 from a begin that gave a worker its read until `ended` takes it
int cli_diff_view_begin(const CliDiffViewSourceErrMsgCfg *args);
int cli_diff_view_ended(const CliDiffViewSourceErrMsgCfg *args);
int cli_diff_view_reading(const CliDiffViewSourceErrMsgCfg *args);
// the view closed, with its cells released
void cli_diff_view_close(const CliDiffViewSourceErrMsgCfg *args);
struct CliDiffViewSourceErrMsgCfg
{
    const char *root;
    unsigned int source;
    const char *path;
    const char *other_path;
    const char *id;
    const char *other_id;
    unsigned long long at_ms;
    const char *text;
    unsigned long long size;
    VerbaLinea *err_msg;
    int *open_out;
};

typedef struct
{
    int (*open)(const CliDiffViewSourceErrMsgCfg *args);
    int (*begin)(const CliDiffViewSourceErrMsgCfg *args);
    int (*ended)(const CliDiffViewSourceErrMsgCfg *args);
    int (*reading)(const CliDiffViewSourceErrMsgCfg *args);
    void (*close)(const CliDiffViewSourceErrMsgCfg *args);
} CliDiffViewSourceErrMsgNs;
EMBED_TABLE_LAYOUT(CliDiffViewSourceErrMsgNs, open, begin, ended, reading, close);
EMBED_TABLE_STORAGE CliDiffViewSourceErrMsgNs cli_diff_view_source_err_msg EMBED_UNUSED = {
    .open = cli_diff_view_open,
    .begin = cli_diff_view_begin,
    .ended = cli_diff_view_ended,
    .reading = cli_diff_view_reading,
    .close = cli_diff_view_close,
};

// the options read from the settings `entries`. White space goes aside where `diff-space` reads `aside`
void cli_diff_view_option_begin(const CliDiffViewOptionOnCfg *args);
// whether `option` is on, into `on_out`, and whether its box takes a press, into `enabled_out`. White space's box takes
// a press while structure is off. Structure's never does in this view
void cli_diff_view_option_get(const CliDiffViewOptionOnCfg *args);
// `option` turned, where its box takes a press. The call saves its setting in orior's folder, and compares the lines of
// the open view again. It returns the row that is where the row `at` was
unsigned int cli_diff_view_option_toggle(const CliDiffViewOptionOnCfg *args);
struct CliDiffViewOptionOnCfg
{
    const StateEntries *entries;
    unsigned int option;
    unsigned int at;
    int *on_out;
    int *enabled_out;
};

typedef struct
{
    void (*begin)(const CliDiffViewOptionOnCfg *args);
    void (*option_get)(const CliDiffViewOptionOnCfg *args);
    unsigned int (*option_toggle)(const CliDiffViewOptionOnCfg *args);
} CliDiffViewOptionOnNs;
EMBED_TABLE_LAYOUT(CliDiffViewOptionOnNs, begin, option_get, option_toggle);
EMBED_TABLE_STORAGE CliDiffViewOptionOnNs cli_diff_view_option_on EMBED_UNUSED = {
    .begin = cli_diff_view_option_begin,
    .option_get = cli_diff_view_option_get,
    .option_toggle = cli_diff_view_option_toggle,
};

// how many rows the open view has, none while it has no change
unsigned int cli_diff_view_rows(const CliDiffViewAtRowLengthCfg *args);
// the row `at` into `row`. 1, or 0 past the last
int cli_diff_view_row(const CliDiffViewAtRowLengthCfg *args);
// the token marks of the row `at` into `mark`, `marks_max` at max. The call returns how many, none in this view
unsigned int cli_diff_view_marks(const CliDiffViewAtRowLengthCfg *args);
// the change that the step goes to in `direction`: 1 the next and -1 the one before, each wraps at the ends. For 0, it
// is the change that the row `at` is in or after, by a binary search over the changes' first rows. The call returns the
// change's first row, and the where sentence follows
unsigned int cli_diff_view_step(const CliDiffViewAtRowLengthCfg *args);
// the sentences, each copied into `text_out` with its zero, and its bytes into `length_out`. Each call returns
// `text_out`, which holds CLI_DIFF_VIEW_TEXT_MAX bytes.
//
// where the view is among the changes, `change N of M`, empty while none differ
const char *cli_diff_view_where(const CliDiffViewAtRowLengthCfg *args);
// the bar's text `part`
const char *cli_diff_view_bar(const CliDiffViewAtRowLengthCfg *args);
// the summary of a compare by structure, empty in this view
const char *cli_diff_view_summary(const CliDiffViewAtRowLengthCfg *args);
// the sentence that the body shows in place of rows, empty while rows differ
const char *cli_diff_view_empty(const CliDiffViewAtRowLengthCfg *args);
// How many times the view changed its compare since the process began: each open and close, an option's turn among
// them. A caller that keeps what it read of the rows reads them again where the count moved
unsigned long long cli_diff_view_changes(const CliDiffViewAtRowLengthCfg *args);
struct CliDiffViewAtRowLengthCfg
{
    unsigned int at;
    int direction;
    unsigned int part;
    CliDiffViewRow *row;
    CliDiffViewMark *mark;
    unsigned int marks_max;
    unsigned long long *length_out;
    char *text_out;
};

typedef struct
{
    unsigned int (*rows)(const CliDiffViewAtRowLengthCfg *args);
    int (*row)(const CliDiffViewAtRowLengthCfg *args);
    unsigned int (*marks)(const CliDiffViewAtRowLengthCfg *args);
    unsigned int (*step)(const CliDiffViewAtRowLengthCfg *args);
    const char *(*where)(const CliDiffViewAtRowLengthCfg *args);
    const char *(*bar)(const CliDiffViewAtRowLengthCfg *args);
    const char *(*summary)(const CliDiffViewAtRowLengthCfg *args);
    const char *(*empty)(const CliDiffViewAtRowLengthCfg *args);
    unsigned long long (*changes)(const CliDiffViewAtRowLengthCfg *args);
} CliDiffViewAtRowLengthNs;
EMBED_TABLE_LAYOUT(CliDiffViewAtRowLengthNs, rows, row, marks, step, where, bar, summary, empty, changes);
EMBED_TABLE_STORAGE CliDiffViewAtRowLengthNs cli_diff_view_at_row_length EMBED_UNUSED = {
    .rows = cli_diff_view_rows,
    .row = cli_diff_view_row,
    .marks = cli_diff_view_marks,
    .step = cli_diff_view_step,
    .where = cli_diff_view_where,
    .bar = cli_diff_view_bar,
    .summary = cli_diff_view_summary,
    .empty = cli_diff_view_empty,
    .changes = cli_diff_view_changes,
};

#endif
