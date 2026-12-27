// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_settings.c: the calls of window_settings.h, with the steps that only they take
#include "window_settings.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/base/pool/pool.h"
#include "../../../includes/develop/debug/debug_pane.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/runner/job_runs.h"
#include "../../../includes/formats/png/png.h"
#include "../../../includes/graphics/font/font_input.h"
#include "../../../includes/network/comms/comms.h"
#include "../../../includes/program/command_line/command_line.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/reader_menus.h"
#include "../../../includes/program/command_line/saved_setting.h"
#include "../../../includes/program/install/install.h"
#include "../../../includes/program/machine/overseer.h"
#include "../../../includes/program/machine/reach.h"
#include "../../../includes/program/machine/report.h"
#include "../../../includes/program/machine/settings.h"
#include "../../../includes/program/machine/state.h"
#include "../../../includes/program/plugins/plugins.h"
#include "../../../includes/text/json_tree/json_tree.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/reply.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/backdrop.h"
#include "../../../includes/window/controls.h"
#include "../../../includes/window/faces.h"
#include "../../../includes/window/lights.h"
#include "../../../includes/window/pages.h"
#include "../../../includes/window/top_menu.h"
#include "../../../includes/window/window_ground.h"
#include "../../cli/src/builds/builds.h"
#include "../../cli/src/builds/maven.h"
#include "../../cli/src/builds/maven_internal.h"
#include "../../cli/src/code/crumbs.h"
#include "../../cli/src/code/diff_view.h"
#include "../../cli/src/code/forge_comments.h"
#include "../../cli/src/code/git.h"
#include "../../cli/src/code/line_history.h"
#include "../../cli/src/code/merge_view.h"
#include "../../cli/src/code/references.h"
#include "../../cli/src/code/review.h"
#include "../../cli/src/code/review_comments.h"
#include "../../cli/src/command_line/command_job.h"
#include "../../cli/src/command_line/pane_commands.h"
#include "../../cli/src/command_line/view_commands.h"
#include "../../cli/src/command_line/view_opens.h"
#include "../../cli/src/command_line/view_switches.h"
#include "../../cli/src/comms/link.h"
#include "../../cli/src/comms/macro.h"
#include "../../cli/src/comms/sessions.h"
#include "../../cli/src/databases/db_grid.h"
#include "../../cli/src/databases/db_pane.h"
#include "../../cli/src/debug/breakpoints.h"
#include "../../cli/src/debug/profile_pane.h"
#include "../../cli/src/deploy/containers_pane.h"
#include "../../cli/src/editor/bookmarks.h"
#include "../../cli/src/editor/code_page.h"
#include "../../cli/src/editor/definitions.h"
#include "../../cli/src/editor/document_changes.h"
#include "../../cli/src/editor/files.h"
#include "../../cli/src/editor/history.h"
#include "../../cli/src/editor/marks.h"
#include "../../cli/src/editor/view_edits.h"
#include "../../cli/src/editor/view_tidy.h"
#include "../../cli/src/machine/settings_sync.h"
#include "../../cli/src/machine/trust.h"
#include "../../cli/src/notebooks/notebook_cells.h"
#include "../../cli/src/notebooks/notebook_edit.h"
#include "../../cli/src/notebooks/notebook_kernel.h"
#include "../../cli/src/plugins/templates.h"
#include "../../cli/src/preview/latex_export.h"
#include "../../cli/src/preview/preview.h"
#include "../../cli/src/remote/remote_views.h"
#include "../../cli/src/runs/qry.h"
#include "../../cli/src/scripts/scripts.h"
#include "../../cli/src/tests/testing.h"
#include "../../cli/src/toolchains/format.h"
#include "change_peek.h"
#include "changes.h"
#include "comms.h"
#include "crumbs.h"
#include "dbgrid.h"
#include "definitions.h"
#include "diffview.h"
#include "explorer.h"
#include "git.h"
#include "gui_chrome.h"
#include "gui_switches.h"
#include "gutter.h"
#include "mergeview.h"
#include "notebook.h"
#include "plugin_panels.h"
#include "preview.h"
#include "printform.h"
#include "quick.h"
#include "reader_bar.h"
#include "reference_peek.h"
#include "reviewview.h"
#include "run.h"
#include "runs.h"
#include "search.h"
#include "structure.h"
#include "window.h"
#include "window_internal.h"
#include "window_menus.h"
#include "window_panes.h"
#include "window_pointer.h"
#include "window_texts.h"

// the most bytes of the palette's colors as a plugin reads them, with the end
#define GUI_WINDOW_COLORS_TEXT (1ULL << 16u)

// the setting `key` saved as `value` in orior's folder, or taken out where `value` is EMBED_NULL
void window_setting_save(const GuiWindowCtx *args)
{
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = args->key, .value = args->value);
}

// The View menu's switches and tool views. A switch takes `on` or `off` as its word, and turns from where it is
// without one. It goes into its setting and takes effect at once. A tool view opens the side_menu tool it names. It
// closes the tool where the tool shows.
//
// The place of the side_menu tool named `name`, the count where none is
unsigned int window_tool_named(const GuiWindowCtx *args)
{
    return EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = args->name);
}

void window_hints_want(const GuiWindowCtx *args)
{
    (void)args;
    const GuiSwitches *const switches = gui_switches.state();
    servers_panels_hints_want(&(ServersPanelsCfg){.hints = (switches->type_hints ? HINTS_TYPES : 0u) |
                                                           (switches->parameter_hints ? HINTS_PARAMETERS : 0u)});
}

// the session of the views saved in orior's folder, and the side_menu's group where the tool displayed has the side
void window_session_save(const GuiWindowCtx *args)
{
    view_session_save(&(ViewAtCfg){.root = command_line_root()});
    const int tool = gui_chrome_record.state()->side_menu.panes->displayed;
    // the tool displayed is among the tools
    if ((tool >= 0) &&
        (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &gui_chrome_record.state()->side_menu,
                    .at = (unsigned int)tool) == TOOL_DOCK_LEFT))
    {
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_GROUP_KEY, .value = cli_view_tools[tool].name);
    }
}

// The calls of theme.colors that wait, answered with the palette's named colors. The answer is a JSON object of each
// name and its color as `#rrggbb`, or `#rrggbbaa` where the color is not opaque. The tokens of the displayed language
// stay out. Where the text has no cell or does not fit, the answer is null
void window_plugin_colors_answered(const GuiWindowCtx *args)
{
    if (cli_scripts_window_colors_asked() == 0u)
    {
        return;
    }
    const Palette *const palette = args->window->palette;
    PlatformText out;
    platform_text_begun(&out, GUI_WINDOW_COLORS_TEXT, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long length = 0ULL;
    if (out.cell != EMBED_NULL)
    {
        mmgr_line_ch(&out.line, '{');
        const unsigned int count = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = palette);
        int written = 0;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            char name[LABEL_MAX];
            EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = palette, .at = at, .name = name,
                       .size = EMBED_SIZEOF(name));
            if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "token.", .cap = LABEL_MAX}))
            {
                continue;
            }
            char value[16];
            EMBED_CALL(palette_size_color.value_text, PaletteSizeColorCfg, .size = EMBED_SIZEOF(value),
                       .color = EMBED_CALL(window_palette_at.name_color, PaletteAtCfg, .palette = palette, .at = at),
                       .text = value, .alpha_always = 0);
            if (written)
            {
                mmgr_line_ch(&out.line, ',');
            }
            written = 1;
            EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out.line,
                       .text_bytes = (const unsigned char *)name,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = LABEL_MAX}));
            mmgr_line_ch(&out.line, ':');
            EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out.line,
                       .text_bytes = (const unsigned char *)value,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = EMBED_SIZEOF(value)}));
        }
        mmgr_line_ch(&out.line, '}');
        length = mmgr_line_finish(&out.line);
    }
    EMBED_CALL(cli_scripts_window.colors_answered, CliScriptsWindowCfg, .colors = (length != 0ULL) ? out.cell : "null",
               .colors_length = (length != 0ULL) ? length : 4ULL);
    if (out.cell != EMBED_NULL)
    {
        platform_text_ended(&out);
    }
}
