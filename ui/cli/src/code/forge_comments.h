// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// forge_comments.h: the review comments of the open pull request of the tree's branch, through gh. The Review pane
// shows them after the tree's own comments (review_comments.h).
//
// A read of them is a bounded job of the jobs' ring of threads.c. The job pushes its list on a ticket ring and wakes
// the view's thread. The step takes the list. A resolve, an open again or a delete of a comment runs in the job, and
// the list comes again after it.
//
// Each comment is a record of fixed bytes, with its text inline. A text past its bytes is a refusal with a reason
// (forge_comments.c)
#ifndef CLI_FORGE_COMMENTS_H
#define CLI_FORGE_COMMENTS_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

// The bytes of a comment's text, of its id and of its thread's id, each with its end. An id is `P` and the number of
// the forge's comment
#define CLI_FORGE_COMMENT_TEXT 1024u
#define CLI_FORGE_COMMENT_ID 32u
#define CLI_FORGE_COMMENT_THREAD 64u

// One comment: 1 in `done` where a resolve closed its thread. Its line counts from 1, 0 where it names no line. Then
// its id, its thread on the forge, its file in the tree, and its text, each text with its bytes
typedef struct
{
    int done;
    unsigned long long line;
    char id[CLI_FORGE_COMMENT_ID];
    char thread[CLI_FORGE_COMMENT_THREAD];
    char path[PATH_MAX_LEN];
    unsigned long long path_length;
    char text[CLI_FORGE_COMMENT_TEXT];
    unsigned long long text_length;
} CliForgeComment;

typedef struct CliForgeCommentsCfg CliForgeCommentsCfg;

// The list begins empty, with `woken` to run as a job ends. Then the job that is out, waited for. The call returns at
// once where none is out
void cli_forge_comments_begin(const CliForgeCommentsCfg *args);
void cli_forge_comments_waited(const CliForgeCommentsCfg *args);
// A list that a job pushed, taken in place of the last. A failure goes into `why_out`, ERR_MSG_MAX_LEN bytes, with
// its bytes into `length_out`. The call gives 1 where a job ended, else 0
int cli_forge_comments_step(const CliForgeCommentsCfg *args);
// The list read again in a job, in the tree at `root`. The call gives 1, or 0 where a job is out
int cli_forge_comments_read(const CliForgeCommentsCfg *args);
// How many comments the list has. The first count starts the first read, in the tree at `root`
unsigned int cli_forge_comments_count(const CliForgeCommentsCfg *args);
// The comment `at` into `comment_out`. Then the comment with the id `id` into `comment_out`. Each call gives 1, or 0
// where no comment is there
int cli_forge_comments_at(const CliForgeCommentsCfg *args);
int cli_forge_comments_find(const CliForgeCommentsCfg *args);
// The thread of the comment `id` resolved where `done`, else opened again. Then the comment `id` deleted. Each runs in
// a job. The call gives 1, or 0 with why given in `err_msg`
int cli_forge_comments_resolve(const CliForgeCommentsCfg *args);
int cli_forge_comments_delete(const CliForgeCommentsCfg *args);
// How many times the list changed since the process began. A caller that keeps an order of the rows orders them again
// where the count moved
unsigned long long cli_forge_comments_changes(const CliForgeCommentsCfg *args);

struct CliForgeCommentsCfg
{
    void (*woken)(void);
    const char *root;
    unsigned int at;
    const char *id;
    int done;
    CliForgeComment *comment_out;
    char *why_out;
    unsigned long long *length_out;
    VerbaLinea *err_msg;
};

typedef struct
{
    void (*begin)(const CliForgeCommentsCfg *args);
    void (*waited)(const CliForgeCommentsCfg *args);
    int (*step)(const CliForgeCommentsCfg *args);
    int (*read)(const CliForgeCommentsCfg *args);
    unsigned int (*count)(const CliForgeCommentsCfg *args);
    int (*at)(const CliForgeCommentsCfg *args);
    int (*find)(const CliForgeCommentsCfg *args);
    int (*resolve)(const CliForgeCommentsCfg *args);
    int (*remove)(const CliForgeCommentsCfg *args);
    unsigned long long (*changes)(const CliForgeCommentsCfg *args);
} CliForgeCommentsNs;
EMBED_TABLE_LAYOUT(CliForgeCommentsNs, begin, waited, step, read, count, at, find, resolve, remove, changes);
EMBED_TABLE_STORAGE CliForgeCommentsNs cli_forge_comments EMBED_UNUSED = {
    .begin = cli_forge_comments_begin,
    .waited = cli_forge_comments_waited,
    .step = cli_forge_comments_step,
    .read = cli_forge_comments_read,
    .count = cli_forge_comments_count,
    .at = cli_forge_comments_at,
    .find = cli_forge_comments_find,
    .resolve = cli_forge_comments_resolve,
    .remove = cli_forge_comments_delete,
    .changes = cli_forge_comments_changes,
};

#endif
