// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_clone.c: `imp file clone`, a repository cloned into a new folder, git's progress written over one
// line as git writes it
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/git.h"

// the bytes of the line written to the terminal, a cell of each run
#define CLI_CLONE_LINE (1u << 16u)

// What git's progress wrote on the terminal's line: the characters of the line displayed last, and whether git wrote.
// Also the run's cell of CLI_CLONE_LINE bytes that each line goes into
typedef struct
{
    unsigned long long displayed;
    int wrote;
    char *line;
} CliCloneDisplayed;

// a line of git's progress written over the one before it, ended where git ended it
static void files_clone_line(const EachLineEndedCfg *args)
{
    CliCloneDisplayed *const displayed = args->context;
    displayed->wrote = 1;
    const unsigned long long width =
        EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = args->line,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->line, .cap = POOL_BYTES}));
    VerbaLinea over = {displayed->line, CLI_CLONE_LINE, 0ULL};
    mmgr_line_ch(&over, '\r');
    mmgr_line_put(&over, args->line);
    for (unsigned long long at = width; at < displayed->displayed; at += 1ULL)
    {
        mmgr_line_ch(&over, ' ');
    }
    if (args->ended)
    {
        mmgr_line_ch(&over, '\n');
    }
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = displayed->line,
               .length = mmgr_line_ok(&over) ? over.at : 0ULL);
    displayed->displayed = args->ended ? 0ULL : width;
}

int command_line_clone_words(const CommandLineWordsCountCtx *args)
{
    const char *const url = (args->count > 0u) ? args->words[0] : CLI_GIT_ORIOR;
    char parent[PATH_MAX_LEN] = "";
    if (args->count > 1u)
    {
        VerbaLinea supplied = {parent, EMBED_SIZEOF(parent), 0ULL};
        mmgr_line_put(&supplied, args->words[1]);
        (void)mmgr_line_finish(&supplied);
    }
    else
    {
        (void)EMBED_CALL(path_capacity_internal.folder_current, PathCapacityCtx, .path_out = parent,
                         .capacity_bytes = EMBED_SIZEOF(parent));
    }
    char target[PATH_MAX_LEN];
    char err_buf[4096];
    VerbaLinea err_msg = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
    if (!EMBED_CALL(cli_git_err_msg_folder.clone_folder, CliGitErrMsgFolderCfg, .url = url, .parent = parent,
                    .folder = target, .err_msg = &err_msg))
    {
        EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = err_buf,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return WRONG;
    }
    CliCloneDisplayed displayed = {0ULL, 0,
                                   g_platform_guard->temporary_buf_alloc(CLI_CLONE_LINE, g_command_line_owner)};
    if (displayed.line == EMBED_NULL)
    {
        return NO_CODE;
    }
    if (!EMBED_CALL(cli_git_err_msg.clone, CliGitErrMsgCfg, .url = url, .target = target,
                    .progress_line = files_clone_line, .context = &displayed, .err_msg = &err_msg))
    {
        g_platform_guard->buf_release(displayed.line, g_command_line_owner);
        // where git wrote why, it is on the screen already
        if (!displayed.wrote)
        {
            EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = err_buf,
                       .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        }
        return NO_CODE;
    }
    VerbaLinea line = {displayed.line, CLI_CLONE_LINE, 0ULL};
    command_line_message_put(&(MessageCfg){.id = "command-line-clone.cloned-into",
                                           .out = &line,
                                           .names = (const char *const[]){"target"},
                                           .values = (const char *const[]){target},
                                           .count = 1u});
    EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = displayed.line,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    line.at = 0ULL;
    command_line_message_put(&(MessageCfg){.id = "command-line-clone.open-hint",
                                           .out = &line,
                                           .names = (const char *const[]){"folder"},
                                           .values = (const char *const[]){target},
                                           .count = 1u});
    EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = displayed.line,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    g_platform_guard->buf_release(displayed.line, g_command_line_owner);
    return 0;
}
