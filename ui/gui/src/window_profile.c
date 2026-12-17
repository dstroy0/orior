// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_profile.c: the profiler's commands. Profile File runs the Python file in the editor under the profiler, here
// or on another machine, and Stop Profiling stops it. The Profile pane's rows open a function's file, and zoom in and
// out
#include "window_internal.h"

// the profiler's commands that the window runs here
static const char *const s_window_profile_commands[] = {
    "profile", "profile-remote", "stop-profile", "profile-open", "profile-zoom", "profile-zoom-out", "profile-whole"};

// The Profile pane shown at the work's foot where it is not
EMBED_INLINE void window_profile_shown(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "profile");
    // the tools are fewer than an int counts
    if ((tool < g_gui_tools_count) && (window->side_menu.foot != (int)tool))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
    }
    window->pending = 1;
}

// The file in the editor profiled, on the machine that `key` names as `user@host:folder` where it is not NULL. 1
// where the profile began, else 0 with a notice that tells why
EMBED_INLINE int window_profile_started(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    if (!EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window, .value_out = path, .row_out = &row))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("profile.no-file"), .failed = 1});
        return 0;
    }
    char language[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = path,
                    .id_out = language) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = language, .other = "python", .cap = 8ULL}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("profile.python-only"), .failed = 1});
        return 0;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int started = EMBED_CALL(cli_profile_pane.start, CliProfilePaneCfg, .root = cli_command_line_root(),
                                   .path = path, .remote = args->key, .err_msg = &err_msg);
    if (!started)
    {
        (void)mmgr_line_finish(&err_msg);
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
    }
    EMBED_CALL(window_profile_shown, GuiWindowCtx, .window = window);
    return started;
}

// A function of the Profile pane, which `words`, `count` of them, name, opened at its line. 1, or 0 with a notice that
// tells why
EMBED_INLINE int window_profile_opened(const GuiWindowCtx *args)
{
    CliProfilePaneRow row;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_profile_pane.function, CliProfilePaneCfg, .words = args->words, .count = args->count,
                    .row = &row, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        return 0;
    }
    if (!row.placed)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("profile.file-outside"), .failed = 1});
        return 0;
    }
    const CliPosition place = {row.line, 0ULL};
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = row.path, .place = &place);
    return 1;
}

int window_profile_is(const GuiWindowCtx *args)
{
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_window_profile_commands,
                      .count = sizeof(s_window_profile_commands) / sizeof(s_window_profile_commands[0]));
}

int window_profile_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "profile"))
    {
        return EMBED_CALL(window_profile_started, GuiWindowCtx, .window = window) ? 1 : 2;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "profile-remote"))
    {
        if (args->count == 0u)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name) ? 1 : 2;
        }
        return EMBED_CALL(window_profile_started, GuiWindowCtx, .window = window, .key = args->words[0]) ? 1 : 2;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "stop-profile"))
    {
        CliProfilePaneStatus status;
        EMBED_CALL(cli_profile_pane.status, CliProfilePaneCfg, .status_out = &status);
        if (!status.running)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("profile.not-running"), .failed = 1});
            return 2;
        }
        EMBED_CALL(cli_profile_pane.stop, CliProfilePaneCfg, .root = cli_command_line_root());
        window->pending = 1;
        return 1;
    }
    if ((args->count == 0u) && (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "profile-open") ||
                                EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "profile-zoom")))
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name) ? 1 : 2;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "profile-open"))
    {
        return EMBED_CALL(window_profile_opened, GuiWindowCtx, .window = window, .words = args->words,
                          .count = args->count)
                   ? 1
                   : 2;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int done = 1;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "profile-zoom"))
    {
        done = EMBED_CALL(cli_profile_pane.zoom, CliProfilePaneCfg, .words = args->words, .count = args->count,
                          .err_msg = &err_msg);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "profile-zoom-out"))
    {
        done = EMBED_CALL(cli_profile_pane.zoom_out, CliProfilePaneCfg, .err_msg = &err_msg);
    }
    else
    {
        EMBED_CALL(cli_profile_pane.whole, CliProfilePaneCfg, .root = cli_command_line_root());
    }
    if (!done)
    {
        (void)mmgr_line_finish(&err_msg);
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        return 2;
    }
    EMBED_CALL(window_profile_shown, GuiWindowCtx, .window = window);
    return 1;
}
