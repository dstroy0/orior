// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pane_commands.c: the commands of the Commit pane and of the Search pane. Each is a row of one table, with the tool or
// the choice that it stands for and its function. A notice says what came of a command of git
#include "pane_commands.h"

#include "../code/git.h"
#include "../editor/files.h"

#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"

// the calls of the program that holds the open views
static CliPaneCommandsCfg s_views;

// A command of a pane: its name, the tool or the choice of the pane that runs it, and its function
typedef struct
{
    const char *name;
    unsigned int which;
    int (*run)(const CliViewCommandsCfg *args, unsigned int which);
} PaneCommand;

// `text` as a notice, or the first line of the refusal of git where `text` is NULL. 1 where git did not refuse
static int pane_noticed(const char *text)
{
    if (text != NULL)
    {
        notice_post(&(NoticesCfg){.text = text, .failed = 0});
        return 1;
    }
    char refusal[CLI_CHANGES_REFUSAL_MAX];
    const unsigned long long length = EMBED_CALL(cli_changes.refusal, CliGitChangesCfg, .text_out = refusal);
    const unsigned long long first = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = refusal,
                                                .at = 0ULL, .size = length, .set = "\n");
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    mmgr_line_put_n(&line, refusal, first);
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = 1});
    return 0;
}

// the files taken go into a commit after each open view is on the disk, and Commit and Push pushes it too
static int pane_commit(const CliViewCommandsCfg *args, unsigned int which)
{
    if (s_views.save_all != NULL)
    {
        s_views.save_all(s_views.context);
    }
    const int push = which == CLI_CHANGES_COMMIT_PUSH;
    const int committed = EMBED_CALL(cli_changes.commit, CliGitChangesCfg, .root = args->root, .push = push);
    return pane_noticed(
        committed ? command_line_message(push ? "changes.committed-pushed" : "changes.committed") : NULL);
}

static int pane_refresh(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)which;
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = args->root);
    return 1;
}

// The files taken go back to the last commit on the second run of the command. Each open view of one of them reads
// again from the disk, and the changes read again
static int pane_rollback(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)which;
    const unsigned int taken = EMBED_CALL(cli_changes.taken, CliGitChangesCfg, .at = 0u);
    if (!EMBED_CALL(cli_changes.rollback, CliGitChangesCfg, .root = args->root, .now_ms = args->now_ms))
    {
        if (taken != 0u)
        {
            notice_post(&(NoticesCfg){.text = command_line_message("changes.armed"), .failed = 0});
        }
        return 1;
    }
    const unsigned int count = EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .at = 0u);
    for (unsigned int at = 0u; (s_views.file_reread != NULL) && (at < count); at += 1u)
    {
        CliChangedRow row;
        if (EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = at, .row = &row) &&
            (row.type == CLI_CHANGES_ROW_FILE) && row.taken)
        {
            s_views.file_reread(s_views.context, row.path);
        }
    }
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = args->root);
    if (EMBED_CALL(cli_changes.refusal, CliGitChangesCfg, .text_out = NULL) != 0ULL)
    {
        return pane_noticed(NULL);
    }
    char words[64];
    VerbaLinea line = {words, sizeof(words), 0ULL};
    command_line_message_put(
        &(MessageCfg){.id = (taken == 1u) ? "changes.rolled-file-back-last" : "changes.rolled-files-back-last",
                      .out = &line,
                      .number_names = (const char *const[]){"taken"},
                      .numbers = (const unsigned long long[]){(unsigned long long)taken},
                      .number_count = 1u});
    (void)mmgr_line_finish(&line);
    return pane_noticed(words);
}

static int pane_pull(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)which;
    const int pulled = EMBED_CALL(cli_changes.pull, CliGitChangesCfg, .root = args->root);
    return pane_noticed(pulled ? command_line_message("changes.pulled") : NULL);
}

static int pane_push(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)which;
    const int pushed = EMBED_CALL(cli_changes.push, CliGitChangesCfg, .root = args->root);
    return pane_noticed(pushed ? command_line_message("changes.pushed") : NULL);
}

// the commit takes each file where it leaves some out, else it leaves out each file
static int pane_take_all(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)args;
    (void)which;
    EMBED_CALL(cli_changes.take_all, CliGitChangesCfg,
               .on = EMBED_CALL(cli_changes.taken, CliGitChangesCfg, .at = 0u) <
                     EMBED_CALL(cli_changes.files, CliGitChangesCfg, .at = 0u));
    return 1;
}

// a choice beside the field turns, or the set of files moves on, and the search runs again
static int pane_search(const CliViewCommandsCfg *args, unsigned int which)
{
    EMBED_CALL(cli_search_pane.option, CliSearchPaneCfg, .which = which, .now_ms = args->now_ms);
    return 1;
}

static const PaneCommand s_changes[] = {
    {"commit", CLI_CHANGES_COMMIT, pane_commit},
    {"commit-push", CLI_CHANGES_COMMIT_PUSH, pane_commit},
    {"pull", CLI_CHANGES_PULL, pane_pull},
    {"push", CLI_CHANGES_PUSH, pane_push},
    {"refresh-changes", CLI_CHANGES_READ, pane_refresh},
    {"rollback", CLI_CHANGES_ROLLBACK, pane_rollback},
    {"take-all", CLI_CHANGES_ALL, pane_take_all},
};
static const PaneCommand s_search[] = {
    {"next-scope", CLI_SEARCH_SET, pane_search},
    {"toggle-match-case", CLI_SEARCH_CASE, pane_search},
    {"toggle-match-whole-word", CLI_SEARCH_WORD, pane_search},
    {"toggle-structural-search", CLI_SEARCH_SHAPE, pane_search},
    {"toggle-use-regular-expression", CLI_SEARCH_REGEX, pane_search},
};
#define CHANGES_COMMANDS (sizeof(s_changes) / sizeof(s_changes[0]))
#define SEARCH_COMMANDS (sizeof(s_search) / sizeof(s_search[0]))

// the command of `table`, `count` rows, that `args` names run: 1, or 0 where the table has none of the name
static int pane_ran(const PaneCommand *table, unsigned long long count, const CliViewCommandsCfg *args)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = table[at].name, .cap = LABEL_MAX_LEN}))
        {
            *args->ran_out = table[at].run(args, table[at].which);
            return 1;
        }
    }
    return 0;
}

// the name of the command of `table`, `count` rows, for `which`, empty where the table has none
static const char *pane_named(const PaneCommand *table, unsigned long long count, unsigned int which)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        if (table[at].which == which)
        {
            return table[at].name;
        }
    }
    return "";
}

int cli_pane_commands_command(const CliViewCommandsCfg *args)
{
    // a row of the menus that runs in the console can have the name of a command of a pane
    return !args->console &&
           (pane_ran(s_changes, CHANGES_COMMANDS, args) || pane_ran(s_search, SEARCH_COMMANDS, args));
}

void cli_pane_commands_views(const CliPaneCommandsCfg *args)
{
    s_views = *args;
}

const char *cli_pane_commands_changes(const CliPaneCommandsCfg *args)
{
    return pane_named(s_changes, CHANGES_COMMANDS, args->which);
}

const char *cli_pane_commands_search(const CliPaneCommandsCfg *args)
{
    return pane_named(s_search, SEARCH_COMMANDS, args->which);
}
