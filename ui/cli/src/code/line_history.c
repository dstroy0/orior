// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// line_history.c: the history of the file on display, read by git from the text as the editor holds it
#include "line_history.h"

#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/platform/platform.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/messages/messages.h"

// The history, EMBED_NULL while Git Blame is off. Its cell is of the persistent tier, because it lives across frames
// while Git Blame is on, and no caller holds it. `key` is the view that the history is for, empty where the next step
// reads it again. `read` is 1 where git read it
static struct
{
    CliLineHistory *cell;
    char key[NAME_MAX_LEN];
    int read;
} s_history;

int cli_line_history_set(int on)
{
    s_history.key[0] = '\0';
    s_history.read = 0;
    if (!on)
    {
        if (s_history.cell != EMBED_NULL)
        {
            EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &s_history.cell->text);
            g_platform_guard->buf_release(s_history.cell, g_view_owner);
        }
        s_history.cell = EMBED_NULL;
        return 1;
    }
    if (s_history.cell == EMBED_NULL)
    {
        // The cell lasts until the reader turns the history off: the persistent tier
        s_history.cell = g_platform_guard->persistent_buf_alloc(EMBED_SIZEOF(*s_history.cell), g_view_owner);
        if (s_history.cell == EMBED_NULL)
        {
            return 0;
        }
        s_history.cell->text = (CliGitText){0};
    }
    return 1;
}

int cli_line_history_on(void)
{
    return s_history.cell != EMBED_NULL;
}

// The whole text of the view, as the editor holds it, read by git into the history. `context` is the path of the file.
// A file that git cannot read has no history, and a notice tells why
static void history_text(const EachTextLengthCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    s_history.read = EMBED_CALL(cli_git_length.line_history, CliGitLengthCfg, .root = command_line_root(),
                                .file = args->context, .text_text = args->text, .length = args->length,
                                .found_line_history_pointer = s_history.cell, .err_msg = &err_msg);
    if (!s_history.read && (mmgr_line_finish(&err_msg) != 0ULL))
    {
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
    }
}

int cli_line_history_step(void)
{
    if (s_history.cell == EMBED_NULL)
    {
        return 0;
    }
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    if ((displayed < 0) || !editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}))
    {
        const int read = s_history.read;
        s_history.key[0] = '\0';
        s_history.read = 0;
        return read;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = s_history.key, .cap = NAME_MAX_LEN}))
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_history.key, .src = key, .cap = EMBED_SIZEOF(s_history.key)});
    s_history.read = 0;
    if (view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}))
    {
        EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &s_history.cell->text);
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = history_text, .context = path);
    }
    return 1;
}

void cli_line_history_stale(void)
{
    s_history.key[0] = '\0';
}

const CliLineHistory *cli_line_history(void)
{
    return s_history.read ? s_history.cell : EMBED_NULL;
}
