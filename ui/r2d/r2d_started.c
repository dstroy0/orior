// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_started.c: the calls of r2d_started.h, with the steps that only they take
#include "r2d_started.h"
#include "../../includes/command_line/command_line_base.h"
#include "../../includes/command_line/commands.h"
#include "../../includes/editor/document.h"
#include "../../includes/editor/view.h"
#include "../../includes/machine/reach.h"
#include "../../includes/machine/report.h"
#include "../../includes/messages/messages.h"
#include "../../includes/pool/pool.h"
#include "../../includes/raster/raster.h"
#include "../../includes/reddo/reddo2d/reddo_icon.h"
#include "../../includes/servers/servers_internal.h"
#include "../../includes/system_calls/query_calls.h"
#include "../../includes/system_calls/system_calls.h"
#include "../../includes/text/text.h"
#include "../../includes/window/block.h"
#include "../../includes/window/chrome.h"
#include "../../includes/window/controls.h"
#include "../../includes/window/faces.h"
#include "../../includes/window/frame.h"
#include "../../includes/window/glyphs.h"
#include "../../includes/window/hits.h"
#include "../../includes/window/icons.h"
#include "../../includes/window/input_event.h"
#include "../../includes/window/lights.h"
#include "../../includes/window/menubar.h"
#include "../../includes/window/pages.h"
#include "../../includes/window/palette.h"
#include "../../includes/window/pointer.h"
#include "../../includes/window/reader_bar.h"
#include "../../includes/window/statusbar.h"
#include "../../includes/window/system.h"
#include "../../includes/window/tip.h"
#include "../../includes/window/window_ground.h"
#include "../../includes/window/work.h"
#include "../cli/src/editor/files.h"
#include "../gui/src/preferences_view.h"
#include "console.h"
#include "game/game_editor.h"
#include "r2d.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "view/gameview.h"
#include "view/gameview_play.h"
#include "view/projectview.h"
#include "view/skeletonview.h"
#include "view/viewpanels.h"

// The message `id` said with the end of a line
void r2d_message_said(const char *id)
{
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea said = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&said, command_line_message(id));
    mmgr_line_ch(&said, '\n');
    (void)mmgr_line_finish(&said);
    EMBED_CALL(r2d_said, R2dCfg, .text = text);
}

int r2d_command_named(const R2dReadCfg *args)
{
    CommandLineItem item;
    const unsigned int titles = menu_titles();
    for (unsigned int at = 0u; at < titles; at += 1u)
    {
        if (command_line_menu_command(&(CommandsMenuCfg){
                .menu = menu_title_menu(&(MenusCfg){.at = at}), .word_text = args->text, .item = &item}))
        {
            return 1;
        }
    }
    // a popup menu stands on no title of the bar, and the settings of Preferences are in one
    return menus_named(&(MenusCfg){.name = args->text, .item = &item}) && (item.setting == 0);
}

// 1 where the path `path` ends in `end`, after a name of its own
int r2d_path_ends(const char *path, const char *end)
{
    const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN);
    const unsigned long long tail = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = LABEL_MAX_LEN);
    return (length > tail) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path + (length - tail), .other = end, .cap = LABEL_MAX_LEN);
}

// R2d started on the file `relative` of the tree `root`, beside this r2d, and let go. 1, or 0 where it does not
// start
int r2d_import_started(const char *root, const char *relative)
{
    char program[PATH_MAX_LEN];
    const PlatformSetting settings[1u] = {{R2D_SETTING_ROOT, root}};
    const char *const words[3u] = {program, relative, NULL};
    unsigned int id = 0u;
    // the new r2d starts outside the job of this r2d, which ends each process in it, and so it runs on alone
    return EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                      .capacity_bytes = PATH_MAX_LEN) &&
           EMBED_CALL(words_id_internal.started_outside, WordsIdCtx, .words = words, .id = &id, .settings = settings,
                      .count = 1u);
}

// Tab, the program beside this r2d, started on the tree `root` with the command `command` of its File menu on the path
// `path`, and let go. 1, or 0 where it does not start
int r2d_tab_started(const char *root, const char *command, const char *path)
{
    char program[PATH_MAX_LEN];
    if (!EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                    .capacity_bytes = PATH_MAX_LEN))
    {
        return 0;
    }
    VerbaLinea line = mmgr_line_over(program, sizeof(program));
    line.at = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = program,
                         .at = cellul.len(&(CatenaFinitaCfg){.src = program, .cap = sizeof(program)}), .set = "/\\");
    mmgr_line_put(&line, "tab");
    mmgr_line_put(&line, system_facts()->program_end);
    // the start takes out a setting with no value, and thus tab does not get a file or a workspace that r2d started
    // with
    const PlatformSetting settings[3u] = {{R2D_SETTING_ROOT, root}, {"ORIOR_FILE", NULL}, {"ORIOR_WORKSPACE", NULL}};
    const char *const words[5u] = {program, "file", command, path, NULL};
    unsigned int id = 0u;
    // tab starts outside the job of this r2d, which ends each process in it, and so it runs on alone
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(words_id_internal.started_outside, WordsIdCtx, .words = words, .id = &id, .settings = settings,
                      .count = 3u);
}
