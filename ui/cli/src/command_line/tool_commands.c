// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tool_commands.c: the commands of the containers, of the profiler and of the program itself, each a row of one table
// with its function. The quick open, the Database pane, the export of LaTeX and the tabs of the terminal know their
// own commands. Each of them gets a name that the table does not have
#include "tool_commands.h"

#include "project_commands.h"
#include "view_layout.h"
#include "view_opens.h"
#include "view_panes.h"
#include "view_settings.h"

#include "../databases/db_pane.h"
#include "../debug/profile_pane.h"
#include "../deploy/containers_pane.h"
#include "../editor/quick.h"
#include "../machine/settings_sync.h"
#include "../preview/latex_export.h"

#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/command_line/reader_menus.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/plugins/plugins.h"
#include "../../../../includes/servers/servers.h"
#include "../../../../includes/system_calls/system_calls.h"
#include "../../../../includes/terminal/terminal_tabs.h"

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
                      .given = (args->count != 0u) ? args->words[0] : NULL);
}

// the pane of the tool `name` shown at the foot where it is not there
static void tool_shown(const char *name)
{
    unsigned int at = 0u;
    while ((at < g_tools_count) && !tool_is(g_tools[at].name, name))
    {
        at += 1u;
    }
    // the tools are fewer than an int counts
    if ((at < g_tools_count) && (cli_view_panes()->sides.foot != (int)at))
    {
        EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = at);
    }
}

// ---- the containers ----

static int containers_read(const CliViewCommandsCfg *args)
{
    (void)args;
    if (!EMBED_CALL(cli_containers_pane.read, CliContainersPaneCfg, .kind = 0u))
    {
        return tool_refused("containers.refreshing");
    }
    tool_shown("containers");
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
    tool_shown("containers");
    return 1;
}

// The logs, a terminal or a program of the container named, in a tab of the terminal. The act is the word of the
// command after `container-`
static int containers_terminal(const CliViewCommandsCfg *args)
{
    CliContainersLine line;
    if (!EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = args->name + sizeof("container-") - 1u,
                    .words = args->words, .count = args->count, .line_out = &line))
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
    VerbaLinea line = {far, sizeof(far), 0ULL};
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
    if (!EMBED_CALL(cli_containers_pane.act, CliContainersPaneCfg, .act = args->name + sizeof("container-") - 1u,
                    .name = args->words[0]))
    {
        return tool_refused("containers.busy");
    }
    tool_shown("containers");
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
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const char *const remote = tool_is(args->name, "profile-remote") ? args->words[0] : NULL;
    const int started = EMBED_CALL(cli_profile_pane.start, CliProfilePaneCfg, .root = args->root, .path = path,
                                   .remote = remote, .err_msg = &err_msg);
    tool_shown("profile");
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
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_profile_pane.function, CliProfilePaneCfg, .words = args->words, .count = args->count,
                    .row = &row, .err_msg = &err_msg))
    {
        return tool_refused_why(&err_msg, why);
    }
    if (!row.placed)
    {
        return tool_refused("profile.file-outside");
    }
    // the open of a file reads a colon and the line from 1 as its place
    char place[PATH_MAX_LEN];
    VerbaLinea placed = {place, sizeof(place), 0ULL};
    mmgr_line_put(&placed, row.path);
    mmgr_line_ch(&placed, ':');
    mmgr_line_decimal(&placed, (unsigned long long)row.line + 1ULL, 1u);
    if (mmgr_line_finish(&placed) == 0ULL)
    {
        return tool_refused("view-files.path-longer-than-path");
    }
    return cli_view_opens_file(place);
}

// the graph of the profile on one function, one step out, or whole again
static int profile_zoomed(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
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
    tool_shown("profile");
    return 1;
}

// ---- the program ----

// the place of this machine for the sync of the settings, which an export or an import with no file or folder takes
static int program_sync_place(const CliViewCommandsCfg *args)
{
    EMBED_CALL(cli_view_settings.save, CliViewSettingsCfg, .key = CLI_SYNC_PLACE_KEY, .value = args->words[0]);
    return 1;
}

// The menus of the reader, menus.json, opened in the program that the system has for it. The call makes the file where
// it is not there, with a note on its parts
static int program_menus(const CliViewCommandsCfg *args)
{
    (void)args;
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return (EMBED_CALL(reader_menus.file, ReaderMenusCfg, .path_out = path, .err_msg = &err_msg) &&
            EMBED_CALL(path_err_msg_name_internal.home_reveal, PathErrMsgNameCtx, .path = path, .err_msg = &err_msg)) ||
           tool_refused_why(&err_msg, why);
}

// The language servers that serve no open view stopped, and a notice with how many. The paths of the views are in one
// cell of the temporary tier for this call alone, with the pointers to them after them
static int program_servers(const CliViewCommandsCfg *args)
{
    (void)args;
    const unsigned int count = editor_view_count();
    const unsigned long long rooms = (unsigned long long)count * PATH_MAX_LEN;
    char *const cell = (count != 0u) ? g_platform_guard->temporary_buf_alloc(
                                           rooms + ((unsigned long long)count * sizeof(const char *)), g_view_owner)
                                     : NULL;
    // the rooms are a whole number of the alignment of a pointer, and thus the cell past them holds the pointers
    const char **const paths = (cell != NULL) ? (const char **)(void *)(cell + rooms) : NULL;
    unsigned int given = 0u;
    for (unsigned int at = 0u; (cell != NULL) && (at < count); at += 1u)
    {
        char *const path = cell + ((unsigned long long)at * PATH_MAX_LEN);
        if (view_path_at(&(ViewAtCfg){.at = at, .path_out = path}))
        {
            paths[given] = path;
            given += 1u;
        }
    }
    const unsigned int stopped =
        ((count == 0u) || (cell != NULL)) ? servers_stop_idle(&(ServersPathsCfg){.paths = paths, .count = given}) : 0u;
    g_platform_guard->buf_release(cell, g_view_owner);
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "window-commands.language-servers-stopped",
                                           .out = &line,
                                           .number_names = (const char *const[]){"stopped"},
                                           .numbers = (const unsigned long long[]){(unsigned long long)stopped},
                                           .number_count = 1u});
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = 0});
    return 1;
}

// The quick open that the command names, with its word typed after what the box reads. 1, or 0 where the quick open
// has no such command
static int quick_opened(const CliViewCommandsCfg *args)
{
    char key[NAME_MAX_LEN];
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    const int keyed =
        (displayed >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key});
    const char *const typed = (args->count != 0u) ? args->words[0] : "";
    if (!EMBED_CALL(cli_quick.open, CliQuickCfg, .command = args->name, .root = args->root, .key = keyed ? key : NULL,
                    .text = typed, .length = cellul.len(&(CatenaFinitaCfg){.src = typed, .cap = CLI_QUICK_TEXT_MAX}),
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
        {"menus-and-toolbar", 0u, program_menus},
        {"profile", 0u, profile_started},
        {"profile-open", 1u, profile_opened},
        {"profile-remote", 1u, profile_started},
        {"profile-whole", 0u, profile_zoomed},
        {"profile-zoom", 1u, profile_zoomed},
        {"profile-zoom-out", 0u, profile_zoomed},
        {"servers-stop-idle", 0u, program_servers},
        {"stop-profile", 0u, profile_stopped},
        {CLI_SYNC_PLACE_KEY, 1u, program_sync_place},
    };
    for (unsigned int at = 0u; at < sizeof(s_commands) / sizeof(s_commands[0]); at += 1u)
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
    const int terminal = !quick_opened(args) && !EMBED_CALL(cli_db_pane_tree.command, CliDbPaneTreeCfg,
                                                            .name = args->name, .words = args->words,
                                                            .count = args->count, .root = args->root);
    if (terminal &&
        !terminal_tabs_command(&(TerminalTabsCfg){.name = args->name, .words = args->words, .count = args->count}))
    {
        return 0;
    }
    s_wish |= terminal ? CLI_TOOL_WISH_TERMINAL : 0u;
    *args->ran_out = 1;
    return 1;
}
