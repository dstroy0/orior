// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// window_containers.c: the Containers pane's commands. They choose Docker or the cluster, read the list again, and
// start, stop or restart a container. A container's or a pod's logs, a terminal in it and a command in it each run in a
// tab of the terminal. A folder of a container opens in a window of its own. The command lines are the Containers pane
// module's (deploy/containers_pane.h). Its shape is the profiler's commands (window_profile.c)
#include "../../cli/src/messages/messages.h"
#include "window_internal.h"

// the Containers pane's commands that the window runs here
static const char *const s_window_containers_commands[] = {
    "containers-type", "containers-read", "container-logs", "container-run",    "container-terminal",
    "container-open",  "container-start", "container-stop", "container-restart"};

// The Containers pane shown at the work's foot where it is not
EMBED_INLINE void window_containers_shown(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "containers");
    // the tools are fewer than an int counts
    if ((tool < g_gui_tools_count) && (window->side_menu.foot != (int)tool))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
    }
    window->pending = 1;
}

// The box of the command `name` opened for the words after the first, with the first word kept before what the
// reader types. 1 where it opened
EMBED_INLINE int window_containers_rest_ask(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = args->name))
    {
        return 0;
    }
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = window->words_given, .src = args->words[0], .cap = sizeof(window->words_given)});
    return 1;
}

// The act `key`, a word of the module's command lines, on the container or pod of `words`, run in a tab of the
// terminal. 1 where the tab started, else 0 with a notice that tells why
EMBED_INLINE int window_containers_terminal(const GuiWindowCtx *args)
{
    CliContainersLine line;
    if (!EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = args->key, .words = args->words,
                    .count = args->count, .line_out = &line))
    {
        cli_notice_post(
            &(CliNoticesCfg){.text = cli_message("window-containers.window-cannot-make-command"), .failed = 1});
        return 0;
    }
    if (!cli_terminal_tabs_run(
            &(CliTerminalTabsCfg){.name = line.word[0], .words = line.word + 1, .count = line.count - 1u}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("terminal.no-room"), .failed = 1});
        return 0;
    }
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = args->window);
    return 1;
}

// The folder of `words`, the container and then the folder, opened in a window of its own as `docker:name:folder`. 1
// where the window opened
EMBED_INLINE int window_containers_folder(const GuiWindowCtx *args)
{
    char far[CLI_PATH_MAX_LEN];
    VerbaLinea line = {far, sizeof(far), 0ULL};
    mmgr_line_put(&line, "docker:");
    mmgr_line_put(&line, args->words[0]);
    mmgr_line_ch(&line, ':');
    mmgr_line_put(&line, args->words[1]);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("containers.folder-too-long"), .failed = 1});
        return 0;
    }
    const char *const words[1] = {far};
    return EMBED_CALL(window_remote_window_open, GuiWindowCtx, .words = words, .count = 1u);
}

int window_containers_is(const GuiWindowCtx *args)
{
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_window_containers_commands,
                      .count = sizeof(s_window_containers_commands) / sizeof(s_window_containers_commands[0]));
}

int window_containers_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const int read = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "containers-read");
    if ((args->count == 0u) && !read)
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name) ? 1 : 2;
    }
    if (read || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "containers-type"))
    {
        if (!read)
        {
            const int pods = EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "pods");
            if (!pods && !EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "docker"))
            {
                cli_notice_post(&(CliNoticesCfg){.text = cli_message("containers.type-needed"), .failed = 1});
                return 2;
            }
            EMBED_CALL(cli_containers_pane.kind_set, CliContainersPaneCfg,
                       .kind = pods ? CLI_CONTAINERS_PODS : CLI_CONTAINERS_DOCKER);
        }
        else if (!EMBED_CALL(cli_containers_pane.read, CliContainersPaneCfg, .kind = 0u))
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("containers.refreshing"), .failed = 1});
            return 2;
        }
        EMBED_CALL(window_containers_shown, GuiWindowCtx, .window = window);
        return 1;
    }
    const int logs = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "container-logs");
    if (logs || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "container-terminal"))
    {
        return EMBED_CALL(window_containers_terminal, GuiWindowCtx, .window = window, .key = logs ? "logs" : "terminal",
                          .words = args->words, .count = args->count)
                   ? 1
                   : 2;
    }
    const int run = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "container-run");
    if (run || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "container-open"))
    {
        if (args->count == 1u)
        {
            return EMBED_CALL(window_containers_rest_ask, GuiWindowCtx, .window = window, .name = name,
                              .words = args->words)
                       ? 1
                       : 2;
        }
        const int done = run ? EMBED_CALL(window_containers_terminal, GuiWindowCtx, .window = window, .key = "run",
                                          .words = args->words, .count = args->count)
                             : EMBED_CALL(window_containers_folder, GuiWindowCtx, .words = args->words);
        return done ? 1 : 2;
    }
    // a start, a stop or a restart: the act is the command's word after `container-`
    const char *const act = name + sizeof("container-") - 1u;
    if (!EMBED_CALL(cli_containers_pane.act, CliContainersPaneCfg, .act = act, .name = args->words[0]))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("containers.busy"), .failed = 1});
        return 2;
    }
    EMBED_CALL(window_containers_shown, GuiWindowCtx, .window = window);
    return 1;
}
