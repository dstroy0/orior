// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tool_commands.c: the commands of the containers, of the profiler and of the program itself, each a row of one table
// with its function. The quick open, the Database pane, the export of LaTeX and the tabs of the terminal know their
// own commands. Each of them gets a name that the table does not have
#include "tool_commands.h"

#include "../../../../includes/program/command_line/saved_setting.h"
#include "project_commands.h"
#include "view_layout.h"
#include "view_opens.h"
#include "view_panes.h"

#include "../databases/db_pane.h"
#include "../debug/profile_pane.h"
#include "../deploy/containers_pane.h"
#include "../editor/quick.h"
#include "../machine/settings_sync.h"
#include "../preview/latex_export.h"
#include "../scripts/scripts.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/terminal/terminal_tabs.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/reader_menus.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// what the commands ask of the window
static unsigned int s_wish;

static int tool_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the message `id` as the notice of a refusal. Always 0
static int tool_refused(const char *id)
{
    notice_post(&(NoticesCfg){.text = command_line_message(id), .failed = 1});
    return 0;
}

// the text of `err_msg` as the notice of a refusal. Always 0
static int tool_refused_why(VerbaLinea *err_msg, const char *why)
{
    (void)mmgr_line_finish(err_msg);
    notice_post(&(NoticesCfg){.text = why, .failed = 1});
    return 0;
}

// the question for the words of the command, which keeps the word that it has
static int tool_asked(const CliViewCommandsCfg *args)
{
    return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name,
                      .given = (args->count != 0u) ? args->words[0] : EMBED_NULL);
}

// ---- the containers ----

static int containers_read(const CliViewCommandsCfg *args)
{
    (void)args;
    if (!EMBED_CALL(cli_containers_pane.read, CliContainersPaneCfg, .kind = 0u))
    {
        return tool_refused("containers.refreshing");
    }
    cli_view_panes_footed("containers");
    return 1;
}

static int containers_type(const CliViewCommandsCfg *args)
{
    const int pods = tool_is(args->words[0], "pods");
    if (!pods && !tool_is(args->words[0], "docker"))
    {
        return tool_refused("containers.type-needed");
    }
    EMBED_CALL(cli_containers_pane.kind_set, CliContainersPaneCfg,
               .kind = pods ? CLI_CONTAINERS_PODS : CLI_CONTAINERS_DOCKER);
    cli_view_panes_footed("containers");
    return 1;
}

// The logs, a terminal or a program of the container named, in a tab of the terminal. The act is the word of the
// command after `container-`
static int containers_terminal(const CliViewCommandsCfg *args)
{
    CliContainersLine line;
    if (!EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg,
                    .act = args->name + EMBED_SIZEOF("container-") - 1u, .words = args->words, .count = args->count,
                    .line_out = &line))
    {
        return tool_refused("window-containers.window-cannot-make-command");
    }
    if (!terminal_tabs_run(&(TerminalTabsCfg){.name = line.word[0], .words = line.word + 1, .count = line.count - 1u}))
    {
        return tool_refused("terminal.no-room");
    }
    s_wish |= CLI_TOOL_WISH_TERMINAL;
    return 1;
}

// a folder of a container in a window of its own, as `docker:name:folder`
static int containers_folder(const CliViewCommandsCfg *args)
{
    char far[PATH_MAX_LEN];
    VerbaLinea line = {far, EMBED_SIZEOF(far), 0ULL};
    mmgr_line_put(&line, "docker:");
    mmgr_line_put(&line, args->words[0]);
    mmgr_line_ch(&line, ':');
    mmgr_line_put(&line, args->words[1]);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return tool_refused("containers.folder-too-long");
    }
    return EMBED_CALL(cli_project_commands.remote, CliProjectCfg, .address = far);
}

// a container started, stopped or started again. The act is the word of the command after `container-`
static int containers_act(const CliViewCommandsCfg *args)
{
    if (!EMBED_CALL(cli_containers_pane.act, CliContainersPaneCfg, .act = args->name + EMBED_SIZEOF("container-") - 1u,
                    .name = args->words[0]))
    {
        return tool_refused("containers.busy");
    }
    cli_view_panes_footed("containers");
    return 1;
}

// ---- the profiler ----

// The Python file on display profiled here, or on the machine that the word of profile-remote names. That word is a
// user, a host and a folder
static int profile_started(const CliViewCommandsCfg *args)
{
    char path[PATH_MAX_LEN];
    char language[NAME_MAX_LEN];
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    if ((displayed < 0) || !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}))
    {
        return tool_refused("profile.no-file");
    }
    if (!EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = language) ||
        !tool_is(language, "python"))
    {
        return tool_refused("profile.python-only");
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const char *const remote = tool_is(args->name, "profile-remote") ? args->words[0] : EMBED_NULL;
    const int started = EMBED_CALL(cli_profile_pane.start, CliProfilePaneCfg, .root = args->root, .path = path,
                                   .remote = remote, .err_msg = &err_msg);
    cli_view_panes_footed("profile");
    return started || tool_refused_why(&err_msg, why);
}

static int profile_stopped(const CliViewCommandsCfg *args)
{
    CliProfilePaneStatus status;
    EMBED_CALL(cli_profile_pane.status, CliProfilePaneCfg, .status_out = &status);
    if (!status.running)
    {
        return tool_refused("profile.not-running");
    }
    EMBED_CALL(cli_profile_pane.stop, CliProfilePaneCfg, .root = args->root);
    return 1;
}

// the function that the words name, left for the view to open at its line
static int profile_opened(const CliViewCommandsCfg *args)
{
    CliProfilePaneRow row;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_profile_pane.function, CliProfilePaneCfg, .words = args->words, .count = args->count,
                    .row = &row, .err_msg = &err_msg))
    {
        return tool_refused_why(&err_msg, why);
    }
    if (!row.placed)
    {
        return tool_refused("profile.file-outside");
    }
    return cli_view_opens_place(row.path, &(Position){row.line, 0ULL});
}

// the graph of the profile on one function, one step out, or whole again
static int profile_zoomed(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    int done = 1;
    if (tool_is(args->name, "profile-zoom"))
    {
        done = EMBED_CALL(cli_profile_pane.zoom, CliProfilePaneCfg, .words = args->words, .count = args->count,
                          .err_msg = &err_msg);
    }
    else if (tool_is(args->name, "profile-zoom-out"))
    {
        done = EMBED_CALL(cli_profile_pane.zoom_out, CliProfilePaneCfg, .err_msg = &err_msg);
    }
    else
    {
        EMBED_CALL(cli_profile_pane.whole, CliProfilePaneCfg, .root = args->root);
    }
    if (!done)
    {
        return tool_refused_why(&err_msg, why);
    }
    cli_view_panes_footed("profile");
    return 1;
}

// ---- the program ----

// the place of this machine for the sync of the settings, which an export or an import with no file or folder takes
static int program_sync_place(const CliViewCommandsCfg *args)
{
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = CLI_SYNC_PLACE_KEY, .value = args->words[0]);
    return 1;
}

// The menus of the reader, menus.json, opened in the program that the system has for it. The call makes the file where
// it is not there, with a note on its parts
static int program_menus(const CliViewCommandsCfg *args)
{
    (void)args;
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return (EMBED_CALL(reader_menus.file, ReaderMenusCfg, .path_out = path, .err_msg = &err_msg) &&
            EMBED_CALL(path_err_msg_name_internal.home_reveal, PathErrMsgNameCtx, .path = path, .err_msg = &err_msg)) ||
           tool_refused_why(&err_msg, why);
}

// The bound of the pool, in mebibytes, saved for the next start. A word that is no number inside the bounds is a
// refusal
static int program_budget(const CliViewCommandsCfg *args)
{
    const char *const word = args->words[0];
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long mib =
        text_text_number(&(TextAtSizeCfg){.text = word, .at = 0ULL, .size = size, .end = &end});
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea said = {text, EMBED_SIZEOF(text), 0ULL};
    const int inside =
        (size != 0ULL) && (end == size) && (mib >= POOL_BUDGET_LEAST_MIB) && (mib <= POOL_BUDGET_MOST_MIB);
    if (!inside)
    {
        command_line_message_put(
            &(MessageCfg){.id = "view.memory-budget-bounds",
                          .out = &said,
                          .number_names = (const char *const[]){"u", "u2"},
                          .numbers = (const unsigned long long[]){POOL_BUDGET_LEAST_MIB, POOL_BUDGET_MOST_MIB},
                          .number_count = 2u});
        (void)mmgr_line_finish(&said);
        notice_post(&(NoticesCfg){.text = text, .failed = 1});
        return 0;
    }
    char value[24];
    VerbaLinea number = {value, EMBED_SIZEOF(value), 0ULL};
    mmgr_line_decimal(&number, mib, 1u);
    (void)mmgr_line_finish(&number);
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = POOL_BUDGET_KEY, .value = value);
    command_line_message_put(&(MessageCfg){.id = "view.memory-budget-set",
                                           .out = &said,
                                           .number_names = (const char *const[]){"u"},
                                           .numbers = (const unsigned long long[]){mib},
                                           .number_count = 1u});
    mmgr_line_put(&said, command_line_message("debug-pane-commands.next-start"));
    (void)mmgr_line_finish(&said);
    notice_post(&(NoticesCfg){.text = text});
    return 1;
}

// the plugins that a notice names at most
#define PROGRAM_SLOW_PLUGINS_NAMED 5u

// A notice of the plugins that took the most time. It gives the time, the asks and the longest ask of each
static int program_slow_plugins(const CliViewCommandsCfg *args)
{
    (void)args;
    const unsigned long long bytes = (unsigned long long)CLI_SCRIPTS_TIMED * EMBED_SIZEOF(CliScriptsTimed);
    // Explicit cast reads the temporary cell as the records of time
    CliScriptsTimed *const timed = (CliScriptsTimed *)g_platform_guard->temporary_buf_alloc(bytes, g_view_owner);
    unsigned long long untimed = 0ULL;
    const unsigned int count = (timed != EMBED_NULL) ? EMBED_CALL(cli_scripts.timed, CliScriptsCfg, .timed_out = timed,
                                                                  .untimed_out = &untimed)
                                                     : 0u;
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea said = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&said, command_line_message((count != 0u) ? "view.slow-plugins" : "view.slow-plugins-none"));
    const unsigned int named = (count < PROGRAM_SLOW_PLUGINS_NAMED) ? count : PROGRAM_SLOW_PLUGINS_NAMED;
    for (unsigned int at = 0u; at < named; at += 1u)
    {
        mmgr_line_put(&said, (at != 0u) ? "; " : "");
        command_line_message_put(&(MessageCfg){
            .id = "view.slow-plugin",
            .out = &said,
            .names = (const char *const[]){"id"},
            .values = (const char *const[]){timed[at].id},
            .count = 1u,
            .number_names = (const char *const[]){"spent", "asks", "most"},
            .numbers = (const unsigned long long[]){timed[at].spent_ms, timed[at].asks, timed[at].most_ms},
            .number_count = 3u});
    }
    if (count > named)
    {
        command_line_message_put(
            &(MessageCfg){.id = "view.slow-plugins-more",
                          .out = &said,
                          .number_names = (const char *const[]){"count"},
                          .numbers = (const unsigned long long[]){(unsigned long long)(count - named)},
                          .number_count = 1u});
    }
    if (untimed != 0ULL)
    {
        command_line_message_put(&(MessageCfg){.id = "view.slow-plugins-untimed",
                                               .out = &said,
                                               .number_names = (const char *const[]){"count"},
                                               .numbers = (const unsigned long long[]){untimed},
                                               .number_count = 1u});
    }
    g_platform_guard->buf_release(timed, g_view_owner);
    (void)mmgr_line_finish(&said);
    notice_post(&(NoticesCfg){.text = text});
    return 1;
}

// The language servers that serve no open view stopped, and a notice with how many. The paths of the views are in one
// cell of the temporary tier for this call alone, with the pointers to them after them
static int program_servers(const CliViewCommandsCfg *args)
{
    (void)args;
    const unsigned int count = editor_view_count();
    const unsigned long long rooms = (unsigned long long)count * PATH_MAX_LEN;
    char *const cell = (count != 0u)
                           ? g_platform_guard->temporary_buf_alloc(
                                 rooms + ((unsigned long long)count * EMBED_SIZEOF(const char *)), g_view_owner)
                           : EMBED_NULL;
    // the rooms are a whole number of the alignment of a pointer, and thus the cell past them holds the pointers
    const char **const paths = (cell != EMBED_NULL) ? (const char **)(void *)(cell + rooms) : EMBED_NULL;
    unsigned int given = 0u;
    for (unsigned int at = 0u; (cell != EMBED_NULL) && (at < count); at += 1u)
    {
        char *const path = cell + ((unsigned long long)at * PATH_MAX_LEN);
        if (view_path_at(&(ViewAtCfg){.at = at, .path_out = path}))
        {
            paths[given] = path;
            given += 1u;
        }
    }
    const unsigned int stopped = ((count == 0u) || (cell != EMBED_NULL))
                                     ? servers_stop_idle(&(ServersPathsCfg){.paths = paths, .count = given})
                                     : 0u;
    g_platform_guard->buf_release(cell, g_view_owner);
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "window-commands.language-servers-stopped",
                                           .out = &line,
                                           .number_names = (const char *const[]){"stopped"},
                                           .numbers = (const unsigned long long[]){(unsigned long long)stopped},
                                           .number_count = 1u});
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = 0});
    return 1;
}

// The quick open that the command names, with its word typed after what the box reads. `file` with a path opens that
// file and no box. 1, or 0 where the quick open has no such command
static int quick_opened(const CliViewCommandsCfg *args)
{
    if (tool_is(args->name, "file") && (args->count != 0u))
    {
        return cli_view_opens_file(args->words[0]);
    }
    char key[NAME_MAX_LEN];
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    const int keyed = (displayed >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key});
    const char *const typed = (args->count != 0u) ? args->words[0] : "";
    if (!EMBED_CALL(cli_quick.open, CliQuickCfg, .command = args->name, .root = args->root,
                    .key = keyed ? key : EMBED_NULL, .text = typed,
                    .length = cellul.len(&(CatenaFinitaCfg){.src = typed, .cap = CLI_QUICK_TEXT_MAX}),
                    .now_ms = args->now_ms))
    {
        return 0;
    }
    s_wish |= CLI_TOOL_WISH_QUICK;
    return 1;
}

unsigned int cli_tool_commands_wish_taken(void)
{
    const unsigned int wish = s_wish;
    s_wish = 0u;
    return wish;
}

int cli_tool_commands_command(const CliViewCommandsCfg *args)
{
    // `least` is the count of the words that the command needs
    static const struct
    {
        const char *name;
        unsigned int least;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"container-logs", 1u, containers_terminal},
        {"container-open", 2u, containers_folder},
        {"container-restart", 1u, containers_act},
        {"container-run", 2u, containers_terminal},
        {"container-start", 1u, containers_act},
        {"container-stop", 1u, containers_act},
        {"container-terminal", 1u, containers_terminal},
        {"containers-read", 0u, containers_read},
        {"containers-type", 1u, containers_type},
        {"find-slow-plugin", 0u, program_slow_plugins},
        {"menus-and-toolbar", 0u, program_menus},
        {"profile", 0u, profile_started},
        {"profile-open", 1u, profile_opened},
        {"profile-remote", 1u, profile_started},
        {"profile-whole", 0u, profile_zoomed},
        {"profile-zoom", 1u, profile_zoomed},
        {"profile-zoom-out", 0u, profile_zoomed},
        {"servers-stop-idle", 0u, program_servers},
        {"stop-profile", 0u, profile_stopped},
        {POOL_BUDGET_KEY, 1u, program_budget},
        {CLI_SYNC_PLACE_KEY, 1u, program_sync_place},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (tool_is(args->name, s_commands[at].name))
        {
            *args->ran_out = (args->count < s_commands[at].least) ? tool_asked(args) : s_commands[at].run(args);
            return 1;
        }
    }
    if (EMBED_CALL(cli_latex_export.command, CliLatexExportCfg, .name = args->name, .words = args->words,
                   .count = args->count, .root = args->root, .ran_out = args->ran_out))
    {
        return 1;
    }
    const int terminal =
        !quick_opened(args) && !EMBED_CALL(cli_db_pane_tree.command, CliDbPaneTreeCfg, .name = args->name,
                                           .words = args->words, .count = args->count, .root = args->root);
    if (terminal &&
        !terminal_tabs_command(&(TerminalTabsCfg){.name = args->name, .words = args->words, .count = args->count}))
    {
        return 0;
    }
    s_wish |= terminal ? CLI_TOOL_WISH_TERMINAL : 0u;
    *args->ran_out = 1;
    return 1;
}
