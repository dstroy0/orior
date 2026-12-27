// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_commands.c: the commands of the jobs and of the lines of the run on display, each a row of one table with its
// function. The id names a job, and the row from 0 names a line of a run
#include "job_commands.h"

#include "save_commands.h"
#include "view_opens.h"

#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/develop/runner/job_runs.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/messages/messages.h"

static int job_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the message `id` as the notice of a refusal. Always 0
static int job_refused(const char *id)
{
    notice_post(&(NoticesCfg){.text = command_line_message(id), .failed = 1});
    return 0;
}

static int job_stop(const CliViewCommandsCfg *args)
{
    return EMBED_CALL(job_runs_run.stop, JobRunsRunCfg, .root = args->root);
}

static int job_select_all(const CliViewCommandsCfg *args)
{
    (void)args;
    job_runs_select_all();
    return job_runs_selected() || job_refused("runs.none-shown");
}

// Each line of the run on the clipboard. The call counts the bytes first, and the text is in one cell of the temporary
// tier for this call alone
static int job_copy_all(const CliViewCommandsCfg *args)
{
    (void)args;
    const unsigned int rows = EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u);
    unsigned long long bytes = 0ULL;
    JobRunLine line;
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        if (EMBED_CALL(job_runs_row.line, JobRunsRowCfg, .row_at = row, .line_out = &line))
        {
            bytes += line.length + 1ULL;
        }
    }
    if (bytes == 0ULL)
    {
        return job_refused("runs.nothing-to-copy");
    }
    char *const text = g_platform_guard->temporary_buf_alloc(bytes + 1ULL, g_view_owner);
    if (text == EMBED_NULL)
    {
        return job_refused("runs.nothing-to-copy");
    }
    VerbaLinea lines = {text, bytes + 1ULL, 0ULL};
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        if (EMBED_CALL(job_runs_row.line, JobRunsRowCfg, .row_at = row, .line_out = &line))
        {
            mmgr_line_put_n(&lines, line.text, line.length);
            mmgr_line_ch(&lines, '\n');
        }
    }
    const unsigned long long length = mmgr_line_finish(&lines);
    if (length != 0ULL)
    {
        (void)command_line_clipboard_text_write(&(SizeTextCtx){.size = length, .text = text});
    }
    g_platform_guard->buf_release(text, g_view_owner);
    return (length != 0ULL) || job_refused("runs.nothing-to-copy");
}

// The line of the row named on the clipboard. While Select all holds the lines, each of them goes there
static int job_copy(const CliViewCommandsCfg *args)
{
    if (job_runs_selected())
    {
        return job_copy_all(args);
    }
    if (args->count == 0u)
    {
        return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    }
    const char *stop = EMBED_NULL;
    const unsigned long long row = cellul.to_ulong(&(TransfiguroCfg){.src = args->words[0], .end = &stop});
    JobRunLine line;
    // the number of the row is far inside what an unsigned int counts where the store has such a row
    if ((stop == args->words[0]) || (row > 0xffffffffULL) ||
        !EMBED_CALL(job_runs_row.line, JobRunsRowCfg, .row_at = (unsigned int)row, .line_out = &line))
    {
        return job_refused("runs.not-output-line");
    }
    (void)command_line_clipboard_text_write(&(SizeTextCtx){.size = line.length, .text = line.text});
    return 1;
}

// The job named chosen, and then its path copied, its file opened, its run stopped or a run of it started. Each changed
// file saves before the run
static int job_named(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    }
    const char *const id = args->words[0];
    const int copy_path = job_is(args->name, "job-copy-path");
    char path[PATH_MAX_LEN];
    path[0] = '\0';
    // the job already chosen keeps its form, with the values typed in it
    const int chosen = cellul.eq(&(CatenaFinitaCfg){
        .src = EMBED_CALL(job_runs_run.chosen, JobRunsRunCfg, .root = EMBED_NULL), .other = id, .cap = PATH_MAX_LEN});
    if (!EMBED_CALL(job_runs_row.choose, JobRunsRowCfg, .id = id, .path_out = path,
                    .chosen_stays = copy_path || chosen))
    {
        return job_refused("jobs.unknown-id");
    }
    if (copy_path)
    {
        (void)command_line_clipboard_text_write(&(SizeTextCtx){
            .size = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = EMBED_SIZEOF(path)}), .text = path});
        return 1;
    }
    if (job_is(args->name, "job-edit"))
    {
        (void)cli_view_opens_file(path);
        return 1;
    }
    if (job_is(args->name, "job-stop"))
    {
        return job_stop(args);
    }
    (void)cli_save_commands_all(0);
    return EMBED_CALL(job_runs_run.start, JobRunsRunCfg, .root = args->root);
}

int cli_job_commands_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"job-copy-path", job_named},
        {"job-edit", job_named},
        {"job-start", job_named},
        {"job-stop", job_named},
        {"output-copy", job_copy},
        {"output-copy-all", job_copy_all},
        {"output-select-all", job_select_all},
        {"stop", job_stop},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (job_is(args->name, s_commands[at].name))
        {
            *args->ran_out = s_commands[at].run(args);
            return 1;
        }
    }
    return 0;
}
