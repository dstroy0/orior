// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_comments.c: the commands of the Review popup, each on a review comment by its id. Open opens the comment's
// file at the line where it sits. Show Changes shows the file's changes. Resolve resolves the comment or opens it
// again, Delete deletes it, and Copy Comment puts its body on the clipboard. An id of `P` and a number names a comment
// of the pull request (forge_comments.h). The step takes the pull request's list as its job ends
#include "../../cli/src/code/forge_comments.h"
#include "window_internal.h"

// the commands of the Review popup, in the order of their acts
static const char *const s_comment_commands[5] = {"comment-open", "comment-changes", "comment-resolve",
                                                  "comment-delete", "comment-copy"};

int window_comments_is(const GuiWindowCtx *args)
{
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_comment_commands,
                      .count = sizeof(s_comment_commands) / sizeof(s_comment_commands[0]));
}

// The command `name` on the comment of the pull request whose id is the first of `words`. A resolve and a delete run
// in a job of the forge's list, and the list comes again as the job ends. A failure goes to a notice
EMBED_INLINE int window_comments_forge_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const id = args->words[0];
    static CliForgeComment s_comment;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_forge_comments.find, CliForgeCommentsCfg, .id = id, .comment_out = &s_comment))
    {
        cli_message_put(&(CliMessageCfg){.id = "review-comments.no-comment",
                                         .out = &err_msg,
                                         .names = (const char *const[]){"id"},
                                         .values = (const char *const[]){id},
                                         .count = 1u});
        cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : id, .failed = 1});
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-open"))
    {
        const CliPosition place = {(s_comment.line != 0ULL) ? s_comment.line - 1ULL : 0ULL, 0ULL};
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = s_comment.path, .place = &place);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-changes"))
    {
        const char *const words[1] = {s_comment.path};
        return EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = "show-changes", .words = words,
                          .count = 1u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-copy"))
    {
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = s_comment.text);
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("review-comments.copied")});
        return 1;
    }
    int started = 0;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-resolve"))
    {
        // `done` resolves its thread and `open` opens it again, and no word turns it over
        const char *const word = (args->count > 1u) ? args->words[1] : "";
        const int done = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "done");
        const int open = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "open");
        started = EMBED_CALL(cli_forge_comments.resolve, CliForgeCommentsCfg, .id = id,
                             .done = done || (!open && !s_comment.done), .err_msg = &err_msg);
    }
    else
    {
        started = EMBED_CALL(cli_forge_comments.remove, CliForgeCommentsCfg, .id = id, .err_msg = &err_msg);
    }
    if (!started && (mmgr_line_finish(&err_msg) != 0ULL))
    {
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
    }
    return started;
}

void window_comments_step(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    unsigned long long length = 0ULL;
    if (!EMBED_CALL(cli_forge_comments.step, CliForgeCommentsCfg, .why_out = why, .length_out = &length))
    {
        return;
    }
    if (length != 0ULL)
    {
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
    }
    args->window->pending = 1;
}

int window_comments_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (args->count == 0u)
    {
        // the comment's id comes first, and a person gives it where the call has none
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = args->name);
    }
    const char *const id = args->words[0];
    if (id[0] == 'P')
    {
        return EMBED_CALL(window_comments_forge_run, GuiWindowCtx, .window = window, .name = args->name,
                          .words = args->words, .count = args->count);
    }
    const unsigned int at = EMBED_CALL(cli_comments.find, CliCommentsCfg, .id = id);
    CliComment comment;
    if ((at == CLI_COMMENTS_NONE) || !EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = at, .comment_out = &comment))
    {
        char said[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea line = {said, sizeof(said), 0ULL};
        cli_message_put(&(CliMessageCfg){.id = "review-comments.no-comment",
                                         .out = &line,
                                         .names = (const char *const[]){"id"},
                                         .values = (const char *const[]){id},
                                         .count = 1u});
        cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&line) != 0ULL) ? said : id, .failed = 1});
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-open"))
    {
        unsigned int line = comment.line;
        (void)EMBED_CALL(cli_comments.anchored, CliCommentsCfg, .root = cli_command_line_root(), .at = at,
                         .line_out = &line);
        const CliPosition place = {line, 0ULL};
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = comment.path, .place = &place);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-changes"))
    {
        const char *const words[1] = {comment.path};
        return EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = "show-changes", .words = words,
                          .count = 1u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-resolve"))
    {
        // `done` resolves it and `open` opens it again, and no word turns it over
        const char *const word = (args->count > 1u) ? args->words[1] : "";
        const int done = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "done");
        const int open = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "open");
        return EMBED_CALL(cli_comments.resolve, CliCommentsCfg, .id = id,
                          .done = done || (!open && !comment.done));
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-delete"))
    {
        return EMBED_CALL(cli_comments.remove, CliCommentsCfg, .id = id);
    }
    EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = comment.body);
    cli_notice_post(&(CliNoticesCfg){.text = cli_message("review-comments.copied")});
    return 1;
}
