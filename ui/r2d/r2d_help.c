// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_help.c: the commands of the Help menu of r2d. Keyboard Shortcuts opens Preferences at its shortcuts. Report Issue
// opens the page of a new issue in the browser. Show Release Notes opens the notes of this release in the window of
// tab. About puts the name and the version of r2d into the Console
#include "../../includes/machine/report.h"
#include "../../includes/servers/servers_internal.h"
#include "../cli/src/editor/files.h"
#include "console.h"
#include "r2d.h"

#define R2D_COMMAND_KEYS "r2d-keys"
#define R2D_COMMAND_REPORT "report-issue"
#define R2D_COMMAND_NOTES "show-release-notes"
#define R2D_COMMAND_ABOUT "about"

// the name and the version of r2d, as About shows them
static const char s_about[] = "r2d " VERSION;

// Preferences on show at its shortcuts. Where it is open already, it stays open and shows them
static void help_keys_shown(const R2dCfg *args)
{
    GuiPreferences *const preferences = &args->r2d->preferences_view.preferences;
    if (!preferences->displayed)
    {
        r2d_preferences_toggled(args);
    }
    preferences->section = GUI_PREFERENCES_SHORTCUTS;
    gui_preferences_shown(&(GuiPreferencesSizeCfg){.preferences = preferences});
    args->r2d->owed = 1;
}

// The page of a new issue about the window opened in the browser. The person submits it there. 1, or 0 with the reason
// said
static int help_reported(const R2dCfg *args)
{
    // an address is larger than a frame of the stack takes, and thus it is a cell that this call gives back
    char *const page = (char *)g_platform_guard->temporary_buf_alloc(REPORT_URL, g_view_owner);
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    if (page == NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "archive-path.not-enough-memory",
                                               .out = &why,
                                               .names = (const char *const[]){"what"},
                                               .values = (const char *const[]){R2D_COMMAND_REPORT},
                                               .count = 1u});
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = args->r2d, .text = reason) == 0;
    }
    const Report report = {"ui", "", "", "", ""};
    VerbaLinea address = {page, REPORT_URL, 0ULL};
    EMBED_CALL(report_root_out.page, ReportRootOutCfg, .report = &report, .root = args->r2d->root, .out = &address);
    (void)mmgr_line_finish(&address);
    const int opened = EMBED_CALL(report_err_msg.open_page, ReportErrMsgCfg, .url = page, .err_msg = &why);
    (void)mmgr_line_finish(&why);
    g_platform_guard->buf_release(page, g_view_owner);
    return opened || (EMBED_CALL(r2d_refused, R2dCfg, .r2d = args->r2d, .text = reason) == 0);
}

// The notes of this release written from the program into the folder of orior, and opened in the window of tab. 1, or 0
// with the reason said
static int help_noted(const R2dCfg *args)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        mmgr_line_put(&line, folder);
        mmgr_line_put(&line, "/release_notes.md");
    }
    // the bytes of the notes go as characters
    if ((line.at == 0ULL) || (mmgr_line_finish(&line) == 0ULL) ||
        !EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = (const char *)g_release_notes,
                    .size = g_release_notes_size, .fresh = 1))
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = args->r2d,
                          .text = command_line_message("help.release-notes-not-written")) == 0;
    }
    return EMBED_CALL(r2d_mount_opened, R2dCfg, .r2d = args->r2d, .text = path);
}

int r2d_help_run(const R2dCfg *args)
{
    const char *const name = args->text;
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_KEYS, .cap = LABEL_MAX_LEN))
    {
        help_keys_shown(args);
        return 1;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_REPORT, .cap = LABEL_MAX_LEN))
    {
        return help_reported(args);
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_NOTES, .cap = LABEL_MAX_LEN))
    {
        return help_noted(args);
    }
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_ABOUT, .cap = LABEL_MAX_LEN))
    {
        return REACH_NONE;
    }
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = s_about, .length = sizeof(s_about) - 1u,
               .type = R2D_CONSOLE_LOG);
    EMBED_CALL(r2d_view_panels.footed, R2dViewPanelsCfg, .at = R2D_FOOT_CONSOLE);
    return 1;
}
