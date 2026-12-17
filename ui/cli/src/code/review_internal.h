// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// review_internal.h: what the review sources share. That is the files that a change touched, with their texts, and the
// pieces and the files named apart that the comparison of them gives. One review holds them in a record of its own
#ifndef REVIEW_INTERNAL_H
#define REVIEW_INTERNAL_H
#include "embed_dispatch_layout.h"
#include "review.h"

typedef struct CliReviewOneCtx CliReviewOneCtx;
typedef struct CliReviewLineCtx CliReviewLineCtx;
typedef struct CliReviewCtx CliReviewCtx;
typedef struct CliReviewTextLengthCtx CliReviewTextLengthCtx;
typedef struct CliReviewTextLengthTypeCtx CliReviewTextLengthTypeCtx;

// the max files that a reviewed change touches, and the bytes of their texts. The max pieces, and the bytes of their
// texts. The bytes that the code reads each text in, and the max calls that the pieces make in all
#define CLI_REVIEW_FILES 1024u
#define CLI_REVIEW_TEXT (1u << 25u)
#define CLI_REVIEW_PIECES 8192u
#define CLI_REVIEW_TEXTS_MAX (1u << 25u)
#define CLI_REVIEW_TEXT_CAPACITY (16ULL << 20u)
#define CLI_REVIEW_CALLS (1u << 18u)

// the max lines of a text the review reads
#define CLI_REVIEW_LINES (1u << 18u)

// A file that a change touched: its path now and its path before, and its text before and now, each where it has one.
// These are places in the texts
typedef struct
{
    unsigned int path;
    unsigned int was_path;
    unsigned int was;
    unsigned long long was_size;
    int has_was;
    unsigned int now;
    unsigned long long now_size;
    int has_now;
} CliReviewFile;

// A piece of the review: a declaration's file and name and type, and how the change touched it. Also the file that it
// moved from, where that is another, and its line. Also its text as it was and as it is, as places in the pieces'
// texts. Last, the pieces that it calls, `count` of them from `first` in the calls
typedef struct
{
    unsigned int path;
    unsigned int name;
    unsigned int type;
    const char *how;
    int has_from;
    unsigned int from;
    unsigned int line;
    unsigned int was;
    unsigned int now;
    unsigned int first;
    unsigned int count;
} CliReviewPiece;

// A review: the files, their texts, the pieces, their texts and calls, and the files named apart. The files' texts are
// in a cell of their size. The pieces' texts and the calls are in one cell, the texts at cli_review_texts_bytes() and
// the calls at their max. The comparison's capacity is a cell of cli_review_compared_bytes(). The code takes each for
// one review, and gives each back before that review ends
typedef struct CliReview
{
    void *compared;
    CliReviewFile file[CLI_REVIEW_FILES];
    unsigned int files;
    char *text;
    unsigned int used;
    unsigned long long text_capacity;
    CliReviewPiece piece[CLI_REVIEW_PIECES];
    unsigned int pieces;
    char *texts;
    unsigned int texts_used;
    unsigned long long texts_capacity;
    unsigned int *call;
    unsigned int calls;
    unsigned int other[CLI_REVIEW_FILES];
    unsigned int others;
} CliReview;

// `length` bytes put in the pieces' texts, a 0 after them: their place, 0 where they do not fit, an empty text there
// (review_compare.c)
unsigned int cli_review_piece_text_append(const CliReviewTextLengthCtx *args);
// `length` bytes put in the files' texts, a 0 after them. Their place, 0 where they do not fit (review_texts.c)
unsigned int cli_review_text_append(const CliReviewTextLengthCtx *args);
// a text written into a line, put after the files' texts where the code wrote it whole, and the line given back. 1, or
// 0
int cli_review_text_add(const CliReviewLineCtx *args);

// the files compared: the pieces, sorted by path and line, each with the pieces that it calls. Also the files named
// apart, sorted, each once, in the comparison's capacity (review_compare.c)
void cli_review_compare(CliReview *review);
// the bytes that the comparison's capacity takes
unsigned long long cli_review_compared_bytes(void);
// the most bytes that the comparison of the review's files puts in the pieces' texts (review_compare.c)
unsigned long long cli_review_texts_bytes(const CliReview *review);

// `length` bytes of `text` with the whitespace at either end left off (review_text.c)
void cli_review_trim(const CliReviewTextLengthTypeCtx *args);
// the lines that two texts contain alike, each line's whitespace at its ends left off, into `same`, and the lines of
// the longer into `longest`. Two texts of no lines contain all alike. 1, or 0 where the cellblock could not meet the
// cell that the code reads their lines into
int cli_review_share(const CliReviewOneCtx *args);
// whether `text` calls `name`: the name, not part of a longer one, then an opening parenthesis
int cli_review_calls(const CliReviewCtx *args);

struct CliReviewOneCtx
{
    const char *one;
    const char *other;
    unsigned long long *same;
    unsigned long long *longest;
    struct CliReview *review;
};

struct CliReviewLineCtx
{
    PlatformText *line;
    int written;
    unsigned int *at;
    unsigned long long *size;
    struct CliReview *review;
};

struct CliReviewCtx
{
    const char *text;
    const char *name;
    struct CliReview *review;
};

struct CliReviewTextLengthCtx
{
    const char *text;
    unsigned long long length;
    struct CliReview *review;
};

struct CliReviewTextLengthTypeCtx
{
    const char **text_pointer;
    unsigned long long *length_pointer;
    struct CliReview *review;
};

typedef struct
{
    unsigned int (*piece_text_append)(const CliReviewTextLengthCtx *args);
    unsigned int (*text_append)(const CliReviewTextLengthCtx *args);
} CliReviewTextLengthNs;
EMBED_TABLE_LAYOUT(CliReviewTextLengthNs, piece_text_append, text_append);
EMBED_TABLE_STORAGE CliReviewTextLengthNs cli_review_text_length_internal EMBED_UNUSED = {
    .piece_text_append = cli_review_piece_text_append,
    .text_append = cli_review_text_append,
};

typedef struct
{
    int (*text_add)(const CliReviewLineCtx *args);
} CliReviewLineNs;
EMBED_TABLE_LAYOUT(CliReviewLineNs, text_add);
EMBED_TABLE_STORAGE CliReviewLineNs cli_review_line_internal EMBED_UNUSED = {
    .text_add = cli_review_text_add,
};

typedef struct
{
    void (*trim)(const CliReviewTextLengthTypeCtx *args);
} CliReviewTextLengthTypeNs;
EMBED_TABLE_LAYOUT(CliReviewTextLengthTypeNs, trim);
EMBED_TABLE_STORAGE CliReviewTextLengthTypeNs cli_review_text_length_type_internal EMBED_UNUSED = {
    .trim = cli_review_trim,
};

typedef struct
{
    int (*share)(const CliReviewOneCtx *args);
} CliReviewOneNs;
EMBED_TABLE_LAYOUT(CliReviewOneNs, share);
EMBED_TABLE_STORAGE CliReviewOneNs cli_review_one_internal EMBED_UNUSED = {
    .share = cli_review_share,
};

typedef struct
{
    int (*calls)(const CliReviewCtx *args);
} CliReviewNsTable;
EMBED_TABLE_LAYOUT(CliReviewNsTable, calls);
EMBED_TABLE_STORAGE CliReviewNsTable cli_review_internal EMBED_UNUSED = {
    .calls = cli_review_calls,
};

#endif
