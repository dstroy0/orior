// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// review_comments.h: the review comments of a tree, as a pull request's review leaves them on the lines of a change.
// The tree keeps each comment by the file's path, the line's number and the line's text. A comment stays open until the
// reader resolves it.
//
// As the file moves on, a comment sits at the line with its text that is nearest its number. Where no line holds the
// text, it sits at its number, and it shows as gone from its line. The reader writes a comment in a draft at the end of
// its text, and keeps it or drops it.
//
// The table is the process's own, at fixed bounds. Each change goes into orior's folder under the tree's key as a JSON
// array, and the next start reads it back. The window's thread alone calls these (review_comments.c)
#ifndef CLI_REVIEW_COMMENTS_H
#define CLI_REVIEW_COMMENTS_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/state.h"
#include "diff_view.h"
#include "embed_dispatch_layout.h"

typedef struct CliCommentsCfg CliCommentsCfg;

// The bounds: the comments of a tree, and the bytes of every path, line text and body. Then a comment's id with its
// end, and the bytes of the draft. Last, the bytes of a line's text with its end, as the compare's row holds the line,
// three for each unit at most. A longer line keeps only its start, and its whole line does not match that start. Thus
// a comment on such a line shows as gone from its line
#define CLI_COMMENTS_MAX 256u
#define CLI_COMMENTS_TEXT (128u << 10u)
#define CLI_COMMENT_ID 16u
#define CLI_COMMENTS_DRAFT (8u << 10u)
#define CLI_COMMENTS_LINE ((3u * CLI_DIFF_VIEW_ROW_UNITS) + 1u)
// a comment that is not there
#define CLI_COMMENTS_NONE 0xffffffffu

// A comment: its id, its file's path under the tree, its line's text when the reader left it, and its body. Then the
// line's number from 0, and whether the reader resolved it. The comments go in the order that the reader left them
typedef struct
{
    char id[CLI_COMMENT_ID];
    const char *path;
    const char *text;
    const char *body;
    unsigned int line;
    int done;
} CliComment;

// The comments of the tree at `root` read back from the saved `entries`. Then how many there are, and the comment `at`
// into `comment_out`: 1, or 0 past them. Then the comment of the id `id`: its place, CLI_COMMENTS_NONE where none has
// it
void cli_comments_begin(const CliCommentsCfg *args);
unsigned int cli_comments_count(const CliCommentsCfg *args);
int cli_comments_at(const CliCommentsCfg *args);
unsigned int cli_comments_find(const CliCommentsCfg *args);
// The comment `body` left on the line `line` of the file `path`, whose text is `text`, with a new id: 1, or 0 with why
// where the table has no room. Then the comment `id` resolved where `done`, or open again. Then the comment `id`
// deleted. Each change saves: 1, or 0 where no comment has the id
int cli_comments_add(const CliCommentsCfg *args);
int cli_comments_resolve(const CliCommentsCfg *args);
int cli_comments_delete(const CliCommentsCfg *args);
// The line where the comment `at` sits, from `length` lines of `lines`, each with its length in `lengths`: the nearest
// line with its text into `line_out`, 1. Else its own number, within the lines, and 0 where no line holds its text
int cli_comments_anchor(const CliCommentsCfg *args);
// The line where the comment `at` sits in its file as the file is on the disk of the tree at `root`, as
// cli_comments_anchor finds it. 1, or 0 where no line holds the comment's text or the file does not read
int cli_comments_anchored(const CliCommentsCfg *args);
// The draft: begun on the line `line` of the file `path`, whose text is `text`. Then `length` bytes of `text` typed at
// its end, and the key `name`: Backspace takes the last character, and Enter begins a line, 1 where the draft took it.
// Then the draft kept as a comment, 1, or 0 with why where it is empty or the table refuses it. Then the draft dropped
void cli_comments_draft_begin(const CliCommentsCfg *args);
void cli_comments_draft_type(const CliCommentsCfg *args);
int cli_comments_draft_key(const CliCommentsCfg *args);
int cli_comments_draft_keep(const CliCommentsCfg *args);
void cli_comments_draft_drop(const CliCommentsCfg *args);
// Whether the reader writes a draft: 1 with its path, its line and its body into `comment_out`, the body's length into
// `length_out`. Else 0
int cli_comments_draft(const CliCommentsCfg *args);
// How many times the table changed since the process began: each begin, add, resolve and delete. A caller that keeps
// the comments in an order of its own orders them again where the count moved
unsigned long long cli_comments_changes(const CliCommentsCfg *args);

struct CliCommentsCfg
{
    const char *root;
    const StateEntries *entries;
    unsigned int at;
    const char *id;
    const char *path;
    unsigned int line;
    const char *text;
    unsigned long long length;
    const char *body;
    int done;
    const char *name;
    const char *const *lines;
    const unsigned long long *lengths;
    CliComment *comment_out;
    unsigned int *line_out;
    unsigned long long *length_out;
    VerbaLinea *err_msg;
};

typedef struct
{
    void (*begin)(const CliCommentsCfg *args);
    unsigned int (*count)(const CliCommentsCfg *args);
    int (*at)(const CliCommentsCfg *args);
    unsigned int (*find)(const CliCommentsCfg *args);
    int (*add)(const CliCommentsCfg *args);
    int (*resolve)(const CliCommentsCfg *args);
    int (*remove)(const CliCommentsCfg *args);
    int (*anchor)(const CliCommentsCfg *args);
    int (*anchored)(const CliCommentsCfg *args);
    void (*draft_begin)(const CliCommentsCfg *args);
    void (*draft_type)(const CliCommentsCfg *args);
    int (*draft_key)(const CliCommentsCfg *args);
    int (*draft_keep)(const CliCommentsCfg *args);
    void (*draft_drop)(const CliCommentsCfg *args);
    int (*draft)(const CliCommentsCfg *args);
    unsigned long long (*changes)(const CliCommentsCfg *args);
} CliCommentsNs;
EMBED_TABLE_LAYOUT(CliCommentsNs, begin, count, at, find, add, resolve, remove, anchor, anchored, draft_begin,
                   draft_type, draft_key, draft_keep, draft_drop, draft, changes);
EMBED_TABLE_STORAGE CliCommentsNs cli_comments EMBED_UNUSED = {
    .begin = cli_comments_begin,
    .count = cli_comments_count,
    .at = cli_comments_at,
    .find = cli_comments_find,
    .add = cli_comments_add,
    .resolve = cli_comments_resolve,
    .remove = cli_comments_delete,
    .anchor = cli_comments_anchor,
    .anchored = cli_comments_anchored,
    .draft_begin = cli_comments_draft_begin,
    .draft_type = cli_comments_draft_type,
    .draft_key = cli_comments_draft_key,
    .draft_keep = cli_comments_draft_keep,
    .draft_drop = cli_comments_draft_drop,
    .draft = cli_comments_draft,
    .changes = cli_comments_changes,
};

#endif
