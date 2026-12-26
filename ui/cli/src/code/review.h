// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// review.h: a change reviewed by its structure: the declarations it touches, across its files, and not file by file. A
// change is the tree's against its last commit, or a commit's against its first parent.
//
// Each declaration that a change adds, takes out or changes is a piece of the review. The piece holds its text as it
// was and as it is. A declaration's text runs from its line to the line before the next declaration, with its blank
// lines at the end left off.
//
// A declaration taken out of a place and put in at another counts as one piece that moved. That holds in the same file
// or another, by its name and its type, with the max of its lines kept. The pieces that call one another are together,
// each caller before what it calls. The call names apart a file whose language it does not read, or whose lines
// outside its declarations changed.
//
// The window shows the open review over the editor as rows. Each group of pieces comes in turn, with a gap row between
// two groups. A piece has a head row, then its lines. The lines of a piece that changed or moved are the shortest edit
// of its text as it was to its text as it is. Then come the files named apart, a row each.
//
// The bar's sentence names the two sides, and the name of who made the commit stays out of sight. Only the window's
// thread asks for a review, reads its rows and closes it. A worker reads the change (review.c, review_compare.c,
// review_text.c)
#ifndef REVIEW_H
#define REVIEW_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliReviewOpenCfg CliReviewOpenCfg;
typedef struct CliReviewRowCfg CliReviewRowCfg;

// What a row is: a piece's head, a line that the two texts share, a line put in or a line taken out. Last, a file named
// apart, and the gap between two groups
#define CLI_REVIEW_ROW_PIECE 0u
#define CLI_REVIEW_ROW_SAME 1u
#define CLI_REVIEW_ROW_ADDED 2u
#define CLI_REVIEW_ROW_REMOVED 3u
#define CLI_REVIEW_ROW_OTHER 4u
#define CLI_REVIEW_ROW_GAP 5u

// how the change touched a piece, on its head row
#define CLI_REVIEW_HOW_ADDED 0u
#define CLI_REVIEW_HOW_REMOVED 1u
#define CLI_REVIEW_HOW_CHANGED 2u
#define CLI_REVIEW_HOW_MOVED 3u

// no line in the file for a row
#define CLI_REVIEW_NONE 0xffffffffu

// the max bytes of a row's text that the call copies out, with its end
#define CLI_REVIEW_ROW_TEXT_MAX 1024u

// the bar's two sentences: the sides of the change, and the sentence for a change that touches nothing
#define CLI_REVIEW_SENTENCE_SIDES 0u
#define CLI_REVIEW_SENTENCE_EMPTY 1u

// A row as the window reads it: what it is, and how the change touched its piece. Also the file that a press opens,
// and its line there from 0, CLI_REVIEW_NONE where it has none. Last, its text, cut to CLI_REVIEW_ROW_TEXT_MAX bytes
typedef struct
{
    unsigned int type;
    unsigned int how;
    char path[PATH_MAX_LEN];
    unsigned int line;
    char text[CLI_REVIEW_ROW_TEXT_MAX];
    unsigned long long length;
} CliReviewRow;

// The change of the tree `root` against its last commit given to a worker, which reads it as a review. Where the caller
// gives `commit`, the change is that commit's against its first parent. A later ask takes the place of one that goes
// on. 1, or 0 with why in `err_msg` where the call cannot take the ask.
//
// Then the end of that read taken once: 1, with 1 into `open_out` where the review is now the open one. Where the
// change has no review, `open_out` takes 0 and `err_msg` says why, and the review open before stays. The call drops a
// review of another tree than `root`. Next, 1 where a read goes on.
//
// Then the review closed, with its cells given back. Last, 1 where a review is open
int cli_review_begin(const CliReviewOpenCfg *args);
int cli_review_ended(const CliReviewOpenCfg *args);
int cli_review_reading(const CliReviewOpenCfg *args);
void cli_review_close(const CliReviewOpenCfg *args);
int cli_review_is_open(const CliReviewOpenCfg *args);
struct CliReviewOpenCfg
{
    const char *root;
    const char *commit;
    VerbaLinea *err_msg;
    int *open_out;
};

typedef struct
{
    int (*begin)(const CliReviewOpenCfg *args);
    int (*ended)(const CliReviewOpenCfg *args);
    int (*reading)(const CliReviewOpenCfg *args);
    void (*close)(const CliReviewOpenCfg *args);
    int (*is_open)(const CliReviewOpenCfg *args);
} CliReviewOpenNs;
EMBED_TABLE_LAYOUT(CliReviewOpenNs, begin, ended, reading, close, is_open);
EMBED_TABLE_STORAGE CliReviewOpenNs cli_review_opening EMBED_UNUSED = {
    .begin = cli_review_begin,
    .ended = cli_review_ended,
    .reading = cli_review_reading,
    .close = cli_review_close,
    .is_open = cli_review_is_open,
};

// The rows of the open review, 0 where none is open. Then the row `at` read into `row_out`: 1, or 0 where the review
// has no such row. Last, the sentence `part` of the bar written after `out`
unsigned int cli_review_rows(const CliReviewRowCfg *args);
int cli_review_row(const CliReviewRowCfg *args);
void cli_review_sentence(const CliReviewRowCfg *args);
struct CliReviewRowCfg
{
    unsigned int at;
    CliReviewRow *row_out;
    unsigned int part;
    VerbaLinea *out;
};

typedef struct
{
    unsigned int (*rows)(const CliReviewRowCfg *args);
    int (*row)(const CliReviewRowCfg *args);
    void (*sentence)(const CliReviewRowCfg *args);
} CliReviewRowNs;
EMBED_TABLE_LAYOUT(CliReviewRowNs, rows, row, sentence);
EMBED_TABLE_STORAGE CliReviewRowNs cli_review_row_table EMBED_UNUSED = {
    .rows = cli_review_rows,
    .row = cli_review_row,
    .sentence = cli_review_sentence,
};

#endif
