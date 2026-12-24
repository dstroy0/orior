// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// comment_commands.c: the commands of the Review popup, each on a review comment by its id. An id of `P` and a number
// names a comment of the pull request (code/forge_comments.h). Each other id names a comment of the tree
// (code/review_comments.h)
#include "comment_commands.h"

#include "view_opens.h"

#include "../code/forge_comments.h"
#include "../code/review_comments.h"

#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/messages/messages.h"

// A comment that a command acts on. `forge` is 1 for one of the pull request. `at` is the place of one of the tree, and
// `line` counts from 0
typedef struct
{
    const char *id;
    const char *path;
    const char *body;
    unsigned long long line;
    unsigned int at;
    int done;
    int forge;
} CommentNamed;

static int comment_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// The comment of the id `id` into `named`. 1, or 0 where no comment has the id. The path and the body stay as they are
// until the list that holds the comment changes, or the next call
static int comment_found(const char *id, CommentNamed *named)
{
    // the text of a comment of the pull request is too long for the stack of a call
    static CliForgeComment s_comment;
    if (id[0] == 'P')
    {
        const int found = EMBED_CALL(cli_forge_comments.find, CliForgeCommentsCfg, .id = id, .comment_out = &s_comment);
        // the forge counts its lines from 1, and gives 0 for a comment on no line
        *named = (CommentNamed){.id = id,
                                .path = s_comment.path,
                                .body = s_comment.text,
                                .line = (s_comment.line != 0ULL) ? s_comment.line - 1ULL : 0ULL,
                                .done = s_comment.done,
                                .forge = 1};
        return found;
    }
    const unsigned int at = EMBED_CALL(cli_comments.find, CliCommentsCfg, .id = id);
    CliComment comment;
    if ((at == CLI_COMMENTS_NONE) || !EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = at, .comment_out = &comment))
    {
        return 0;
    }
    *named = (CommentNamed){.id = id,
                            .path = comment.path,
                            .body = comment.body,
                            .line = comment.line,
                            .at = at,
                            .done = comment.done};
    return 1;
}

// the file of the comment, left for the view to open at the line where the comment is now
static int comment_opened(const CommentNamed *named, const CliViewCommandsCfg *args)
{
    unsigned long long line = named->line;
    if (!named->forge)
    {
        // a line that is not there gives the line that the comment had
        unsigned int anchored = (unsigned int)named->line;
        (void)EMBED_CALL(cli_comments.anchored, CliCommentsCfg, .root = args->root, .at = named->at,
                         .line_out = &anchored);
        line = anchored;
    }
    return cli_view_opens_place(named->path, &(Position){line, 0ULL});
}

static int comment_changes(const CommentNamed *named, const CliViewCommandsCfg *args)
{
    int ran = 0;
    const char *const words[1] = {named->path};
    (void)EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = "show-changes", .words = words, .count = 1u,
                     .root = args->root, .ran_out = &ran);
    return ran;
}

static int comment_copied(const CommentNamed *named, const CliViewCommandsCfg *args)
{
    (void)args;
    (void)command_line_clipboard_text_write(&(SizeTextCtx){
        .size = cellul.len(&(CatenaFinitaCfg){.src = named->body, .cap = POOL_BYTES}), .text = named->body});
    notice_post(&(NoticesCfg){.text = command_line_message("review-comments.copied")});
    return 1;
}

// what a job of the pull request gave as it started, with the notice of its failure in `err_msg`
static int comment_started(int started, VerbaLinea *err_msg)
{
    if (!started && (mmgr_line_finish(err_msg) != 0ULL))
    {
        notice_post(&(NoticesCfg){.text = err_msg->out, .failed = 1});
    }
    return started;
}

// The comment resolved with the word `done`, and open again with the word `open`. No word turns it over
static int comment_resolved(const CommentNamed *named, const CliViewCommandsCfg *args)
{
    const char *const word = (args->count > 1u) ? args->words[1] : "";
    const int done = comment_is(word, "done") || (!comment_is(word, "open") && !named->done);
    if (!named->forge)
    {
        return EMBED_CALL(cli_comments.resolve, CliCommentsCfg, .id = named->id, .done = done);
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return comment_started(EMBED_CALL(cli_forge_comments.resolve, CliForgeCommentsCfg, .id = named->id, .done = done,
                                      .err_msg = &err_msg),
                           &err_msg);
}

static int comment_deleted(const CommentNamed *named, const CliViewCommandsCfg *args)
{
    (void)args;
    if (!named->forge)
    {
        return EMBED_CALL(cli_comments.remove, CliCommentsCfg, .id = named->id);
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return comment_started(
        EMBED_CALL(cli_forge_comments.remove, CliForgeCommentsCfg, .id = named->id, .err_msg = &err_msg), &err_msg);
}

// the notice that no comment has the id `id`. Always 0
static int comment_missing(const char *id)
{
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "review-comments.no-comment",
                                           .out = &line,
                                           .names = (const char *const[]){"id"},
                                           .values = (const char *const[]){id},
                                           .count = 1u});
    notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&line) != 0ULL) ? said : id, .failed = 1});
    return 0;
}

int cli_comment_commands_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CommentNamed *named, const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"comment-changes", comment_changes}, {"comment-copy", comment_copied},
        {"comment-delete", comment_deleted},  {"comment-open", comment_opened},
        {"comment-resolve", comment_resolved},
    };
    for (unsigned int at = 0u; at < sizeof(s_commands) / sizeof(s_commands[0]); at += 1u)
    {
        if (!comment_is(args->name, s_commands[at].name))
        {
            continue;
        }
        CommentNamed named;
        if (args->count == 0u)
        {
            *args->ran_out = EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
        }
        else if (!comment_found(args->words[0], &named))
        {
            *args->ran_out = comment_missing(args->words[0]);
        }
        else
        {
            *args->ran_out = s_commands[at].run(&named, args);
        }
        return 1;
    }
    return 0;
}
