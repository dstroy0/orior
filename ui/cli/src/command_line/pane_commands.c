// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pane_commands.c: the commands of the Commit, Search, Git, Problems, Plugins and Testing panes, and the update of the
// snapshots of a build. Each is a row of one table, with the tool or the choice that it stands for and its function. A
// notice says what came of a command of git
#include "pane_commands.h"

#include "../print/print_form.h"
#include "comment_commands.h"
#include "compare_commands.h"
#include "cursor_commands.h"
#include "debug_commands.h"
#include "door_commands.h"
#include "file_commands.h"
#include "history_commands.h"
#include "job_commands.h"
#include "line_commands.h"
#include "macro_commands.h"
#include "notebook_commands.h"
#include "place_commands.h"
#include "project_commands.h"
#include "save_commands.h"
#include "split_commands.h"
#include "symbol_commands.h"
#include "tab_commands.h"
#include "theme_commands.h"
#include "tool_commands.h"
#include "view_panes.h"

#include "../builds/builds.h"
#include "../code/git.h"
#include "../editor/files.h"
#include "../scripts/scripts.h"
#include "../tests/testing.h"

#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/messages/messages.h"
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

// `text` as a notice, or the first line of the refusal of git where `text` is EMBED_NULL. 1 where git did not refuse
static int pane_noticed(const char *text)
{
    if (text != EMBED_NULL)
    {
        notice_post(&(NoticesCfg){.text = text, .failed = 0});
        return 1;
    }
    char refusal[CLI_CHANGES_REFUSAL_MAX];
    const unsigned long long length = EMBED_CALL(cli_changes.refusal, CliGitChangesCfg, .text_out = refusal);
    const unsigned long long first = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = refusal,
                                                .at = 0ULL, .size = length, .set = "\n");
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
    mmgr_line_put_n(&line, refusal, first);
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = 1});
    return 0;
}

// The act `which` of the changes begun, whose end cli_pane_commands_step tells. The first press of a roll back asks for
// the second one. 1, or 0 with a notice of why nothing begins
static int pane_act(const CliViewCommandsCfg *args, unsigned int which)
{
    if ((which == CLI_CHANGES_ROLLBACK) && (EMBED_CALL(cli_changes.taken, CliGitChangesCfg, .at = 0u) == 0u))
    {
        // with no file taken there is nothing to roll back
        return 1;
    }
    const int answer =
        EMBED_CALL(cli_changes.act, CliGitChangesCfg, .root = args->root, .which = which, .now_ms = args->now_ms);
    if (answer == CLI_CHANGES_ACT_ARMED)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("changes.armed"), .failed = 0});
    }
    return (answer != CLI_CHANGES_ACT_REFUSED) || pane_noticed(EMBED_NULL);
}

// the files taken go into a commit after each open view is on the disk, and Commit and Push pushes it too
static int pane_commit(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)cli_save_commands_all(0);
    return pane_act(args, which);
}

static int pane_refresh(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)which;
    EMBED_CALL(cli_changes.ask, CliGitChangesCfg, .root = args->root);
    return 1;
}

// Git rolled files back. Each open view of one of them reads again from the disk, and the notice counts them
static int pane_rolled(void)
{
    char path[PATH_MAX_LEN];
    unsigned int count = 0u;
    while (EMBED_CALL(cli_changes.acted_file, CliGitChangesCfg, .at = count, .text_out = path))
    {
        if (s_views.file_reread != EMBED_NULL)
        {
            s_views.file_reread(s_views.context, path);
        }
        count += 1u;
    }
    if (EMBED_CALL(cli_changes.refusal, CliGitChangesCfg, .text_out = EMBED_NULL) != 0ULL)
    {
        return pane_noticed(EMBED_NULL);
    }
    char words[64];
    VerbaLinea line = {words, EMBED_SIZEOF(words), 0ULL};
    command_line_message_put(
        &(MessageCfg){.id = (count == 1u) ? "changes.rolled-file-back-last" : "changes.rolled-files-back-last",
                      .out = &line,
                      .number_names = (const char *const[]){"taken"},
                      .numbers = (const unsigned long long[]){(unsigned long long)count},
                      .number_count = 1u});
    (void)mmgr_line_finish(&line);
    return pane_noticed(words);
}

int cli_pane_commands_step(void)
{
    // the notice of each act that git did, in the order of the acts below
    static const unsigned int s_acts[4] = {CLI_CHANGES_COMMIT, CLI_CHANGES_COMMIT_PUSH, CLI_CHANGES_PULL,
                                           CLI_CHANGES_PUSH};
    static const char *const s_ids[4] = {"changes.committed", "changes.committed-pushed", "changes.pulled",
                                         "changes.pushed"};
    unsigned int which = 0u;
    const int acted = EMBED_CALL(cli_changes.acted, CliGitChangesCfg, .which_out = &which);
    if (acted == CLI_CHANGES_ACTED_NONE)
    {
        return 0;
    }
    if (which == CLI_CHANGES_ROLLBACK)
    {
        (void)pane_rolled();
        return 1;
    }
    unsigned int at = 0u;
    while ((at < 3u) && (s_acts[at] != which))
    {
        at += 1u;
    }
    (void)pane_noticed((acted == CLI_CHANGES_ACTED_DONE) ? command_line_message(s_ids[at]) : EMBED_NULL);
    return 1;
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

// the choice of the Git pane moves on to the next repository of the tree
static int pane_repository(const CliViewCommandsCfg *args, unsigned int which)
{
    EMBED_CALL(cli_git_log.option, CliGitLogCfg, .which = which, .root = args->root, .now_ms = args->now_ms);
    return 1;
}

// the check of the tree starts, or the check that runs stops
static int pane_check(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)which;
    servers_problems_check(&(ServersProblemsCfg){.root = args->root});
    return 1;
}

// A panel of a plugin comes on display, or the plugin takes the press of a tab or of an action. The word of the command
// is the number of the panel, the tab or the action from 0. The answer is 0 where the plugins have none of that number
static int pane_panels(const CliViewCommandsCfg *args, unsigned int which)
{
    if (args->count == 0u)
    {
        return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    }
    const char *const word = args->words[0];
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = word, .at = 0ULL, .size = size, .end = &end);
    const unsigned int count = (which == CLI_PANE_PANELS_VIEW) ? cli_scripts_panels_count() : CLI_SCRIPTS_PANEL_PARTS;
    if ((size == 0ULL) || (end != size) || (number >= (unsigned long long)count))
    {
        return 0;
    }
    // the number is less than `count`, which an unsigned int holds
    const unsigned int place = (unsigned int)number;
    if (which == CLI_PANE_PANELS_VIEW)
    {
        EMBED_CALL(cli_scripts_panels.choose, CliScriptsPanelsCfg, .at = place);
        return 1;
    }
    return EMBED_CALL(cli_scripts_panels.press, CliScriptsPanelsCfg, .at = place,
                      .source = (which == CLI_PANE_PANELS_TAB) ? CLI_SCRIPTS_PRESS_TAB : CLI_SCRIPTS_PRESS_ACTION);
}

// The tests of the tree run after each open view is on the disk. The run takes all of them, all with coverage, or those
// whose last outcome failed. With no failed test there is nothing to run, and that is no refusal
static int pane_tests(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)cli_save_commands_all(0);
    const int failed = which == CLI_TESTS_RUN_FAILED;
    return EMBED_CALL(cli_tests_pane.run, CliTestsPaneCfg, .root = args->root, .failed = failed,
                      .cover = which == CLI_TESTS_COVER) ||
           failed;
}

static int pane_tests_stop(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)args;
    (void)which;
    EMBED_CALL(cli_tests_pane.stop, CliTestsPaneCfg, .at = 0u);
    return 1;
}

// the spread of a run over the cores, on or off by the word of the command, else the other state
static int pane_tests_parallel(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)which;
    EMBED_CALL(cli_tests_pane.parallel_set, CliTestsPaneCfg,
               .on = EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words,
                                .count = args->count,
                                .on = EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .at = 0u)));
    return 1;
}

// The update of each snapshot dependency starts on a job of this program, and the notice of the job says how it ended
static int pane_snapshots(const CliViewCommandsCfg *args, unsigned int which)
{
    (void)which;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (EMBED_CALL(cli_builds_path_root.build_snapshots_update, CliBuildsPathRootCfg, .root = args->root,
                   .err_msg = &err_msg))
    {
        return 1;
    }
    (void)mmgr_line_finish(&err_msg);
    notice_post(&(NoticesCfg){.text = why, .failed = 1});
    return 0;
}

static const PaneCommand s_changes[] = {
    {"commit", CLI_CHANGES_COMMIT, pane_commit},
    {"commit-push", CLI_CHANGES_COMMIT_PUSH, pane_commit},
    {"pull", CLI_CHANGES_PULL, pane_act},
    {"push", CLI_CHANGES_PUSH, pane_act},
    {"refresh-changes", CLI_CHANGES_READ, pane_refresh},
    {"rollback", CLI_CHANGES_ROLLBACK, pane_act},
    {"take-all", CLI_CHANGES_ALL, pane_take_all},
};
static const PaneCommand s_search[] = {
    {"next-scope", CLI_SEARCH_SET, pane_search},
    {"toggle-match-case", CLI_SEARCH_CASE, pane_search},
    {"toggle-match-whole-word", CLI_SEARCH_WORD, pane_search},
    {"toggle-structural-search", CLI_SEARCH_SHAPE, pane_search},
    {"toggle-use-regular-expression", CLI_SEARCH_REGEX, pane_search},
};
static const PaneCommand s_git[] = {
    {"repository-picker", CLI_GIT_LOG_REPO, pane_repository},
};
static const PaneCommand s_problems[] = {
    {"check-project", 0u, pane_check},
};
static const PaneCommand s_panels[] = {
    {"execute-action", CLI_PANE_PANELS_ACTION, pane_panels},
    {"open-view", CLI_PANE_PANELS_VIEW, pane_panels},
    {"switch-to-tab", CLI_PANE_PANELS_TAB, pane_panels},
};
static const PaneCommand s_tests[] = {
    {"cancel-test-run", CLI_TESTS_STOP, pane_tests_stop},
    {"cover-tests", CLI_TESTS_COVER, pane_tests},
    {"parallel-tests", CLI_TESTS_PARALLEL, pane_tests_parallel},
    {"rerun-failed-tests", CLI_TESTS_RUN_FAILED, pane_tests},
    {"run-tests", CLI_TESTS_RUN, pane_tests},
};
static const PaneCommand s_builds[] = {
    {"update-snapshots", 0u, pane_snapshots},
};
#define CHANGES_COMMANDS (EMBED_SIZEOF(s_changes) / EMBED_SIZEOF(s_changes[0]))
#define SEARCH_COMMANDS (EMBED_SIZEOF(s_search) / EMBED_SIZEOF(s_search[0]))
#define GIT_COMMANDS (EMBED_SIZEOF(s_git) / EMBED_SIZEOF(s_git[0]))
#define PROBLEMS_COMMANDS (EMBED_SIZEOF(s_problems) / EMBED_SIZEOF(s_problems[0]))
#define PANELS_COMMANDS (EMBED_SIZEOF(s_panels) / EMBED_SIZEOF(s_panels[0]))
#define TESTS_COMMANDS (EMBED_SIZEOF(s_tests) / EMBED_SIZEOF(s_tests[0]))
#define BUILDS_COMMANDS (EMBED_SIZEOF(s_builds) / EMBED_SIZEOF(s_builds[0]))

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
           (pane_ran(s_changes, CHANGES_COMMANDS, args) || pane_ran(s_search, SEARCH_COMMANDS, args) ||
            pane_ran(s_git, GIT_COMMANDS, args) || pane_ran(s_problems, PROBLEMS_COMMANDS, args) ||
            pane_ran(s_panels, PANELS_COMMANDS, args) || pane_ran(s_tests, TESTS_COMMANDS, args) ||
            pane_ran(s_builds, BUILDS_COMMANDS, args) || cli_view_panes_command(args) ||
            cli_file_commands_command(args) || cli_project_commands_command(args) || cli_tab_commands_command(args) ||
            cli_line_commands_command(args) || cli_job_commands_command(args) || cli_save_commands_command(args) ||
            cli_tool_commands_command(args) || cli_comment_commands_command(args) || cli_theme_commands_command(args) ||
            cli_place_commands_command(args) || cli_print_form_command(args) || cli_debug_commands_command(args) ||
            cli_notebook_commands_command(args) || cli_symbol_commands_command(args) ||
            cli_history_commands_command(args) || cli_macro_commands_command(args) ||
            cli_split_commands_command(args) || cli_cursor_commands_command(args) || cli_door_commands_command(args) ||
            cli_compare_commands_command(args));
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

const char *cli_pane_commands_git(const CliPaneCommandsCfg *args)
{
    return pane_named(s_git, GIT_COMMANDS, args->which);
}

const char *cli_pane_commands_panels(const CliPaneCommandsCfg *args)
{
    return pane_named(s_panels, PANELS_COMMANDS, args->which);
}

const char *cli_pane_commands_tests(const CliPaneCommandsCfg *args)
{
    return pane_named(s_tests, TESTS_COMMANDS, args->which);
}
