// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compare_commands.c: the commands of the two views that compare texts. The words count the conflicts from 1, as the
// merge view does in its sentence
#include "compare_commands.h"

#include "../code/diff_view.h"
#include "../code/merge_view.h"

#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

static unsigned int s_row;
static int s_laid;
static char s_resolved[PATH_MAX_LEN];
static int s_written;

static int compare_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

static int compare_words_ask(const CliViewCommandsCfg *args)
{
    return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
}

// White space set aside in the changes, or not, with the rows laid again for the file on display. 1, or 0 where the
// option cannot turn
static int compare_space(const CliViewCommandsCfg *args)
{
    int on = 0;
    int enabled = 0;
    EMBED_CALL(cli_diff_view_option_on.option_get, CliDiffViewOptionOnCfg, .option = CLI_DIFF_VIEW_SPACE, .on_out = &on,
               .enabled_out = &enabled);
    if (enabled && EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words,
                              .count = args->count, .on = on) != on)
    {
        s_row = EMBED_CALL(cli_diff_view_option_on.option_toggle, CliDiffViewOptionOnCfg, .option = CLI_DIFF_VIEW_SPACE,
                           .at = s_row);
        s_laid = 1;
    }
    return enabled;
}

// The conflict that the first word names, from 0, into `at_out`. 1, or 0 where the word names no conflict
static int compare_conflict(const CliViewCommandsCfg *args, unsigned int *at_out)
{
    const char *const word = (args->count != 0u) ? args->words[0] : "";
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = word, .at = 0ULL, .size = size, .end = &end);
    if ((size == 0ULL) || (end != size) || (number == 0ULL) ||
        (number > EMBED_CALL(cli_merge.conflicts, CliMergeCfg, .at = 0u)))
    {
        return 0;
    }
    // the conflicts are fewer than an unsigned int counts
    *at_out = (unsigned int)number - 1u;
    return 1;
}

// the text that the reader writes for a conflict done, and the conflict keeps it
static int compare_done(const CliViewCommandsCfg *args)
{
    (void)args;
    EMBED_CALL(cli_merge.done, CliMergeCfg, .at = 0u);
    return 1;
}

// `err_msg` as the notice of a refusal, or the message `id` where it is empty
static void compare_refused(VerbaLinea *err_msg, const char *why, const char *id)
{
    const int known = mmgr_line_finish(err_msg) != 0ULL;
    notice_post(&(NoticesCfg){.text = known ? why : command_line_message(id), .failed = 1});
}

// the result of the merge written to its file. A worker stages the file, and cli_compare_commands_step takes the end
static int compare_resolved(const CliViewCommandsCfg *args)
{
    (void)args;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_merge.resolve, CliMergeCfg, .err_msg = &err_msg))
    {
        compare_refused(&err_msg, why, "merge-view.cannot-resolve");
        return 0;
    }
    return 1;
}

// the file `path` staged as resolved, for the window to read again, and the notice of it
static void compare_staged(const char *path)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_resolved, .src = path, .cap = EMBED_SIZEOF(s_resolved)});
    s_written = 1;
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "merge-view.resolved",
                                           .out = &line,
                                           .names = (const char *const[]){"path"},
                                           .values = (const char *const[]){path},
                                           .count = 1u});
    notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&line) != 0ULL) ? said : path});
}

int cli_compare_commands_step(const char *root)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    char path[PATH_MAX_LEN] = "";
    unsigned int which = 0u;
    int done = 0;
    if (!EMBED_CALL(cli_merge.ended, CliMergeCfg, .root = root, .path_out = path, .err_msg = &err_msg,
                    .ended_out = &which, .done_out = &done))
    {
        return 0;
    }
    const int find = which == CLI_MERGE_ENDED_FIND;
    if (!done)
    {
        compare_refused(&err_msg, why, find ? "merge-view.no-file-in-conflict" : "merge-view.cannot-resolve");
    }
    else if (find)
    {
        cli_view_commands_over_set(CLI_VIEW_OVER_CONFLICTS);
    }
    else
    {
        compare_staged(path);
    }
    return 1;
}

int cli_compare_commands_command(const CliViewCommandsCfg *args)
{
    // `choice` settles the conflict that the word names. CLI_MERGE_OPEN is for a command that has a call of its own
    static const struct
    {
        const char *name;
        unsigned int choice;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"conflict-both", CLI_MERGE_BOTH, EMBED_NULL},     {"conflict-done", CLI_MERGE_OPEN, compare_done},
        {"conflict-edit", CLI_MERGE_WRITTEN, EMBED_NULL},  {"conflict-resolve", CLI_MERGE_OPEN, compare_resolved},
        {"conflict-theirs", CLI_MERGE_THEIRS, EMBED_NULL}, {"conflict-yours", CLI_MERGE_YOURS, EMBED_NULL},
        {"diff-space", CLI_MERGE_OPEN, compare_space},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (!compare_is(args->name, s_commands[at].name))
        {
            continue;
        }
        unsigned int conflict = 0u;
        if (s_commands[at].run != EMBED_NULL)
        {
            *args->ran_out = s_commands[at].run(args);
        }
        else if (!compare_conflict(args, &conflict))
        {
            *args->ran_out = compare_words_ask(args);
        }
        else
        {
            EMBED_CALL(cli_merge.take, CliMergeCfg, .at = conflict, .choice = s_commands[at].choice);
            *args->ran_out = 1;
        }
        return 1;
    }
    return 0;
}

void cli_compare_commands_row(unsigned int row)
{
    s_row = row;
}

int cli_compare_commands_row_taken(unsigned int *row_out)
{
    const int laid = s_laid;
    s_laid = 0;
    *row_out = laid ? s_row : *row_out;
    return laid;
}

int cli_compare_commands_laid(void)
{
    return s_laid;
}

int cli_compare_commands_resolved_taken(char *path_out)
{
    const int written = s_written;
    s_written = 0;
    if (written)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = path_out, .src = s_resolved, .cap = PATH_MAX_LEN});
    }
    return written;
}
