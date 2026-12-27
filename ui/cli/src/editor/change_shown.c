// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// change_shown.c: the place of the change on display. Each read of the change itself is one pass of the store's diff
#include "change_shown.h"

#include "view_edits.h"

#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/messages/messages.h"

static CliChangeShown s_shown = {{0}, CLI_CHANGE_NONE, 0ULL};

// what the revert of a change needs: the view that takes the edit, where why goes, and whether the view took it
typedef struct
{
    const char *key;
    VerbaLinea *err_msg;
    int applied;
} ShownRevert;

static void shown_set(const char *key, unsigned int at)
{
    VerbaLinea line = {s_shown.key, EMBED_SIZEOF(s_shown.key), 0ULL};
    mmgr_line_put(&line, key);
    s_shown.at = (mmgr_line_finish(&line) != 0ULL) ? at : CLI_CHANGE_NONE;
    s_shown.shown_ms = clock_milliseconds();
}

const CliChangeShown *cli_change_shown(void)
{
    return &s_shown;
}

void cli_change_shown_close(void)
{
    s_shown.at = CLI_CHANGE_NONE;
}

int cli_change_shown_read(CliChange *change, unsigned int *count)
{
    if (s_shown.at == CLI_CHANGE_NONE)
    {
        return 0;
    }
    if (!EMBED_CALL(cli_document_change.find, CliChangeCfg, .key = s_shown.key, .at = s_shown.at, .change_out = change,
                    .count_out = count))
    {
        cli_change_shown_close();
        return 0;
    }
    return 1;
}

int cli_change_shown_at(const char *key, unsigned long long line)
{
    unsigned int at = CLI_CHANGE_NONE;
    if ((key == EMBED_NULL) || !EMBED_CALL(cli_document_change.find, CliChangeCfg, .key = key, .at = CLI_CHANGE_NONE,
                                           .line = line, .at_out = &at))
    {
        return 0;
    }
    shown_set(key, at);
    return 1;
}

int cli_change_shown_step(const char *key, unsigned long long line, int by, unsigned long long *line_out)
{
    if (key == EMBED_NULL)
    {
        return 0;
    }
    const int same = (s_shown.at != CLI_CHANGE_NONE) &&
                     cellul.eq(&(CatenaFinitaCfg){.src = s_shown.key, .other = key, .cap = NAME_MAX_LEN});
    CliChange change;
    unsigned int at = CLI_CHANGE_NONE;
    if (!EMBED_CALL(cli_document_change.step, CliChangeCfg, .key = key, .at = same ? s_shown.at : CLI_CHANGE_NONE,
                    .line = line, .by = by, .change_out = &change, .at_out = &at))
    {
        return 0;
    }
    shown_set(key, at);
    *line_out = EMBED_CALL(cli_document_change.marked_from, CliChangeCfg, .change = &change);
    return 1;
}

// The text of the revert read into a cell of this call, and the edit put into the view as one step. The cell goes back
// before the call returns
static void shown_reverted(const CliChangeRevertCfg *each)
{
    ShownRevert *const revert = each->context;
    char *const text = g_platform_guard->temporary_buf_alloc(each->length + 1ULL, g_view_owner);
    if (text == EMBED_NULL)
    {
        mmgr_line_put(revert->err_msg, command_line_message("change-peek.revert-s-text-could"));
        return;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = each->cell, .offset = 0ULL, .dst = text, .bytes = each->length + 1ULL});
    const Edit edit = {each->from, each->to, text, each->length};
    revert->applied = EMBED_CALL(cli_view_edits.apply, CliViewEditsCfg, .key = revert->key, .edit = &edit, .count = 1u,
                                 .err_msg = revert->err_msg);
    g_platform_guard->buf_release(text, g_view_owner);
}

int cli_change_shown_revert(const char *key, VerbaLinea *err_msg)
{
    CliChange change;
    unsigned int count = 0u;
    if (!cli_change_shown_read(&change, &count))
    {
        mmgr_line_put(err_msg, command_line_message("change-peek.no-change-displayed"));
        return 0;
    }
    ShownRevert revert = {key, err_msg, 0};
    (void)EMBED_CALL(cli_document_change.revert, CliChangeCfg, .key = s_shown.key, .change = &change,
                     .each = shown_reverted, .context = &revert, .err_msg = err_msg);
    cli_change_shown_close();
    return revert.applied;
}
