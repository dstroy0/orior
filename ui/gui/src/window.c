// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window.c: the window on the view's thread. This file holds the begin and the end of the window, the frames that
// it reads, its scroll, its size and its tick. The other window_*.c files hold the rest of the window, and
// window_internal.h holds what they share.
//
// The window's own state is what moves on the screen, and the side_menu's displayed tool. Also whether the editor
// takes the keys, and the settings that it draws with. Last, the rows' scroll offsets, and the marks that the
// pointer leaves on them
#include "window.h"
#include "../../../includes/arith/arith.h"
#include "../../../includes/callback_cfg/callback_cfg.h"
#include "../../../includes/command_line/command_line.h"
#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/command_line/command_line_base_calls.h"
#include "../../../includes/command_line/reader_menus.h"
#include "../../../includes/comms/comms.h"
#include "../../../includes/debug/debug_pane.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/font/font_input.h"
#include "../../../includes/formats/png/png.h"
#include "../../../includes/install/install.h"
#include "../../../includes/json_tree/json_tree.h"
#include "../../../includes/machine/reach.h"
#include "../../../includes/machine/report.h"
#include "../../../includes/machine/settings.h"
#include "../../../includes/machine/state.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/plugins/plugins.h"
#include "../../../includes/pool/pool.h"
#include "../../../includes/runner/job_runs.h"
#include "../../../includes/text/reply.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/backdrop.h"
#include "../../../includes/window/controls.h"
#include "../../../includes/window/lights.h"
#include "../../../includes/window/top_menu.h"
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
#include "../../cli/src/command_line/view_settings.h"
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
#include "../../cli/src/machine/overseer.h"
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
#include "faces.h"
#include "git.h"
#include "gutter.h"
#include "mergeview.h"
#include "notebook.h"
#include "pages.h"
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
#include "window_ground.h"
#include "window_internal.h"

// The calls that one file makes into another. The file that defines each one describes it
static const Tool *window_tool(const GuiWindowCtx *args);
static const GuiPaneTable *window_pane_table(const GuiWindowCtx *args);
static GuiPane *window_pane(const GuiWindowCtx *args);
static const GuiPane *window_pane_read(const GuiWindowCtx *args);
static const GuiPaneTable *window_foot_table(const GuiWindowCtx *args);
static GuiPane *window_foot_pane(const GuiWindowCtx *args);
static const GuiPane *window_foot_pane_read(const GuiWindowCtx *args);
static const GuiPaneTable *window_definitions_table(const GuiWindowCtx *args);
static const GuiPaneTable *window_right_table(const GuiWindowCtx *args);
static GuiPane *window_right_pane(const GuiWindowCtx *args);
static const GuiPane *window_right_pane_read(const GuiWindowCtx *args);
static const GuiPaneTable *window_floated_table(const GuiWindowCtx *args);
static void window_floated_set(const GuiWindowCtx *args);
static int window_floated_terminal(const GuiWindowCtx *args);
static void window_floated_layout(const GuiWindowCtx *args);
// The view over the editor and the preview in the floated window (window.c). First the host of the views
// over the main window's editor: the window's host, or a host with no view while the view floats. Then the part `at`,
// one of GUI_FLOATED_*, set floated, with GUI_FLOATED_TOOL for none. Last, the part's frame, its draw and its input
static Work *window_work_here(const GuiWindowCtx *args);
static void window_floated_part_set(const GuiWindowCtx *args);
static void window_floated_part_frame(const GuiWindowCtx *args);
static void window_floated_part_draw(const GuiWindowCtx *args);
static void window_floated_part_input(const GuiWindowCtx *args);
// the main window's answer to a key and to typed text, as the floated window passes them on (window.c)
static void window_key(const InputHandlerCfg *args);
static void window_definitions_follow(const GuiWindowCtx *args);
static void window_definitions_toggle(const GuiWindowCtx *args);
static int window_table_displayed(const GuiWindowCtx *args);
static float window_on_screen(const GuiWindowCtx *args);
static const char *window_displayed_key(const GuiWindowCtx *args);
// whether the view over the editor is the diff view or the merge view, which step from change to change
static int window_work_compares(const GuiWindowCtx *args);
static void window_editor_frame_read(const GuiWindowCtx *args);
static const char *window_beside_key(const GuiWindowCtx *args);
static void window_beside_frame_read(const GuiWindowCtx *args);
static void window_beside_take(const GuiWindowCtx *args);
static void window_split_follow(const GuiWindowCtx *args);
static void window_split_move(const GuiWindowCtx *args);
static void window_frames_taken(void);
static void window_frames_given(void);
static void window_terminal_take(const GuiWindowCtx *args);
static void window_pane_read_event(const GuiWindowCtx *args);
static void window_scroll_units(const GuiWindowCtx *args);
static void window_tokens_load(const GuiWindowCtx *args);
static void window_view_take(const GuiWindowCtx *args);
static void window_damage_add(const GuiWindowCtx *args);
static void window_scroll_to(const GuiWindowCtx *args);
static int window_autoscroll_past(const GuiWindowCtx *args);
static void window_view_resize(const GuiWindowCtx *args);
static void window_autohide_layout(const GuiWindowCtx *args);
static void window_autohide(const GuiWindowCtx *args);
static int window_side_show(const GuiWindowCtx *args);
static void window_terminal(const GuiWindowCtx *args);
static void window_side(const GuiWindowCtx *args);
static void window_sides_positioned(const GuiWindowCtx *args);
static void window_menus_close(const GuiWindowCtx *args);
static void window_motion_layout(const GuiWindowCtx *args);
static unsigned int window_caret_color(const GuiWindowCtx *args);
static int window_caret_cover(const GuiWindowCtx *args);
static int window_is(const GuiWindowCtx *args);
static unsigned int window_words_split(const GuiWindowCtx *args);
static int window_words_ask(const GuiWindowCtx *args);
static void window_setting_save(const GuiWindowCtx *args);
static void window_settings_layout(const GuiWindowCtx *args);
static void window_preferences_toggle(const GuiWindowCtx *args);
// Preferences begun over the window's glyphs, palette and chrome. 1, or 0 where its lattice has no place
static int window_preferences_begin(const GuiWindowCtx *args);
static void window_setting_apply(const GuiWindowCtx *args);
static void window_settings_read(const GuiWindowCtx *args);
static void window_preference_row_value(const GuiWindowCtx *args);
static void window_palette_rebuild(const GuiWindowCtx *args);
static void window_themes_read(const GuiWindowCtx *args);
// The scheme that the window shows: the system's where the window follows it, else the chosen one. Then the setting
// that names the theme of that scheme
static unsigned int window_scheme(const WindowWindow *window);
static const char *window_theme_key(const WindowWindow *window);
// The theme of the scheme that shows taken from its setting, and the palette made anew in that scheme. The frame and
// the stages lay out again
static void window_scheme_apply(const GuiWindowCtx *args);
// the hints that the window's switches ask the panels for (window.c)
static void window_hints_want(const GuiWindowCtx *args);
static void window_theme_colored(const GuiWindowCtx *args);
static int window_theme_is(const GuiWindowCtx *args);
static int window_theme_run(const GuiWindowCtx *args);
// The chosen theme's image over the editor's ground and the ground of its split, in the raster's clip. The base draws
// first, and the frame keeps both as its base (window.c)
static void window_theme_image_draw(const GuiWindowCtx *args);
static int window_setting_on(const GuiWindowCtx *args);
static unsigned int window_tool_named(const GuiWindowCtx *args);
static int window_switch_next(const GuiWindowCtx *args);
static int window_view_is(const GuiWindowCtx *args);
static int window_view_run(const GuiWindowCtx *args);
static int window_displayed_place(const GuiWindowCtx *args);
static int window_breakpoint_run(const GuiWindowCtx *args);
static int window_debug_started(const GuiWindowCtx *args);
static int window_debug_begin(const GuiWindowCtx *args);
static void window_debug_shown(const GuiWindowCtx *args);
static void window_debug_mixed_follow(const GuiWindowCtx *args);
static int window_debug_is(const GuiWindowCtx *args);
static int window_debug_run(const GuiWindowCtx *args);
// whether `name` is a command of the profiler (window.c)
static int window_profile_is(const GuiWindowCtx *args);
// The profiler's command `name` run with its `words`, `count` of them: 1 where it ran, 2 where it refused with a
// notice
static int window_profile_run(const GuiWindowCtx *args);
// whether `name` is a command of the Containers pane (window.c)
static int window_containers_is(const GuiWindowCtx *args);
// The Containers pane's command `name` run with its `words`, `count` of them: 1 where it ran, 2 where it refused with
// a notice
static int window_containers_run(const GuiWindowCtx *args);
static int window_marks_run(const GuiWindowCtx *args);
// Toggle Bookmark and Bookmarks…, the command `name` run (window.c). 1 where `name` is one of them
static int window_bookmarks_run(const GuiWindowCtx *args);
// The notebook of a tab (window.c). First whether `name` is one of its commands, and the command run: 1
// where it ran, 2 where it refused with a notice. Then the model's text put into the view under `key`: 1, or 0 with a
// notice. Then whether the tab under `key` has changes not saved. Then the model under `key` closed as its tab closes.
// Last, the models' step and the view that follows the tab on display
static int window_notebook_is(const GuiWindowCtx *args);
static int window_notebook_run(const GuiWindowCtx *args);
static int window_notebook_put(const GuiWindowCtx *args);
static int window_tab_changed(const GuiWindowCtx *args);
static void window_notebook_closed(const GuiWindowCtx *args);
static void window_notebook_follow(const GuiWindowCtx *args);
// r2d started on the file at `name` from the top of the tree, a program of its own that tab lets go
// (window.c). 1, or 0 with a notice
static int window_r2d_started(const GuiWindowCtx *args);
static int window_print_run(const GuiWindowCtx *args);
static int window_quick_is(const GuiWindowCtx *args);
static void window_margin_step(const GuiWindowCtx *args);
static int window_file_is(const GuiWindowCtx *args);
static void window_path_whole(const GuiWindowCtx *args);
static void window_joined_notice(const GuiWindowCtx *args);
static void window_failed_notice(const GuiWindowCtx *args);
static int window_workspace_folder(const GuiWindowCtx *args);
static void window_workspace_mounted(void);
// the file that the window's start setting names, opened as the window starts
static void window_file_started(const GuiWindowCtx *args);
static int window_folder_window_open(const GuiWindowCtx *args);
static int window_remote_window_open(const GuiWindowCtx *args);
static int window_folder_wanted(const GuiWindowCtx *args);
static void window_own_file_open(const GuiWindowCtx *args);
static int window_clone_open(const GuiWindowCtx *args);
static int window_pick_open(const GuiWindowCtx *args);
// the ends of the clone and the picker taken on the window's thread, in the order that they came (window.c)
static void window_runs_ended_step(const GuiWindowCtx *args);
static int window_trust_ask(const GuiWindowCtx *args);
static void window_trust_answered(const GuiWindowCtx *args);
static void window_rights_ask(const GuiWindowCtx *args);
static void window_rights_answered(const GuiWindowCtx *args);
static void window_plugin_opened(const GuiWindowCtx *args);
static void window_plugin_colors_answered(const GuiWindowCtx *args);
static void window_plugin_chrome(const GuiWindowCtx *args);
static void window_plugin_panels(const GuiWindowCtx *args);
// The paints of the grounds of `window` that ended, shown in the step of each pass, each with a frame owed. The end of
// a paint wakes the window, and the pass that it wakes runs no tick (window_ground.c)
static void window_ground_step(const GuiWindowCtx *args);
static int window_jobs_is(const GuiWindowCtx *args);
static int window_jobs_run(const GuiWindowCtx *args);
static int window_sql_run(const GuiWindowCtx *args);
static int window_act(const GuiWindowCtx *args);
static const char *window_refactor_kind(const GuiWindowCtx *args);
static int window_actions_open(const GuiWindowCtx *args);
static void window_macro_bindings_read(const GuiWindowCtx *args);
static const char *window_macro_keyed(const GuiWindowCtx *args);
static int window_edit_is(const GuiWindowCtx *args);
static void window_macro_recorded(const GuiWindowCtx *args);
static int window_edit_run(const GuiWindowCtx *args);
static void window_autosave_after_apply(const GuiWindowCtx *args);
static void window_autosave_step(const GuiWindowCtx *args);
static int window_file_run(const GuiWindowCtx *args);
static void window_panels_take(const GuiWindowCtx *args);
static void window_panels_hide(const GuiWindowCtx *args);
static void window_editing(const GuiWindowCtx *args);
static void window_menus_positioned(const GuiWindowCtx *args);
static void window_displayed(const GuiWindowCtx *args);
static void window_frame_telemetry(const GuiWindowCtx *args);
static void window_view_input(const GuiWindowCtx *args);
static void window_tab_show(const GuiWindowCtx *args);
static void window_tab_close(const GuiWindowCtx *args);
static void window_tabs_close(const GuiWindowCtx *args);
static void window_tab_save(const GuiWindowCtx *args);
static void window_tabs_save(const GuiWindowCtx *args);
static void window_save_all(void *context);
// the command `name` of the menus run for a pane with its `count` `words`: 1 where it ran
static int window_pane_command(void *context, const char *name, const char *const *words, unsigned int count);
static void window_file_reread(void *context, const char *path);
static int window_place_go(const GuiWindowCtx *args);
static void window_file_open(const GuiWindowCtx *args);
static void window_pane_opened(const GuiWindowCtx *args);
static int window_comments_is(const GuiWindowCtx *args);
static int window_comments_run(const GuiWindowCtx *args);
// The pull request's comments taken as their job ends. A failure goes to a notice
static void window_comments_step(const GuiWindowCtx *args);
static void window_tool_toggle(const GuiWindowCtx *args);
static int window_tool_shown(const GuiWindowCtx *args);
static void window_menus_fill(const char *name);
static int window_name_among(const GuiWindowCtx *args);
static int window_item_disabled(const CommandLineItem *item);
static int window_item_checked(const CommandLineItem *item);
static void window_reader_menus_read(const GuiWindowCtx *args);
static void window_reader_bar_follow(const GuiWindowCtx *args);
static unsigned int window_tab_at(const GuiWindowCtx *args);
static void window_clipboard_put(const GuiWindowCtx *args);
static int window_row_folder(const GuiWindowCtx *args);
static void window_files_pasted(const GuiWindowCtx *args);
static void window_files_compared(const GuiWindowCtx *args);
static void window_rename_accepted(const GuiWindowCtx *args);
static int window_command_run(const GuiWindowCtx *args);
static int window_command_named(const char *command, const char *const *words, unsigned int count);
static void window_bar_tool_pressed(const GuiWindowCtx *args);
static const char *window_command_keys(const GuiWindowCtx *args);
static void window_menu_chosen(const GuiWindowCtx *args);
static void window_quick_chosen(const GuiWindowCtx *args);
static int window_word_number(const GuiWindowCtx *args);
static void window_hand_track(const GuiWindowCtx *args);
static void window_glide_step(const GuiWindowCtx *args);
static int window_pointer_drive(const GuiWindowCtx *args);
static void window_hit_read(const GuiWindowCtx *args);
static int window_terminal_grip(const GuiWindowCtx *args);
static int window_preview_grip(const GuiWindowCtx *args);
static void window_pointer_track(const GuiWindowCtx *args);
static int window_shift(const GuiWindowCtx *args);
static void window_menus_away(const GuiWindowCtx *args);
static unsigned int window_terminal_hit(const GuiWindowCtx *args);
static void window_view_scroll(const GuiWindowCtx *args);
static void window_key_take(const GuiWindowCtx *args);
static GuiStatus window_status_read(const GuiWindowCtx *args);
static void window_editor_bar_numbers(const GuiWindowCtx *args);
static void window_editor_bar_layout(const GuiWindowCtx *args);
static void window_tabs_bar_numbers(const GuiWindowCtx *args);
static void window_tabs_bar_layout(const GuiWindowCtx *args);
static void window_tabs_follow(const GuiWindowCtx *args);
static int window_editor_menu(const GuiWindowCtx *args);

// The box of the command `name` opened for the words after the first. The first word stays before what the reader
// types. 1 where the box opened
static int window_words_rest_ask(const GuiWindowCtx *args);
static void window_view_result_shown(const GuiWindowCtx *args);
static void window_layout_taken(const GuiWindowCtx *args);

// The commands of the tabs' groups in window.c run with `words`, `count` of them. These are tab-group,
// tab-ungroup, group-fold, group-rename, group-ungroup and group-close. 1, or 0 where `name` is none of them
static int window_group_run(const GuiWindowCtx *args);

// A press on the label of the group of the tab `at`, which folds or unfolds the group
static void window_group_press(const GuiWindowCtx *args);

// The label's menu as the menus' own rows: Fold, Rename, Ungroup and Close. 1, or 0 where the tab `at` has no group
static int window_group_menu(const GuiWindowCtx *args);

// The window, which the menus' answers and the walk's threads reach. Then whether the walk colored a line since the
// window last took the frame, set on the walk's threads. Last, what wakes the view's thread
static WindowWindow *s_window;

static embed_atomic_u32 s_window_colored;

// whether Column Selection Mode is on, as its switch and the settings set it
static int s_window_column_mode;

// The path under the tree that Cut or Copy kept, empty for none, and whether a paste moves it
static char s_window_files_clipboard[PATH_MAX_LEN];

static int s_window_files_clipboard_moves;

// the file under the tree that Select for Compare kept, empty for none
static char s_window_files_compared[PATH_MAX_LEN];

static void (*s_window_woken)(void);

// The frames the window reads for one call: the editor's, each terminal pane's and the second split's. Each is in a
// cell of the call or NULL. Then how deep the window's calls run now. The cells go back as the outermost call returns
typedef struct
{
    void *cell[4];
    unsigned int depth;
} WindowFrames;
static WindowFrames s_frames;

const TopMenuTool g_top_menu_tools[] = {
    {"preferences", "gear", "tool.preferences"},
    {"notifications", "bell", "tool.notifications"},
    {"toolchains", "wrench", "tool.toolchains"},
    {"definitions", "m", "tool.definitions"},
};
const unsigned int g_top_menu_tools_count = sizeof(g_top_menu_tools) / sizeof(g_top_menu_tools[0]);
_Static_assert(sizeof(g_top_menu_tools) / sizeof(g_top_menu_tools[0]) <= TOP_MENU_TOOLS,
               "the bar holds the window's tools");
_Static_assert(TOP_MENU_TOOL_DEFINITIONS < sizeof(g_top_menu_tools) / sizeof(g_top_menu_tools[0]),
               "each place of a bar tool is among the window's bar tools");
// the kinds of the status bar's items, by the numbers that the CLI names them with
const GuiStatusItem g_gui_status_items[] = {
    {NULL, GUI_STATUS_ITEM_LOCK},      {NULL, GUI_STATUS_ITEM_INDENTATION}, {NULL, GUI_STATUS_ITEM_ENCODING},
    {NULL, GUI_STATUS_ITEM_LINE_ENDS}, {NULL, GUI_STATUS_ITEM_SELECTION},   {NULL, GUI_STATUS_ITEM_CURSOR},
    {NULL, GUI_STATUS_ITEM_FOCUS},     {NULL, GUI_STATUS_ITEM_MEMORY},      {NULL, GUI_STATUS_ITEM_PLUGINS},
};
const unsigned int g_gui_status_items_count = sizeof(g_gui_status_items) / sizeof(g_gui_status_items[0]);
_Static_assert((sizeof(g_gui_status_items) / sizeof(g_gui_status_items[0]) == GUI_STATUS_ITEMS) &&
                   (CLI_STATUS_ITEMS == GUI_STATUS_ITEMS),
               "the window's status items fill the layout as the bar starts");

static int window_begin_called(const GuiWindowWokenCfg *args)
{
    VerbaLinea *err_msg = args->err_msg;
    memor.set(&(MemoriaCfg){.dst = args->window, .val = 0, .bytes = sizeof(*args->window)});
    // the block reserved for the largest monitor before any part positions a raster: every raster the window draws is a
    // part of it
    if (!EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = &g_gui_pages, .width = args->display_width,
                    .height = args->display_height))
    {
        mmgr_line_put(err_msg, command_line_message("window.cannot-reserve-memory-block"));
        return 0;
    }
    // the themes' cell lasts until the window ends; with none the window refuses the theme commands
    (void)EMBED_CALL(gui_themes_owner.init, GuiThemesOwnerCfg, .themes = &args->window->themes, .owner = g_view_owner);
    // the reader's plugins folder kept open as one of the program's own files until the window ends
    plugins_watch_start();
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &args->window->palette_own, .scheme = SCHEME_DARK);
    args->window->palette = &args->window->palette_own.colors;
    args->window->raster = &args->window->framebuffer.raster[0];
    EMBED_CALL(gui_editor_table.init, GuiEditorCfg, .editor = &args->window->editor);
    args->window->editor.hints = servers_panels_hints();
    EMBED_CALL(gui_menubar.init, GuiMenubarCfg, .menubar = &args->window->menubar);
    if (!EMBED_CALL(gui_chrome.begin, GuiChromeCfg, .chrome = &args->window->chrome, .tools = g_tools,
                    .tools_count = g_tools_count, .time_ms = clock_milliseconds()))
    {
        mmgr_line_put(err_msg, command_line_message("window.lattice-no-slot-left"));
        return 0;
    }
    EMBED_CALL(gui_pane.side_menu_set, GuiPaneCfg, .side_menu_read = &args->window->chrome.side_menu);
    args->window->frame.top_menu_tools_count = g_top_menu_tools_count;
    args->window->reader_bar_pointed = -1;
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &args->window->icons);
    for (unsigned int at = 0u; at < GUI_PANE_TOOLS; at += 1u)
    {
        EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &args->window->panes[at]);
    }
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &args->window->definitions_pane);
    EMBED_CALL(busy_still_table.init, BusyStillCfg, .busy = &args->window->busy);
    EMBED_CALL(window_pointer.init, PointerCfg, .pointer = &args->window->pointer);
    EMBED_CALL(window_pointer.init, PointerCfg, .pointer = &args->window->dialog_pointer);
    EMBED_CALL(window_pointer.init, PointerCfg, .pointer = &args->window->floated_pointer);
    args->window->floated_tool = SIDE_MENU_NONE;
    for (unsigned int hand = 0u; hand < WINDOW_HANDS; hand += 1u)
    {
        args->window->hands[hand].used = 0;
        args->window->hands[hand].shown = 0;
        args->window->hands[hand].name[0] = '\0';
    }
    args->window->raw_wanted = 0;
    args->window->lock_wanted = 0;
    args->window->relative_x = 0LL;
    args->window->relative_y = 0LL;
    args->window->relative_read_held = 0;
    args->window->sessions_held = 0;
    args->window->macro_held = 0;
    args->window->driven_count = 0u;
    for (unsigned int hand = 0u; hand <= WINDOW_HANDS; hand += 1u)
    {
        args->window->glide[hand].active = 0;
    }
    EMBED_CALL(gui_hover.init, GuiHoverCfg, .hover = &args->window->hover);
    EMBED_CALL(gui_signature.init, GuiSignatureCfg, .signature = &args->window->signature);
    EMBED_CALL(window_tip.init, TipCfg, .tip = &args->window->tip);
    EMBED_CALL(gui_suggest.init, GuiSuggestCfg, .suggest = &args->window->suggest);
    EMBED_CALL(gui_rename.init, GuiRenameCfg, .rename = &args->window->rename);
    EMBED_CALL(gui_rename.init, GuiRenameCfg, .rename = &args->window->remote);
    EMBED_CALL(gui_rename.init, GuiRenameCfg, .rename = &args->window->words);
    if (!EMBED_CALL(window_preferences_begin, GuiWindowCtx, .window = args->window) ||
        !EMBED_CALL(window_background.init, BackgroundCfg, .background_fill = &args->window->dialog_ground,
                    .now_ms = clock_milliseconds()))
    {
        mmgr_line_put(err_msg, command_line_message("window.lattice-no-slot-left"));
        return 0;
    }
    // the dialog's lattice is still until its window shows
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &args->window->dialog_ground, .paused = 1,
               .now_ms = clock_milliseconds());
    EMBED_CALL(window_dialog.init, DialogCfg, .dialog = &args->window->dialog);
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &args->window->glyphs, .faces = &g_gui_faces,
                    .err_msg = err_msg))
    {
        return 0;
    }
    // the font plugins that pass the broker are the chain of pen faces, in the order of the plugins. They draw at the
    // base locale and the pen's whole width. A refused font posts its notice, and the window goes on without it
    _Static_assert(PLUGINS_FONTS <= PEN_FACES, "the window's chain of pen faces holds every font that loads");
    const FontProgram *fonts[PLUGINS_FONTS];
    unsigned int font_count = 0u;
    EMBED_CALL(plugins_font.load, PluginsFontCfg, .programs_out = fonts, .count_out = &font_count);
    (void)EMBED_CALL(glyphs_pen.put, GlyphsPenCfg, .glyphs = &args->window->glyphs, .programs = fonts,
                     .count = font_count, .tag = "", .pen = 100u);
    // no thumb's drag waits for a frame, and the first frame the view passes on sets where the scroll is
    args->window->scroll_drag_top = ~0ULL;
    args->window->scroll_top_sent = ~0ULL;
    args->window->display_width = args->display_width;
    args->window->display_height = args->display_height;
    // the lights placed over the largest monitor, once: a size of the window moves no light
    EMBED_CALL(lights_table.display, LightsCfg, .width = args->display_width, .height = args->display_height);
    return 1;
}

int gui_window_begin(const GuiWindowWokenCfg *args)
{
    window_frames_taken();
    const int answer = window_begin_called(args);
    window_frames_given();
    return answer;
}

void gui_window_end(const GuiWindowCfg *args)
{
    window_frames_given();
    WindowWindow *const window = args->window;
    view_session_save(&(ViewAtCfg){.root = command_line_root()});
    terminal_tabs_end();
    cli_build_snapshots_waited();
    cli_command_job_waited();
    // the job of the pull request's comments ends before the pool closes
    EMBED_CALL(cli_forge_comments.waited, CliForgeCommentsCfg, .at = 0u);
    servers_problems_end();
    servers_panels_end();
    folder_watch_stop();
    plugins_languages_end();
    cli_files_explorer_end();
    comms_pane_end();
    cli_door_macro_close();
    cli_sessions_close();
    comms_end();
    notices_end();
    EMBED_CALL(gui_explorer_theme.set, GuiExplorerThemeCfg, .theme_read = NULL);
    EMBED_CALL(gui_themes_owner.free, GuiThemesOwnerCfg, .themes = &window->themes);
    EMBED_CALL(document_colored.colors_to, DocumentColoredCfg, .colored = NULL, .threaded = 0);
    // the window reads nothing of the views from here on: the map goes back, and the frames stay the views'
    view_map_release(&(ViewMapCfg){.key = NULL});
    window->editor.frame = NULL;
    window->minimap.lines = 0;
    window->terminal.frame[0] = NULL;
    window->terminal.frame[1] = NULL;
    window->hover.panel = NULL;
    window->suggest.panel = NULL;
    window->signature.panel = NULL;
    s_window = NULL;
    // no paint draws into a ground as the window lets its rasters go
    EMBED_CALL(gui_chrome.end, GuiChromeCfg, .chrome = &window->chrome, .time_ms = clock_milliseconds());
    EMBED_CALL(gui_ground.settled, GuiGroundCfg, .ground = &window->dialog_ground);
    EMBED_CALL(window_glyphs.free, GlyphsCfg, .glyphs = &args->window->glyphs);
    for (unsigned int at = 0u; at < ICON_CACHE_ENTRIES; at += 1u)
    {
        if (args->window->icons.entry[at].used)
        {
            args->window->icons.entry[at].mask_bits.cover = NULL;
            args->window->icons.entry[at].used = 0;
        }
    }
    args->window->icons.count = 0u;
    args->window->busy.cell = NULL;
    args->window->busy.cell_bytes = 0ULL;
    args->window->busy.under_saved = 0;
    args->window->busy.displayed = 0;
    EMBED_CALL(window_buttons.init, ButtonsCfg, .buttons = &args->window->tab_buttons);
    args->window->theme_image = (Raster){0};
    args->window->theme_image_path[0] = '\0';
    EMBED_CALL(gui_preferences_view.end, GuiPreferencesViewCfg, .view = &args->window->preferences_view);
    args->window->dialog_raster.pixels = NULL;
    args->window->dialog_raster.width = 0u;
    args->window->dialog_raster.height = 0u;
    EMBED_CALL(window_background.free, BackgroundCfg, .background_fill = &args->window->dialog_ground,
               .now_ms = clock_milliseconds());
    args->window->dialog_ground_raster.pixels = NULL;
    args->window->dialog_ground_raster.width = 0u;
    args->window->dialog_ground_raster.height = 0u;
    args->window->dialog_ground_next = (Raster){0};
    EMBED_CALL(framebuffer_rings.free, FramebufferRingsCfg, .framebuffer = &args->window->framebuffer);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
}

// The tool whose pane the side shows, NULL where none. Then its table of pane, NULL where it has none. Last, the
// pane's own state, one state for each tool
static const Tool *window_tool(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools, which are fewer than the pane states
    return (args->window_read->chrome.side_menu.displayed >= 0)
               ? &g_tools[args->window_read->chrome.side_menu.displayed]
               : NULL;
}

static const GuiPaneTable *window_pane_table(const GuiWindowCtx *args)
{
    const Tool *const tool = window_tool(args);
    return (tool != NULL) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = tool->name) : NULL;
}

static GuiPane *window_pane(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools
    return &args->window->panes[(args->window->chrome.side_menu.displayed >= 0)
                                    ? (unsigned int)args->window->chrome.side_menu.displayed
                                    : 0u];
}

static const GuiPane *window_pane_read(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools
    return &args->window_read->panes[(args->window_read->chrome.side_menu.displayed >= 0)
                                         ? (unsigned int)args->window_read->chrome.side_menu.displayed
                                         : 0u];
}

// The footer tool whose pane is in the panel at the work's foot, NULL where none is. Then its foot table. Last, the
// pane's own state, one state for each tool
static const GuiPaneTable *window_foot_table(const GuiWindowCtx *args)
{
    const int at = args->window_read->chrome.side_menu.foot;
    // the tool is among the tools
    const GuiPaneTable *const table =
        (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_tools[at].name) : NULL;
    return ((table != NULL) &&
            (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &args->window_read->chrome.side_menu,
                        .at = (unsigned int)at) == TOOL_DOCK_BOTTOM))
               ? table
               : NULL;
}

// The tool whose pane is in the side at the right of the work, NULL where none is. Then its pane
static const GuiPaneTable *window_right_table(const GuiWindowCtx *args)
{
    const int at = args->window_read->chrome.side_menu.right;
    // the tool is among the tools
    const GuiPaneTable *const table =
        (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_tools[at].name) : NULL;
    return ((table != NULL) &&
            (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &args->window_read->chrome.side_menu,
                        .at = (unsigned int)at) == TOOL_DOCK_RIGHT))
               ? table
               : NULL;
}

static GuiPane *window_right_pane(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window
                ->panes[(args->window->chrome.side_menu.right >= 0) ? (unsigned int)args->window->chrome.side_menu.right
                                                                    : 0u];
}

static const GuiPane *window_right_pane_read(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window_read->panes[(args->window_read->chrome.side_menu.right >= 0)
                                         ? (unsigned int)args->window_read->chrome.side_menu.right
                                         : 0u];
}

static GuiPane *window_foot_pane(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window
                ->panes[(args->window->chrome.side_menu.foot >= 0) ? (unsigned int)args->window->chrome.side_menu.foot
                                                                   : 0u];
}

static const GuiPane *window_foot_pane_read(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window_read->panes[(args->window_read->chrome.side_menu.foot >= 0)
                                         ? (unsigned int)args->window_read->chrome.side_menu.foot
                                         : 0u];
}

// The Definitions pane's table where its column shows, NULL where it does not
static const GuiPaneTable *window_definitions_table(const GuiWindowCtx *args)
{
    return args->window_read->frame.definitions_displayed ? &gui_definitions_table : NULL;
}

// the table of the tool in the floated window, NULL where no tool floats
static const GuiPaneTable *window_floated_table(const GuiWindowCtx *args)
{
    const int at = args->window_read->floated_tool;
    // the floated tool is among the tools
    return (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_tools[at].name) : NULL;
}

// The definitions read again where the word under the displayed view's cursor moved, while their column shows. They
// also read again as a command's job ends, which can write the bridge. Rows that changed draw anew, and the Write
// button draws anew as a job starts and ends
static void window_definitions_follow(const GuiWindowCtx *args)
{
    if (!args->window->frame.definitions_displayed)
    {
        return;
    }
    const int runs = EMBED_CALL(cli_command_job.runs, CliCommandJobCfg, .name = NULL);
    const int ended = args->window->definitions_job && !runs;
    args->window->pending = (runs != args->window->definitions_job) || args->window->pending;
    args->window->definitions_job = runs;
    const int displayed = editor_view_displayed();
    // the view displayed is among the views: its key and path copied out of the views table
    char displayed_key[NAME_MAX_LEN];
    char displayed_path[PATH_MAX_LEN];
    const int named = (displayed >= 0) &&
                      editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = displayed_key}) &&
                      view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path});
    if (EMBED_CALL(cli_definitions.read, CliDefinitionsCfg, .root = command_line_root(),
                   .key = named ? displayed_key : NULL, .path = named ? displayed_path : NULL, .again = ended))
    {
        args->window->definitions_pane.scroll = 0u;
        args->window->definitions_pane.pointed = GUI_PANE_NONE;
        args->window->pending = 1;
    }
}

// The definitions' column shown where it does not show, else taken away. The frame positions the work's inside again,
// and the view takes the editor's new size. The column shown reads the definitions of the displayed view
static void window_definitions_toggle(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    EMBED_CALL(frame_displayed.definitions, FrameDisplayedCfg, .frame = &window->frame,
               .displayed = !window->frame.definitions_displayed);
    if (window->chrome.stage != NULL)
    {
        window->chrome.stages_stale = 1;
        EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
    }
    EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &window->definitions_pane);
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
    window->pending = 1;
}

// Whether the pane of `table_read` is in sight. It is where its tool's window is the side's and the side is open. It is
// also where its tool's pane is in the panel at the foot, or in the side at the right
static int window_table_displayed(const GuiWindowCtx *args)
{
    return ((window_pane_table(args) == args->table_read) && !args->window_read->chrome.side_menu.collapsed) ||
           (window_foot_table(args) == args->table_read) || (window_right_table(args) == args->table_read);
}

// the rows the editor shows, and the columns
EMBED_INLINE unsigned int window_rows(const GuiWindowCtx *args)
{
    const int line_height = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE,
                                       .scale = args->window_read->frame.scale);
    const int rows = (line_height > 0) ? args->window_read->frame.editor.height / line_height : 0;
    // the count takes in rows only where there is capacity for them
    return (rows > 0) ? (unsigned int)rows : 0u;
}

EMBED_INLINE unsigned int window_columns(const GuiWindowCtx *args)
{
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = args->window->frame.scale);
    const float cell =
        EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = &args->window->glyphs, .size = size);
    const int gutter =
        EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg, .editor_read = &args->window->editor,
                   .cell = cell, .scale = args->window->frame.scale);
    const float pixel_width = (float)(args->window->frame.editor.width - gutter);
    // the count takes in columns only where there is capacity for them
    return ((cell > 0.0f) && (pixel_width > 0.0f)) ? (unsigned int)(pixel_width / cell) : 0u;
}

// the lines the editor shows, with the fraction of the last
static float window_on_screen(const GuiWindowCtx *args)
{
    const int line_height = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE,
                                       .scale = args->window_read->frame.scale);
    return (line_height > 0) ? (float)args->window_read->frame.editor.height / (float)line_height : 0.0f;
}

// the key of the view displayed, copied into the window thread's own buffer, NULL for none
static char s_displayed_key[NAME_MAX_LEN];

static const char *window_displayed_key(const GuiWindowCtx *args)
{
    (void)args;
    const int displayed = editor_view_displayed();
    // the view displayed is among the views
    return ((displayed >= 0) &&
            editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = s_displayed_key}))
               ? s_displayed_key
               : NULL;
}

// The frame of the view under `key` read into a cell of this call, the cell into `*cell_out`. Returns the frame, or
// NULL where the view keeps none or no cell is there to take
static const ViewFrame *window_frame_read(const char *key, void **cell_out)
{
    *cell_out = NULL;
    const unsigned long long bytes = view_frame_bytes(&(ViewAtCfg){.key = key});
    void *const cell = (bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(bytes, g_view_owner) : NULL;
    const ViewFrame *const frame =
        (cell != NULL) ? view_frame_read(&(ViewAtCfg){.key = key, .frame_out = cell, .capacity = bytes}) : NULL;
    if (frame == NULL)
    {
        g_platform_guard->buf_release(cell, g_view_owner);
        return NULL;
    }
    *cell_out = cell;
    return frame;
}

// The editor's frame read anew for the view on display, in place of the one the call read before
static void window_editor_frame_read(const GuiWindowCtx *args)
{
    g_platform_guard->buf_release(s_frames.cell[0], g_view_owner);
    s_frames.cell[0] = NULL;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    args->window->editor.frame = (key != NULL) ? window_frame_read(key, &s_frames.cell[0]) : NULL;
}

// the key of the view of the editor's second split, copied into the window thread's own buffer, NULL for none
static char s_beside_key[NAME_MAX_LEN];

static const char *window_beside_key(const GuiWindowCtx *args)
{
    (void)args;
    const int beside = view_beside();
    // the view beside is among the views
    return ((beside >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)beside, .key_out = s_beside_key}))
               ? s_beside_key
               : NULL;
}

// The frame of the view of the editor's second split read anew, in place of the one the call read before. There is
// none while the split has no rectangle
static void window_beside_frame_read(const GuiWindowCtx *args)
{
    g_platform_guard->buf_release(s_frames.cell[3], g_view_owner);
    s_frames.cell[3] = NULL;
    const char *const key = (args->window->frame.split.width > 0)
                                ? EMBED_CALL(window_beside_key, GuiWindowCtx, .window = args->window)
                                : NULL;
    args->window->beside.frame = (key != NULL) ? window_frame_read(key, &s_frames.cell[3]) : NULL;
}

// The frame of the terminal's pane `at` read anew where the pane has one, in place of the one the call read before
EMBED_INLINE void window_terminal_frame_read(const GuiWindowCtx *args)
{
    GuiTerminal *const terminal = &args->window->terminal;
    g_platform_guard->buf_release(s_frames.cell[1u + args->at], g_view_owner);
    s_frames.cell[1u + args->at] = NULL;
    terminal->frame[args->at] = terminal->framed[args->at]
                                    ? window_frame_read(terminal->view[args->at].key, &s_frames.cell[1u + args->at])
                                    : NULL;
}

// A call of the window begins: the outermost call reads the frames of the editor, of the terminal's panes and of the
// second split
static void window_frames_taken(void)
{
    if (s_window == NULL)
    {
        return;
    }
    s_frames.depth += 1u;
    if (s_frames.depth == 1u)
    {
        EMBED_CALL(window_editor_frame_read, GuiWindowCtx, .window = s_window);
        EMBED_CALL(window_terminal_frame_read, GuiWindowCtx, .window = s_window, .at = 0u);
        EMBED_CALL(window_terminal_frame_read, GuiWindowCtx, .window = s_window, .at = 1u);
        EMBED_CALL(window_beside_frame_read, GuiWindowCtx, .window = s_window);
    }
}

// A call of the window ends: as the outermost call ends, every frame it read goes back and no frame stays
static void window_frames_given(void)
{
    s_frames.depth = (s_frames.depth != 0u) ? s_frames.depth - 1u : 0u;
    if (s_frames.depth != 0u)
    {
        return;
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        g_platform_guard->buf_release(s_frames.cell[at], g_view_owner);
        s_frames.cell[at] = NULL;
    }
    if (s_window != NULL)
    {
        s_window->editor.frame = NULL;
        s_window->terminal.frame[0] = NULL;
        s_window->terminal.frame[1] = NULL;
        s_window->beside.frame = NULL;
    }
}

// The terminal read again of its tabs: the panel and its panes. Then each pane's frame of its tab's text and the table
// of its runs' tokens, taken anew in place of those it gave back
static void window_terminal_take(const GuiWindowCtx *args)
{
    GuiTerminal *const terminal = &args->window->terminal;
    terminal->panel = terminal_tabs_panel();
    for (unsigned int view = 0u; view < 2u; view += 1u)
    {
        const int displayed = terminal_tabs_view(&(TerminalTabsCfg){.view = view, .out = &terminal->view[view]});
        const char *const key = displayed ? terminal->view[view].key : NULL;
        terminal->framed[view] = (key != NULL) && (view_frame_build(&(ViewAtCfg){.key = key}) != 0ULL);
        EMBED_CALL(window_terminal_frame_read, GuiWindowCtx, .window = args->window, .at = view);
    }
    args->window->pending = 1;
}

// The columns and rows of each of the terminal's screens on display go to its tabs, where they moved. A screen that
// comes back on display passes them again as it shows
EMBED_INLINE void window_terminal_resize(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    int sized = 0;
    // the floated terminal's screens are in its own window's frame
    const WindowFrame *const frame = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window)
                                         ? &window->floated_frame
                                         : &window->frame;
    for (unsigned int view = 0u; view < 2u; view += 1u)
    {
        unsigned int columns = 0u;
        unsigned int rows = 0u;
        const int displayed =
            EMBED_CALL(gui_terminal.size, GuiTerminalCfg, .terminal_read = &window->terminal, .frame = frame,
                       .glyphs = &window->glyphs, .view = view, .columns = &columns, .rows = &rows);
        if (displayed && ((columns != window->terminal_columns[view]) || (rows != window->terminal_rows[view])))
        {
            terminal_tabs_size(&(TerminalTabsCfg){.view = view, .columns = columns, .rows = rows});
            sized = 1;
        }
        window->terminal_columns[view] = columns;
        window->terminal_rows[view] = rows;
    }
    if (sized)
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
    }
}

// The data of each pane in sight read anew on `event`, one of the pane's events, for the tree and the view displayed.
// The floated tool's pane is in sight in its own window. A pane's table reads on the events that change its data and
// no other. With `on` 1 only the tokens changed and the text did not. Then the changes against the last commit stay as
// the last read left them
static void window_pane_read_event(const GuiWindowCtx *args)
{
    const GuiPaneTable *const tables[5] = {
        EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = args->window),
        EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window),
        EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = args->window),
        EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = args->window),
        EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = args->window)};
    const int displayed = editor_view_displayed();
    // the view displayed is among the views: its key and path copied out of the views table
    char displayed_key[NAME_MAX_LEN];
    char displayed_path[PATH_MAX_LEN];
    const int named = (displayed >= 0) &&
                      editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = displayed_key}) &&
                      view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path});
    const char *const key = named ? displayed_key : NULL;
    const char *const path = named ? displayed_path : NULL;
    for (unsigned int at = 0u; at < sizeof(tables) / sizeof(tables[0]); at += 1u)
    {
        if (tables[at] == NULL)
        {
            continue;
        }
        EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = tables[at], .event = args->event, .root = command_line_root(),
                   .key = key, .path = path);
    }
    // the view displayed or saved: its changes against the last commit, which the gutter marks, and its crumbs at the
    // cursor
    if ((args->event == GUI_PANE_VIEW) || (args->event == GUI_PANE_SAVED))
    {
        Position cursor = {0ULL, 0ULL};
        if (key != NULL)
        {
            (void)view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor, .anchor = NULL});
        }
        if (!args->on && (key != NULL) && (path != NULL))
        {
            // A worker reads the file as the last commit has it from git, and stores it beside the text. The gutter's
            // marks and the change peek use it
            cli_git_head_later(&(CliGitRootPathKeyCfg){.root = command_line_root(), .path = path, .key = key});
        }
        EMBED_CALL(cli_crumbs.read, CliCrumbsCfg, .key = key, .path = path, .line = cursor.line);
    }
}

// every view with changes not saved saved, as a pane's action asks before it runs the tree's code

EMBED_INLINE void window_scroll_damage(const GuiWindowCtx *args);

// a line's height and a cell's width of the editor's code, in pixels at the frame's scale, into `line_out` and
// `cell_out`
static void window_scroll_units(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    *args->line_out =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = window->frame.scale);
    *args->cell_out =
        EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = (Glyphs *)&window->glyphs, .size = size);
}

// The scroll put where the frame the view passed on is, where the view moved on its own. A key, find or the map moved
// its top line or its first cell column. The scroll stays there, on a whole line and a whole cell
EMBED_INLINE void window_scroll_adopt(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const ViewFrame *const frame = window->editor.frame;
    if ((frame == NULL) || ((frame->top == window->scroll_top_sent) && (frame->left == window->scroll_left_sent)))
    {
        return;
    }
    int line = 0;
    float cell = 0.0f;
    EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
    window->scroll_down = (double)frame->top * (double)line;
    window->scroll_down_to = window->scroll_down;
    window->scroll_across = (double)frame->left * (double)cell;
    window->scroll_across_to = window->scroll_across;
    window->scroll_top_sent = frame->top;
    window->scroll_left_sent = frame->left;
    window->scroll_moving = 0;
    window->editor.scroll_y = 0;
    window->editor.scroll_x = 0.0f;
}

// The displayed view's frame and map taken anew in place of those it gave back, and its names table's count read.
// Then the displayed pane's data where the view's change reaches it. `edited` is 1 where the text changed, which the
// map's lines show no more. A take where the view only scrolled, `on` 1, marks the scroll's part of the frame changed.
// Any other take owes a frame whole
EMBED_INLINE void window_map_span(const GuiWindowCtx *args);

// The palette of the language plugin the view under `key` opens in, loaded as the window's tokens. The window reads it
// again only as the view displayed changes. A view of no language, or none, leaves the window with no tokens
static void window_tokens_load(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const key = (args->key != NULL) ? args->key : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = window->tokens_key, .other = key, .cap = sizeof(window->tokens_key)}))
    {
        return;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = window->tokens_key,
                      .src = key,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = sizeof(window->tokens_key)}) + 1ULL});
    EMBED_CALL(window_palette_own.tokens_clear, PaletteOwnCfg, .own = &window->palette_own);
    window->tokens_id[0] = '\0';
    char path[PATH_MAX_LEN];
    if ((key[0] == '\0') || !EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = key, .path_out = path) ||
        (path[0] == '\0'))
    {
        return;
    }
    const int known = EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path,
                                 .id_out = window->tokens_id);
    if (known)
    {
        (void)EMBED_CALL(plugins_id_each.palette_each, PluginsIdEachCfg, .id = window->tokens_id,
                         .each = gui_preferences_view_token_each, .context = &window->palette_own);
        // the language's tokens, one concern, put in the colors of the scheme once each token is in
        EMBED_CALL(window_palette_own.tokens_place, PaletteOwnCfg, .own = &window->palette_own);
    }
    else
    {
        window->tokens_id[0] = '\0';
    }
}

// The view of the second split takes the split's rows and columns where they moved, or where another view went
// there. A view in both splits keeps the size of the editor. Then the view builds its frame, and the window reads the
// frame and the names of its colors
static void window_beside_take(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const shown = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char displayed_key[NAME_MAX_LEN];
    displayed_key[0] = '\0';
    if (shown != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = displayed_key,
                                .src = shown,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = shown, .cap = NAME_MAX_LEN - 1u}) + 1u});
    }
    const char *const key =
        (window->frame.split.width > 0) ? EMBED_CALL(window_beside_key, GuiWindowCtx, .window = window) : NULL;
    if (key == NULL)
    {
        window->beside_sized = -1;
        EMBED_CALL(window_beside_frame_read, GuiWindowCtx, .window = window);
        return;
    }
    const int own = !cellul.eq(&(CatenaFinitaCfg){.src = key, .other = displayed_key, .cap = NAME_MAX_LEN});
    const int line_height =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = window->frame.scale);
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell =
        EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = &window->glyphs, .size = size);
    const int gutter = EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                  .editor_read = &window->beside, .cell = cell, .scale = window->frame.scale);
    const int rows = (line_height > 0) ? (window->frame.split.height / line_height) : 0;
    const float across = (float)(window->frame.split.width - gutter);
    // each count takes in rows and columns only where there is room for them
    const unsigned int row_count = (rows > 0) ? (unsigned int)rows : 0u;
    const unsigned int column_count = ((cell > 0.0f) && (across > 0.0f)) ? (unsigned int)(across / cell) : 0u;
    const int beside = view_beside();
    if (own && ((beside != window->beside_sized) || (row_count != window->beside_rows) ||
                (column_count != window->beside_columns)))
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const ViewInput sized = {.type = VIEW_SIZE, .rows = row_count, .columns = column_count};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &sized, .err_msg = &err_msg);
        window->beside_sized = beside;
        window->beside_rows = row_count;
        window->beside_columns = column_count;
    }
    window->beside_sized = own ? window->beside_sized : -1;
    if (own)
    {
        (void)view_frame_build(&(ViewAtCfg){.key = key});
    }
    EMBED_CALL(window_beside_frame_read, GuiWindowCtx, .window = window);
    memor.cpy(&(MemoriaCfg){.dst = window->beside.names_key,
                            .src = key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = NAME_MAX_LEN - 1u}) + 1u});
    window->beside.names_count =
        EMBED_CALL(document_names.count, DocumentNamesCfg, .key = key, .serial = &window->beside.names_serial);
    // The second split shows spaces, a block selection and the colors of pairs as the editor shows them. The
    // formatter's line width is the width of the file on display, and it shows only where the two splits show that
    // file
    window->beside.whitespace = window->editor.whitespace;
    window->beside.column = window->editor.column;
    window->beside.margin_line = !own && window->editor.margin_line;
    window->beside.margin = window->editor.margin;
    window->beside.pairs = window->editor.pairs;
}

// The split laid out again where the views of its two halves moved. A view beside the one on display opens the split
// to the right, unless the split is open already. Where the two views traded places, the editor takes the other half,
// and the keys go there with it. No view beside shuts the split
static void window_split_follow(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int displayed = editor_view_displayed();
    const int beside = view_beside();
    if ((displayed == window->split_displayed_seen) && (beside == window->split_beside_seen))
    {
        return;
    }
    const int traded = (beside >= 0) && (displayed != beside) && (displayed == window->split_beside_seen) &&
                       (beside == window->split_displayed_seen);
    window->split_displayed_seen = displayed;
    window->split_beside_seen = beside;
    const int open = (window->frame.split_mode != FRAME_SPLIT_OFF) ? window->frame.split_mode : FRAME_SPLIT_RIGHT;
    const int mode = (beside >= 0) ? open : FRAME_SPLIT_OFF;
    const int second = (beside >= 0) && (traded ? !window->frame.split_second : window->frame.split_second);
    if ((mode != window->frame.split_mode) || (second != window->frame.split_second))
    {
        EMBED_CALL(frame_displayed.split, FrameDisplayedCfg, .frame = &window->frame, .displayed = mode,
                   .second = second);
        if (window->chrome.stage != NULL)
        {
            window->chrome.stages_stale = 1;
            EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
        }
        EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
    }
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
}

// The keys go to the other half of the split, where the split is open. Two views trade places, and the editor takes
// the other half. One view in both halves stays, and only the editor moves
static void window_split_move(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int beside = view_beside();
    if (beside < 0)
    {
        return;
    }
    if (beside != editor_view_displayed())
    {
        view_beside_swap();
        EMBED_CALL(window_split_follow, GuiWindowCtx, .window = window);
        return;
    }
    EMBED_CALL(frame_displayed.split, FrameDisplayedCfg, .frame = &window->frame, .displayed = window->frame.split_mode,
               .second = !window->frame.split_second);
    EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
}

static void window_view_take(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    EMBED_CALL(window_tokens_load, GuiWindowCtx, .window = window, .key = key);
    const int displayed = editor_view_displayed();
    // the rest auto save waits out starts at an edit of the text; a view that only scrolled or colored retains its text
    if (args->edited && !args->on)
    {
        window->edited_ms = clock_milliseconds();
    }
    // A view that only scrolled keeps its text, its cursor and its file. The panes, the changes against the last
    // commit and the crumbs stay as the last read left them. `on` 1 says the view only scrolled. A view that kept its
    // text and its file keeps its changes against the last commit, and the pane read leaves them as they are
    if (!args->on || (displayed != window->view_displayed))
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW,
                   .on = !args->edited && (displayed == window->view_displayed));
    }
    if (displayed != window->view_displayed)
    {
        // another file displayed: the map is anew beside it, at the editor's size
        window->view_displayed = displayed;
        window->map_known = 0;
        // the scroll takes the place the other file's view is at
        window->scroll_top_sent = ~0ULL;
        EMBED_CALL(gui_minimap.clear, GuiMinimapCfg, .map = &window->minimap);
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const ViewInput sized = {.type = VIEW_SIZE, .rows = window->rows, .columns = window->columns};
        if (key != NULL)
        {
            (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &sized, .err_msg = &err_msg);
        }
    }
    if (key != NULL)
    {
        (void)view_frame_build(&(ViewAtCfg){.key = key});
    }
    EMBED_CALL(window_editor_frame_read, GuiWindowCtx, .window = window);
    // The names and the map's colors move only as the text's colors move. The window reads them again where the text
    // or its colors serial moved since the last read. They stay as they are where only the frame moved
    const unsigned int colors = (window->editor.frame != NULL) ? window->editor.frame->colors_serial : 0u;
    const int recolored =
        (key == NULL) || (window->editor.frame == NULL) || (colors != window->colors_serial) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = window->colors_key, .other = key, .cap = sizeof(window->colors_key)});
    if (recolored)
    {
        window->editor.names_key[0] = '\0';
        if (key != NULL)
        {
            memor.cpy(
                &(MemoriaCfg){.dst = window->editor.names_key,
                              .src = key,
                              .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = NAME_MAX_LEN - 1u}) + 1u});
        }
        window->editor.names_count = (key != NULL) ? EMBED_CALL(document_names.count, DocumentNamesCfg, .key = key,
                                                                .serial = &window->editor.names_serial)
                                                   : 0u;
    }
    if (args->edited || recolored || !window->minimap.lines || (key == NULL))
    {
        // the map goes again into the cell the view keeps, and the cell goes back only where no text shows
        const int placed =
            (key != NULL) && window->map_known &&
            view_map_place(&(ViewMapCfg){.key = key, .first = window->map_first, .last = window->map_last});
        if (!placed)
        {
            view_map_release(&(ViewMapCfg){.key = NULL});
        }
        window->minimap.lines = placed;
    }
    window->colors_serial = colors;
    window->colors_key[0] = '\0';
    if (key != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = window->colors_key,
                                .src = key,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = NAME_MAX_LEN - 1u}) + 1u});
    }
    window->recolored = recolored;
    // the map's lines follow the view: a frame that moved the map's first row takes the lines it now is for
    EMBED_CALL(window_map_span, GuiWindowCtx, .window = window);
    EMBED_CALL(window_scroll_adopt, GuiWindowCtx, .window = window);
    // Every frame the view answers shows the caret through the input rest. Its blink begins after the rest, and the
    // caret stays on display while the keys go.
    window->caret_blink_start_ms = clock_milliseconds() + GUI_CARET_INPUT_REST_MS;
    // The second split reads its view again, and a scroll draws it again, for a view that both splits show scrolls
    // in both
    EMBED_CALL(window_beside_take, GuiWindowCtx, .window = window);
    if (args->on)
    {
        EMBED_CALL(window_scroll_damage, GuiWindowCtx, .window = window);
        EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = window->frame.split);
    }
    else
    {
        window->pending = 1;
    }
}

// The smallest rectangle that holds the rectangles `caret` and `other`, where an empty one adds nothing
EMBED_INLINE Rect window_rect_join(const GuiWindowCtx *args)
{
    const Rect add = args->caret;
    const Rect had = args->other;
    if ((add.width <= 0) || (add.height <= 0))
    {
        return had;
    }
    if ((had.width <= 0) || (had.height <= 0))
    {
        return add;
    }
    const int left = (had.x < add.x) ? had.x : add.x;
    const int top = (had.y < add.y) ? had.y : add.y;
    const int right = ((had.x + had.width) > (add.x + add.width)) ? (had.x + had.width) : (add.x + add.width);
    const int foot = ((had.y + had.height) > (add.y + add.height)) ? (had.y + had.height) : (add.y + add.height);
    return (Rect){left, top, right - left, foot - top};
}

// The rectangle `caret` joined to the frame's changes, where an empty one adds nothing. Their union is the smallest
// rectangle that holds both
static void window_damage_add(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    window->damage = EMBED_CALL(window_rect_join, GuiWindowCtx, .caret = args->caret, .other = window->damage);
}

// The part of the frame a scroll changes: the editor's text and gutter, its two scrollbars and the map's column
EMBED_INLINE void window_scroll_damage(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->frame;
    const Rect area = {frame->editor.x, frame->editor.y, frame->editor.width + frame->editor_bar.width,
                       frame->editor.height + frame->editor_bar_across.height};
    EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = area);
    EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = frame->map);
}

// The scroll sent toward `down` and `across` pixels. Across stays inside the grid, from its first cell column to where
// the widest line's last columns fill the view. Down has no bound here: the view stops the rows at the text's ends.
// With `on` 0 the scroll is there at the next frame, with no ease
static void window_scroll_to(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const ViewFrame *const frame = window->editor.frame;
    int line = 0;
    float cell = 0.0f;
    EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
    const unsigned long long widest = (frame != NULL) ? frame->widest : 0ULL;
    const double max_across = (widest > window->columns) ? ((double)(widest - window->columns) * (double)cell) : 0.0;
    window->scroll_down_to = args->down;
    // a scroll that the code asks for ends a flick, and the wheel gives the next flick its speed after this call
    window->flick_down = 0.0;
    const double below_max = (args->across > max_across) ? max_across : args->across;
    window->scroll_across_to = (args->across < 0.0) ? 0.0 : below_max;
    if (!args->on)
    {
        window->scroll_down = window->scroll_down_to;
        window->scroll_across = window->scroll_across_to;
    }
    if (!window->scroll_moving)
    {
        window->scroll_stepped_ms = clock_milliseconds();
    }
    window->scroll_moving = 1;
    EMBED_CALL(window_scroll_damage, GuiWindowCtx, .window = window);
}

// One way of the scroll stepped by the share `share` of its distance. It stops once it is within GUI_SCROLL_STILL of a
// pixel of where it goes. Returns 1 where it still moves
EMBED_INLINE int window_scroll_toward(const GuiWindowCtx *args)
{
    *args->position += (args->to - *args->position) * args->share;
    if (arith_abs(args->to - *args->position) < GUI_SCROLL_STILL)
    {
        *args->position = args->to;
        return 0;
    }
    return 1;
}

// The pixels of the autoscroll's distance `distance` past GUI_AUTOSCROLL_REST_PIXELS, its sign kept: 0 inside them
static int window_autoscroll_past(const GuiWindowCtx *args)
{
    const int distance = args->x;
    if (distance > GUI_AUTOSCROLL_REST_PIXELS)
    {
        return distance - GUI_AUTOSCROLL_REST_PIXELS;
    }
    return (distance < -GUI_AUTOSCROLL_REST_PIXELS) ? (distance + GUI_AUTOSCROLL_REST_PIXELS) : 0;
}

// One step of the autoscroll at a frame. The pointer's distance from the press point, down and across apart, past
// GUI_AUTOSCROLL_REST_PIXELS, sets the speed each way: GUI_AUTOSCROLL_PIXELS_A_SECOND for each pixel. The scroll goes
// toward the side of the press point the pointer is on, by the time since the last step. The scroll's own step eases
// it there and sends the rows crossed. An autoscroll with no editor ends
EMBED_INLINE void window_autoscroll_step(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (!window->autoscroll)
    {
        return;
    }
    if (window->editor.frame == NULL)
    {
        window->autoscroll = 0;
        return;
    }
    const unsigned long long now_ms = clock_milliseconds();
    const unsigned long long since_ms = now_ms - window->autoscroll_stepped_ms;
    window->autoscroll_stepped_ms = now_ms;
    const int past_down =
        EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = window->autoscroll_pointer_y - window->autoscroll_y);
    const int past_across =
        EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = window->autoscroll_pointer_x - window->autoscroll_x);
    if ((past_down == 0) && (past_across == 0))
    {
        return;
    }
    const double seconds = (double)since_ms / 1000.0;
    const double down = window->scroll_down_to + ((double)past_down * GUI_AUTOSCROLL_PIXELS_A_SECOND * seconds);
    const double across = window->scroll_across_to + ((double)past_across * GUI_AUTOSCROLL_PIXELS_A_SECOND * seconds);
    EMBED_CALL(window_scroll_to, GuiWindowCtx, .window = window, .on = 1, .down = (down < 0.0) ? 0.0 : down,
               .across = across);
}

// One step of the scroll at a frame. A thumb's drag puts the view at its line and cell column first. Then each way
// moves the share of its distance the time since the last step gives. The view gets the whole rows the scroll crossed
// down, and the cell column it is at across. The editor draws the part of a line past them. Where the view's top does
// not move for rows sent, the text ends there, and the scroll stops on that line
EMBED_INLINE void window_scroll_step(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if (!window->scroll_moving || (key == NULL) || (window->editor.frame == NULL))
    {
        window->scroll_moving = 0;
        return;
    }
    int line = 0;
    float cell = 0.0f;
    EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
    if ((line <= 0) || (cell <= 0.0f))
    {
        window->scroll_moving = 0;
        return;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (window->scroll_drag_top != ~0ULL)
    {
        const ViewInput put = {.type = VIEW_SCROLL, .top = window->scroll_drag_top};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &put, .err_msg = &err_msg);
        window->scroll_drag_top = ~0ULL;
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 1);
        if (window->editor.frame == NULL)
        {
            return;
        }
    }
    const unsigned long long now_ms = clock_milliseconds();
    const unsigned long long since_ms = now_ms - window->scroll_stepped_ms;
    window->scroll_stepped_ms = now_ms;
    const double span = (double)((since_ms < GUI_SCROLL_STEP_MAX_MS) ? since_ms : GUI_SCROLL_STEP_MAX_MS);
    // Once the wheel's turns stop for the gap, a flick moves where the scroll goes by its speed. Friction takes its
    // speed away, and below the stop speed it ends
    if ((window->flick_down != 0.0) && ((now_ms - window->wheel_turned_ms) > GUI_FLICK_GAP_MS))
    {
        window->scroll_down_to += window->flick_down * span;
        window->flick_down *= arith_exp(-span / GUI_FLICK_FRICTION_MS);
        const double size = (window->flick_down < 0.0) ? -window->flick_down : window->flick_down;
        window->flick_down = (size < GUI_FLICK_STOP) ? 0.0 : window->flick_down;
    }
    // the scroll is where it goes at once while the eased scroll is off
    const double share = window->scroll_smooth ? (1.0 - arith_exp(-span / GUI_SCROLL_EASE_MS)) : 1.0;
    const double rows_before = arith_floor(window->scroll_down / (double)line);
    const int down_moves = EMBED_CALL(window_scroll_toward, GuiWindowCtx, .position = &window->scroll_down,
                                      .to = window->scroll_down_to, .share = share);
    const int across_moves = EMBED_CALL(window_scroll_toward, GuiWindowCtx, .position = &window->scroll_across,
                                        .to = window->scroll_across_to, .share = share);
    // a flick that waits for the gap, or goes on, asks for the next step
    window->scroll_moving = down_moves || across_moves || (window->flick_down != 0.0);
    // the rows crossed are few each frame, far inside what a long long represents
    const long long crossed = (long long)(arith_floor(window->scroll_down / (double)line) - rows_before);
    // the cell column is not negative, the scroll across kept at 0 and more
    const unsigned long long left = (unsigned long long)(window->scroll_across / (double)cell);
    if (crossed != 0LL)
    {
        const unsigned long long top_before = editor_view_top(&(ViewAtCfg){.key = key});
        const ViewInput rows = {.type = VIEW_WHEEL, .wheel_rows = crossed, .top = VIEW_WHEEL_UNBOUND};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &rows, .err_msg = &err_msg);
        if (left != window->scroll_left_sent)
        {
            const ViewInput slid = {.type = VIEW_SLIDE, .column = left};
            (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &slid, .err_msg = &err_msg);
        }
        const unsigned long long top_after = editor_view_top(&(ViewAtCfg){.key = key});
        window->scroll_top_sent = top_after;
        window->scroll_left_sent = left;
        if (top_after == top_before)
        {
            // the text ends this way: the scroll stops on the line it was at
            window->scroll_down = rows_before * (double)line;
            window->scroll_down_to = window->scroll_down;
            window->flick_down = 0.0;
            window->scroll_moving = across_moves;
        }
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 1);
    }
    else if (left != window->scroll_left_sent)
    {
        const ViewInput slid = {.type = VIEW_SLIDE, .column = left};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &slid, .err_msg = &err_msg);
        window->scroll_left_sent = left;
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 1);
    }
    // the part of a line and of a cell past the view's top line and first cell column, each less than one of them
    window->editor.scroll_y =
        (int)(window->scroll_down - (arith_floor(window->scroll_down / (double)line) * (double)line));
    window->editor.scroll_x = (float)(window->scroll_across - ((double)left * (double)cell));
    EMBED_CALL(window_scroll_damage, GuiWindowCtx, .window = window);
}

// The editor's size goes to the view displayed, and the count of titles the bar shows goes to the menus, where either
// moved. Then the sizes of the terminal's screens
static void window_view_resize(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    EMBED_CALL(window_terminal_resize, GuiWindowCtx, .window = window);
    const unsigned int rows = EMBED_CALL(window_rows, GuiWindowCtx, .window_read = window);
    const unsigned int columns = window_columns(args);
    const unsigned int titles = menu_titles();
    const unsigned int displayed = (window->menubar.folded_from < titles) ? window->menubar.folded_from : titles;
    const unsigned int folded = window->menubar.folded_from < titles;
    menus_bar(&(MenusCfg){.displayed = displayed, .folded = (int)folded});
    if ((rows == window->rows) && (columns == window->columns))
    {
        return;
    }
    window->rows = rows;
    window->columns = columns;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput sized = {.type = VIEW_SIZE, .rows = rows, .columns = columns};
    if ((key != NULL) &&
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &sized, .err_msg = &err_msg))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 1);
    }
}

// The lines of the map beside the view, taken of the view where they moved. The map's column is whole, away or on
// display, and the window takes the lines either way. A map that comes back draws at once
EMBED_INLINE void window_map_span(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if ((window->editor.frame == NULL) || (window->frame.map_whole.height <= 0))
    {
        return;
    }
    EMBED_CALL(gui_minimap_position.place, GuiMinimapPositionCfg, .map = &window->minimap,
               .place = window->frame.map_whole, .clip = window->frame.map, .scale = window->frame.scale,
               .editor = &window->editor,
               .on_screen = EMBED_CALL(window_on_screen, GuiWindowCtx, .window_read = window));
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    if (!EMBED_CALL(gui_minimap_first.span, GuiMinimapFirstCfg, .map_read = &window->minimap, .first = &first,
                    .last = &last) ||
        (window->map_known && (window->map_first == first) && (window->map_last == last)))
    {
        return;
    }
    window->map_known = 1;
    window->map_first = first;
    window->map_last = last;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const int placed = (key != NULL) && view_map_place(&(ViewMapCfg){.key = key, .first = first, .last = last});
    if (!placed)
    {
        view_map_release(&(ViewMapCfg){.key = NULL});
    }
    window->minimap.lines = placed;
    // the map's column alone draws again, as a change of the frame, and not a whole frame
    EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = window->frame.map);
}

static void window_autohide_layout_called(const GuiWindowAutohideCfg *args)
{
    args->window->pending = 1;
    EMBED_CALL(gui_chrome.layout, GuiChromeCfg, .chrome = &args->window->chrome, .frame = &args->window->frame,
               .palette = args->window->palette, .menubar = &args->window->menubar, .glyphs = &args->window->glyphs,
               .time_ms = args->time_ms);
}

void gui_window_autohide_layout(const GuiWindowAutohideCfg *args)
{
    window_frames_taken();
    window_autohide_layout_called(args);
    window_frames_given();
}

static void window_autohide_layout(const GuiWindowCtx *args)
{
    WindowWindow *window = args->window;
    EMBED_CALL(gui_window_autohide.autohide_layout, GuiWindowAutohideCfg, .window = window,
               .time_ms = clock_milliseconds());
}

// The claim made, as the editor takes the keys, or let go, as they leave it. It is never made while the switch is off.
// The strip's switch makes a claim of the strip alone at all other times
static void window_autohide(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    args->window->pending = EMBED_CALL(gui_chrome.claim, GuiChromeCfg, .chrome = &window->chrome,
                                       .frame = &window->frame, .palette = window->palette, .menubar = &window->menubar,
                                       .glyphs = &window->glyphs, .on = args->on, .time_ms = clock_milliseconds()) ||
                            args->window->pending;
}

// Whether the side is in the work now. It is where the side_menu's tool on display has the side pane as its window, and
// the pane is open. It is also where its width is the width it slides away at
static int window_side_show(const GuiWindowCtx *args)
{
    return EMBED_CALL(window_sides.is, SidesCfg, .sides_read = &args->window_read->chrome.sides,
                      .side_menu_read = &args->window_read->chrome.side_menu, .time_ms = clock_milliseconds());
}

// The terminal read again of its tabs, and the work's inside laid out again with its panel at its foot. The panel is
// open for the terminal, or for a footer tool's pane at the terminal panel's height. A panel that opens comes in from
// the foot unless the window is `starting`. The editor's and the screens' sizes go on where they moved
static void window_terminal(const GuiWindowCtx *args)
{
    EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = args->window);
    const TerminalPanel *const panel = &args->window->terminal.panel;
    const int foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window) != NULL;
    // The floated terminal is in its own window, and the main window has no panel for it. A closed panel ends the float
    const int floated = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = args->window);
    if (floated && !panel->open)
    {
        args->window->floated_tool = SIDE_MENU_NONE;
    }
    // a panel's height in the page's pixels is far inside what an int represents
    const int height = ((panel->open && !floated) || foot) ? (int)panel->height : 0;
    // the bit of the terminal tool is lit while its panel is open
    args->window->chrome.side_menu.window_lit = 0u;
    for (unsigned int at = 0u; at < g_tools_count; at += 1u)
    {
        if (panel->open && cellul.eq(&(CatenaFinitaCfg){.src = g_tools[at].name, .other = "terminal", .cap = 16ULL}))
        {
            args->window->chrome.side_menu.window_lit |= 1u << at;
        }
    }
    if (height != args->window->frame.terminal_height)
    {
        const unsigned long long now_ms = clock_milliseconds();
        if ((args->window->frame.terminal_height == 0) && !args->starting)
        {
            EMBED_CALL(window_docks.show, DocksCfg, .docks = &args->window->chrome.docks,
                       .still = args->window->chrome.motion_still, .time_ms = now_ms);
        }
        EMBED_CALL(frame_displayed.terminal, FrameDisplayedCfg, .frame = &args->window->frame, .height = height,
                   .away = EMBED_CALL(window_docks.away, DocksCfg, .docks_read = &args->window->chrome.docks,
                                      .time_ms = now_ms));
        // a movement under way, or the arrival begun, runs on with the panel as it now is
        if ((args->window->chrome.stage != NULL) ||
            (EMBED_CALL(window_docks.arrive_end_ms, DocksCfg, .docks_read = &args->window->chrome.docks,
                        .time_ms = now_ms) != 0ULL))
        {
            args->window->chrome.stages_stale = 1;
            window_autohide_layout(args);
        }
    }
    args->window->pending = 1;
    window_view_resize(args);
}

// the work's inside positioned again as the side_menu's tool displayed has a side or not, the editor's size passed on
// where it moved
static void window_side(const GuiWindowCtx *args)
{
    const int side = EMBED_CALL(window_side_show, GuiWindowCtx, .window_read = args->window);
    EMBED_CALL(frame_displayed.side, FrameDisplayedCfg, .frame = &args->window->frame, .displayed = side,
               .away = EMBED_CALL(window_sides.away, SidesCfg, .sides_read = &args->window->chrome.sides,
                                  .time_ms = clock_milliseconds()));
    args->window->pending = 1;
    // a movement under way runs on with the side as it now is
    if (args->window->chrome.stage != NULL)
    {
        args->window->chrome.stages_stale = 1;
        window_autohide_layout(args);
    }
    window_view_resize(args);
}

// The side laid out again as the pane's waits show it or close it, or as a preview changes its tool. The displayed
// pane's data reads as it shows
static void window_sides_positioned(const GuiWindowCtx *args)
{
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = args->window, .event = GUI_PANE_DISPLAYED);
    EMBED_CALL(window_side, GuiWindowCtx, .window = args->window);
}

// The open menus closed, as menu.js closes them on a press or the wheel away from them. They also close as the window
// resizes or its keys go to another window
static void window_menus_close(const GuiWindowCtx *args)
{
    if (menus_levels() != 0u)
    {
        menus_close(&(MenusCfg){.level = 0u});
        args->window->pending = 1;
    }
}

static int window_resize_called(const GuiWindowWidthCfg *args)
{
    unsigned int width = args->width;
    unsigned int height = args->height;
    if ((width != args->window->frame.width) || (height != args->window->frame.height))
    {
        EMBED_CALL(window_menus_close, GuiWindowCtx, .window = args->window);
    }
    int system_scale = args->system_scale;
    // the frame takes its place at the zoom's share of the scale the system gives
    args->window->system_scale = system_scale;
    // a percent of a percent is far inside what an int represents
    const int scale =
        (system_scale * (int)EMBED_CALL(gui_preferences_step.preference_zoom_percent, GuiPreferencesStepCfg,
                                        .step = args->window->preferences_view.values.zoom_step)) /
        SCALE_ONE;
    // Every take the size needs comes first, with nothing of the window changed. The rasters come at the first size
    // with capacity for the largest monitor. The base's tile tables come where it has none yet. No take comes from the
    // shared cells at any size after the first. A window past the rasters' capacity, or a take refused, keeps the size
    // it has, whole
    if ((args->window->framebuffer.pages == NULL) &&
        !EMBED_CALL(block_framebuffer.init, BlockFramebufferCfg, .framebuffer = &args->window->framebuffer,
                    .width = width, .height = height))
    {
        return 0;
    }
    if (!EMBED_CALL(frame_buffer_framebuffer.fits, FramebufferCfg, .framebuffer_read = &args->window->framebuffer,
                    .width = width, .height = height))
    {
        return 0;
    }
    if (!EMBED_CALL(gui_chrome.taken, GuiChromeCfg, .chrome = &args->window->chrome, .width = width, .height = height))
    {
        return 0;
    }
    // then the size taken in one step: the rasters, the base's map and the ground at the size, and the frame positioned
    // for it
    (void)EMBED_CALL(block_framebuffer.fit, BlockFramebufferCfg, .framebuffer = &args->window->framebuffer,
                     .width = width, .height = height);
    args->window->displayed = NULL;
    const int positioned =
        EMBED_CALL(gui_chrome.resized, GuiChromeCfg, .chrome = &args->window->chrome, .frame = &args->window->frame,
                   .ground = &args->window->framebuffer.raster[FRAMEBUFFER_BACKGROUND],
                   .ground_next = &args->window->framebuffer.raster[FRAMEBUFFER_BACKGROUND_NEXT],
                   .palette = args->window->palette, .menubar = &args->window->menubar, .glyphs = &args->window->glyphs,
                   .width = width, .height = height, .scale = scale, .time_ms = clock_milliseconds());
    args->window->pending = 1;
    EMBED_CALL(window_view_resize, GuiWindowCtx, .window = args->window);
    return positioned;
}

int gui_window_resize(const GuiWindowWidthCfg *args)
{
    window_frames_taken();
    const int answer = window_resize_called(args);
    window_frames_given();
    return answer;
}

int gui_window_icon(const GuiWindowIconCfg *args)
{
    unsigned int size = args->size;
    // the eye's line at the size, no thinner than a pixel
    const float stroke = LOGO_STROKE * (float)size / LOGO_SIDE;
    const RasterMask *const logo = EMBED_CALL(window_icons.icon, IconsCfg, .icons = &args->window->icons, .name = "eye",
                                              .size = size, .stroke = (stroke < 1.0f) ? 1.0f : stroke);
    if ((logo == NULL) || (logo->cover == NULL) ||
        !EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = args->icon, .width = size, .height = size,
                    .part = BLOCK_ICONS, .segment = args->segment))
    {
        return 0;
    }
    EMBED_CALL(raster_xy_color.stencil, RasterXYColorCfg, .raster = args->icon, .mask_bits = logo,
               .color = args->window->palette->text);
    return 1;
}

// Less motion as the system's wish and the saved setting now ask. The claim's slides go to where they end, and the
// name goes home with no flight. The lattice stays still, and the window owes a frame
static void window_motion_layout(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    EMBED_CALL(gui_chrome.motion, GuiChromeCfg, .chrome = &window->chrome, .frame = &window->frame,
               .palette = window->palette, .menubar = &window->menubar, .glyphs = &window->glyphs,
               .time_ms = clock_milliseconds());
    EMBED_CALL(busy_still_table.still, BusyStillCfg, .busy = &window->busy, .still = window->chrome.motion_still);
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &window->preferences_view.ground,
               .paused = !window->preferences_view.preferences.displayed || window->chrome.lattice_frozen,
               .now_ms = clock_milliseconds());
    window->pending = 1;
}

void gui_window_motion_wish(const GuiWindowReducedCfg *args)
{
    args->window->chrome.motion_system = args->reduced;
    EMBED_CALL(cli_view_commands.motion_still, CliViewCommandsCfg, .on = args->reduced);
    EMBED_CALL(window_motion_layout, GuiWindowCtx, .window = args->window);
}

void gui_window_scheme_wish(const GuiWindowReducedCfg *args)
{
    window_frames_taken();
    WindowWindow *const window = args->window;
    const int changed = (window->scheme_system_light != 0) != (args->light != 0);
    window->scheme_system_light = args->light != 0;
    if (changed && window->scheme_follows)
    {
        EMBED_CALL(window_scheme_apply, GuiWindowCtx, .window = window);
    }
    window_frames_given();
}

static void window_show_called(const GuiWindowDisplayedCfg *args)
{
    EMBED_CALL(gui_chrome.shown, GuiChromeCfg, .chrome = &args->window->chrome, .on = args->displayed,
               .time_ms = clock_milliseconds());
    args->window->pending = args->displayed || args->window->pending;
}

void gui_window_show(const GuiWindowDisplayedCfg *args)
{
    window_frames_taken();
    window_show_called(args);
    window_frames_given();
}

// The caret's ink, 0 or 255. The caret hides while the editor does not have the keys. It shows through the input
// rest before its blink begins. Then it shows for the first half of each blink and hides for the second. It shows
// while no cursor is, while the system asks for less motion, or while another window has the keys.
static unsigned int window_caret_color(const GuiWindowCtx *args)
{
    const unsigned long long now_ms = clock_milliseconds();
    const unsigned long long begun_ms = args->window_read->caret_blink_start_ms;
    if (!args->window_read->editing)
    {
        return 0u;
    }
    if ((args->window_read->editor.frame == NULL) || args->window_read->chrome.motion_still ||
        args->window_read->blurred || (now_ms < begun_ms))
    {
        return 255u;
    }
    return (((now_ms - begun_ms) % GUI_CARET_BLINK_PERIOD_MS) < (GUI_CARET_BLINK_PERIOD_MS / 2ULL)) ? 255u : 0u;
}

// The deadline at which the caret's ink next changes. While the input rest runs, it is the end of the blink's first
// half. After the rest, it is the end of the half of the blink the caret is in. It is 0 while the editor lacks the
// keys, or while no cursor is. It is also 0 while the system asks for less motion, or another window has the keys.
EMBED_INLINE unsigned long long window_caret_deadline_ms(const GuiWindowCtx *args)
{
    const unsigned long long now_ms = clock_milliseconds();
    const unsigned long long begun_ms = args->window_read->caret_blink_start_ms;
    const unsigned long long half_ms = GUI_CARET_BLINK_PERIOD_MS / 2ULL;
    if (!args->window_read->editing || (args->window_read->editor.frame == NULL) ||
        args->window_read->chrome.motion_still || args->window_read->blurred)
    {
        return 0ULL;
    }
    if (now_ms < begun_ms)
    {
        return begun_ms + half_ms;
    }
    return now_ms + half_ms - ((now_ms - begun_ms) % half_ms);
}

static void window_tick_called(const GuiWindowCfg *args)
{
    // the autoscroll moves the scroll first, then the editor's scroll steps once a frame, whatever turned or dragged it
    // since the last
    EMBED_CALL(window_autoscroll_step, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_scroll_step, GuiWindowCtx, .window = args->window);
    const unsigned long long now_ms = clock_milliseconds();
    EMBED_CALL(window_autosave_step, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_trust_answered, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_rights_answered, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_rights_ask, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_plugin_opened, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_plugin_colors_answered, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_plugin_chrome, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_plugin_panels, GuiWindowCtx, .window = args->window);
    // The claim, the side's slide, the panel's arrival, the side pane's waits, the wordmark, the ground and the beads.
    // The tab beads move with the chrome's
    const unsigned int chrome =
        EMBED_CALL(gui_chrome.tick, GuiChromeCfg, .chrome = &args->window->chrome, .frame = &args->window->frame,
                   .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = args->window->palette,
                   .menubar = &args->window->menubar, .buttons_more_read = &args->window->tab_buttons,
                   .menu_open = menus_levels() > 0u, .time_ms = now_ms);
    const int moving = (chrome & GUI_CHROME_MOVING) != 0u;
    if ((chrome & GUI_CHROME_RESTED) != 0u)
    {
        // the slides at rest, the editor's size and the map's span passed on where they moved
        EMBED_CALL(window_view_resize, GuiWindowCtx, .window = args->window);
        EMBED_CALL(window_map_span, GuiWindowCtx, .window = args->window);
    }
    if ((chrome & GUI_CHROME_SIDES) != 0u)
    {
        // the side pane's waits reached: the pane collapsed or displayed again, or a tool's pane displayed as a preview
        EMBED_CALL(window_sides_positioned, GuiWindowCtx, .window = args->window);
    }
    args->window->pending = ((chrome & GUI_CHROME_OWED) != 0u) || args->window->pending;
    // Preferences' own ground while its window shows
    if (args->window->preferences_view.preferences.displayed)
    {
        EMBED_CALL(gui_preferences_view.tick, GuiPreferencesViewCfg, .view = &args->window->preferences_view);
    }
    if (args->window->dialog.displayed)
    {
        args->window->dialog_pending = EMBED_CALL(gui_ground.tick, GuiGroundCfg, .palette = args->window->palette,
                                                  .ground = &args->window->dialog_ground) ||
                                       args->window->dialog_pending;
    }
    // the busy circle as it comes or goes owes a frame whole, and so does the tip as its rest ends
    args->window->pending =
        EMBED_CALL(busy_running.tick, BusyRunningCfg, .busy = &args->window->busy, .now_ms = clock_milliseconds()) ||
        args->window->pending;
    args->window->pending =
        EMBED_CALL(tip_time.tick, TipTimeCfg, .tip = &args->window->tip, .time_ms = now_ms) || args->window->pending;
    // The caret where its ink changed, and the circle where its stage changed. Where nothing else owes a frame, each
    // pays it alone as it draws again, and a frame owed after this tick still pays whole. No caret shows while the
    // view does not draw. A caret under the circle owes the frame whole, as neither knows where the other lies
    const int caret_changed =
        !args->window->chrome.wordmark.exists &&
        (EMBED_CALL(window_caret_color, GuiWindowCtx, .window_read = args->window) != args->window->caret_color);
    const int busy_stepped = args->window->busy.under_saved && !args->window->chrome.off_screen &&
                             (EMBED_CALL(window_busy.stage_at, BusyCfg, .busy_read = &args->window->busy,
                                         .now_ms = clock_milliseconds()) != args->window->busy.stage_drawn);
    const int crossed =
        args->window->busy.under_saved && args->window->editor.caret_saved &&
        !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                    .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->window->busy.under_rect,
                                       .other = args->window->editor.caret_rect));
    const int alone = !args->window->pending && !moving && !crossed;
    // the carets of the other cursors blink with the view's own, and the frame draws them whole
    const int others = (args->window->editor.frame != NULL) && (args->window->editor.frame->others != 0u);
    args->window->caret_alone = caret_changed && alone && !others;
    args->window->busy_alone = busy_stepped && alone;
    args->window->pending =
        args->window->pending || ((caret_changed || busy_stepped) && !alone) || (caret_changed && others);
}

void gui_window_tick(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_tick_called(args);
    window_frames_given();
}

// whether a panel or a menu lies over `caret`, which stops the caret from a draw over them
static int window_caret_cover(const GuiWindowCtx *args)
{
    if ((args->window_read->hover.panel != NULL) &&
        !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                    .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->window_read->hover.rect,
                                       .other = args->caret)))
    {
        return 1;
    }
    if ((args->window_read->suggest.panel != NULL) &&
        !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                    .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->window_read->suggest.rect,
                                       .other = args->caret)))
    {
        return 1;
    }
    if ((args->window_read->signature.panel != NULL) &&
        !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                    .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                       .one = args->window_read->signature.rect, .other = args->caret)))
    {
        return 1;
    }
    const unsigned int levels = menus_levels();
    for (unsigned int level = 0u; (level < levels) && (level < MENUBAR_MENU_LEVELS); level += 1u)
    {
        if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                        .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                           .one = args->window_read->menubar.menu_rect[level], .other = args->caret)))
        {
            return 1;
        }
    }
    return 0;
}

static void window_flip_called(const GuiWindowCfg *args)
{
    args->window->displayed = args->window->raster;
    args->window->raster =
        EMBED_CALL(framebuffer_rings.flip, FramebufferRingsCfg, .framebuffer = &args->window->framebuffer);
}

void gui_window_flip(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_flip_called(args);
    window_frames_given();
}

static Rect window_caret_draw_called(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    window->caret_alone = 0;
    window->caret_color = EMBED_CALL(window_caret_color, GuiWindowCtx, .window_read = window);
    window->editor.caret_color = window->caret_color;
    return EMBED_CALL(gui_editor_raster.caret_redrawn, GuiEditorRasterCfg, .editor = &window->editor,
                      .raster = (window->displayed != NULL) ? window->displayed : window->raster,
                      .palette = window->palette);
}

Rect gui_window_caret_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    const Rect answer = window_caret_draw_called(args);
    window_frames_given();
    return answer;
}

static Rect window_busy_draw_called(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    window->busy_alone = 0;
    return EMBED_CALL(busy_frame.redrawn, BusyFrameCfg, .now_ms = clock_milliseconds(), .busy = &window->busy,
                      .raster = (window->displayed != NULL) ? window->displayed : window->raster);
}

Rect gui_window_busy_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    const Rect answer = window_busy_draw_called(args);
    window_frames_given();
    return answer;
}

// the deadline that set the last wait, its place among gui_window_timeout_ms's deadlines, GUI_WINDOW_WAKES for none
static unsigned int s_timeout_source = GUI_WINDOW_WAKES;

const char *const g_gui_window_wake_names[GUI_WINDOW_WAKES] = {
    "autohide", "scroll", "slide",    "ground",  "preferences", "dialog",   "wordmark", "caret", "sides",
    "busy",     "panels", "terminal", "notices", "menus",       "runs",     "search",   "git",   "preview",
    "comms",    "debug",  "profile",  "tip",     "bead",        "overseer", "glide",    "quick", "grid",
};

unsigned int gui_window_timeout_source(void)
{
    return s_timeout_source;
}

// a stage from now while the window's own pointer or a hand glides, and 0 while none glides
EMBED_INLINE unsigned long long window_glide_due_ms(const GuiWindowCtx *args)
{
    for (unsigned int hand = 0u; hand <= WINDOW_HANDS; hand += 1u)
    {
        if (args->window_read->glide[hand].active)
        {
            return clock_milliseconds() + GUI_STAGE_MS;
        }
    }
    return 0ULL;
}

static unsigned long long window_timeout_ms_called(const GuiWindowInputCfg *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned long long now_ms = clock_milliseconds();
    // the chrome's deadlines, the tab beads with the chrome's beads
    unsigned long long chrome[GUI_CHROME_WAKES];
    EMBED_CALL(gui_chrome.deadlines, GuiChromeCfg, .chrome_read = &window->chrome,
               .buttons_more_read = &window->tab_buttons, .deadlines_out = chrome, .time_ms = now_ms);
    const unsigned long long deadlines[] = {
        chrome[GUI_CHROME_WAKE_CLAIM],
        // the editor's scroll steps at the next frame while it moves or the autoscroll runs
        (window->scroll_moving || window->autoscroll) ? now_ms + 1ULL : 0ULL,
        chrome[GUI_CHROME_WAKE_SLIDE],
        chrome[GUI_CHROME_WAKE_GROUND],
        window->preferences_view.preferences.displayed
            ? EMBED_CALL(background_clock.next_deadline_ms, BackgroundClockCfg,
                         .background_fill = &window->preferences_view.ground, .now_ms = clock_milliseconds())
            : 0ULL,
        window->dialog.displayed ? EMBED_CALL(background_clock.next_deadline_ms, BackgroundClockCfg,
                                              .background_fill = &window->dialog_ground, .now_ms = clock_milliseconds())
                                 : 0ULL,
        chrome[GUI_CHROME_WAKE_WORDMARK],
        EMBED_CALL(window_caret_deadline_ms, GuiWindowCtx, .window_read = window),
        chrome[GUI_CHROME_WAKE_SIDES],
        // the circle's clock stops while the window is off screen, and a wake from a module's thread starts it as any
        // wake does
        window->chrome.off_screen ? 0ULL
                                  : EMBED_CALL(window_busy.next_deadline_ms, BusyCfg, .busy_read = &window->busy,
                                               .now_ms = clock_milliseconds()),
        servers_panels_due_ms(),
        terminal_tabs_next_ms(),
        notices_due_ms(),
        menus_rest_due(),
        EMBED_CALL(cli_runs_pane.deadline_ms, CliRunsPaneCfg, .root = command_line_root(),
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = &gui_runs_table)),
        EMBED_CALL(cli_search_pane.deadline_ms, CliSearchPaneCfg, .at = 0u),
        EMBED_CALL(cli_git_log.deadline_ms, CliGitLogCfg, .at = 0u),
        EMBED_CALL(cli_preview.deadline_ms, CliPreviewCfg, .now_ms = now_ms),
        EMBED_CALL(comms_pane.deadline_ms, CommsPaneCfg,
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = &gui_comms_table)),
        EMBED_CALL(debug_pane_view.deadline_ms, DebugPaneViewCfg, .now_ms = now_ms),
        EMBED_CALL(cli_profile_pane.deadline_ms, CliProfilePaneCfg, .now_ms = now_ms),
        EMBED_CALL(window_tip_read.deadline_ms, TipReadCfg, .tip_read = &window->tip),
        chrome[GUI_CHROME_WAKE_BEAD],
        // the overseer's next tick while it has a record, or the next half blink while a dot blinks
        EMBED_CALL(cli_overseer.due_ms, CliOverseerCfg, .now_ms = now_ms),
        EMBED_CALL(window_glide_due_ms, GuiWindowCtx, .window_read = window),
        // the quick open asks for its rows again while the read of the tree runs
        EMBED_CALL(cli_quick.deadline_ms, CliQuickCfg, .at = 0u),
        // the Database tool's grid reads the rows the view reaches
        EMBED_CALL(cli_db_grid_step.deadline_ms, CliDbGridStepCfg, .now_ms = now_ms),
    };
    _Static_assert((sizeof(deadlines) / sizeof(deadlines[0])) == GUI_WINDOW_WAKES,
                   "each deadline of the window needs its name in g_gui_window_wake_names");
    unsigned long long earliest = 0ULL;
    s_timeout_source = GUI_WINDOW_WAKES;
    for (unsigned int index = 0u; index < (sizeof(deadlines) / sizeof(deadlines[0])); index += 1u)
    {
        if ((deadlines[index] != 0ULL) && ((earliest == 0ULL) || (deadlines[index] < earliest)))
        {
            earliest = deadlines[index];
            s_timeout_source = index;
        }
    }
    if (earliest == 0ULL)
    {
        return 0ULL;
    }
    return (earliest > now_ms) ? earliest - now_ms : 1ULL;
}

unsigned long long gui_window_timeout_ms(const GuiWindowInputCfg *args)
{
    window_frames_taken();
    const unsigned long long answer = window_timeout_ms_called(args);
    window_frames_given();
    return answer;
}

// The commands that the window runs. It finds the part of the window that a command is for,
// and writes where each command got to.

// The commands the parts' menus run with their rows' `words`, `count` of them. A path opens, or a folder of the tree
// opens or closes. A path, a commit's id or its message goes on the clipboard. The explorer lists again or its folders
// close.
//
// The tab of a path closes, or every tab but it. A file opens in a window of its own. A commit's files open or close.
// Returns 1, or 0 where `name` is none of them
EMBED_INLINE int window_words_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : "";
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-open"))
    {
        if ((args->count != 0u) && !cli_files_explorer_open(&(CliFilesExplorerCfg){.path = first}))
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = first, .place = NULL);
        }
        return 1;
    }
    // the file opened in a window of its own on the same tree, which starts this program again with the file
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-open-window") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-new-window"))
    {
        // a start that fails says why in its notice
        if (args->count == 0u)
        {
            (void)EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
            return 1;
        }
        (void)EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = command_line_root(), .words = args->words,
                         .count = 1u);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-copy-path") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-copy-id"))
    {
        if (args->count != 0u)
        {
            EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = first);
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-copy-message"))
    {
        char text[GUI_WINDOW_MESSAGE_MAX];
        VerbaLinea out = {text, sizeof(text), 0ULL};
        if ((args->count != 0u) &&
            EMBED_CALL(cli_git_log.message, CliGitLogCfg, .name = first, .out = &out, .root = command_line_root()) &&
            mmgr_line_finish(&out))
        {
            EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = text);
        }
        return 1;
    }
    // Cut and Copy keep the row's path and whether it moves, until the next of them
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-cut") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-copy"))
    {
        VerbaLinea retained = {s_window_files_clipboard, sizeof(s_window_files_clipboard), 0ULL};
        mmgr_line_put(&retained, first);
        s_window_files_clipboard_moves = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-cut");
        if (mmgr_line_finish(&retained) == 0ULL)
        {
            s_window_files_clipboard[0] = '\0';
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-paste"))
    {
        EMBED_CALL(window_files_pasted, GuiWindowCtx, .window = window, .name = first);
        return 1;
    }
    // a terminal opened in the row's folder
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-terminal"))
    {
        char folder[PATH_MAX_LEN];
        char whole[PATH_MAX_LEN];
        if (EMBED_CALL(window_row_folder, GuiWindowCtx, .name = first, .value_out = folder))
        {
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = command_line_root(), .relative = folder,
                       .joined = whole);
            const char *const words[1] = {whole};
            (void)terminal_tabs_command(&(TerminalTabsCfg){.name = "new", .words = words, .count = 1u});
            EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
        }
        return 1;
    }
    // Select for Compare keeps the row's file, and Compare with Selected shows it beside the row's file
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-select-compare"))
    {
        VerbaLinea retained = {s_window_files_compared, sizeof(s_window_files_compared), 0ULL};
        mmgr_line_put(&retained, first);
        if (mmgr_line_finish(&retained) == 0ULL)
        {
            s_window_files_compared[0] = '\0';
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-compare"))
    {
        EMBED_CALL(window_files_compared, GuiWindowCtx, .window = window, .name = first,
                   .value = (args->count > 1u) ? args->words[1] : s_window_files_compared);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "explorer-refresh"))
    {
        cli_files_explorer_refresh();
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "explorer-collapse"))
    {
        cli_files_explorer_collapse();
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-close"))
    {
        const unsigned int at = EMBED_CALL(window_tab_at, GuiWindowCtx, .name = first);
        if (at < editor_view_count())
        {
            EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = at);
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-close-others"))
    {
        // every other view closed once, the last first, a changed one located for a second close
        char key[NAME_MAX_LEN];
        for (unsigned int at = editor_view_count(); at > 0u; at -= 1u)
        {
            if (editor_view_key(&(ViewAtCfg){.at = at - 1u, .key_out = key}) &&
                !cellul.eq(&(CatenaFinitaCfg){.src = key, .other = first, .cap = NAME_MAX_LEN}))
            {
                EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = at - 1u);
            }
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-files"))
    {
        (void)EMBED_CALL(cli_git_log.toggle_id, CliGitLogCfg, .name = first, .root = command_line_root());
        return 1;
    }
    return 0;
}

// A Comms command run by the CLI. The Comms pane shows in the panel at the foot where the command shows a view of it.
// The text it answers goes on the clipboard, and the file it answers opens. Returns 1, or 0 where `name` is no Comms
// command
EMBED_INLINE int window_comms_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char clipboard_text[GUI_WINDOW_MESSAGE_MAX];
    char open_text[PATH_MAX_LEN];
    VerbaLinea clipboard = {clipboard_text, sizeof(clipboard_text), 0ULL};
    VerbaLinea open_out = {open_text, sizeof(open_text), 0ULL};
    int displayed = 0;
    if (!EMBED_CALL(comms_command.run, CommsCommandCfg, .name = args->name, .words = args->words, .count = args->count,
                    .clipboard = &clipboard, .open_out = &open_out, .displayed_out = &displayed))
    {
        return 0;
    }
    for (unsigned int at = 0u; displayed && (at < g_tools_count); at += 1u)
    {
        // the tools are fewer than an int counts
        if (cellul.eq(&(CatenaFinitaCfg){.src = g_tools[at].name, .other = "comms", .cap = 16ULL}) &&
            (window->chrome.side_menu.foot != (int)at))
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
        }
    }
    if (mmgr_line_finish(&clipboard) != 0ULL)
    {
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = clipboard_text);
    }
    if (mmgr_line_finish(&open_out) != 0ULL)
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open_text, .place = NULL);
    }
    window->pending = 1;
    return 1;
}

// The commands of the view's changes and its crumbs. The cursor goes to a declaration's line, its word the line. The
// crumbs show or not by their word `on` or `off`, else they turn. The change at the cursor's line shows. The cursor
// goes on the change after or before it. Returns 1, or 0 where `name` is none of them
EMBED_INLINE int window_widgets_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : "";
    const unsigned long long line = (window->editor.frame != NULL) ? window->editor.frame->cursor.line : 0ULL;
    const int next = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "next-change");
    Position place = {0ULL, 0ULL};
    int placed = 0;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "symbol-go"))
    {
        placed = EMBED_CALL(cli_crumbs.go, CliCrumbsCfg, .text = first, .place_out = &place);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breadcrumbs"))
    {
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = first, .key = "on");
        const int off = EMBED_CALL(window_is, GuiWindowCtx, .name = first, .key = "off");
        EMBED_CALL(cli_crumbs.displayed_set, CliCrumbsCfg,
                   .on = on || (!off && !EMBED_CALL(cli_crumbs.displayed, CliCrumbsCfg, .at = 0u)));
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "change-peek"))
    {
        (void)EMBED_CALL(gui_change_peek.show, GuiChangePeekCfg,
                         .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .line = line);
    }
    else if ((next || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "previous-change")) &&
             EMBED_CALL(window_work_compares, GuiWindowCtx, .at = 0u))
    {
        // The diff or merge view takes the id as a key of that name, as the editor's view does. The view is over the
        // editor or in the floated window
        (void)EMBED_CALL(window_work.key, WorkCfg, .work = &args->window->work,
                         .frame = (window->floated_part == GUI_FLOATED_WORK) ? &window->floated_frame : &window->frame,
                         .glyphs = &window->glyphs, .name = name);
        window->pending = 1;
    }
    else if (next || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "previous-change"))
    {
        placed = EMBED_CALL(gui_change_peek.step, GuiChangePeekCfg,
                            .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .line = line,
                            .by = next ? 1 : -1, .line_out = &place.line);
    }
    else
    {
        return 0;
    }
    if (placed)
    {
        const ViewInput positioned = {.type = VIEW_POSITION, .row = place.line, .column = place.col};
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &positioned, .edited = 0);
    }
    return 1;
}

// The name at `line`, `col` of the view displayed, the file at `path`, renamed to `name` in every file of the tree.
// Returns 1 with the count of places and files in a notice, or 0 with why in a notice
EMBED_INLINE int window_rename_applied(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned int files = 0u;
    // a place in a file is far inside what an unsigned int counts
    const int written = cli_references_rename(&(CliReferencesPlaceCfg){.path = args->key,
                                                                       .line = (unsigned int)args->place->line,
                                                                       .col = (unsigned int)args->place->col,
                                                                       .name = args->name,
                                                                       .root = command_line_root(),
                                                                       .rows = window->rows,
                                                                       .columns = window->columns,
                                                                       .files_out = &files,
                                                                       .err_msg = &err_msg});
    if (written <= 0)
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.no-symbol"),
            .failed = 1});
        return 0;
    }
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    // each count with its own singular and plural, then the two and the new name in one sentence
    char places[NAME_MAX_LEN];
    char renamed[NAME_MAX_LEN];
    VerbaLinea places_line = {places, sizeof(places), 0ULL};
    VerbaLinea renamed_line = {renamed, sizeof(renamed), 0ULL};
    command_line_message_put(&(MessageCfg){.id = (written == 1) ? "window-commands.place" : "window-commands.places",
                                           .out = &places_line,
                                           .number_names = (const char *const[]){"count"},
                                           // an int that is positive counts the places written
                                           .numbers = (const unsigned long long[]){(unsigned long long)written},
                                           .number_count = 1u});
    command_line_message_put(&(MessageCfg){.id = (files == 1u) ? "window-commands.file" : "window-commands.files",
                                           .out = &renamed_line,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = (const unsigned long long[]){files},
                                           .number_count = 1u});
    (void)mmgr_line_finish(&places_line);
    (void)mmgr_line_finish(&renamed_line);
    command_line_message_put(&(MessageCfg){.id = "window-commands.renamed",
                                           .out = &line,
                                           .names = (const char *const[]){"places", "files", "name"},
                                           .values = (const char *const[]){places, renamed, args->name},
                                           .count = 3u});
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = 0});
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
    return 1;
}

// the rename box's name accepted: the name the box opened on renamed to the box's text, and the box closed
static void window_rename_accepted(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char path[PATH_MAX_LEN];
    const Position place = window->rename.from;
    char name[NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = name, .src = window->rename.text, .bytes = sizeof(name)});
    EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->rename);
    if ((key != NULL) && EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = key, .path_out = path))
    {
        (void)EMBED_CALL(window_rename_applied, GuiWindowCtx, .window = window, .key = path, .place = &place,
                         .name = name);
    }
}

// Go to Definition, Find All References and Rename Symbol, each on the name at the cursor of the view displayed. The
// first opens the file at the declaration the hover shows first. The second finds the references and shows the
// References pane. The third renames the name to the word given, or opens the rename box over the name where the words
// give none.
//
// Peek Definition and Peek References show the same results in the reference peek. Show Call Hierarchy
// shows the callers in the References pane, and Peek Call Hierarchy shows them in the peek. Returns 1, or 0 with why
// in a notice
EMBED_INLINE int window_symbol_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char path[PATH_MAX_LEN];
    Position cursor = {0ULL, 0ULL};
    if ((key == NULL) || !EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = key, .path_out = path) ||
        !view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor, .anchor = NULL}))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("editor.no-file"), .failed = 1});
        return 0;
    }
    const int peek_definition = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-definition");
    if (peek_definition || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "definition"))
    {
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        char word_found[NAME_MAX_LEN];
        if (!EMBED_CALL(editor_view_line.word_at, ViewLineCfg, .key = key, .line_value = cursor.line,
                        .col_value = cursor.col, .from = &from, .to = &to, .word_text = word_found,
                        .capacity = sizeof(word_found)))
        {
            notice_post(&(NoticesCfg){.text = command_line_message("editor.no-symbol"), .failed = 1});
            return 0;
        }
        char found[PATH_MAX_LEN];
        unsigned long long line = 0ULL;
        unsigned long long col = 0ULL;
        // a line of a file is far inside what an unsigned int counts
        if (!cli_references_definition(&(CliReferencesPlaceCfg){.root = command_line_root(),
                                                                .path = path,
                                                                .key = key,
                                                                .line = (unsigned int)cursor.line,
                                                                .name = word_found,
                                                                .path_out = found,
                                                                .line_out = &line,
                                                                .col_out = &col}))
        {
            notice_post(&(NoticesCfg){.text = command_line_message("window-commands.window-cannot-find-declaration"),
                                      .failed = 1});
            return 0;
        }
        const Position place = {line, col};
        if (peek_definition)
        {
            return EMBED_CALL(gui_reference_peek.open, GuiReferencePeekCfg, .from = GUI_REFERENCE_PEEK_ONE, .key = key,
                              .line = cursor.line, .path = found, .position = place, .root = command_line_root());
        }
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = found, .place = &place);
        return 1;
    }
    // The references of the name at the cursor, or the callers of the function on the cursor's line. They go in the
    // reference peek under the cursor's line for a peek, else in the References pane
    const int peek_callers = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-call-hierarchy");
    const int peek_references = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-references");
    const int callers = peek_callers || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "show-call-hierarchy");
    if (callers || peek_references || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "find-all-references"))
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        // a place in a file is far inside what an unsigned int counts
        const CliReferencesPlaceCfg place = {.path = path,
                                             .line = (unsigned int)cursor.line,
                                             .col = (unsigned int)cursor.col,
                                             .root = command_line_root(),
                                             .err_msg = &err_msg};
        const int found = callers ? cli_references_callers(&place) : cli_references_find(&place);
        if (found != 1)
        {
            const char *const none = callers ? command_line_message("window-notice.no-function")
                                             : command_line_message("window-notice.no-symbol");
            notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : none, .failed = 1});
            return 0;
        }
        if (peek_callers || peek_references)
        {
            // the callers' title names the function that they call
            char function[NAME_MAX_LEN];
            char report[ERR_MSG_MAX_LEN];
            unsigned long long reported = 0ULL;
            (void)cli_references_report(
                &(CliReferencesLengthCfg){.length_out = &reported, .text_out = report, .name_out = function});
            if (!EMBED_CALL(gui_reference_peek.open, GuiReferencePeekCfg, .from = GUI_REFERENCE_PEEK_TABLE, .key = key,
                            .line = cursor.line, .path = path, .name = peek_callers ? function : NULL,
                            .root = command_line_root()))
            {
                notice_post(&(NoticesCfg){.text = command_line_message("reference-peek.no-results"), .failed = 1});
                return 0;
            }
            return 1;
        }
        // the References pane displayed where it is not, its rows read anew
        const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "references");
        // the tools are fewer than an int counts
        if ((tool < g_tools_count) && (window->chrome.side_menu.displayed != (int)tool))
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
        }
        else
        {
            EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
        }
        return 1;
    }
    if (args->count != 0u)
    {
        return EMBED_CALL(window_rename_applied, GuiWindowCtx, .window = window, .key = path, .place = &cursor,
                          .name = args->words[0]);
    }
    if (!EMBED_CALL(gui_rename.open, GuiRenameCfg, .rename = &window->rename, .key = key))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("editor.no-symbol"), .failed = 1});
        return 0;
    }
    return 1;
}

// The Run menu's test commands, which the Testing pane's buttons run too. A run saves every view first. Run Tests runs
// the tree's tests, and Run Tests with Coverage runs them with coverage. Rerun Failed Tests runs again the tests whose
// last outcome failed, and Cancel Test Run stops the run. Run Tests in Parallel turns the spread over the cores on or
// off, from its word or from where it is. 1 where `name` is one of them, else 0
EMBED_INLINE int window_tests_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    const int failed = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "rerun-failed-tests");
    const int cover = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "cover-tests");
    if (failed || cover || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "run-tests"))
    {
        EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = window);
        (void)EMBED_CALL(cli_tests_pane.run, CliTestsPaneCfg, .root = command_line_root(), .failed = failed,
                         .cover = cover);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "cancel-test-run"))
    {
        EMBED_CALL(cli_tests_pane.stop, CliTestsPaneCfg, .at = 0u);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "parallel-tests"))
    {
        EMBED_CALL(cli_tests_pane.parallel_set, CliTestsPaneCfg,
                   .on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                    .on = EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .at = 0u)));
    }
    else
    {
        return 0;
    }
    window->pending = 1;
    return 1;
}

// The editor's split as its commands run it. Split Right and Split Down open the split in their direction, or turn
// an open split that way. The view beside is the view on display before, else the view on display. A tab's Split
// Right and Split Down put that tab's view beside.
//
// Open to the Side opens its file in the other half, else the view on display before. Move Editor into Next Group gives
// the keys to the other half, and Join All Editor Groups shuts the split. Returns 1, or 0 where `name` is no command of
// the split
EMBED_INLINE int window_split_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    const int right = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "split-right") ||
                      EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-split-right");
    const int down = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "split-down") ||
                     EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-split-down");
    const int tab = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-split-right") ||
                    EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-split-down");
    const int displayed = editor_view_displayed();
    const int last = editor_view_last();
    if (right || down)
    {
        const unsigned int at = (tab && (args->count != 0u))
                                    ? EMBED_CALL(window_tab_at, GuiWindowCtx, .name = args->words[0])
                                    : editor_view_count();
        // the tab's view where it is not the one on display, else the one on display before, else the one on display
        const int other = (last >= 0) ? last : displayed;
        // the count of views is far inside what an int counts
        const int beside = ((at < editor_view_count()) && ((int)at != displayed)) ? (int)at : other;
        if ((view_beside() < 0) && (beside >= 0))
        {
            view_beside_show(&(ViewAtCfg){.at = (unsigned int)beside});
        }
        EMBED_CALL(frame_displayed.split, FrameDisplayedCfg, .frame = &window->frame,
                   .displayed = down ? FRAME_SPLIT_DOWN : FRAME_SPLIT_RIGHT, .second = window->frame.split_second);
        EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
        EMBED_CALL(window_split_follow, GuiWindowCtx, .window = window);
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-to-the-side"))
    {
        // The file opens on display in the editor's half, and the view on display before goes beside it. Then the
        // halves turn, and the file is in the other half with the keys. A file of the other half trades places as
        // it shows, and the follow turns the halves
        const int before = view_beside();
        if (args->count != 0u)
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = args->words[0], .place = NULL);
        }
        else if (last >= 0)
        {
            view_show(&(ViewAtCfg){.at = (unsigned int)last});
        }
        const int opened = editor_view_displayed();
        if ((displayed >= 0) && (opened >= 0) && (opened != displayed) && (opened != before))
        {
            view_beside_show(&(ViewAtCfg){.at = (unsigned int)displayed});
            const int open = window->frame.split_mode != FRAME_SPLIT_OFF;
            EMBED_CALL(frame_displayed.split, FrameDisplayedCfg, .frame = &window->frame,
                       .displayed = open ? window->frame.split_mode : FRAME_SPLIT_RIGHT,
                       .second = open ? !window->frame.split_second : 1);
            EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
        }
        EMBED_CALL(window_split_follow, GuiWindowCtx, .window = window);
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "move-editor-into-next-group"))
    {
        EMBED_CALL(window_split_move, GuiWindowCtx, .window = window);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "join-all-editor-groups"))
    {
        view_beside_close();
        EMBED_CALL(window_split_follow, GuiWindowCtx, .window = window);
        return 1;
    }
    return 0;
}

// A command of the catalog that impero runs at a terminal or in its console. The window runs it itself on a bounded
// job, as impero runs it, and what it writes prints on a printed tab of the terminal. 1 where `name` is such a command,
// whether the job starts or a notice tells why not; 0 where it is not one. The `item` that a person chose says which
// item of the name it is
EMBED_INLINE int window_terminal_item_run(const GuiWindowCtx *args)
{
    if (!EMBED_CALL(cli_command_job.is, CliCommandJobCfg, .name = args->name, .item = args->item))
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_command_job.start, CliCommandJobCfg, .name = args->name, .item = args->item,
                    .words = args->words, .count = args->count, .root = command_line_root(), .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
        return 1;
    }
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = args->window);
    return 1;
}

// The language servers that no open tab needs stopped: those that have none of the tabs' files open. The paths go in
// one cell of the temporary tier for this call alone. It holds a path's room for each tab and then a pointer to each.
// A notice tells how many stopped
EMBED_INLINE void window_servers_idle_stop(const GuiWindowCtx *args)
{
    (void)args;
    const unsigned int count = editor_view_count();
    const unsigned long long rooms = (unsigned long long)count * PATH_MAX_LEN;
    char *const cell = (count != 0u) ? g_platform_guard->temporary_buf_alloc(
                                           rooms + ((unsigned long long)count * sizeof(const char *)), g_view_owner)
                                     : NULL;
    // Explicit cast reads the cell past the rooms, a whole number of pointers' alignment, as the pointers to them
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
                                           .numbers = (const unsigned long long[]){(unsigned long long)(stopped)},
                                           .number_count = 1u});
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = 0});
}

// The number of a cursor of the view in the word `word` into `number_out`: 1, or 0 where the word is no number or the
// number is past VIEW_CURSORS
static int window_cursor_number(const char *word, unsigned int *number_out)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = word, .at = 0ULL, .size = size, .end = &end);
    if ((size == 0ULL) || (end != size) || (number > (unsigned long long)VIEW_CURSORS))
    {
        return 0;
    }
    // the number is no more than VIEW_CURSORS, which an unsigned int counts
    *number_out = (unsigned int)number;
    return 1;
}

// The place `<line>:<col>` of `text` at `at`, each counted from 1 as Go to Line counts them, into `place_out` counted
// from 0, and the place past it into `end_out`. Returns 1, or 0 where no such place is there
static int window_place_read(const char *text, unsigned long long size, unsigned long long at, Position *place_out,
                             unsigned long long *end_out)
{
    unsigned long long line_end = at;
    const unsigned long long line =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = at, .size = size, .end = &line_end);
    if ((line_end == at) || (line_end >= size) || (text[line_end] != ':'))
    {
        return 0;
    }
    unsigned long long col_end = line_end + 1ULL;
    const unsigned long long col = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = line_end + 1ULL,
                                              .size = size, .end = &col_end);
    if ((col_end == line_end + 1ULL) || (line == 0ULL) || (col == 0ULL))
    {
        return 0;
    }
    *place_out = (Position){line - 1ULL, col - 1ULL};
    *end_out = col_end;
    return 1;
}

// The word `<line>:<col>` or `<anchor line>:<anchor col>-<line>:<col>` read into the cursor's `anchor_out` and
// `place_out`. A single place puts both there. Returns 1, or 0 where the word is neither
static int window_cursor_places(const char *word, Position *anchor_out, Position *place_out)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    if (!window_place_read(word, size, 0ULL, anchor_out, &end))
    {
        return 0;
    }
    if (end == size)
    {
        *place_out = *anchor_out;
        return 1;
    }
    unsigned long long last = end;
    return (word[end] == '-') && window_place_read(word, size, end + 1ULL, place_out, &last) && (last == size);
}

// Whether the command `name` goes to the view by its name. The catalog's item says that it needs the editor, and the
// view says that it runs the name
EMBED_INLINE int window_view_named(const GuiWindowCtx *args)
{
    CommandLineItem item;
    return menus_named(&(MenusCfg){.name = args->name, .item = &item}) && (item.needs != NULL) &&
           EMBED_CALL(window_is, GuiWindowCtx, .name = item.needs, .key = "editor") &&
           view_command_known(&(ViewAtCfg){.key = args->name});
}

// The command `name` run with its `count` `words`, whoever asked for it. The catalog's `item` comes where a person
// chose a row or pressed the keys of one, and NULL where the command comes by its name alone
static int window_command_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    // 1 where a branch below runs the command, 0 where its part refused it or none takes it. Also where the command got
    // to, a branch of the window's own until a fall below says other
    int ran = 1;
    const char *part = "window";
    // what came of it where a fall below says, else ran or refused as `ran` says
    const char *outcome = NULL;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "exit"))
    {
        window->closing = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "next-display"))
    {
        // the view's thread orders the move of the system, and the system moves the window
        window->displays_moved += 1u;
    }
    else if (EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = name, .words = args->words,
                        .count = args->count, .root = command_line_root(), .now_ms = clock_milliseconds(),
                        .ran_out = &ran, .console = (args->item != NULL) && args->item->console))
    {
        // the CLI ran the command, and the window draws what the command left
        EMBED_CALL(window_view_result_shown, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = CLI_SYNC_PLACE_KEY))
    {
        // this machine's place for the settings' sync, which an export or an import with no file or folder takes
        if (args->count == 0u)
        {
            ran = EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        else
        {
            EMBED_CALL(window_setting_save, GuiWindowCtx, .key = CLI_SYNC_PLACE_KEY, .value = args->words[0]);
            EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window = window, .key = CLI_SYNC_PLACE_KEY,
                       .value = args->words[0]);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "servers-stop-idle"))
    {
        EMBED_CALL(window_servers_idle_stop, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "back") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "forward"))
    {
        ran = EMBED_CALL(window_place_go, GuiWindowCtx, .window = window,
                         .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "forward"));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "run-sql-file") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "run-statement"))
    {
        ran = EMBED_CALL(window_sql_run, GuiWindowCtx, .window = window,
                         .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "run-sql-file"));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "quick-fix"))
    {
        ran = EMBED_CALL(window_actions_open, GuiWindowCtx, .window = window, .value = NULL);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "quick-fix-apply"))
    {
        ran = (args->count != 0u) ? EMBED_CALL(window_act, GuiWindowCtx, .window = window, .name = args->words[0])
                                  : EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
    }
    else if (EMBED_CALL(window_refactor_kind, GuiWindowCtx, .name = name) != NULL)
    {
        // a refactor of its own kind at the cursor or over the choice
        ran = EMBED_CALL(window_actions_open, GuiWindowCtx, .window = window,
                         .value = EMBED_CALL(window_refactor_kind, GuiWindowCtx, .name = name));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "outline-pin"))
    {
        // The Outline stays on a file: the file displayed without words, else the file named, which opens first. The
        // word `none` ends the pin
        if ((args->count != 0u) && EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "none"))
        {
            gui_structure_pin(&(GuiPaneCfg){.path = NULL});
        }
        else
        {
            if (args->count != 0u)
            {
                EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = args->words[0], .place = NULL);
            }
            char path[PATH_MAX_LEN];
            const int displayed = editor_view_displayed();
            // the view displayed is among the views where it is not negative
            ran = (displayed >= 0) && view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path});
            if (ran)
            {
                gui_structure_pin(&(GuiPaneCfg){.path = path});
            }
        }
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "new-window"))
    {
        // a window of its own on the folder named, or on the same tree where the words name none
        char folder[PATH_MAX_LEN];
        if (args->count != 0u)
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = args->words[0], .value_out = folder);
        }
        ran = EMBED_CALL(window_folder_window_open, GuiWindowCtx,
                         .name = (args->count != 0u) ? folder : command_line_root());
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "close-editor"))
    {
        // the view displayed is among the views
        const int displayed = editor_view_displayed();
        if (displayed >= 0)
        {
            EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = (unsigned int)displayed);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "close-all"))
    {
        EMBED_CALL(window_tabs_close, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "previous-used-editor"))
    {
        // the view displayed before is among the views
        const int last = editor_view_last();
        if (last >= 0)
        {
            EMBED_CALL(window_tab_show, GuiWindowCtx, .window = window, .at = (unsigned int)last);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "save"))
    {
        // the view displayed is among the views
        const int displayed = editor_view_displayed();
        if (displayed >= 0)
        {
            EMBED_CALL(window_tab_save, GuiWindowCtx, .window = window, .at = (unsigned int)displayed);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "save-all"))
    {
        EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(cli_db_pane_tree.command, CliDbPaneTreeCfg, .name = name, .words = args->words,
                        .count = args->count, .root = command_line_root()))
    {
        // the Database pane's own commands: db-choose, db-copy-name, db-first-rows, db-read-again and its head's
        // actions
        window->pending = 1;
    }
    else if (EMBED_CALL(window_breakpoint_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a breakpoint command ran
    }
    else if (EMBED_CALL(window_marks_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a marked files' command ran
        window->pending = 1;
    }
    else if (EMBED_CALL(window_bookmarks_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a bookmarks' command ran
        window->pending = 1;
    }
    else if (EMBED_CALL(window_group_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a command of the tabs' groups ran
    }
    else if (EMBED_CALL(window_notebook_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_notebook_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count) == 1;
    }
    else if (EMBED_CALL(cli_latex_export.command, CliLatexExportCfg, .name = name, .words = args->words,
                        .count = args->count, .root = command_line_root(), .ran_out = &ran))
    {
        // the CLI ran its export
        window->pending = 1;
    }
    else if (EMBED_CALL(window_print_run, GuiWindowCtx, .window = window, .name = name))
    {
        // a print command ran
        window->pending = 1;
    }
    else if (EMBED_CALL(window_debug_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_debug_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count) == 1;
    }
    else if (EMBED_CALL(window_profile_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_profile_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count) == 1;
    }
    else if (EMBED_CALL(window_containers_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_containers_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count) == 1;
    }
    else if (EMBED_CALL(window_quick_is, GuiWindowCtx, .name = name))
    {
        // the quick open for the command, with the command's word typed after what it reads
        const char *const typed = (args->count != 0u) ? args->words[0] : "";
        (void)EMBED_CALL(cli_quick.open, CliQuickCfg, .command = name, .root = command_line_root(),
                         .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .text = typed,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = typed, .cap = CLI_QUICK_TEXT_MAX}),
                         .displayed = EMBED_CALL(gui_quick.displayed, GuiQuickCfg, .frame = &window->frame),
                         .now_ms = clock_milliseconds());
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "definition") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-definition") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "find-all-references") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-references") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-call-hierarchy") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "show-call-hierarchy") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "rename"))
    {
        ran = EMBED_CALL(window_symbol_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_file_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_file_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_edit_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_edit_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_jobs_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_jobs_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_view_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_view_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_theme_is, GuiWindowCtx, .name = name))
    {
        ran = EMBED_CALL(window_theme_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_comments_is, GuiWindowCtx, .name = name))
    {
        // a command of the Review popup on a review comment by its id
        ran = EMBED_CALL(window_comments_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                         .count = args->count);
        window->pending = 1;
    }
    else if (EMBED_CALL(window_comms_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        window->pending = 1;
    }
    else if (EMBED_CALL(window_split_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "definitions"))
    {
        // the definitions' column shown or taken away, as the bar's m does
        EMBED_CALL(window_definitions_toggle, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "menus-and-toolbar"))
    {
        // menus.json, made with a note on its parts where it is not there, opened in the reader's own program as
        // the reader's settings.json is. It lies outside every tree. The window reads it again as it comes back to the
        // front
        char path[PATH_MAX_LEN];
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        ran = EMBED_CALL(reader_menus.file, ReaderMenusCfg, .path_out = path, .err_msg = &err_msg) &&
              EMBED_CALL(path_err_msg_name_internal.home_reveal, PathErrMsgNameCtx, .path = path, .err_msg = &err_msg);
        if (!ran && (mmgr_line_finish(&err_msg) != 0ULL))
        {
            notice_post(&(NoticesCfg){.text = why, .failed = 1});
        }
        window->pending = 1;
    }
    else if (EMBED_CALL(window_words_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        window->pending = 1;
    }
    else if (EMBED_CALL(window_widgets_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        window->pending = 1;
    }
    else if (terminal_tabs_command(&(TerminalTabsCfg){.name = name, .words = args->words, .count = args->count}))
    {
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_tests_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a test command of the Run menu ran
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "update-snapshots"))
    {
        // the update runs on a bounded job of this process, and its notice tells how it ended
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        if (!EMBED_CALL(cli_builds_path_root.build_snapshots_update, CliBuildsPathRootCfg, .root = command_line_root(),
                        .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            notice_post(&(NoticesCfg){.text = why, .failed = 1});
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "cursor"))
    {
        // `cursor <number> <line>:<col>[-<line>:<col>]` puts the view's cursor of that number there, its anchor at the
        // first place where two come. Cursor 0 is the view's own, and a number one past the last adds a cursor
        part = "view";
        unsigned int cursor_number = 0u;
        Position anchor = {0ULL, 0ULL};
        Position place = {0ULL, 0ULL};
        if (args->count == 0u)
        {
            ran = EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        else
        {
            ran = (args->count == 2u) && window_cursor_number(args->words[0], &cursor_number) &&
                  (window->editor.frame != NULL) && (cursor_number <= window->editor.frame->others + 1u) &&
                  window_cursor_places(args->words[1], &anchor, &place);
            if (ran)
            {
                const ViewInput put = {.type = VIEW_CURSOR, .row = cursor_number, .from = anchor, .to = place};
                EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
                EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &put, .edited = 1);
            }
        }
    }
    else if (EMBED_CALL(window_terminal_item_run, GuiWindowCtx, .window = window, .name = name, .item = args->item,
                        .words = args->words, .count = args->count))
    {
        // a command of the command line runs in a terminal tab of its own
        part = "terminal";
    }
    else if (EMBED_CALL(window_view_named, GuiWindowCtx, .name = name))
    {
        // A command of the editor with no branch here goes to the view by its name, its keys or not. The catalog's
        // item says that it needs the editor, and the view says that it runs the name. Keys of two strokes reach the
        // view as no key that it knows, and so the name goes in their place
        part = "view";
        EMBED_CALL(window_key_take, GuiWindowCtx, .window = window, .name = name, .on = 0, .keyed = 1);
    }
    else if (args->keyed)
    {
        // the keys brought a command with no branch here, and their own path goes on with them
        part = "keys";
        outcome = "passed";
        ran = 0;
    }
    else
    {
        ran = 0;
        part = "none";
        outcome = "none";
    }
    // The command's telemetry line to the error stream: `command <chain> <part> <outcome>`. The part is where it got
    // to: a branch of the window, its keys, the view by its name, a terminal tab, or none. The outcome is ran, refused
    // where its part refused it, passed where its keys go on down their own path, or none
    if (window->telemetry)
    {
        char text[ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        mmgr_line_put(&line, "command ");
        mmgr_line_put(&line, name);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, part);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, (outcome != NULL) ? outcome : (ran ? "ran" : "refused"));
        mmgr_line_ch(&line, '\n');
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
                   .length = mmgr_line_finish(&line));
    }
    return ran;
}

// A command the command line asks for, through the interface or as the window started. A path's file opens, or a
// command of the menus, the window's or the view's runs. Returns 1, 0 where its part refused it, and REACH_NONE
// where it is none of them
static int window_command_named(const char *command, const char *const *words, unsigned int count)
{
    WindowWindow *const window = s_window;
    if (window == NULL)
    {
        return 0;
    }
    // A command can change any part of the window, and it owes a frame. The pointer's command owes none of its own.
    // Each input it drives owes the frame that its handler finds
    if (!EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "pointer"))
    {
        window->pending = 1;
    }
    // The door macros: a macro starts under a name or ends, the macros list, and one goes away. One goes to every host
    // as often as asked, on the hand the sender's name gives. The door holds each until the window steps, and a send
    // until every step has its answer. The door refuses a second while one waits
    const int door_record = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "door-record");
    const int door_stop = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "door-stop");
    const int door_macros = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "door-macros");
    const int door_forget = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "door-forget");
    const int door_send = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "door-send");
    if (door_record || door_stop || door_macros || door_forget || door_send)
    {
        if (cli_door_macro_pending() || window->macro_held)
        {
            return 0;
        }
        char text[ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        const char *const first = (count > 0u) ? words[0] : NULL;
        int ok = 0;
        if (door_macros)
        {
            EMBED_CALL(cli_door_macro.list, CliDoorMacroCfg, .out = NULL);
            window->macro_held = 1;
            return REACH_HOLD;
        }
        if (door_record)
        {
            ok = EMBED_CALL(cli_door_macro.record, CliDoorMacroCfg, .name = first, .err_msg = &line);
            if (ok)
            {
                mmgr_line_put(&line, "recording ");
                mmgr_line_put(&line, first);
            }
        }
        else if (door_stop)
        {
            ok = EMBED_CALL(cli_door_macro.stop, CliDoorMacroCfg, .out = &line, .err_msg = &line);
        }
        else if (door_forget)
        {
            ok = EMBED_CALL(cli_door_macro.forget, CliDoorMacroCfg, .name = first, .err_msg = &line);
            if (ok)
            {
                mmgr_line_put(&line, "forgot ");
                mmgr_line_put(&line, first);
            }
        }
        else
        {
            // the words after the name: a number is the times to replay, `--as` and a name the sender
            unsigned long long times = 1ULL;
            const char *sender = NULL;
            for (unsigned int at = 1u; at < count; at += 1u)
            {
                if (EMBED_CALL(window_is, GuiWindowCtx, .name = words[at], .key = "--as") && (at + 1u < count))
                {
                    sender = words[at + 1u];
                    at += 1u;
                }
                else
                {
                    // a count of rounds is far inside what an int represents
                    times = (unsigned long long)EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[at]);
                }
            }
            ok = EMBED_CALL(cli_door_macro.send, CliDoorMacroCfg, .name = first, .times = times, .sender = sender,
                            .err_msg = &line);
            if (ok)
            {
                window->macro_held = 1;
                return REACH_HOLD;
            }
        }
        EMBED_CALL(cli_door_macro.answered, CliDoorMacroCfg, .out = &line, .ok = ok);
        window->macro_held = 1;
        return REACH_HOLD;
    }
    // every other command the door runs is a step of the door macro that records
    if (cli_door_macro_recording())
    {
        (void)EMBED_CALL(cli_door_macro.recorded, CliDoorMacroCfg, .command = command, .request = words,
                         .count = count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "file"))
    {
        if (count != 0u)
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = words[0], .place = NULL);
        }
        return count != 0u;
    }
    // A question asked in the dialog: its title, its body and one to four buttons, after `--error` where it tells of an
    // error. The dialog is modal over the window that holds the focus. The interface holds the command until a person
    // answers, and the answer is the label of the button pressed
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "ask"))
    {
        const int error = (count != 0u) && EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "--error");
        // the flag word, where it is, comes before the title
        const unsigned int first = error ? 1u : 0u;
        const unsigned int owner =
            (window->preferences_view.preferences.displayed && window->preferences_view.preferences.focused)
                ? VIEW_PREFERENCES
                : VIEW_MAIN;
        const int asked =
            (count >= first + 3u) &&
            EMBED_CALL(gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .window = window, .owner = owner,
                       .title = words[first], .body = words[first + 1u], .labels = words + first + 2u,
                       .count = count - first - 2u, .preferred = 0u, .held = 1, .error = error);
        return asked ? REACH_HOLD : 0;
    }
    // The window's own pointer for a test, and the system's cursor stays where it is. While it is on, the window does
    // not read the system's leaves, and a cursor off the window does not end a rest. `off` gives the pointer back
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "pointer"))
    {
        if ((count != 0u) && EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "off"))
        {
            window->pointer_own = 0;
            return 1;
        }
        return EMBED_CALL(window_pointer_drive, GuiWindowCtx, .window = window, .words = words, .count = count);
    }
    // The mouse's raw input: `on` reads the mouse's own motion as relative input, and `off` stops the read. `lock`
    // keeps the pointer in the window's middle and takes it off the screen, and `free` lets it go. `read` answers the
    // relative motion added up since the last read, across then down, and starts the counts again
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "raw"))
    {
        if (count == 0u)
        {
            return 0;
        }
        if (EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "read"))
        {
            window->relative_read_held = 1;
            return REACH_HOLD;
        }
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "on");
        const int off = EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "off");
        const int lock = EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "lock");
        const int free_word = EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "free");
        window->raw_wanted = on ? 1 : (off ? 0 : window->raw_wanted);
        window->lock_wanted = lock ? 1 : (free_word ? 0 : window->lock_wanted);
        return on || off || lock || free_word;
    }
    // The sessions on other hosts, reached as text: a host joins or leaves, the hosts list, and a menu's command goes
    // to every host. The door holds each until the sessions module has its answer, which gathers as the window steps.
    // The door refuses a second while one gathers
    const int session_join = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "session-join");
    const int session_leave = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "session-leave");
    const int session_send = EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "session-send");
    if (session_join || session_leave || session_send ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "sessions"))
    {
        if (cli_sessions_pending() || window->sessions_held)
        {
            return 0;
        }
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const char *const first = (count > 0u) ? words[0] : NULL;
        int begun = 1;
        if (session_join)
        {
            begun = EMBED_CALL(cli_sessions.join, CliSessionsCfg, .address = first, .root = command_line_root(),
                               .request = (count > 1u) ? words + 1 : NULL, .count = (count > 1u) ? count - 1u : 0u,
                               .err_msg = &err_msg);
        }
        else if (session_leave)
        {
            begun = EMBED_CALL(cli_sessions.leave, CliSessionsCfg, .address = first, .err_msg = &err_msg);
        }
        else if (session_send)
        {
            begun = EMBED_CALL(cli_sessions.send, CliSessionsCfg, .menu = first,
                               .command = (count > 1u) ? words[1] : NULL, .request = (count > 2u) ? words + 2 : NULL,
                               .count = (count > 2u) ? count - 2u : 0u, .err_msg = &err_msg);
        }
        else
        {
            EMBED_CALL(cli_sessions.list, CliSessionsCfg, .out = NULL);
        }
        if (!begun)
        {
            EMBED_CALL(cli_sessions.refused, CliSessionsCfg, .err_msg = &err_msg);
        }
        window->sessions_held = 1;
        return REACH_HOLD;
    }
    // The window's telemetry lines to the error stream, `on` or `off`. They are the cells' log on the memory tick, the
    // frames' line, the walk's line a step and a frame take's line. They are off until asked, and a window in use
    // writes nothing
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = command, .key = "telemetry"))
    {
        if (count == 0u)
        {
            return 0;
        }
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "on");
        if (!on && !EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "off"))
        {
            return 0;
        }
        window->telemetry = on;
        if (on)
        {
            document_telemetry_on();
        }
        else
        {
            document_telemetry_off();
        }
        return 1;
    }
    CommandLineItem item;
    const int keyed = menus_named(&(MenusCfg){.name = command, .item = &item});
    // a command under a group of its own, as Preferences' rows run it, has its chain joined by dots
    CommandLineItem chained;
    const int known = keyed || chain_item(&(CommandsMenuCfg){.word_text = command, .item = &chained});
    // the window refuses a command of the menus it runs no part for, and the interface answers that it is none of the
    // window's
    if (!known)
    {
        return REACH_NONE;
    }
    return EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = command, .words = words,
                      .count = count);
}

// The bar's tool `at` pressed. Notifications presses the notice the status bar shows, as the page's bell opened the
// notices. Every other tool runs the command of its name, as the menus run theirs. The window refuses a command it has
// no part for, as it refuses any
static void window_bar_tool_pressed(const GuiWindowCtx *args)
{
    if (args->at >= g_top_menu_tools_count)
    {
        return;
    }
    if (args->at == TOP_MENU_TOOL_NOTIFICATIONS)
    {
        notices_press(&(NoticesCfg){.part = NOTICES_PRESS_NOTICE});
        args->window->pending = 1;
        return;
    }
    (void)window_command_named(g_top_menu_tools[args->at].name, NULL, 0u);
}

// the keys of the catalog row of the command `name`, empty where no row is or the row has no keys
static const char *window_command_keys(const GuiWindowCtx *args)
{
    CommandLineItem item;
    return ((args->name[0] != '\0') && menus_named(&(MenusCfg){.name = args->name, .item = &item})) ? item.keys : "";
}

// a menu's choice: the menus laid out again and, `on` where the reader chose an item, the `item`'s command run with
// its keys
static void window_menu_chosen(const GuiWindowCtx *args)
{
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = args->window);
    if (args->on)
    {
        // A part's own row runs with the words its args carry, a tab between two of them. A path or an id holds no
        // tab
        const char *const own_word = menus_own_word(&(MenusCfg){.item_args = args->item->args});
        char copied[PATH_MAX_LEN];
        const char *words[GUI_WINDOW_WORDS];
        const unsigned int count = (own_word != NULL)
                                       ? EMBED_CALL(window_words_split, GuiWindowCtx, .name = own_word,
                                                    .value_out = copied, .words_out = words, .byte = '\t')
                                       : 0u;
        // a person chose the row, and a command that needs its words asks for them
        EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 1);
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = args->window, .name = args->item->command,
                         .item = args->item, .words = words, .count = count);
        EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 0);
    }
}

// What a choice of the quick open opens: a file at its place where it has one, or a command run with its keys
static void window_quick_chosen(const GuiWindowCtx *args)
{
    const CliQuickChoice *const choice = args->choice;
    if (choice->type == CLI_QUICK_CHOSE_PATH)
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = choice->path,
                   .place = choice->placed ? &choice->place : NULL);
    }
    else if (choice->type == CLI_QUICK_CHOSE_COMMAND)
    {
        // a person chose the command, and a command that needs its words asks for them
        EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 1);
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = args->window, .name = choice->command);
        EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 0);
    }
}

// The commands of the Review popup, each on a review comment by its id. Open opens the comment's
// file at the line where it sits. Show Changes shows the file's changes. Resolve resolves the comment or opens it
// again, Delete deletes it, and Copy Comment puts its body on the clipboard. An id of `P` and a number names a comment
// of the pull request (forge_comments.h). The step takes the pull request's list as its job ends

// the commands of the Review popup, in the order of their acts
static const char *const s_comment_commands[5] = {"comment-open", "comment-changes", "comment-resolve",
                                                  "comment-delete", "comment-copy"};

static int window_comments_is(const GuiWindowCtx *args)
{
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_comment_commands,
                      .count = sizeof(s_comment_commands) / sizeof(s_comment_commands[0]));
}

// The command `name` on the comment of the pull request whose id is the first of `words`. A resolve and a delete run
// in a job of the forge's list, and the list comes again as the job ends. A failure goes to a notice
EMBED_INLINE int window_comments_forge_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const id = args->words[0];
    static CliForgeComment s_comment;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_forge_comments.find, CliForgeCommentsCfg, .id = id, .comment_out = &s_comment))
    {
        command_line_message_put(&(MessageCfg){.id = "review-comments.no-comment",
                                               .out = &err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){id},
                                               .count = 1u});
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : id, .failed = 1});
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-open"))
    {
        const Position place = {(s_comment.line != 0ULL) ? s_comment.line - 1ULL : 0ULL, 0ULL};
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = s_comment.path, .place = &place);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-changes"))
    {
        const char *const words[1] = {s_comment.path};
        return EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = "show-changes", .words = words,
                          .count = 1u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-copy"))
    {
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = s_comment.text);
        notice_post(&(NoticesCfg){.text = command_line_message("review-comments.copied")});
        return 1;
    }
    int started = 0;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-resolve"))
    {
        // `done` resolves its thread and `open` opens it again, and no word turns it over
        const char *const word = (args->count > 1u) ? args->words[1] : "";
        const int done = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "done");
        const int open = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "open");
        started = EMBED_CALL(cli_forge_comments.resolve, CliForgeCommentsCfg, .id = id,
                             .done = done || (!open && !s_comment.done), .err_msg = &err_msg);
    }
    else
    {
        started = EMBED_CALL(cli_forge_comments.remove, CliForgeCommentsCfg, .id = id, .err_msg = &err_msg);
    }
    if (!started && (mmgr_line_finish(&err_msg) != 0ULL))
    {
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
    }
    return started;
}

static void window_comments_step(const GuiWindowCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    unsigned long long length = 0ULL;
    if (!EMBED_CALL(cli_forge_comments.step, CliForgeCommentsCfg, .why_out = why, .length_out = &length))
    {
        return;
    }
    if (length != 0ULL)
    {
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
    }
    args->window->pending = 1;
}

static int window_comments_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (args->count == 0u)
    {
        // the comment's id comes first, and a person gives it where the call has none
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = args->name);
    }
    const char *const id = args->words[0];
    if (id[0] == 'P')
    {
        return EMBED_CALL(window_comments_forge_run, GuiWindowCtx, .window = window, .name = args->name,
                          .words = args->words, .count = args->count);
    }
    const unsigned int at = EMBED_CALL(cli_comments.find, CliCommentsCfg, .id = id);
    CliComment comment;
    if ((at == CLI_COMMENTS_NONE) || !EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = at, .comment_out = &comment))
    {
        char said[ERR_MSG_MAX_LEN];
        VerbaLinea line = {said, sizeof(said), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "review-comments.no-comment",
                                               .out = &line,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){id},
                                               .count = 1u});
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&line) != 0ULL) ? said : id, .failed = 1});
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-open"))
    {
        unsigned int line = comment.line;
        (void)EMBED_CALL(cli_comments.anchored, CliCommentsCfg, .root = command_line_root(), .at = at,
                         .line_out = &line);
        const Position place = {line, 0ULL};
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = comment.path, .place = &place);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-changes"))
    {
        const char *const words[1] = {comment.path};
        return EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = "show-changes", .words = words,
                          .count = 1u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-resolve"))
    {
        // `done` resolves it and `open` opens it again, and no word turns it over
        const char *const word = (args->count > 1u) ? args->words[1] : "";
        const int done = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "done");
        const int open = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "open");
        return EMBED_CALL(cli_comments.resolve, CliCommentsCfg, .id = id, .done = done || (!open && !comment.done));
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "comment-delete"))
    {
        return EMBED_CALL(cli_comments.remove, CliCommentsCfg, .id = id);
    }
    EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = comment.body);
    notice_post(&(NoticesCfg){.text = command_line_message("review-comments.copied")});
    return 1;
}

// The Containers pane's commands. They choose Docker or the cluster, read the list again, and
// start, stop or restart a container. A container's or a pod's logs, a terminal in it and a command in it each run in a
// tab of the terminal. A folder of a container opens in a window of its own. The command lines are the Containers pane
// module's (deploy/containers_pane.h). Its shape is the profiler's commands (window.c)

// the Containers pane's commands that the window runs here
static const char *const s_window_containers_commands[] = {
    "containers-type", "containers-read", "container-logs", "container-run",    "container-terminal",
    "container-open",  "container-start", "container-stop", "container-restart"};

// The Containers pane shown at the work's foot where it is not
EMBED_INLINE void window_containers_shown(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "containers");
    // the tools are fewer than an int counts
    if ((tool < g_tools_count) && (window->chrome.side_menu.foot != (int)tool))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
    }
    window->pending = 1;
}

// The act `key`, a word of the module's command lines, on the container or pod of `words`, run in a tab of the
// terminal. 1 where the tab started, else 0 with a notice that tells why
EMBED_INLINE int window_containers_terminal(const GuiWindowCtx *args)
{
    CliContainersLine line;
    if (!EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = args->key, .words = args->words,
                    .count = args->count, .line_out = &line))
    {
        notice_post(
            &(NoticesCfg){.text = command_line_message("window-containers.window-cannot-make-command"), .failed = 1});
        return 0;
    }
    if (!terminal_tabs_run(&(TerminalTabsCfg){.name = line.word[0], .words = line.word + 1, .count = line.count - 1u}))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("terminal.no-room"), .failed = 1});
        return 0;
    }
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = args->window);
    return 1;
}

// The folder of `words`, the container and then the folder, opened in a window of its own as `docker:name:folder`. 1
// where the window opened
EMBED_INLINE int window_containers_folder(const GuiWindowCtx *args)
{
    char far[PATH_MAX_LEN];
    VerbaLinea line = {far, sizeof(far), 0ULL};
    mmgr_line_put(&line, "docker:");
    mmgr_line_put(&line, args->words[0]);
    mmgr_line_ch(&line, ':');
    mmgr_line_put(&line, args->words[1]);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("containers.folder-too-long"), .failed = 1});
        return 0;
    }
    const char *const words[1] = {far};
    return EMBED_CALL(window_remote_window_open, GuiWindowCtx, .words = words, .count = 1u);
}

static int window_containers_is(const GuiWindowCtx *args)
{
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_window_containers_commands,
                      .count = sizeof(s_window_containers_commands) / sizeof(s_window_containers_commands[0]));
}

static int window_containers_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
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
                notice_post(&(NoticesCfg){.text = command_line_message("containers.type-needed"), .failed = 1});
                return 2;
            }
            EMBED_CALL(cli_containers_pane.kind_set, CliContainersPaneCfg,
                       .kind = pods ? CLI_CONTAINERS_PODS : CLI_CONTAINERS_DOCKER);
        }
        else if (!EMBED_CALL(cli_containers_pane.read, CliContainersPaneCfg, .kind = 0u))
        {
            notice_post(&(NoticesCfg){.text = command_line_message("containers.refreshing"), .failed = 1});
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
            return EMBED_CALL(window_words_rest_ask, GuiWindowCtx, .window = window, .name = name, .words = args->words)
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
        notice_post(&(NoticesCfg){.text = command_line_message("containers.busy"), .failed = 1});
        return 2;
    }
    EMBED_CALL(window_containers_shown, GuiWindowCtx, .window = window);
    return 1;
}

// The dialog's system window on the view's thread. It holds the dialog's raster and lattice, and
// passes each input to the dialog part (parts/dialog.c). It sends the answer to the kept command of the interface, or
// keeps it for the caller. The view opens the window modal over its owner while the dialog shows, and closes it after
// (thread.c)

typedef struct
{
    WindowWindow *window;
    const DialogChange *change;
} WindowDialogCtx;

int gui_window_dialog_ask(const GuiWindowDialogAskCfg *args)
{
    WindowWindow *const window = args->window;
    if (window->dialog.displayed || (args->owner >= VIEW_SURFACES) || (args->owner == VIEW_DIALOG))
    {
        return 0;
    }
    if (!EMBED_CALL(dialog_asking.ask, DialogAskCfg, .dialog = &window->dialog, .title = args->title,
                    .body = args->body, .labels = args->labels, .count = args->count, .preferred = args->preferred,
                    .error = args->error))
    {
        return 0;
    }
    window->dialog_owner = args->owner;
    window->dialog_held = args->held;
    window->dialog_answer = (DialogChange){DIALOG_NOTHING, DIALOG_BUTTONS_MAX};
    window->dialog_pending = 1;
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &window->dialog_ground, .paused = 0,
               .now_ms = clock_milliseconds());
    return 1;
}

void gui_window_dialog_want(const GuiWindowDialogWantCfg *args)
{
    EMBED_CALL(dialog_wanting.want, DialogWantCfg, .dialog_read = &args->window->dialog,
               .glyphs = &args->window->glyphs, .scale = args->window->system_scale,
               .width_pointer = args->width_pointer, .height_pointer = args->height_pointer);
}

// The dialog's answer taken: the command that waits answered with the pressed button's label, or refused for a close.
// Else the answer stays for the caller. The lattice stops while no dialog shows
EMBED_INLINE void window_dialog_answered(const WindowDialogCtx *args)
{
    WindowWindow *const window = args->window;
    const DialogChange *const change = args->change;
    window->dialog_answer = *change;
    if (window->dialog_held)
    {
        window->dialog_held = 0;
        if (change->type == DIALOG_ANSWERED)
        {
            reach_held_answer(&(ReachCfg){.done = 1, .text = window->dialog.label[change->button]});
        }
        else
        {
            reach_held_answer(
                &(ReachCfg){.done = 0, .text = command_line_message("window-dialog.dialog-closed-no-answer")});
        }
    }
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &window->dialog_ground, .paused = 1,
               .now_ms = clock_milliseconds());
}

// a change the dialog answered: a new frame owed, and the answer taken where the dialog ended
EMBED_INLINE void window_dialog_changed(const WindowDialogCtx *args)
{
    const unsigned int type = args->change->type;
    if (type == DIALOG_NOTHING)
    {
        return;
    }
    args->window->dialog_pending = 1;
    if ((type == DIALOG_ANSWERED) || (type == DIALOG_CLOSED))
    {
        // the dialog's window closed sends no leave: its pointer goes off with the window, and the main window's
        // pointer follows the next move
        Pointer *const pointer = &args->window->dialog_pointer;
        (void)EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = pointer->x,
                         .y = pointer->y, .shape = pointer->shape, .shown = 0);
        EMBED_CALL(window_dialog_answered, WindowDialogCtx, .window = args->window, .change = args->change);
    }
}

void gui_window_dialog_resize(const GuiWindowWidthCfg *args)
{
    WindowWindow *const window = args->window;
    const unsigned int width = args->width;
    const unsigned int height = args->height;
    window->dialog_system_scale = args->system_scale;
    EMBED_CALL(dialog_width.resize, DialogWidthCfg, .dialog = &window->dialog, .glyphs = &window->glyphs,
               .width = width, .height = height, .scale = args->system_scale);
    window->dialog_pending = 1;
    // The raster's pixels are for as long as the view does, as the system shows them again each time it paints.
    // The window makes them once, with room for the largest monitor
    if (window->dialog_raster.pixels == NULL)
    {
        const unsigned int max_width = (width > window->display_width) ? width : window->display_width;
        const unsigned int max_height = (height > window->display_height) ? height : window->display_height;
        if (!EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &window->dialog_raster, .width = max_width,
                        .height = max_height, .part = BLOCK_DIALOG) ||
            !EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &window->dialog_ground_raster, .width = max_width,
                        .height = max_height, .part = BLOCK_DIALOG_GROUND) ||
            !EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &window->dialog_ground_next, .width = max_width,
                        .height = max_height, .part = BLOCK_DIALOG_GROUND, .segment = 1u))
        {
            return;
        }
        window->dialog_capacity = (unsigned long long)max_width * max_height;
    }
    if (((unsigned long long)width * height) > window->dialog_capacity)
    {
        return;
    }
    window->dialog_raster.width = width;
    window->dialog_raster.height = height;
    window->dialog_ground_raster.width = width;
    window->dialog_ground_raster.height = height;
    window->dialog_ground_next.width = width;
    window->dialog_ground_next.height = height;
    EMBED_CALL(gui_ground.settled, GuiGroundCfg, .ground = &window->dialog_ground);
    (void)EMBED_CALL(window_background_raster.layout, BackgroundRasterCfg, .now_ms = clock_milliseconds(),
                     .background_fill = &window->dialog_ground, .raster = &window->dialog_ground_raster,
                     .raster_next = &window->dialog_ground_next, .width = width, .height = height,
                     .scale = args->system_scale, .palette = window->palette);
}

void gui_window_dialog_hits(const GuiWindowHitsCfg *args)
{
    const Dialog *const dialog = &args->window->dialog;
    ViewHits *const hits = args->hits;
    hits->width = dialog->width;
    hits->height = dialog->height;
    // the dialog keeps the size it opened at, and it has no border to drag
    hits->border = 0;
    hits->minimize = (Rect){0, 0, 0, 0};
    hits->maximize = (Rect){0, 0, 0, 0};
    hits->close = (Rect){0, 0, 0, 0};
    // The close mark and each button take their presses. The rest of the head band moves the window
    hits->client[0] = EMBED_CALL(window_dialog_read.close_rect, DialogReadCfg, .dialog_read = dialog);
    hits->clients = 1u;
    for (unsigned int at = 0u; (at < dialog->buttons) && (hits->clients < WINDOW_HIT_CLIENTS); at += 1u)
    {
        hits->client[hits->clients] =
            EMBED_CALL(window_dialog_read.button_rect, DialogReadCfg, .dialog_read = dialog, .at = at);
        hits->clients += 1u;
    }
    hits->caption = EMBED_CALL(window_dialog_read.head_rect, DialogReadCfg, .dialog_read = dialog);
}

unsigned int gui_window_dialog_hit(const GuiWindowInputCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_dialog_hits_table.hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return EMBED_CALL(gui_chrome.hit_of, GuiChromeCfg, .hits_read = &hits, .x = args->input->x, .y = args->input->y);
}

void gui_window_dialog_draw(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    window->dialog_pending = 0;
    if (window->dialog_raster.pixels == NULL)
    {
        return;
    }
    // the lattice under the panes where the window positioned it at the dialog's size, else the deep color
    const Raster *const ground = &window->dialog_ground.raster;
    const int positioned = window->dialog_ground.positioned && (ground->pixels != NULL) &&
                           (ground->width == window->dialog_raster.width) &&
                           (ground->height == window->dialog_raster.height);
    EMBED_CALL(dialog_drawing.draw, DialogDrawCfg, .dialog_read = &window->dialog, .raster = &window->dialog_raster,
               .glyphs = &window->glyphs, .palette = window->palette, .ground = positioned ? ground : NULL);
}

void gui_window_dialog_close(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    if (!window->dialog.displayed)
    {
        return;
    }
    window->dialog.displayed = 0;
    const DialogChange closed = {DIALOG_CLOSED, DIALOG_BUTTONS_MAX};
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = window, .change = &closed);
}

static void window_dialog_move(const InputHandlerCfg *args)
{
    DialogChange change;
    EMBED_CALL(dialog_point.move, DialogPointCfg, .dialog = &args->window->dialog, .x = args->input->x,
               .y = args->input->y, .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = args->window, .change = &change);
}

static void window_dialog_press(const InputHandlerCfg *args)
{
    if (args->input->button != BUTTON_LEFT)
    {
        return;
    }
    DialogChange change;
    EMBED_CALL(dialog_point.press, DialogPointCfg, .dialog = &args->window->dialog, .x = args->input->x,
               .y = args->input->y, .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = args->window, .change = &change);
}

static void window_dialog_release(const InputHandlerCfg *args)
{
    if (args->input->button != BUTTON_LEFT)
    {
        return;
    }
    DialogChange change;
    EMBED_CALL(dialog_point.release, DialogPointCfg, .dialog = &args->window->dialog, .x = args->input->x,
               .y = args->input->y, .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = args->window, .change = &change);
}

static void window_dialog_leave(const InputHandlerCfg *args)
{
    DialogChange change;
    EMBED_CALL(dialog_point.move, DialogPointCfg, .dialog = &args->window->dialog, .x = -1, .y = -1, .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = args->window, .change = &change);
}

static void window_dialog_key(const InputHandlerCfg *args)
{
    DialogChange change;
    EMBED_CALL(dialog_keys.key, DialogKeyCfg, .dialog = &args->window->dialog, .name = args->input->name,
               .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = args->window, .change = &change);
}

// the focus come to the dialog or gone from it: the signal on its border and on the button with the keys follows it
static void window_dialog_focus(const InputHandlerCfg *args)
{
    args->window->dialog.focused = 1;
    args->window->dialog_pending = 1;
}

static void window_dialog_blur(const InputHandlerCfg *args)
{
    args->window->dialog.focused = 0;
    args->window->dialog_pending = 1;
}

static const InputHandlers s_dialog_handlers = {{[INPUT_MOVED] = window_dialog_move,
                                                 [INPUT_DOWN] = window_dialog_press,
                                                 [INPUT_UP] = window_dialog_release,
                                                 [INPUT_LEFT] = window_dialog_leave,
                                                 [INPUT_KEY] = window_dialog_key,
                                                 [INPUT_FOCUS] = window_dialog_focus,
                                                 [INPUT_BLUR] = window_dialog_blur}};

void gui_window_dialog_input(const GuiWindowInputTypeCfg *args)
{
    EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &s_dialog_handlers, .window = args->window,
               .input = args->input);
    // the pointer is on a surface of its own: its move draws nothing on the dialog's frame
    (void)EMBED_CALL(gui_window_pointer_table.surface, GuiWindowPointerCfg, .pointer = &args->window->dialog_pointer,
                     .input = args->input,
                     .hit = EMBED_CALL(gui_window_dialog_input_hit.hit, GuiWindowInputCfg, .window_read = args->window,
                                       .input = args->input));
}

// The runs of SQL, the actions of the language servers and the steps through the problems. Also the
// macros, the status bar's layout, and the Edit and File menus' commands.

// One run of SQL from the editor. It holds the place of the cursor and the anchor, and whether the whole text runs.
// Last, it holds whether the Database pane took the run
typedef struct
{
    Position cursor;
    Position anchor;
    int whole;
    int started;
} WindowSqlRun;

// A place in a text read whole: the text, `length` bytes, and the place
typedef struct
{
    const char *text;
    unsigned long long length;
    Position place;
} WindowSqlByte;

// the byte of `text` where the place `place` falls: its line's start, and the column's byte on it
EMBED_INLINE unsigned long long window_sql_byte(const WindowSqlByte *args)
{
    const char *const text = args->text;
    const unsigned long long length = args->length;
    const Position place = args->place;
    unsigned long long at = 0ULL;
    for (unsigned long long line = 0ULL; (line < place.line) && (at < length); line += 1ULL)
    {
        const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .byte = '\n'});
        at = (end != NULL) ? (unsigned long long)(end - text) + 1ULL : length;
    }
    const char *const line_end = cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .byte = '\n'});
    const unsigned long long size = (line_end != NULL) ? (unsigned long long)(line_end - text) - at : length - at;
    // a column is far inside what an unsigned int counts
    return at + EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = text + at, .size = size,
                           .col = (unsigned int)place.col);
}

// The view's text read whole, and the SQL that the run takes sent to the Database pane's chosen connection. This SQL
// is the whole text, or the choice where the view has one. Else it is the statement around the cursor, from the `;`
// before it to the `;` after it
static void window_sql_text(const EachTextLengthCfg *args)
{
    WindowSqlRun *const run = args->context;
    unsigned long long from = 0ULL;
    unsigned long long to = args->length;
    if (!run->whole)
    {
        const unsigned long long cursor = EMBED_CALL(window_sql_byte, WindowSqlByte, .text = args->text,
                                                     .length = args->length, .place = run->cursor);
        const unsigned long long anchor = EMBED_CALL(window_sql_byte, WindowSqlByte, .text = args->text,
                                                     .length = args->length, .place = run->anchor);
        from = (anchor < cursor) ? anchor : cursor;
        to = (anchor < cursor) ? cursor : anchor;
        if (from == to)
        {
            const char *const before = cellul.chr_last(&(CatenaFinitaCfg){.src = args->text, .cap = from, .byte = ';'});
            const char *const after =
                cellul.chr(&(CatenaFinitaCfg){.src = args->text + from, .cap = args->length - from, .byte = ';'});
            from = (before != NULL) ? (unsigned long long)(before - args->text) + 1ULL : 0ULL;
            to = (after != NULL) ? (unsigned long long)(after - args->text) : args->length;
        }
    }
    // the blanks at either end left out
    from += cellul.span(&(CatenaFinitaCfg){.src = args->text + from, .cap = to - from, .other = TEXT_WHITE});
    to -= (to > from)
              ? cellul.span_last(&(CatenaFinitaCfg){.src = args->text + from, .cap = to - from, .other = TEXT_WHITE})
              : 0ULL;
    run->started = (to > from) && EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .statement = args->text + from,
                                             .size = to - from, .answered = 0, .root = command_line_root());
}

// The SQL of the view displayed run on the Database pane's chosen connection. It is the whole file where `on` is 1.
// Else it is the statement at the cursor or the choice. 1, or 0 with a notice
static int window_sql_run(const GuiWindowCtx *args)
{
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    WindowSqlRun run;
    memor.set(&(MemoriaCfg){.dst = &run, .val = 0, .bytes = sizeof(run)});
    run.whole = args->on;
    if ((key == NULL) || !view_cursor(&(ViewCursorCfg){.key = key, .cursor = &run.cursor, .anchor = &run.anchor}))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("sql.no-file"), .failed = 1});
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = window_sql_text, .context = &run);
    if (!run.started)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("sql.busy"), .failed = 1});
    }
    return run.started;
}

// The max bytes of the titles of a code action ask, a line each, and of the edits of one action
#define GUI_WINDOW_ACTIONS_BYTES 8192u
#define GUI_WINDOW_ACT_BYTES (1u << 20u)

// The action titled `name` of the last ask carried out. Its edits go into the views of the tree, and a command's edits
// come later from its server. A notice tells what changed or why it failed. 1, or 0 with a notice
static int window_act(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    PlatformText edits;
    platform_text_begun(&edits, GUI_WINDOW_ACT_BYTES, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
    int done = servers_act(&(ServersActionsCfg){
        .title = args->name, .root = command_line_root(), .out = &edits.line, .err_msg = &err_msg});
    unsigned int files = 0u;
    if (done && (platform_text_size(&edits) > 0ULL))
    {
        done = servers_edits_write(&(ServersEditsCfg){.root = command_line_root(),
                                                      .text = edits.cell,
                                                      .size = platform_text_size(&edits),
                                                      .rows = window->rows,
                                                      .columns = window->columns,
                                                      .files_out = &files,
                                                      .err_msg = &err_msg}) >= 0;
    }
    platform_text_ended(&edits);
    if (!done)
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.quick-fix-did-not", .name = why);
        return 0;
    }
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "window-edit.applied", .name = args->name, .on = 0);
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
    return 1;
}

// The kind of code action that the command `name` asks for, as its catalog item's `action` names it: NULL where it
// asks for none
static const char *window_refactor_kind(const GuiWindowCtx *args)
{
    CommandLineItem item;
    return (menus_named(&(MenusCfg){.name = args->name, .item = &item}) && (item.action != NULL) &&
            (item.action[0] != '\0'))
               ? item.action
               : NULL;
}

// The code actions at the cursor of the view displayed, over its choice where it has one. `value` narrows them to a
// kind, NULL for every kind. A lone action of a kind runs at once. More open a menu at the caret, a row for each, which
// runs quick-fix-apply with its title. 1, or 0 with a notice where there is none
static int window_actions_open(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char path[PATH_MAX_LEN];
    Position cursor;
    Position anchor;
    // the language servers know a file by the whole path that its view serves
    if ((key == NULL) || !EMBED_CALL(view_full_type.serve, ViewFullTypeCfg, .key = key, .full_out = path) ||
        !view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor, .anchor = &anchor}))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("editor.no-file"), .failed = 1});
        return 0;
    }
    const int before = (anchor.line < cursor.line) || ((anchor.line == cursor.line) && (anchor.col < cursor.col));
    const Position from = before ? anchor : cursor;
    const Position to = before ? cursor : anchor;
    char titles[GUI_WINDOW_ACTIONS_BYTES];
    VerbaLinea out = {titles, sizeof(titles), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // a place in a file is far inside what an unsigned int counts
    const int count = servers_actions(&(ServersActionsCfg){.path = path,
                                                           .from = {(unsigned int)from.line, (unsigned int)from.col},
                                                           .to = {(unsigned int)to.line, (unsigned int)to.col},
                                                           .only = args->value,
                                                           .out = &out,
                                                           .err_msg = &err_msg});
    if ((count <= 0) || (mmgr_line_finish(&out) == 0ULL))
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        notice_post(&(NoticesCfg){.text = (count < 0) ? why : command_line_message("window-notice.no-code-actions"),
                                  .failed = 1});
        return 0;
    }
    // each title ended in place at its line end, a row of the menu
    const char *line = titles;
    menus_own_begin();
    for (int at = 0; at < count; at += 1)
    {
        char *const end = (char *)cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = sizeof(titles), .byte = '\n'});
        if (end == NULL)
        {
            break;
        }
        *end = '\0';
        menus_own_row(
            &(MenusCfg){.item = &(CommandLineItem){line, "quick-fix-apply", "", line, "", "", 0, 0, 0, 0, 0u}});
        line = end + 1;
    }
    if ((count == 1) && (args->value != NULL))
    {
        return EMBED_CALL(window_act, GuiWindowCtx, .window = window, .name = titles);
    }
    const Rect caret =
        EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg, .editor_read = &window->editor,
                   .glyphs = &window->glyphs, .place = window->frame.editor, .scale = window->frame.scale);
    menus_own_open(&(MenusCfg){.rows = NULL,
                               .count = menus_own_count(),
                               .place = MENU_PLACE_POINT,
                               .x = caret.x,
                               .y = caret.y + caret.height});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    return 1;
}

// The keys bound to retained macros, each saved as `keys.macro.` and the macro's name. The window reads them at its
// start and keeps them as the reader binds them. A key press reads them here and not from the disk. Each binding is the
// macro's name and its keys, at most GUI_WINDOW_MACRO_BOUND of them
#define GUI_WINDOW_MACRO_KEYS_KEY "keys.macro."
#define GUI_WINDOW_MACRO_BOUND 32u
typedef struct
{
    char name[NAME_MAX_LEN];
    char keys[NAME_MAX_LEN];
} GuiMacroBinding;
static GuiMacroBinding s_macro_bound[GUI_WINDOW_MACRO_BOUND];
static unsigned int s_macro_bound_count;

// The macro `name` bound to the keys `value`, or its binding taken out where `value` is NULL or empty. 1, or 0 where
// the bindings are full or a text passes its bound
EMBED_INLINE int window_macro_bind(const GuiWindowCtx *args)
{
    unsigned int at = 0u;
    while ((at < s_macro_bound_count) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = s_macro_bound[at].name, .other = args->name, .cap = NAME_MAX_LEN}))
    {
        at += 1u;
    }
    if ((args->value == NULL) || (args->value[0] == '\0'))
    {
        if (at < s_macro_bound_count)
        {
            s_macro_bound_count -= 1u;
            s_macro_bound[at] = s_macro_bound[s_macro_bound_count];
        }
        return 1;
    }
    const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = NAME_MAX_LEN});
    const unsigned long long keys_length = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = NAME_MAX_LEN});
    if ((at == GUI_WINDOW_MACRO_BOUND) || (name_length >= NAME_MAX_LEN) || (keys_length >= NAME_MAX_LEN))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_macro_bound[at].name, .src = args->name, .bytes = name_length + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = s_macro_bound[at].keys, .src = args->value, .bytes = keys_length + 1ULL});
    s_macro_bound_count += (at == s_macro_bound_count) ? 1u : 0u;
    return 1;
}

// the bindings read from the saved `entries`, the ones before forgotten
static void window_macro_bindings_read(const GuiWindowCtx *args)
{
    s_macro_bound_count = 0u;
    for (unsigned int at = 0u; at < args->entries->count; at += 1u)
    {
        char key[PATH_MAX_LEN];
        char value[NAME_MAX_LEN];
        const char *const read =
            state_entry_key(&(StateEntryCfg){.entries = args->entries, .at = at, .out = key, .capacity = sizeof(key)});
        if ((read == NULL) ||
            !cellul.starts(&(CatenaFinitaCfg){.src = read, .other = GUI_WINDOW_MACRO_KEYS_KEY, .cap = PATH_MAX_LEN}))
        {
            continue;
        }
        const char *const keys = state_entry_value(
            &(StateEntryCfg){.entries = args->entries, .key = read, .out = value, .capacity = sizeof(value)});
        (void)EMBED_CALL(window_macro_bind, GuiWindowCtx, .name = read + sizeof(GUI_WINDOW_MACRO_KEYS_KEY) - 1u,
                         .value = keys);
    }
}

// the retained macro whose keys are the key `name`, NULL for none
static const char *window_macro_keyed(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < s_macro_bound_count; at += 1u)
    {
        if (menus_keys_name(&(MenusCfg){.keys = s_macro_bound[at].keys, .name = args->name}))
        {
            return s_macro_bound[at].name;
        }
    }
    return NULL;
}

// the Edit menu's commands run here: whether `name` is one
static int window_edit_is(const GuiWindowCtx *args)
{
    static const char *const s_edit_commands[] = {
        "undo-history",   "compare-clipboard", "macro-record",   "macro-play",          "macro-retain",
        "continuation",   "doc-margin",        "commit-compare", "commit-file-changes", "history-difference",
        "history-revert", "macro-forget",      "macro-keys",     "commit-open"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_edit_commands,
                      .count = sizeof(s_edit_commands) / sizeof(s_edit_commands[0]));
}

// A key or a text the view takes, put as a line of the macro while a macro records and no record plays. `key` is the
// line's type, `key` or `text`, and `name` its `row` bytes, with a backslash and a line break escaped. A record the
// macro's bytes cannot hold ends the macro
static void window_macro_recorded(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (!window->macro_recording || window->macro_playing)
    {
        return;
    }
    VerbaLinea line = {window->macro + window->macro_length, (sizeof(window->macro) - 1u) - window->macro_length, 0ULL};
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, ' ');
    for (unsigned long long at = 0ULL; at < args->row; at += 1ULL)
    {
        const char byte = args->name[at];
        if (byte == '\\')
        {
            mmgr_line_put(&line, "\\\\");
        }
        else if (byte == '\n')
        {
            mmgr_line_put(&line, "\\n");
        }
        else
        {
            mmgr_line_ch(&line, byte);
        }
    }
    mmgr_line_ch(&line, '\n');
    if (!mmgr_line_ok(&line))
    {
        window->macro_recording = 0;
        notice_post(&(NoticesCfg){.text = command_line_message("macro.full"), .failed = 1});
        window->macro[window->macro_length] = '\0';
        return;
    }
    window->macro_length += line.at;
    window->macro[window->macro_length] = '\0';
}

// the macro `name`, `row` bytes of lines, played once: each `key` line's name sent to the view as a key, each `text`
// line's bytes typed, the escapes undone
EMBED_INLINE void window_macro_played(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const text = args->name;
    const unsigned long long size = args->row;
    window->macro_playing = 1;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long end = at + EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                       .text = text + at, .at = 0ULL, .size = size - at, .set = "\n");
        const int keyed = cellul.starts(&(CatenaFinitaCfg){.src = text + at, .other = "key ", .cap = end - at});
        const int typed = cellul.starts(&(CatenaFinitaCfg){.src = text + at, .other = "text ", .cap = end - at});
        unsigned long long read = at + (keyed ? 4ULL : 5ULL);
        char line[GUI_WINDOW_MACRO_BYTES];
        unsigned long long length = 0ULL;
        // the bytes up to each backslash copied whole, the byte after it its escape: n a line feed, any other itself
        while ((keyed || typed) && (read < end))
        {
            const unsigned long long plain =
                EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text + read, .at = 0ULL,
                           .size = end - read, .set = "\\");
            memor.cpy(&(MemoriaCfg){.dst = line + length, .src = text + read, .bytes = plain});
            length += plain;
            read += plain;
            if (read < end)
            {
                const int escaped = (read + 1ULL < end);
                line[length] = escaped ? ((text[read + 1ULL] == 'n') ? '\n' : text[read + 1ULL]) : text[read];
                length += 1ULL;
                read += escaped ? 2ULL : 1ULL;
            }
        }
        line[length] = '\0';
        if (keyed)
        {
            EMBED_CALL(window_key_take, GuiWindowCtx, .window = window, .name = line, .on = 0);
        }
        else if (typed)
        {
            const ViewInput input = {.type = VIEW_TEXT, .text = line, .length = length};
            EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
            EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &input, .edited = 1);
        }
        at = end + 1ULL;
    }
    window->macro_playing = 0;
}

// The file `name` as the commit `value` left it, opened in the editor. The text goes in a cell of the temporary tier
// for this call alone, GUI_WINDOW_CLIPBOARD_BYTES at the most. A text past that refuses with a notice. The file of the
// text is in orior's folder: `commit_`, the commit's id, an underscore, then the path with each slash an underscore.
// 1, or 0 with the reason posted
EMBED_INLINE int window_commit_file_open(const GuiWindowCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char home[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        mmgr_line_put(&line, home);
        mmgr_line_put(&line, "/commit_");
        mmgr_line_put(&line, args->value);
        mmgr_line_ch(&line, '_');
        const char *const name = args->name;
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = PATH_MAX_LEN});
        unsigned long long at = 0ULL;
        while (at < length)
        {
            const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = name + at, .cap = length - at, .byte = '/'});
            // the slash is inside the name, at or after `at`
            const unsigned long long end = (slash != NULL) ? (unsigned long long)(slash - name) : length;
            (void)mmgr_line_put_n(&line, name + at, end - at);
            if (slash != NULL)
            {
                mmgr_line_ch(&line, '_');
            }
            at = end + 1ULL;
        }
    }
    const int named = (line.at != 0ULL) && (mmgr_line_finish(&line) != 0ULL);
    PlatformText text;
    platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
    const int read = named && (text.cell != NULL) &&
                     EMBED_CALL(cli_git_root_file.text_at, CliGitRootFileCfg, .root = command_line_root(),
                                .file = args->name, .id = args->value, .out = &text.line, .err_msg = &err_msg) &&
                     mmgr_line_ok(&text.line);
    const unsigned long long size = read ? mmgr_line_finish(&text.line) : 0ULL;
    const int written =
        read && EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path,
                           .bytes = (size != 0ULL) ? platform_text_bytes(&text) : "", .size = size, .fresh = 1);
    platform_text_ended(&text);
    if (written)
    {
        EMBED_CALL(window_own_file_open, GuiWindowCtx, .window = args->window, .name = path);
        return 1;
    }
    notice_post(&(NoticesCfg){
        .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-open-file"),
        .failed = 1});
    return 0;
}

// The diff view opened over the editor from `source` for the displayed file, or the file at `name` where it is not
// NULL. It compares with the clipboard's `value` of `row` bytes, or the snapshot at `at_ms`. Returns 1, or 0 with the
// reason posted
EMBED_INLINE int window_diff_opened(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = command_line_root(),
                   .source = args->event, .path = args->name, .text = args->value,
                   .size = (args->value != NULL) ? args->row : 0ULL, .at_ms = args->row, .err_msg = &err_msg))
    {
        EMBED_CALL(window_work.open, WorkCfg, .work = &args->window->work, .table = &gui_diffview_table,
                   .frame = &window->frame);
        return 1;
    }
    if (mmgr_line_finish(&err_msg) != 0ULL)
    {
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
    }
    return 0;
}

// The call writes the save of Local History stamped `row` over the view of the file `name`. The write runs from the
// first line to the end of the last, as one step. One undo takes it back. The file opens where no view holds it. The
// save's text is in a cell of the temporary tier for this call alone. 1, or 0 with the reason posted
EMBED_INLINE int window_history_reverted(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = args->name, .place = NULL);
    EMBED_CALL(window_editor_frame_read, GuiWindowCtx, .window = window);
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const ViewFrame *const frame = window->editor.frame;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    PlatformText text;
    platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
    const int read = (key != NULL) && (frame != NULL) && (text.cell != NULL) &&
                     EMBED_CALL(cli_history.read, CliHistoryCfg, .root = command_line_root(), .path = args->name,
                                .at = args->row, .out = &text.line, .err_msg = &err_msg);
    const unsigned long long length = read ? mmgr_line_finish(&text.line) : 0ULL;
    if (read)
    {
        // the last line of the view and its units, which the replacement runs to
        const unsigned long long last = (frame->lines > 0ULL) ? frame->lines - 1ULL : 0ULL;
        unsigned long long units = 0ULL;
        (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = key, .line = last, .count = &units,
                         .dst = NULL, .capacity = 0ULL, .from = 0ULL);
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window,
                   .view_input = &(ViewInput){.type = VIEW_REPLACE,
                                              .text = (length != 0ULL) ? platform_text_bytes(&text) : "",
                                              .length = length,
                                              .from = (Position){0ULL, 0ULL},
                                              .to = (Position){last, units}},
                   .edited = 1);
    }
    platform_text_ended(&text);
    if (!read)
    {
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL)
                                              ? why
                                              : command_line_message("window-notice.cannot-read-snapshot"),
                                  .failed = 1});
    }
    return read;
}

// The saves of Local History of the file `name` in a menu at the editor's corner, the newest first. The stamps are
// `stamps`, `count` of them, the oldest first. A row shows the catalog's label of its command, then the save's day and
// second. The rows of Compare with File come first, then a line, then the rows of Restore Contents. Each group holds
// GUI_WINDOW_HISTORY_ROWS rows at most
#define GUI_WINDOW_HISTORY_ROWS 10u
EMBED_INLINE void window_history_menu(const GuiWindowCtx *args)
{
    const char *const commands[2] = {"history-difference", "history-revert"};
    const unsigned int shown = (args->count < GUI_WINDOW_HISTORY_ROWS) ? args->count : GUI_WINDOW_HISTORY_ROWS;
    menus_own_begin();
    for (unsigned int group = 0u; group < 2u; group += 1u)
    {
        CommandLineItem item;
        if (!menus_named(&(MenusCfg){.name = commands[group], .item = &item}))
        {
            continue;
        }
        if (group != 0u)
        {
            menus_own_line();
        }
        for (unsigned int at = 0u; at < shown; at += 1u)
        {
            const unsigned long long stamp = args->stamps[args->count - 1u - at];
            Civil civil = {1970u, 1u, 1u, 0u, 0u};
            EMBED_CALL(clock_civil, ClockCivilCtx, .seconds = stamp / 1000ULL, .civil_out = &civil);
            char label[LABEL_MAX_LEN];
            VerbaLinea line = {label, sizeof(label), 0ULL};
            mmgr_line_put(&line, item.label);
            mmgr_line_put(&line, "  ");
            mmgr_line_decimal(&line, civil.year, 4u);
            mmgr_line_ch(&line, '-');
            mmgr_line_decimal(&line, civil.month, 2u);
            mmgr_line_ch(&line, '-');
            mmgr_line_decimal(&line, civil.day, 2u);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal(&line, civil.hour, 2u);
            mmgr_line_ch(&line, ':');
            mmgr_line_decimal(&line, civil.minute, 2u);
            mmgr_line_ch(&line, ':');
            mmgr_line_decimal(&line, (stamp / 1000ULL) % 60ULL, 2u);
            // the row's words: the file's path, a tab, then the save's stamp
            char words[PATH_MAX_LEN];
            VerbaLinea words_line = {words, sizeof(words), 0ULL};
            mmgr_line_put(&words_line, args->name);
            mmgr_line_ch(&words_line, '\t');
            mmgr_line_decimal(&words_line, stamp, 1u);
            if ((mmgr_line_finish(&line) != 0ULL) && (mmgr_line_finish(&words_line) != 0ULL))
            {
                menus_own_row(
                    &(MenusCfg){.item = &(CommandLineItem){label, commands[group], "", words, "", "", 0, 0, 0, 0, 0u}});
            }
        }
    }
    menus_own_open(&(MenusCfg){.rows = NULL,
                               .count = menus_own_count(),
                               .place = MENU_PLACE_POINT,
                               .x = args->window->frame.editor.x,
                               .y = args->window->frame.editor.y});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = args->window);
}

// the Edit menu's commands with their `words`, `count` of them: 1 where one ran, 0 where the window refused it with a
// notice
static int window_edit_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : NULL;
    // A commit's file against the file as it is or against another commit, and a commit's changes to a file, each in
    // the diff view
    const int compare = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-compare");
    const int changes = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-file-changes");
    if ((compare || changes) && (args->count < 2u))
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
    }
    if (compare || changes)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const unsigned int source =
            changes ? CLI_DIFF_VIEW_PARENT : ((args->count > 2u) ? CLI_DIFF_VIEW_COMMITS : CLI_DIFF_VIEW_COMMIT);
        if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = command_line_root(),
                       .source = source, .path = changes ? args->words[1] : args->words[0],
                       .id = changes ? args->words[0] : args->words[1],
                       .other_id = (args->count > 2u) ? args->words[2] : NULL, .err_msg = &err_msg))
        {
            EMBED_CALL(window_work.open, WorkCfg, .work = &args->window->work, .table = &gui_diffview_table,
                       .frame = &window->frame);
            return 1;
        }
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.compare-failed"),
            .failed = 1});
        return 0;
    }
    // A file as a commit left it, the words the file and the commit. Its text goes to a file of its own in orior's
    // folder, and the editor opens that file. An edit of it changes no commit
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-open"))
    {
        if (args->count < 2u)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        return EMBED_CALL(window_commit_file_open, GuiWindowCtx, .window = window, .name = args->words[0],
                          .value = args->words[1]);
    }
    // A file's save in Local History against the file, or written over the file's view as one step
    const int difference = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "history-difference");
    const int revert = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "history-revert");
    if (difference || revert)
    {
        const char *stop = NULL;
        const unsigned long long stamp =
            (args->count >= 2u) ? cellul.to_ulong(&(TransfiguroCfg){.src = args->words[1], .end = &stop}) : 0ULL;
        if ((stop == NULL) || (stop == args->words[1]))
        {
            notice_post(&(NoticesCfg){.text = command_line_message("history.words-needed"), .failed = 1});
            return 0;
        }
        if (difference)
        {
            return EMBED_CALL(window_diff_opened, GuiWindowCtx, .window = window, .event = CLI_DIFF_VIEW_SNAPSHOT,
                              .name = args->words[0], .row = stamp);
        }
        return EMBED_CALL(window_history_reverted, GuiWindowCtx, .window = window, .name = args->words[0],
                          .row = stamp);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "undo-history"))
    {
        // Local History: the displayed file against its snapshot, the newest, or the one whose stamp is the word
        const int displayed = editor_view_displayed();
        // a displayed view is at a place the count holds
        char path[PATH_MAX_LEN];
        if ((displayed < 0) || !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}))
        {
            notice_post(&(NoticesCfg){.text = command_line_message("editor.no-file"), .failed = 1});
            return 0;
        }
        unsigned long long stamps[GUI_WINDOW_SNAPSHOTS];
        const unsigned int count =
            EMBED_CALL(cli_history_stamps_table.stamps, CliHistoryStampsCfg, .root = command_line_root(), .path = path,
                       .stamps_out = stamps, .capacity = GUI_WINDOW_SNAPSHOTS);
        if (count == 0u)
        {
            notice_post(&(NoticesCfg){.text = command_line_message("history.none"), .failed = 1});
            return 0;
        }
        // with no word and more than one save, the saves open in a menu to choose from
        if ((first == NULL) && (count > 1u))
        {
            EMBED_CALL(window_history_menu, GuiWindowCtx, .window = window, .name = path, .stamps = stamps,
                       .count = count);
            return 1;
        }
        unsigned long long at_ms = stamps[count - 1u];
        if (first != NULL)
        {
            const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = first, .cap = 32ULL});
            unsigned long long end = 0ULL;
            const unsigned long long stamp =
                EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = first, .at = 0ULL, .size = size, .end = &end);
            at_ms = ((size != 0ULL) && (end == size)) ? stamp : at_ms;
        }
        return EMBED_CALL(window_diff_opened, GuiWindowCtx, .window = window, .event = CLI_DIFF_VIEW_SNAPSHOT,
                          .name = path, .row = at_ms);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "compare-clipboard"))
    {
        // the clipboard's text against the displayed file; the view copies the text, and the cell goes back at once
        PlatformText text;
        platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
        if (text.cell == NULL)
        {
            notice_post(&(NoticesCfg){.text = command_line_message("clipboard.unreadable"), .failed = 1});
            return 0;
        }
        (void)command_line_clipboard_text_read(&(Ctx){.text_verba_linea_pointer = &text.line});
        const unsigned long long length = (mmgr_line_finish(&text.line) != 0ULL) ? platform_text_size(&text) : 0ULL;
        int opened = 0;
        if (length == 0ULL)
        {
            notice_post(&(NoticesCfg){.text = command_line_message("clipboard.no-text"), .failed = 1});
        }
        else
        {
            opened = EMBED_CALL(window_diff_opened, GuiWindowCtx, .window = window, .event = CLI_DIFF_VIEW_CLIPBOARD,
                                .value = text.cell, .row = length);
        }
        platform_text_ended(&text);
        return opened;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "macro-record"))
    {
        // the macro starts, and the last macro goes; or the macro ends
        if (window->macro_recording)
        {
            window->macro_recording = 0;
            notice_post(&(NoticesCfg){.text = command_line_message("macro.recorded"), .failed = 0});
        }
        else
        {
            window->macro_length = 0ULL;
            window->macro[0] = '\0';
            window->macro_recording = 1;
            notice_post(&(NoticesCfg){.text = command_line_message("macro.recording"), .failed = 0});
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "macro-play"))
    {
        // the words: a number is the times to play, any other word names a retained macro; neither plays the last once
        unsigned long long times = 1ULL;
        const char *retained_name = NULL;
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            const char *const given = args->words[at];
            const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = given, .cap = PATH_MAX_LEN});
            unsigned long long end = 0ULL;
            const unsigned long long number =
                EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = given, .at = 0ULL, .size = size, .end = &end);
            if ((size != 0ULL) && (end == size))
            {
                times = number;
            }
            else
            {
                retained_name = given;
            }
        }
        StateEntries entries = {NULL, g_view_owner, 0u};
        char retained_text[GUI_WINDOW_MACRO_BYTES];
        const char *text = window->macro;
        unsigned long long size = window->macro_length;
        if (retained_name != NULL)
        {
            char folder[PATH_MAX_LEN];
            char key[PATH_MAX_LEN];
            VerbaLinea keyed = {key, sizeof(key), 0ULL};
            mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEY);
            mmgr_line_put(&keyed, retained_name);
            (void)mmgr_line_finish(&keyed);
            if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
            {
                entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
            }
            text = state_entry_value(&(StateEntryCfg){
                .entries = &entries, .key = key, .out = retained_text, .capacity = sizeof(retained_text)});
            size = (text != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = text, .cap = GUI_WINDOW_MACRO_BYTES}) : 0ULL;
        }
        if ((text == NULL) || (size == 0ULL))
        {
            notice_post(&(NoticesCfg){.text = (retained_name != NULL)
                                                  ? command_line_message("window-notice.no-macro-named")
                                                  : command_line_message("window-notice.no-macro"),
                                      .failed = 1});
            state_entries_release(&(StateEntriesCfg){.entries = &entries});
            return 0;
        }
        for (unsigned long long played = 0ULL; played < times; played += 1ULL)
        {
            EMBED_CALL(window_macro_played, GuiWindowCtx, .window = window, .name = text, .row = size);
        }
        state_entries_release(&(StateEntriesCfg){.entries = &entries});
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "macro-retain"))
    {
        if (first == NULL)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        if (window->macro_length == 0ULL)
        {
            notice_post(&(NoticesCfg){.text = command_line_message("macro.none"), .failed = 1});
            return 0;
        }
        char key[PATH_MAX_LEN];
        VerbaLinea keyed = {key, sizeof(key), 0ULL};
        mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEY);
        mmgr_line_put(&keyed, first);
        (void)mmgr_line_finish(&keyed);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = window->macro);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "macro-forget"))
    {
        // the macro retained under the name taken out of the settings
        if (first == NULL)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        char key[PATH_MAX_LEN];
        VerbaLinea keyed = {key, sizeof(key), 0ULL};
        mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEY);
        mmgr_line_put(&keyed, first);
        (void)mmgr_line_finish(&keyed);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = NULL);
        // a macro forgotten takes its keys with it
        keyed.at = 0ULL;
        mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEYS_KEY);
        mmgr_line_put(&keyed, first);
        (void)mmgr_line_finish(&keyed);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = NULL);
        (void)EMBED_CALL(window_macro_bind, GuiWindowCtx, .name = first, .value = NULL);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "macro-keys"))
    {
        // the retained macro bound to the keys of the second word, or its keys taken off where it has none
        if (first == NULL)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        const char *const keys = (args->count >= 2u) ? args->words[1] : NULL;
        char key[PATH_MAX_LEN];
        VerbaLinea keyed = {key, sizeof(key), 0ULL};
        mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEYS_KEY);
        mmgr_line_put(&keyed, first);
        if ((mmgr_line_finish(&keyed) == 0ULL) ||
            !EMBED_CALL(window_macro_bind, GuiWindowCtx, .name = first, .value = keys))
        {
            notice_post(&(NoticesCfg){.text = command_line_message("macro.keys-full"), .failed = 1});
            return 0;
        }
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = keys);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "continuation"))
    {
        // the indents, calls, declarations and others, saved as one setting, the words a space apart
        if (first == NULL)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        char value[PATH_MAX_LEN];
        VerbaLinea line = {value, sizeof(value), 0ULL};
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            mmgr_line_put(&line, (at != 0u) ? " " : "");
            mmgr_line_put(&line, args->words[at]);
        }
        (void)mmgr_line_finish(&line);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_CONTINUATION_KEY, .value = value);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_DOC_MARGIN_KEY))
    {
        if (first == NULL)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = name, .value = first);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = name, .value = first);
        return 1;
    }
    return 0;
}

// the rest before auto save writes set from the setting's `value`, whole seconds: the default where it reads no number
// or 0
static void window_autosave_after_apply(const GuiWindowCtx *args)
{
    const unsigned long long size =
        (args->value != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = 32ULL}) : 0ULL;
    unsigned long long end = 0ULL;
    const unsigned long long seconds =
        (size != 0ULL)
            ? EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = args->value, .at = 0ULL, .size = size, .end = &end)
            : 0ULL;
    const int given = (size != 0ULL) && (end == size) && (seconds != 0ULL) && (seconds < (1ULL << 32u));
    args->window->autosave_ms = given ? seconds * 1000ULL : GUI_WINDOW_AUTOSAVE_DEFAULT_MS;
}

// Every changed tab saved in the order the tabs opened, once the edits rest for the window's auto save rest. This runs
// while auto save is on
static void window_autosave_step(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (!window->autosave || (window->edited_ms == 0ULL) ||
        ((clock_milliseconds() - window->edited_ms) < window->autosave_ms))
    {
        return;
    }
    window->edited_ms = 0ULL;
    EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = window, .on = 1);
}

// the File menu's commands with their `words`, `count` of them: 1 where one ran, 0 where the window refused it with a
// notice
static int window_file_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : "";
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "create-file"))
    {
        // an empty file made at the path from the tree's top, with the folders above it, and opened in a tab
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        if (!EMBED_CALL(cli_files_root_err_msg_text.create_file, FilesRootErrMsgTextCfg, .root = command_line_root(),
                        .file = first, .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.file-could-not-made", .name = why);
            return 0;
        }
        cli_files_explorer_refresh();
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = first, .place = NULL);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "create-folder"))
    {
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
        if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path))
        {
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.folder-could-not-made", .name = path);
            return 0;
        }
        cli_files_explorer_refresh();
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "create-repository"))
    {
        // the folder named, made where it is not there yet, else the tree's top
        if (first[0] != '\0')
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
            (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
        }
        else
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = "", .value_out = path);
            path[cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)}) - 1ULL] = '\0';
        }
        char said[ERR_MSG_MAX_LEN];
        VerbaLinea out = {said, sizeof(said), 0ULL};
        if (!EMBED_CALL(cli_git_out.init, CliGitOutCfg, .folder_read = path, .out = &out, .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.no-repository-made", .name = why);
            return 0;
        }
        cli_files_explorer_refresh();
        EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "window-edit.repository", .name = path, .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-file"))
    {
        // The file named opens in a tab. Where the words name none, the system's picker opens, and the file that the
        // user picks opens
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_pick_open, GuiWindowCtx, .name = name, .at = PICK_FILE);
        }
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = path, .place = NULL);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-remote"))
    {
        // A far tree opens in a window of its own, which the remote mode joins to the far host's imp. With no words the
        // box asks for the far tree, and Enter opens it
        if (args->count == 0u)
        {
            // the box's label and example come from the command's row in the catalog
            CommandLineItem item;
            const int named = menus_named(&(MenusCfg){.name = "open-remote", .item = &item});
            EMBED_CALL(gui_rename.open_empty, GuiRenameCfg, .rename = &window->remote,
                       .label = named ? item.input : NULL, .hint = named ? item.hint : NULL);
            window->pending = 1;
            return 1;
        }
        return EMBED_CALL(window_remote_window_open, GuiWindowCtx, .words = args->words, .count = args->count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-folder") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-folder-window"))
    {
        // a window is on one tree, and a folder opens in a window of its own
        return EMBED_CALL(window_folder_wanted, GuiWindowCtx, .words = args->words, .count = args->count,
                          .value_out = path) &&
               EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = path);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "add-file") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "add-folder"))
    {
        // a file or a folder from another place, named or picked, beside the tree as a mount. A file opens in a tab
        const int file = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "add-file");
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_pick_open, GuiWindowCtx, .name = name, .at = file ? PICK_FILE : PICK_FOLDER);
        }
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
        char mounted[NAME_MAX_LEN];
        if (!EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = path, .err_msg = &err_msg,
                        .name_out = mounted))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.window-cannot-add", .name = why);
            return 0;
        }
        cli_files_explorer_refresh();
        if (file)
        {
            EMBED_CALL(window_own_file_open, GuiWindowCtx, .window = window, .name = path);
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-workspace"))
    {
        // the workspace file named or picked, opened in a window of its own on its first folder
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_pick_open, GuiWindowCtx, .name = name, .at = PICK_FILE);
        }
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
        char folder[PATH_MAX_LEN];
        if (!EMBED_CALL(window_workspace_folder, GuiWindowCtx, .name = path, .at = 0u, .value_out = folder))
        {
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.workspace-file-names-no", .name = path);
            return 0;
        }
        return EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = folder, .value = path);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-names"))
    {
        // the zip's names read in the code page that the second word names, or in the zip's own reading without it
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        if (!cli_archive_names_set(&(CliArchiveNamesCfg){.root = command_line_root(),
                                                         .path = first,
                                                         .word = (args->count > 1u) ? args->words[1] : NULL,
                                                         .err_msg = &err_msg}))
        {
            (void)mmgr_line_finish(&err_msg);
            notice_post(&(NoticesCfg){.text = why, .failed = 1});
            return 0;
        }
        cli_files_explorer_refresh();
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-remove"))
    {
        // the mount of that name, with or without its `@`, taken away from beside the tree
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        const char *const mount_name = first + ((first[0] == '@') ? 1 : 0);
        const unsigned int before = capacity_names_internal.mounts().count;
        EMBED_CALL(err_msg_name_internal.unmount, ErrMsgNameCtx, .name = mount_name, .err_msg = &err_msg);
        if (capacity_names_internal.mounts().count == before)
        {
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.no-file-folder-added", .name = first);
            return 0;
        }
        cli_files_explorer_refresh();
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-repository"))
    {
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        return EMBED_CALL(window_clone_open, GuiWindowCtx, .name = first);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "create-project"))
    {
        // the template, the project's name and the folder for it, the tree's own parent where the words name none
        if (args->count < 2u)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        char parent[PATH_MAX_LEN];
        if (args->count > 2u)
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = args->words[2], .value_out = parent);
        }
        else
        {
            const char *const root = command_line_root();
            // the tree's parent is where the words name no folder, and a window with no tree has none
            if (root == NULL)
            {
                notice_post(&(NoticesCfg){.text = command_line_message("root.no-folder-open"), .failed = 1});
                return 0;
            }
            const unsigned long long cut =
                EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = root,
                           .at = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = PATH_MAX_LEN}), .set = "/\\");
            VerbaLinea line = {parent, sizeof(parent), 0ULL};
            mmgr_line_put_n(&line, root, (cut > 1ULL) ? (cut - 1ULL) : 0ULL);
            (void)mmgr_line_finish(&line);
        }
        if (!EMBED_CALL(cli_templates_template_name.create, CliTemplatesTemplateNameCfg, .template_name = first,
                        .parent = parent, .name = args->words[1], .made = path, .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.no-project-made", .name = why);
            return 0;
        }
        return EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = path);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "retain-template"))
    {
        // the template's name, the tree's own where the words give none. A window with no tree has none to save
        const char *const root = command_line_root();
        if (root == NULL)
        {
            notice_post(&(NoticesCfg){.text = command_line_message("root.no-folder-open"), .failed = 1});
            return 0;
        }
        const unsigned long long cut =
            EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = root,
                       .at = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = PATH_MAX_LEN}), .set = "/\\");
        if (!cli_templates_save(&(CliTemplatesNameCfg){
                .name = (first[0] != '\0') ? first : root + cut, .root = root, .made = path, .err_msg = &err_msg}))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-edit.window-cannot-save-project",
                       .name = why);
            return 0;
        }
        EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "window-edit.window-saved-project-template", .name = path,
                   .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "manage-workspace-trust"))
    {
        // the trust is a tree's, and a window with no tree has none to trust
        if (command_line_root() == NULL)
        {
            notice_post(&(NoticesCfg){.text = command_line_message("root.no-folder-open"), .failed = 1});
            return 0;
        }
        return EMBED_CALL(window_trust_ask, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_AUTOSAVE_AFTER_KEY))
    {
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        EMBED_CALL(window_autosave_after_apply, GuiWindowCtx, .window = window, .value = first);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_AUTOSAVE_AFTER_KEY, .value = first);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "reload-plugins"))
    {
        // the window reads the plugins from their folders on each ask: the palette and the view read them anew
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW);
        return 1;
    }
    // environment [place|none]: the tree's environment setting
    if (first[0] == '\0')
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
    }
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = "environment", .value = first);
    return 1;
}

// The floated tool's system window on the view's thread. View, Open Tool Window in a Window, moves
// one tool's pane out of the main window into a window of its own. The pane keeps its state, and draws through its
// table into this window's raster. Each input goes to the pane as the main window sends it to the side's pane.
//
// A row that opens a file opens it in the main window. The close mark or the system's close puts the tool back in the
// main window. The view opens and closes the system window as the tool floats and goes back (thread.c)

// The client's size that the window opens at, in the page's pixels. Then the close mark's box and its two diagonals'
// side, in the page's pixels
#define GUI_FLOATED_WIDTH 380u
#define GUI_FLOATED_HEIGHT 640u
#define GUI_FLOATED_CLOSE_BOX 28
#define GUI_FLOATED_CLOSE_SIDE 9

typedef struct
{
    const WindowWindow *window_read;
    WindowFrame *frame_out;
    int pixels;
} WindowFloatedCtx;

// `pixels` of the page at the floated window's scale
EMBED_INLINE int window_floated_pixels(const WindowFloatedCtx *args)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = args->pixels,
                      .scale = args->window_read->floated_scale);
}

// whether the floated tool is the terminal
static int window_floated_terminal(const GuiWindowCtx *args)
{
    const int at = args->window_read->floated_tool;
    // the floated tool is among the tools
    return (at >= 0) &&
           cellul.eq(&(CatenaFinitaCfg){.src = g_tools[at].name, .other = "terminal", .cap = NAME_MAX_LEN});
}

// The frame that the pane draws and reads its input in: the client whole, as the side, the panel and the column. The
// pane is all the way in, and its colors are whole. The terminal is under the title row, its tabs' head over its
// screens
EMBED_INLINE void window_floated_frame(const WindowFloatedCtx *args)
{
    const WindowWindow *const window = args->window_read;
    WindowFrame *const frame = args->frame_out;
    memor.set(&(MemoriaCfg){.dst = frame, .val = 0, .bytes = sizeof(*frame)});
    frame->width = window->floated_width;
    frame->height = window->floated_height;
    frame->scale = window->floated_scale;
    // a client's sides are far inside what an int represents
    const Rect client = {0, 0, (int)window->floated_width, (int)window->floated_height};
    frame->inside = client;
    frame->side = client;
    frame->terminal = client;
    frame->definitions = client;
    frame->right = client;
    frame->side_share = FIXED_ONE;
    frame->terminal_share = FIXED_ONE;
    if (EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window))
    {
        const int title =
            EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = GUI_PANE_SIDE_HEAD);
        const int head = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window,
                                    .pixels = (2 * TERMINAL_LINE) + TERMINAL_STRIP);
        const int below = (client.height > title) ? (client.height - title) : 0;
        frame->terminal = (Rect){0, title, client.width, below};
        frame->terminal_views =
            (Rect){0, title + ((below > head) ? head : below), client.width, (below > head) ? (below - head) : 0};
        frame->terminal_height = below;
    }
}

// The floated window's frame made again, as its size, its scale or its tool changes. The terminal's screens pass their
// columns and rows on where the frame moved them
static void window_floated_layout(const GuiWindowCtx *args)
{
    EMBED_CALL(window_floated_frame, WindowFloatedCtx, .window_read = args->window,
               .frame_out = &args->window->floated_frame);
    EMBED_CALL(window_floated_part_frame, GuiWindowCtx, .window = args->window);
    if (EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = args->window))
    {
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = args->window);
    }
}

// the close mark's box, at the right end of the pane's title row
EMBED_INLINE Rect window_floated_close_rect(const WindowFloatedCtx *args)
{
    const int box = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = args->window_read,
                               .pixels = GUI_FLOATED_CLOSE_BOX);
    const int head = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = args->window_read,
                                .pixels = GUI_PANE_SIDE_HEAD);
    // a client's side is far inside what an int represents
    return (Rect){(int)args->window_read->floated_width - box, (head - box) / 2, box, box};
}

// the table and the pane of the floated tool, NULL for the table where no tool floats
EMBED_INLINE GuiPane *window_floated_pane(const GuiWindowCtx *args)
{
    // the floated tool is among the tools
    return &args->window->panes[(args->window->floated_tool >= 0) ? (unsigned int)args->window->floated_tool : 0u];
}

// Whether the main window's last change left the tool `at` in it: the side's tool not collapsed, or the panel's tool. A
// pane that slides away is out, though it is still in sight
EMBED_INLINE int window_floated_in(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    if (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &window->chrome.side_menu, .at = args->at) ==
        TOOL_DOCK_LEFT)
    {
        // the tools are fewer than an int counts
        return (window->chrome.side_menu.displayed == (int)args->at) && !window->chrome.side_menu.collapsed;
    }
    return EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = args->at);
}

// The tool `at` floated in its own window, or none where `at` is g_tools_count. A tool in the main window leaves
// it as it floats. The tool that floated before goes back to the main window.
//
// The terminal's panel stays open while the terminal floats, and the main window lays itself out with no panel. A
// closed panel opens as the terminal floats
static void window_floated_set(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int before = window->floated_tool;
    const int terminal_before = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window);
    const int terminal =
        (args->at < g_tools_count) &&
        cellul.eq(&(CatenaFinitaCfg){.src = g_tools[args->at].name, .other = "terminal", .cap = NAME_MAX_LEN});
    if (terminal && !window->terminal.panel.open)
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = args->at);
    }
    else if (!terminal && (args->at < g_tools_count) &&
             EMBED_CALL(window_floated_in, GuiWindowCtx, .window_read = window, .at = args->at))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = args->at);
    }
    // the tools' count is far inside what an int represents
    const int at = (args->at < g_tools_count) ? (int)args->at : SIDE_MENU_NONE;
    window->floated_tool = at;
    window->floated_part = GUI_FLOATED_TOOL;
    window->floated_dragged = 0u;
    // the tool that floated before is among the tools
    if ((before != SIDE_MENU_NONE) && (before != at) && !terminal_before &&
        !EMBED_CALL(window_floated_in, GuiWindowCtx, .window_read = window, .at = (unsigned int)before))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = (unsigned int)before);
    }
    EMBED_CALL(window_floated_frame, WindowFloatedCtx, .window_read = window, .frame_out = &window->floated_frame);
    if (terminal || terminal_before)
    {
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    window->floated_pending = 1;
    window->pending = 1;
    if (at != SIDE_MENU_NONE)
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
    }
}

void gui_window_floated_want(const GuiWindowDialogWantCfg *args)
{
    const int scale = args->window->frame.scale;
    *args->width_pointer = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                    .pixels = (int)GUI_FLOATED_WIDTH, .scale = scale);
    *args->height_pointer = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                     .pixels = (int)GUI_FLOATED_HEIGHT, .scale = scale);
}

static void window_floated_resize_called(const GuiWindowWidthCfg *args)
{
    WindowWindow *const window = args->window;
    const unsigned int width = args->width;
    const unsigned int height = args->height;
    // the zoom of the main window over the scale that the system draws this window at
    const int system = (window->system_scale > 0) ? window->system_scale : SCALE_ONE;
    window->floated_scale = (args->system_scale * window->frame.scale) / system;
    window->floated_width = width;
    window->floated_height = height;
    window->floated_pending = 1;
    EMBED_CALL(window_floated_layout, GuiWindowCtx, .window = window);
    // The raster's pixels are for as long as the view does, as the system shows them again each time it paints. The
    // window makes them once, with room for the largest monitor
    if (window->floated_raster.pixels == NULL)
    {
        const unsigned int max_width = (width > window->display_width) ? width : window->display_width;
        const unsigned int max_height = (height > window->display_height) ? height : window->display_height;
        if (!EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &window->floated_raster, .width = max_width,
                        .height = max_height, .part = BLOCK_FLOATED))
        {
            return;
        }
        window->floated_capacity = (unsigned long long)max_width * max_height;
    }
    if (((unsigned long long)width * height) > window->floated_capacity)
    {
        return;
    }
    window->floated_raster.width = width;
    window->floated_raster.height = height;
}

void gui_window_floated_hits(const GuiWindowHitsCfg *args)
{
    const WindowWindow *const window = args->window;
    ViewHits *const hits = args->hits;
    hits->width = window->floated_width;
    hits->height = window->floated_height;
    hits->border = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = BORDER);
    hits->minimize = (Rect){0, 0, 0, 0};
    hits->maximize = (Rect){0, 0, 0, 0};
    hits->close = (Rect){0, 0, 0, 0};
    // the close mark takes its presses, and the rest of the pane's title row moves the window
    hits->client[0] = EMBED_CALL(window_floated_close_rect, WindowFloatedCtx, .window_read = window);
    hits->clients = 1u;
    // a client's side is far inside what an int represents
    hits->caption = (Rect){
        0, 0, (int)window->floated_width,
        EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = GUI_PANE_SIDE_HEAD)};
}

unsigned int gui_window_floated_hit(const GuiWindowInputCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_floated.hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return EMBED_CALL(gui_chrome.hit_of, GuiChromeCfg, .hits_read = &hits, .x = args->input->x, .y = args->input->y);
}

// the terminal's title row, its name in the face of a pane's head, and its tabs and screens under it
EMBED_INLINE void window_floated_terminal_draw(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->floated_frame;
    // the caller drew no floated tool below 0, and the read keeps the place inside the tools as window_floated_pane
    // does
    const unsigned int tool = (window->floated_tool >= 0) ? (unsigned int)window->floated_tool : 0u;
    const char *const title = command_line_message(g_tools[tool].label);
    const int head =
        EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = GUI_PANE_SIDE_HEAD);
    const unsigned int size = (unsigned int)EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window,
                                                       .pixels = (int)GUI_PANE_SIDE_HEAD_SIZE);
    (void)EMBED_CALL(
        glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = &window->floated_raster, .glyphs = &window->glyphs,
        .face = FACE_HEAD, .size = size,
        .x_f32 = (float)EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = 15),
        .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = &window->glyphs, .face = FACE_HEAD,
                        .size = size, .top = 0, .pixel_height = head),
        .text = title, .length = cellul.len(&(CatenaFinitaCfg){.src = title, .cap = 64ULL}),
        .color = window->palette->text_2, .clip = frame->inside);
    EMBED_CALL(gui_terminal.draw, GuiTerminalCfg, .terminal_read = &window->terminal, .frame = frame,
               .glyphs = &window->glyphs, .raster = &window->floated_raster, .palette = window->palette);
}

static void window_floated_draw_called(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    window->floated_pending = 0;
    const GuiPaneTable *const table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window);
    const int terminal = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window);
    const int part = window->floated_part != GUI_FLOATED_TOOL;
    // a floated tool is among the tools, and the draw below names it by its place
    if ((window->floated_raster.pixels == NULL) ||
        (!part && ((window->floated_tool < 0) || ((table == NULL) && !terminal))))
    {
        return;
    }
    const WindowFrame *const frame = &window->floated_frame;
    const Palette *const palette = window->palette;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &window->floated_raster, .rect = frame->inside,
               .color = palette->surface);
    if (part)
    {
        EMBED_CALL(window_floated_part_draw, GuiWindowCtx, .window = window);
    }
    else if (terminal)
    {
        EMBED_CALL(window_floated_terminal_draw, GuiWindowCtx, .window = window);
    }
    else
    {
        // the tool's place, read past the test above
        const unsigned int tool = (unsigned int)window->floated_tool;
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table,
                   .pane_read = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .frame = frame,
                   .raster = &window->floated_raster, .glyphs = &window->glyphs, .icons = &window->icons,
                   .palette = palette, .title = command_line_message(g_tools[tool].label),
                   .tree = (window->title != NULL) ? window->title : "",
                   .cursor_line = (window->editor.frame != NULL) ? window->editor.frame->cursor.line : 0ULL);
    }
    // the close mark: two diagonals in the middle of its box, brighter under the pointer
    const Rect close = EMBED_CALL(window_floated_close_rect, WindowFloatedCtx, .window_read = window);
    const int side =
        EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = GUI_FLOATED_CLOSE_SIDE);
    const int left = close.x + ((close.width - side) / 2);
    const int top = close.y + ((close.height - side) / 2);
    const Color color = EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = close,
                                   .x = window->floated_pointer.x, .y = window->floated_pointer.y) &&
                                window->floated_pointer.shown
                            ? palette->hover
                            : palette->text_2;
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = &window->floated_raster, .x0 = left, .y0 = top,
               .x1 = left + side, .y1 = top + side, .color = color);
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = &window->floated_raster, .x0 = left + side, .y0 = top,
               .x1 = left, .y1 = top + side, .color = color);
}

static void window_floated_close_called(const GuiWindowCfg *args)
{
    EMBED_CALL(window_floated_set, GuiWindowCtx, .window = args->window, .at = g_tools_count);
}

// The terminal's place under the pointer, with a drag's choice in the screen that the drag began in. `on` is 1 for the
// release that ends the drag. The terminal reads again where its choice moved
EMBED_INLINE void window_floated_terminal_pointed(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    unsigned long long row = 0ULL;
    unsigned long long column = 0ULL;
    const unsigned int view = window->floated_dragged - 1u;
    (void)EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .terminal_read = &window->terminal,
                     .frame = &window->floated_frame, .glyphs = &window->glyphs, .view = view, .x = args->x,
                     .y = args->y, .row = &row, .column = &column);
    const TerminalTabsPressCfg pointed = {TERMINAL_HIT_PANE, view, row, column, 1u, 0, args->on};
    if (terminal_tabs_pointer(&pointed))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
    }
}

static void window_floated_move(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    if (window->floated_dragged != 0u)
    {
        EMBED_CALL(window_floated_terminal_pointed, GuiWindowCtx, .window = window, .x = args->input->x,
                   .y = args->input->y, .on = 0);
    }
    (void)EMBED_CALL(
        gui_pane.move, GuiPaneCfg, .table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window),
        .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .frame = &window->floated_frame,
        .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    // the close mark brightens and dims as the pointer comes and goes
    window->floated_pending = 1;
}

// the release of the left button that ends a drag in a terminal's screen
static void window_floated_release(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    if ((window->floated_dragged != 0u) && (args->input->button != BUTTON_RIGHT))
    {
        EMBED_CALL(window_floated_terminal_pointed, GuiWindowCtx, .window = window, .x = args->input->x,
                   .y = args->input->y, .on = 1);
        window->floated_dragged = 0u;
    }
}

// A press on the terminal is the terminal's: a tab, its close, a new tab, a split, or a screen, which takes the keys. A
// press on a screen begins a drag of its choice
EMBED_INLINE void window_floated_terminal_press(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    GuiWindowHit hit = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    hit.hit = EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .terminal_read = &window->terminal,
                         .frame = &window->floated_frame, .glyphs = &window->glyphs, .x = args->x, .y = args->y,
                         .index = &hit.index, .row = &hit.row, .column = &hit.column);
    const unsigned int terminal_hit = EMBED_CALL(window_terminal_hit, GuiWindowCtx, .hit = &hit);
    if (terminal_hit == 0u)
    {
        return;
    }
    const TerminalTabsPressCfg pressed = {terminal_hit, hit.index, hit.row, hit.column, 1u, 0, 0};
    terminal_tabs_press(&pressed);
    (void)terminal_tabs_keys_follow(&(TerminalTabsPressCfg){.hit = terminal_hit, .index = hit.index});
    window->floated_dragged = (hit.hit == CLI_HIT_TERMINAL) ? (hit.index + 1u) : 0u;
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
}

// A press of the left button: on the close mark the tool goes back to the main window. On the pane's head it runs the
// head's action, and on a row it presses the row. A row that opens a file opens it in the main window
static void window_floated_press(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    const GuiPaneTable *const table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window);
    const int terminal = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window);
    if ((args->input->button != BUTTON_LEFT) ||
        ((table == NULL) && !terminal && (window->floated_part == GUI_FLOATED_TOOL)))
    {
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(window_floated_close_rect, WindowFloatedCtx, .window_read = window),
                   .x = args->input->x, .y = args->input->y))
    {
        EMBED_CALL(window_floated_set, GuiWindowCtx, .window = window, .at = g_tools_count);
        return;
    }
    window->floated_pending = 1;
    if (terminal)
    {
        EMBED_CALL(window_floated_terminal_press, GuiWindowCtx, .window = window, .x = args->input->x,
                   .y = args->input->y);
        return;
    }
    const WindowFrame *const frame = &window->floated_frame;
    GuiPane *const pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window);
    // a press anywhere first takes the keys from the pane's field, and a press on the field gives them back
    pane->keys = 0;
    const unsigned int action =
        EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = pane, .frame = frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    window->pending = 1;
    if (action != 0u)
    {
        EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = pane, .which = action,
                   .root = command_line_root(), .save_all = window_save_all, .file_reread = window_file_reread,
                   .command_run = window_pane_command, .context = window);
        return;
    }
    unsigned int row = 0u;
    if (!EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_read = pane, .frame = frame, .x = args->input->x,
                    .y = args->input->y, .row_pointer = &row))
    {
        return;
    }
    GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0, 0};
    if (EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = row, .frame = frame, .pane = pane,
                   .pane_read = pane, .x = args->input->x, .y = args->input->y, .glyphs = &window->glyphs,
                   .root = command_line_root(), .open_out = &open))
    {
        EMBED_CALL(window_pane_opened, GuiWindowCtx, .window = window, .open = &open);
    }
}

// the wheel over a terminal's screen scrolls it, and over the pane it scrolls the pane's rows
static void window_floated_wheel(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    unsigned int view = 0u;
    if (EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window) &&
        (EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .terminal_read = &window->terminal,
                    .frame = &window->floated_frame, .glyphs = &window->glyphs, .x = args->input->x,
                    .y = args->input->y, .index = &view) == CLI_HIT_TERMINAL))
    {
        terminal_tabs_wheel(&(TerminalTabsCfg){.view = view, .notches = args->input->rows});
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    if (EMBED_CALL(gui_pane.wheel, GuiPaneCfg,
                   .table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window),
                   .frame = &window->floated_frame, .rows = args->input->rows))
    {
        window->floated_pending = 1;
    }
}

// the terminal takes the key while it has the keys, and else the pane's field while it has them
static void window_floated_key(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    const char *terminal_command = NULL;
    const int terminal = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window);
    if (terminal && terminal_tabs_key(&(TerminalTabsCfg){.name = args->input->name, .command_out = &terminal_command}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    // a key of a command of the panel's menu runs that command as the window runs any command
    if (terminal_command != NULL)
    {
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = terminal_command);
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    if (EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .name = args->input->name,
                   .root = command_line_root(), .save_all = window_save_all, .command_run = window_pane_command,
                   .context = window))
    {
        window->floated_pending = 1;
    }
}

// the terminal takes the text while it has the keys, and else the pane's field while it has them
static void window_floated_text(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    if (EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window) &&
        terminal_tabs_text(&(TerminalTabsCfg){.bytes = args->input->text, .length = args->input->size}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    if (EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .text = args->input->text,
                   .length = args->input->size, .root = command_line_root()))
    {
        window->floated_pending = 1;
    }
}

// the pointer gone off the window: no row is under it, and the close mark dims
static void window_floated_leave(const InputHandlerCfg *args)
{
    GuiPane *const pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = args->window);
    pane->pointed = GUI_PANE_NONE;
    args->window->floated_pending = 1;
}

static void window_floated_focus(const InputHandlerCfg *args)
{
    args->window->floated_focused = 1;
    args->window->floated_pending = 1;
}

static void window_floated_blur(const InputHandlerCfg *args)
{
    args->window->floated_focused = 0;
    args->window->floated_pending = 1;
}

static const InputHandlers s_floated_handlers = {{[INPUT_MOVED] = window_floated_move,
                                                  [INPUT_DOWN] = window_floated_press,
                                                  [INPUT_UP] = window_floated_release,
                                                  [INPUT_WHEEL] = window_floated_wheel,
                                                  [INPUT_KEY] = window_floated_key,
                                                  [INPUT_TEXT] = window_floated_text,
                                                  [INPUT_LEFT] = window_floated_leave,
                                                  [INPUT_FOCUS] = window_floated_focus,
                                                  [INPUT_BLUR] = window_floated_blur}};

// The input of the floated tool, or of the floated view or preview. A press on the close mark is the floated window's
// own, whatever floats in it
static void window_floated_input_called(const GuiWindowInputTypeCfg *args)
{
    WindowWindow *const window = args->window;
    const Input *const input = args->input;
    if (!EMBED_CALL(gui_window_floated.open, GuiWindowCfg, .window = window))
    {
        return;
    }
    const int closes =
        (input->type == INPUT_DOWN) && (input->button == BUTTON_LEFT) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(window_floated_close_rect, WindowFloatedCtx, .window_read = window),
                   .x = input->x, .y = input->y);
    if ((window->floated_part != GUI_FLOATED_TOOL) && !closes)
    {
        EMBED_CALL(window_floated_part_input, GuiWindowCtx, .window = window, .input = input);
    }
    else
    {
        EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &s_floated_handlers, .window = window,
                   .input = input);
    }
    // the pointer is on a surface of its own: its move draws nothing on the main window's frame
    (void)EMBED_CALL(gui_window_pointer_table.surface, GuiWindowPointerCfg, .pointer = &args->window->floated_pointer,
                     .input = args->input,
                     .hit = EMBED_CALL(gui_window_floated.hit, GuiWindowInputCfg, .window_read = args->window,
                                       .input = args->input));
}

// Each call that reads the terminal's frames takes them as it begins, and gives them back as it ends
void gui_window_floated_resize(const GuiWindowWidthCfg *args)
{
    window_frames_taken();
    window_floated_resize_called(args);
    window_frames_given();
}

void gui_window_floated_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_floated_draw_called(args);
    window_frames_given();
}

void gui_window_floated_close(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_floated_close_called(args);
    window_frames_given();
}

void gui_window_floated_input(const GuiWindowInputTypeCfg *args)
{
    window_frames_taken();
    window_floated_input_called(args);
    window_frames_given();
}

// The view over the editor or the preview in the floated window, as View, Float names it. The
// main window then shows the text, or the editor with no preview beside it. The floated window draws the view or the
// preview in its client under its title row, which names the tab on display.
//
// The view stays the one view of the work host. Each view that opens over the editor opens in the floated window
// while the view floats. Each input goes to the view or to the preview as the main window sends it to them. A key or
// typed text that the view passes goes on to the main window. Thus undo and the keys of the text work there. The
// close mark or the system's close puts the view or the preview back in the main window (window.c)

// the host of the main window's editor while the view floats, which holds no view
static Work s_work_away;

int gui_window_floated_open(const GuiWindowCfg *args)
{
    return (args->window->floated_tool != SIDE_MENU_NONE) || (args->window->floated_part != GUI_FLOATED_TOOL);
}

// The view or the preview takes the client under the title row, as the editor's rect and the preview's rect. The
// preview shows as it shows beside the text
static void window_floated_part_frame(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    WindowFrame *const frame = &window->floated_frame;
    const int title = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_PANE_SIDE_HEAD,
                                 .scale = window->floated_scale);
    const int below = (frame->inside.height > title) ? (frame->inside.height - title) : 0;
    const Rect part = {0, title, frame->inside.width, below};
    frame->editor = part;
    frame->preview = part;
    frame->preview_mode = FRAME_PREVIEW_BESIDE;
}

static Work *window_work_here(const GuiWindowCtx *args)
{
    return (args->window->floated_part == GUI_FLOATED_WORK) ? &s_work_away : &args->window->work;
}

// The part `at` floated, or none where `at` is GUI_FLOATED_TOOL. A floated tool goes back to the main window first. A
// preview whose mode is off shows beside the text as it floats, and so it shows again there as it goes back. The main
// window lays out its preview again at its next step
static void window_floated_part_set(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (window->floated_tool != SIDE_MENU_NONE)
    {
        EMBED_CALL(window_floated_set, GuiWindowCtx, .window = window, .at = g_tools_count);
    }
    if ((args->at == GUI_FLOATED_PREVIEW) &&
        (EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = clock_milliseconds()) == CLI_PREVIEW_OFF))
    {
        EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "beside");
    }
    window->floated_part = args->at;
    window->floated_dragged = 0u;
    EMBED_CALL(window_floated_layout, GuiWindowCtx, .window = window);
    window->floated_pending = 1;
    window->pending = 1;
}

// The title row: the name of the tab on display, in the face of a pane's head, as the floated terminal names itself
EMBED_INLINE void window_floated_part_title(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int displayed = editor_view_displayed();
    char path[PATH_MAX_LEN];
    // the view on display is not negative, as tested
    const char *const name =
        (displayed >= 0) ? view_name_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}) : NULL;
    if (name == NULL)
    {
        return;
    }
    const int head = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_PANE_SIDE_HEAD,
                                .scale = window->floated_scale);
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = (int)GUI_PANE_SIDE_HEAD_SIZE,
                                 .scale = window->floated_scale);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = &window->floated_raster,
                     .glyphs = &window->glyphs, .face = FACE_HEAD, .size = size,
                     .x_f32 = (float)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 15,
                                                .scale = window->floated_scale),
                     .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = &window->glyphs,
                                     .face = FACE_HEAD, .size = size, .top = 0, .pixel_height = head),
                     .text = name, .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = PATH_MAX_LEN}),
                     .color = window->palette->text_2, .clip = window->floated_frame.inside);
}

// the title row, then the view over the editor or the preview under it
static void window_floated_part_draw(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    EMBED_CALL(window_floated_part_title, GuiWindowCtx, .window = window);
    if (window->floated_part == GUI_FLOATED_WORK)
    {
        EMBED_CALL(window_work.draw, WorkCfg, .work_read = &args->window->work, .frame = &window->floated_frame,
                   .raster = &window->floated_raster, .glyphs = &window->glyphs, .icons = &window->icons,
                   .palette = window->palette);
        return;
    }
    EMBED_CALL(gui_preview.draw, GuiPreviewCfg, .raster = &window->floated_raster, .glyphs = &window->glyphs,
               .palette = window->palette, .frame = &window->floated_frame);
}

// The answer of the view to an input. Where the view moved the cursor of the tab's view, or changed its text, the
// window takes the tab's view anew
EMBED_INLINE void window_floated_part_answered(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if ((args->at == WORK_CURSOR) || (args->at == WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = args->at == WORK_EDITED);
    }
    window->pending = 1;
    window->floated_pending = 1;
}

// a move of the pointer while a press on the view holds goes to the view
static void window_floated_part_move(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    if ((window->floated_dragged != 0u) && (window->floated_part == GUI_FLOATED_WORK))
    {
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .window = window,
                   .at = EMBED_CALL(window_work.moved, WorkCfg, .work = &args->window->work,
                                    .frame = &window->floated_frame, .glyphs = &window->glyphs, .x = args->input->x,
                                    .y = args->input->y, .mods = args->input->mods));
    }
    // the close mark brightens and dims as the pointer comes and goes
    window->floated_pending = 1;
}

// a press on the preview opens a link as the main window opens it
EMBED_INLINE void window_floated_preview_press(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->floated_frame;
    CliPreviewOpen open;
    const unsigned int target =
        EMBED_CALL(gui_preview.press, GuiPreviewCfg, .frame = frame, .x = args->x, .y = args->y, .open_out = &open);
    if (target == CLI_PREVIEW_OPEN_FILE)
    {
        const Position place = {open.line, 0ULL};
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path,
                   .place = open.placed ? &place : NULL);
    }
    else if (target == CLI_PREVIEW_OPEN_PLACE)
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0);
    }
    window->pending = 1;
    window->floated_pending = 1;
}

// A press of the right button on the view, where the view takes it, holds the view until the release of the right
// button. Each move goes to the view
EMBED_INLINE void window_floated_part_right_press(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const unsigned int index =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = &args->window->work, .frame = &window->floated_frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    const unsigned int answer =
        EMBED_CALL(window_work.right_press, WorkCfg, .work = &args->window->work, .frame = &window->floated_frame,
                   .glyphs = &window->glyphs, .index = index, .x = args->input->x, .y = args->input->y,
                   .mods = args->input->mods, .clicks = 1u);
    if (answer != WORK_PASSED)
    {
        window->floated_dragged = GUI_FLOATED_HELD_RIGHT;
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .window = window, .at = answer);
    }
}

// A press of the left button on the view holds it until the release, and each move goes to it. A press on the preview
// goes to the preview
static void window_floated_part_press(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    if ((args->input->button == BUTTON_RIGHT) && (window->floated_part == GUI_FLOATED_WORK) &&
        (window->floated_dragged == 0u))
    {
        EMBED_CALL(window_floated_part_right_press, GuiWindowCtx, .window = window, .input = args->input);
        return;
    }
    if (args->input->button != BUTTON_LEFT)
    {
        return;
    }
    if (window->floated_part == GUI_FLOATED_PREVIEW)
    {
        EMBED_CALL(window_floated_preview_press, GuiWindowCtx, .window = window, .x = args->input->x,
                   .y = args->input->y);
        return;
    }
    EMBED_CALL(window_clicks_counted, GuiWindowCtx, .window = window, .input = args->input);
    const unsigned int index =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = &args->window->work, .frame = &window->floated_frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    if (index == WORK_OUTSIDE)
    {
        return;
    }
    const int answer =
        EMBED_CALL(window_work.press, WorkCfg, .work = &args->window->work, .frame = &window->floated_frame,
                   .glyphs = &window->glyphs, .index = index, .x = args->input->x, .y = args->input->y,
                   .mods = args->input->mods, .clicks = window->clicks);
    window->floated_dragged = 1u;
    // an answer is one of the five of work.h, and not negative
    EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .window = window, .at = (unsigned int)answer);
}

// The release of the button that holds the view ends the hold. The release of another button does nothing
static void window_floated_part_release(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    const unsigned int held = (args->input->button == BUTTON_RIGHT) ? GUI_FLOATED_HELD_RIGHT : 1u;
    if (window->floated_dragged != held)
    {
        return;
    }
    if (window->floated_part == GUI_FLOATED_WORK)
    {
        EMBED_CALL(window_work.released, WorkCfg, .work = &args->window->work, .frame = &window->floated_frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    }
    window->floated_dragged = 0u;
}

// the wheel turns the rows of the view, or the items of the preview with the view beside them led along
static void window_floated_part_wheel(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    if (window->floated_part == GUI_FLOATED_WORK)
    {
        window->floated_pending = EMBED_CALL(window_work.wheel, WorkCfg, .work = &args->window->work,
                                             .frame = &window->floated_frame, .glyphs = &window->glyphs,
                                             .x = args->input->x, .y = args->input->y, .rows = args->input->rows) ||
                                  window->floated_pending;
        return;
    }
    if (EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &window->floated_frame, .rows = args->input->rows))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0);
        window->floated_pending = 1;
    }
}

// the view takes its keys, and each key that it passes goes on to the main window
static void window_floated_part_key(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    const int answer =
        (window->floated_part == GUI_FLOATED_WORK)
            ? EMBED_CALL(window_work.key, WorkCfg, .work = &args->window->work, .frame = &window->floated_frame,
                         .glyphs = &window->glyphs, .name = args->input->name)
            : 0;
    if (answer != 0)
    {
        // an answer is one of the five of work.h, and not negative
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .window = window, .at = (unsigned int)answer);
        return;
    }
    window_key(args);
}

// the view takes its typed text, and text that it passes goes on to the main window
static void window_floated_part_text(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    const int answer =
        (window->floated_part == GUI_FLOATED_WORK)
            ? EMBED_CALL(window_work.text, WorkCfg, .work = &args->window->work, .frame = &window->floated_frame,
                         .glyphs = &window->glyphs, .text = args->input->text, .length = args->input->size)
            : 0;
    if (answer != 0)
    {
        // an answer is one of the five of work.h, and not negative
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .window = window, .at = (unsigned int)answer);
        return;
    }
    window_text(args);
}

// the pointer gone off the window: the close mark dims
static void window_floated_part_leave(const InputHandlerCfg *args)
{
    args->window->floated_pending = 1;
}

static void window_floated_part_focus(const InputHandlerCfg *args)
{
    args->window->floated_focused = args->input->type == INPUT_FOCUS;
    args->window->floated_pending = 1;
}

static const InputHandlers s_part_handlers = {{[INPUT_MOVED] = window_floated_part_move,
                                               [INPUT_DOWN] = window_floated_part_press,
                                               [INPUT_UP] = window_floated_part_release,
                                               [INPUT_WHEEL] = window_floated_part_wheel,
                                               [INPUT_KEY] = window_floated_part_key,
                                               [INPUT_TEXT] = window_floated_part_text,
                                               [INPUT_LEFT] = window_floated_part_leave,
                                               [INPUT_FOCUS] = window_floated_part_focus,
                                               [INPUT_BLUR] = window_floated_part_focus}};

// the input of the floated view or preview
static void window_floated_part_input(const GuiWindowCtx *args)
{
    EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &s_part_handlers, .window = args->window,
               .input = args->input);
}

// The groups of the tabs. A tab goes into a group by name and comes out of it. A group folds, takes
// another name, lets its tabs go, or closes them. The tabs of a group stay next to each other in the row. Thus a tab
// that joins a group moves after its last tab, and a tab that leaves a group moves after it first

// whether the tab `at` is in the group `name`
EMBED_INLINE int window_group_holds(const GuiWindowCtx *args)
{
    char group[VIEW_GROUP];
    return view_group_at(&(ViewAtCfg){.at = args->at, .group_out = group}) && (group[0] != '\0') &&
           cellul.eq(&(CatenaFinitaCfg){.src = group, .other = args->name, .cap = VIEW_GROUP});
}

// the first tab of the group `name`, or the count of the tabs where no tab is in it
EMBED_INLINE unsigned int window_group_first(const GuiWindowCtx *args)
{
    const unsigned int count = editor_view_count();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at, .name = args->name))
        {
            return at;
        }
    }
    return count;
}

// the last tab of the group `name`, or the count of the tabs where no tab is in it
EMBED_INLINE unsigned int window_group_last(const GuiWindowCtx *args)
{
    const unsigned int count = editor_view_count();
    for (unsigned int at = count; at > 0u; at -= 1u)
    {
        if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at - 1u, .name = args->name))
        {
            return at - 1u;
        }
    }
    return count;
}

// The tab `at` moved after the last tab of its group, where it is in a group. Thus the group's other tabs stay next to
// each other when the tab leaves. Gives the tab's place after the move
EMBED_INLINE unsigned int window_group_leave(const GuiWindowCtx *args)
{
    char group[VIEW_GROUP];
    if (!view_group_at(&(ViewAtCfg){.at = args->at, .group_out = group}) || (group[0] == '\0'))
    {
        return args->at;
    }
    const unsigned int last = EMBED_CALL(window_group_last, GuiWindowCtx, .name = group);
    if ((last > args->at) && (last < editor_view_count()))
    {
        editor_view_move(&(ViewAtCfg){.at = args->at, .to = last});
        return last;
    }
    return args->at;
}

// each tab of the group `name` folded where `on`, else unfolded
EMBED_INLINE void window_group_fold(const GuiWindowCtx *args)
{
    const unsigned int count = editor_view_count();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at, .name = args->name))
        {
            view_group_set(&(ViewAtCfg){.at = at, .group = args->name, .on = args->on});
        }
    }
}

// The tab `at` put in the group `name`, after the group's last tab where the group has tabs. The group unfolds. Thus
// the tab that joins it shows
EMBED_INLINE void window_group_join(const GuiWindowCtx *args)
{
    if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = args->at, .name = args->name))
    {
        return;
    }
    unsigned int at = EMBED_CALL(window_group_leave, GuiWindowCtx, .at = args->at);
    const unsigned int last = EMBED_CALL(window_group_last, GuiWindowCtx, .name = args->name);
    if (last < editor_view_count())
    {
        const unsigned int to = (at < last) ? last : (last + 1u);
        editor_view_move(&(ViewAtCfg){.at = at, .to = to});
        at = to;
    }
    view_group_set(&(ViewAtCfg){.at = at, .group = args->name, .on = 0});
    EMBED_CALL(window_group_fold, GuiWindowCtx, .name = args->name, .on = 0);
}

// 1 where the name `name` fits a group's bound, else 0 with a notice that tells why
EMBED_INLINE int window_group_fits(const GuiWindowCtx *args)
{
    if (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = VIEW_GROUP}) < VIEW_GROUP)
    {
        return 1;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "files.path-too-long",
                                           .out = &err_msg,
                                           .names = (const char *const[]){"path"},
                                           .values = (const char *const[]){args->name},
                                           .count = 1u});
    notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : args->name, .failed = 1});
    return 0;
}

// The group `name` with the name `value`. Where a group has that name already, it takes the tabs of `name` after its
// own. Else each tab keeps its fold
EMBED_INLINE void window_group_rename(const GuiWindowCtx *args)
{
    const unsigned int count = editor_view_count();
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->value, .cap = VIEW_GROUP}))
    {
        return;
    }
    if (EMBED_CALL(window_group_last, GuiWindowCtx, .name = args->value) < count)
    {
        // Each join takes one tab out of `name`. Thus the loop ends
        unsigned int at = EMBED_CALL(window_group_first, GuiWindowCtx, .name = args->name);
        while (at < count)
        {
            EMBED_CALL(window_group_join, GuiWindowCtx, .at = at, .name = args->value);
            at = EMBED_CALL(window_group_first, GuiWindowCtx, .name = args->name);
        }
        return;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at, .name = args->name))
        {
            view_group_set(&(ViewAtCfg){.at = at, .group = args->value, .on = view_folded(&(ViewAtCfg){.at = at})});
        }
    }
}

static int window_group_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    const int joins = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-group");
    const int leaves = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-ungroup");
    const int folds = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "group-fold");
    const int renames = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "group-rename");
    const int lets_go = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "group-ungroup");
    const int closes = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "group-close");
    if (!joins && !leaves && !folds && !renames && !lets_go && !closes)
    {
        return 0;
    }
    // the file or the group comes first, and a join and a rename take a group's name after it
    if (args->count == 0u)
    {
        (void)EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        return 1;
    }
    if ((joins || renames) && (args->count == 1u))
    {
        (void)EMBED_CALL(window_words_rest_ask, GuiWindowCtx, .window = window, .name = name, .words = args->words);
        return 1;
    }
    if ((joins || renames) && !EMBED_CALL(window_group_fits, GuiWindowCtx, .name = args->words[1]))
    {
        return 1;
    }
    const char *const first = args->words[0];
    const unsigned int count = editor_view_count();
    if (joins || leaves)
    {
        const unsigned int at = EMBED_CALL(window_tab_at, GuiWindowCtx, .name = first);
        if ((at < count) && joins)
        {
            EMBED_CALL(window_group_join, GuiWindowCtx, .at = at, .name = args->words[1]);
        }
        else if (at < count)
        {
            view_group_set(
                &(ViewAtCfg){.at = EMBED_CALL(window_group_leave, GuiWindowCtx, .at = at), .group = "", .on = 0});
        }
    }
    else if (folds)
    {
        // `on` or `off` sets the fold, and no word turns it over
        const unsigned int at = EMBED_CALL(window_group_first, GuiWindowCtx, .name = first);
        const char *const word = (args->count > 1u) ? args->words[1] : "";
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "on");
        const int off = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "off");
        EMBED_CALL(window_group_fold, GuiWindowCtx, .name = first,
                   .on = on || (!off && (at < count) && !view_folded(&(ViewAtCfg){.at = at})));
    }
    else if (renames)
    {
        EMBED_CALL(window_group_rename, GuiWindowCtx, .name = first, .value = args->words[1]);
    }
    else if (lets_go)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at, .name = first))
            {
                view_group_set(&(ViewAtCfg){.at = at, .group = "", .on = 0});
            }
        }
    }
    else
    {
        // each tab of the group closed once, the last first. A changed one waits on a second close
        for (unsigned int at = count; at > 0u; at -= 1u)
        {
            if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at - 1u, .name = first))
            {
                EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = at - 1u);
            }
        }
    }
    view_session_save(&(ViewAtCfg){.root = command_line_root()});
    window->pending = 1;
    return 1;
}

static void window_group_press(const GuiWindowCtx *args)
{
    char group[VIEW_GROUP];
    if (view_group_at(&(ViewAtCfg){.at = args->at, .group_out = group}) && (group[0] != '\0'))
    {
        const char *const words[1] = {group};
        (void)EMBED_CALL(window_group_run, GuiWindowCtx, .window = args->window, .name = "group-fold", .words = words,
                         .count = 1u);
    }
}

static int window_group_menu(const GuiWindowCtx *args)
{
    static const char *const s_items[] = {"group-fold", "group-rename", "group-ungroup", "group-close"};
    // the rows run with the group's name, copied into the window thread's own buffer, which is while the menu is
    static char s_menu_group[VIEW_GROUP];
    if (!view_group_at(&(ViewAtCfg){.at = args->at, .group_out = s_menu_group}) || (s_menu_group[0] == '\0'))
    {
        return 0;
    }
    menus_own_begin();
    for (unsigned int each = 0u; each < sizeof(s_items) / sizeof(s_items[0]); each += 1u)
    {
        (void)menus_own_named(&(MenusCfg){.command = s_items[each], .item_args = s_menu_group});
    }
    return 1;
}

// The input of the pointer and of the keys, which goes to the part of the window that it is for.
// It also holds the bars of the editor and of the tabs.

EMBED_INLINE void window_tabs_slide(const GuiWindowCtx *args);

// The control `at` of the change peek pressed. Revert writes the CLI's edits into the view displayed as one step and
// closes the peek. The change before or after comes on display with the cursor on its first line. Close closes it, and
// a press on the box off its controls does nothing
EMBED_INLINE void window_change_peek_pressed(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    window->pending = 1;
    if ((args->at == GUI_CHANGE_PEEK_REVERT) && (key != NULL))
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const int reverted = EMBED_CALL(gui_change_peek.revert, GuiChangePeekCfg, .key = key, .err_msg = &err_msg);
        if (!reverted && (mmgr_line_finish(&err_msg) != 0ULL))
        {
            notice_post(&(NoticesCfg){.text = why, .failed = 1});
        }
        EMBED_CALL(gui_change_peek.close, GuiChangePeekCfg, .x = 0);
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
        return;
    }
    if ((args->at == GUI_CHANGE_PEEK_PREVIOUS) || (args->at == GUI_CHANGE_PEEK_NEXT))
    {
        unsigned long long line = 0ULL;
        if (EMBED_CALL(gui_change_peek.step, GuiChangePeekCfg, .key = key,
                       .by = (args->at == GUI_CHANGE_PEEK_NEXT) ? 1 : -1, .line_out = &line))
        {
            const ViewInput positioned = {.type = VIEW_POSITION, .row = line, .column = 0ULL};
            EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &positioned, .edited = 0);
        }
        return;
    }
    if (args->at == GUI_CHANGE_PEEK_CLOSE)
    {
        EMBED_CALL(gui_change_peek.close, GuiChangePeekCfg, .x = 0);
    }
}

// A press on the gutter's row `hit` at its marks' column shows the change of the row's line. Returns 1, or 0 where the
// press is off the column or the line is in no change
EMBED_INLINE int window_change_mark_pressed(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell =
        EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = (Glyphs *)&window->glyphs, .size = size);
    const int text_x =
        window->frame.editor.x + EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                            .editor_read = &window->editor, .cell = cell, .scale = window->frame.scale);
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    return (key != NULL) &&
           EMBED_CALL(gui_gutter.mark_hit, GuiGutterCfg, .x = args->hit->x, .text_x = text_x,
                      .scale = window->frame.scale) &&
           EMBED_CALL(view_row.position_at, ViewRowCfg, .key = key, .row = args->hit->row, .column = 0ULL,
                      .line = &line, .col = &col) &&
           EMBED_CALL(gui_change_peek.show, GuiChangePeekCfg, .key = key, .line = line);
}

// The table of the pane that the row or the action at `hit` is in, with that pane into `pane_out`. It is the foot
// panel's for a hit of the foot, the right side's for a hit of the right, and else the side's
EMBED_INLINE const GuiPaneTable *window_hit_pane(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const unsigned int hit = args->hit->hit;
    if ((hit == CLI_HIT_FOOT_ROW) || (hit == CLI_HIT_FOOT_ACTION))
    {
        *args->pane_out = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window);
        return EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
    }
    if ((hit == CLI_HIT_RIGHT_ROW) || (hit == CLI_HIT_RIGHT_ACTION))
    {
        *args->pane_out = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window);
        return EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    }
    *args->pane_out = EMBED_CALL(window_pane, GuiWindowCtx, .window = window);
    return EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
}

// A press on what the window's layout found under it at `hit`, `on` where Shift is down. It goes to the menus, the
// panels, the status bar, the terminal, and else the part it is on
EMBED_INLINE void window_pressed(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const GuiWindowHit *const hit = args->hit;
    notices_pointer();
    if (hit->hit == CLI_HIT_MENU_TITLE)
    {
        menus_title_press(&(MenusCfg){.at = hit->index});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    if (hit->hit == CLI_HIT_MENU_ROW)
    {
        CommandLineItem chosen;
        const int chose = (hit->level < menus_levels()) &&
                          menus_row_press(&(MenusCfg){.level = hit->level, .at = hit->index, .chosen = &chosen});
        EMBED_CALL(window_menu_chosen, GuiWindowCtx, .window = window, .on = chose, .item = &chosen);
        return;
    }
    // a press on neither closes every menu open
    EMBED_CALL(window_menus_close, GuiWindowCtx, .window = window);
    switch (hit->hit)
    {
    case CLI_HIT_SUGGEST_LIST:
    case CLI_HIT_HOVER_BOX:
    case CLI_HIT_SIGNATURE_BOX:
        return;
    case CLI_HIT_SUGGEST_ROW:
        servers_panels_accept(&(ServersPanelsCfg){.at = hit->index});
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
        return;
    case CLI_HIT_STATUS_NOTICE:
    case CLI_HIT_STATUS_SILENCE:
    case CLI_HIT_STATUS_FOCUS:
        notices_press(&(NoticesCfg){.part = NOTICES_PRESS_NOTICE + (hit->hit - CLI_HIT_STATUS_NOTICE)});
        window->pending = 1;
        return;
    case CLI_HIT_CHANGE_PEEK:
        EMBED_CALL(window_change_peek_pressed, GuiWindowCtx, .window = window, .at = hit->index);
        return;
    case CLI_HIT_REFERENCE_PEEK: {
        // the chosen result opened in the editor where the press opens it
        GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0, 0};
        if (EMBED_CALL(gui_reference_peek.press, GuiReferencePeekCfg, .action = hit->level, .row = hit->index,
                       .open_out = &open) == GUI_REFERENCE_PEEK_OPEN)
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path, .place = &open.place);
        }
        window->pending = 1;
        return;
    }
    case CLI_HIT_STATUS_CRUMB:
        // what is beside the crumb opened as a menu at the crumb
        if (EMBED_CALL(cli_crumbs.menu, CliCrumbsCfg, .at = hit->index, .root = command_line_root()))
        {
            const Rect crumb = EMBED_CALL(gui_crumbs.place, GuiCrumbsCfg, .index = hit->index);
            menus_own_open(&(MenusCfg){
                .rows = NULL, .count = menus_own_count(), .place = MENU_PLACE_POINT, .x = crumb.x, .y = crumb.y});
            EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        }
        return;
    default:
        break;
    }
    EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = window);
    // a press on the terminal is the terminal's; one elsewhere takes the keys from it
    const unsigned int terminal_hit = EMBED_CALL(window_terminal_hit, GuiWindowCtx, .hit = (GuiWindowHit *)hit);
    if ((terminal_hit != 0u) || window->terminal.panel.keys)
    {
        const TerminalTabsPressCfg pressed = {terminal_hit,   hit->index, hit->row, hit->column,
                                              window->clicks, args->on,   0};
        terminal_tabs_press(&pressed);
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    if (terminal_hit != 0u)
    {
        return;
    }
    switch (hit->hit)
    {
    case CLI_HIT_WORDMARK: {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)EMBED_CALL(report_err_msg.open_page, ReportErrMsgCfg, .url = GUI_WINDOW_REPOSITORY, .err_msg = &err_msg);
        break;
    }
    case CLI_HIT_TOOL:
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = hit->index);
        break;
    case CLI_HIT_BAR_TOOL:
        EMBED_CALL(buttons_move.press, ButtonsMoveCfg, .buttons = &window->chrome.top_menu_buttons, .tool = hit->index,
                   .time_ms = clock_milliseconds());
        window->chrome.buttons_moving = 1;
        EMBED_CALL(window_bar_tool_pressed, GuiWindowCtx, .window = window, .at = hit->index);
        break;
    case CLI_HIT_READER_TOOL: {
        // the reader's button runs its item as a menu's row does, where the reader can choose it now
        CommandLineItem item;
        const char *icon = NULL;
        if (EMBED_CALL(reader_menus.toolbar_item, ReaderMenusCfg, .at = hit->index, .item = &item, .icon_out = &icon) &&
            !item.line && !window_item_disabled(&item))
        {
            EMBED_CALL(window_menu_chosen, GuiWindowCtx, .window = window, .item = &item, .on = 1);
        }
        window->pending = 1;
        break;
    }
    case CLI_HIT_PANE_ACTION:
    case CLI_HIT_FOOT_ACTION:
    case CLI_HIT_RIGHT_ACTION: {
        // the pane head's action run, and a run of the tree's code saves every view first. The call reads the hit
        // and does not change it
        GuiPane *pane = NULL;
        const GuiPaneTable *const table =
            EMBED_CALL(window_hit_pane, GuiWindowCtx, .window = window, .hit = (GuiWindowHit *)hit, .pane_out = &pane);
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = pane, .which = hit->index,
                   .root = command_line_root(), .save_all = window_save_all, .file_reread = window_file_reread,
                   .command_run = window_pane_command, .context = window);
        window->pending = 1;
        break;
    }
    case CLI_HIT_DEFINITIONS_ACTION:
        // the Definitions pane's head action run: its field takes the keys, or Write runs its command
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        EMBED_CALL(gui_pane.action, GuiPaneCfg,
                   .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                   .pane = &window->definitions_pane, .which = hit->index, .root = command_line_root(),
                   .save_all = window_save_all, .file_reread = window_file_reread, .command_run = window_pane_command,
                   .context = window);
        window->pending = 1;
        break;
    case CLI_HIT_PANE_ROW:
    case CLI_HIT_FOOT_ROW:
    case CLI_HIT_RIGHT_ROW: {
        // the pane's row pressed: the file it opens, where it opens one. The call reads the hit and does not change it
        GuiPane *pane = NULL;
        const GuiPaneTable *const table =
            EMBED_CALL(window_hit_pane, GuiWindowCtx, .window = window, .hit = (GuiWindowHit *)hit, .pane_out = &pane);
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0, 0};
        if (EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = hit->index, .frame = &window->frame,
                       .pane = pane, .pane_read = pane, .x = hit->x, .y = hit->y, .glyphs = &window->glyphs,
                       .root = command_line_root(), .open_out = &open))
        {
            EMBED_CALL(window_pane_opened, GuiWindowCtx, .window = window, .open = &open);
        }
        window->pending = 1;
        break;
    }
    case CLI_HIT_DEFINITIONS_ROW: {
        // the Definitions pane's row pressed: the file and the line it opens
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0, 0};
        if (EMBED_CALL(gui_pane.press, GuiPaneCfg,
                       .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                       .row = hit->index, .frame = &window->frame, .pane = &window->definitions_pane,
                       .pane_read = &window->definitions_pane, .x = hit->x, .y = hit->y, .glyphs = &window->glyphs,
                       .root = command_line_root(), .open_out = &open))
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path,
                       .place = open.placed ? &open.place : NULL);
        }
        window->pending = 1;
        break;
    }
    case CLI_HIT_TAB:
        EMBED_CALL(window_tab_show, GuiWindowCtx, .window = window, .at = hit->index);
        EMBED_CALL(buttons_move.press, ButtonsMoveCfg, .buttons = &window->tab_buttons, .tool = hit->index,
                   .time_ms = clock_milliseconds());
        break;
    case CLI_HIT_TAB_CLOSE:
        EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = hit->index);
        break;
    case CLI_HIT_TAB_GROUP:
        EMBED_CALL(window_group_press, GuiWindowCtx, .window = window, .at = hit->index);
        break;
    case CLI_HIT_WORK: {
        // a press that opens a menu, as the notebook's kernel text does, places the menu where it now is
        const unsigned int levels = menus_levels();
        const int answer =
            EMBED_CALL(window_work.press, WorkCfg, .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window),
                       .frame = &window->frame, .glyphs = &window->glyphs, .index = hit->index, .x = hit->x,
                       .y = hit->y, .mods = args->input->mods, .clicks = window->clicks);
        // the press holds the view until the release: each move goes to it. A view that moved the cursor of the tab's
        // view, or changed its text, has the view taken anew
        window->work_dragged = 1;
        if ((answer == (int)WORK_CURSOR) || (answer == (int)WORK_EDITED))
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = answer == (int)WORK_EDITED);
        }
        if (menus_levels() != levels)
        {
            EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        }
        // a press on a review's row goes to the row's file at its line
        char went[PATH_MAX_LEN];
        unsigned int line = 0u;
        if (gui_reviewview_went(went, &line))
        {
            const Position place = {line, 0ULL};
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = went, .place = &place);
        }
        // the file that Mark Resolved wrote and staged, read again in an open tab of it
        if (gui_mergeview_resolved(went))
        {
            window_file_reread(window, went);
            char said[PATH_MAX_LEN + 32u];
            VerbaLinea line_said = {said, sizeof(said), 0ULL};
            command_line_message_put(&(MessageCfg){.id = "merge-view.resolved",
                                                   .out = &line_said,
                                                   .names = (const char *const[]){"path"},
                                                   .values = (const char *const[]){went},
                                                   .count = 1u});
            notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&line_said) != 0ULL) ? said : went});
        }
        window->pending = 1;
        break;
    }
    case CLI_HIT_PREVIEW: {
        // a link pressed: a file of the tree opened, or a place of the preview already scrolled to, the view it led
        // taken anew
        CliPreviewOpen open;
        const unsigned int target = EMBED_CALL(gui_preview.press, GuiPreviewCfg, .frame = &window->frame, .x = hit->x,
                                               .y = hit->y, .open_out = &open);
        if (target == CLI_PREVIEW_OPEN_FILE)
        {
            const Position place = {open.line, 0ULL};
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path,
                       .place = open.placed ? &place : NULL);
        }
        else if (target == CLI_PREVIEW_OPEN_PLACE)
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0);
        }
        window->pending = 1;
        break;
    }
    case CLI_HIT_MAP:
    case CLI_HIT_STICKY:
        // a sticky row pressed puts its line at the view's top
        EMBED_CALL(window_view_scroll, GuiWindowCtx, .window = window, .hit = (GuiWindowHit *)hit);
        break;
    case CLI_HIT_EDITOR:
    case CLI_HIT_GUTTER: {
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
        // a press on a table's column line grips it: the drag that follows sets the width of the column before it
        const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                           .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
        const float cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg,
                                      .glyphs = (Glyphs *)&window->glyphs, .size = size);
        window->column_drag =
            (hit->hit == CLI_HIT_EDITOR)
                ? EMBED_CALL(gui_editor_position_cell_scale.column_edge, GuiEditorPositionCellScaleCfg,
                             .editor_read = &window->editor, .place = window->frame.editor, .cell = cell,
                             .scale = window->frame.scale, .x = hit->x, .y = hit->y)
                : 0u;
        if (window->column_drag != 0u)
        {
            break;
        }
        // a press on a row's change mark shows its change
        if ((hit->hit == CLI_HIT_GUTTER) &&
            EMBED_CALL(window_change_mark_pressed, GuiWindowCtx, .window_read = window, .hit = (GuiWindowHit *)hit))
        {
            window->pending = 1;
            break;
        }
        // Alt down with the press adds a cursor there, where the press comes with its input
        const ViewInput pointed = {.type = VIEW_POINTER,
                                   .pointer = VIEW_POINTER_DOWN,
                                   .row = hit->row,
                                   .column = hit->column,
                                   .clicks = window->clicks,
                                   .shift = args->on,
                                   .gutter = hit->hit == CLI_HIT_GUTTER,
                                   .alt = (args->input != NULL) && ((args->input->mods & MOD_ALT) != 0u)};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &pointed, .edited = 0);
        break;
    }
    default:
        break;
    }
}

static void window_wheel(const InputHandlerCfg *args)
{
    WindowWindow *window = args->window;
    // while the name's pane is no view takes the wheel
    if (window->chrome.wordmark.exists)
    {
        return;
    }
    // the wheel scrolls the quick open's rows and nothing under it while the box is open
    if (EMBED_CALL(gui_quick.wheel, GuiQuickCfg, .frame = &window->frame, .rows = args->input->rows))
    {
        window->pending = 1;
        return;
    }
    EMBED_CALL(window_menus_away, GuiWindowCtx, .window = window, .x = args->input->x, .y = args->input->y);
    // over an open menu the wheel scrolls its rows and nothing under it
    if (EMBED_CALL(gui_menubar_glyphs_frame_x.wheel, GuiMenubarGlyphsFrameXCfg, .menubar = &window->menubar,
                   .glyphs = &window->glyphs, .frame = &window->frame, .x = args->input->x, .y = args->input->y,
                   .rows = args->input->rows))
    {
        window->pending = 1;
        return;
    }
    // The wheel over the side, or over the foot panel while a footer tool's pane is in it, scrolls the window's own
    // rows. Over the completion's list it scrolls its rows, and over the editor or the map the text
    const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
    if ((foot != NULL) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(gui_pane.region, GuiPaneCfg, .table = foot, .frame = &window->frame),
                   .x = args->input->x, .y = args->input->y))
    {
        const int moved = EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = foot,
                                     .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window),
                                     .frame = &window->frame, .rows = args->input->rows);
        window->pending = moved || window->pending;
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.side, .x = args->input->x,
                   .y = args->input->y))
    {
        const GuiPaneTable *const table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
        const int moved = (table != NULL) && EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = table,
                                                        .pane = EMBED_CALL(window_pane, GuiWindowCtx, .window = window),
                                                        .frame = &window->frame, .rows = args->input->rows);
        window->pending = moved || window->pending;
        return;
    }
    const GuiPaneTable *const definitions = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window);
    if ((definitions != NULL) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.definitions, .x = args->input->x,
                   .y = args->input->y))
    {
        const int moved =
            EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = definitions, .pane = &window->definitions_pane,
                       .frame = &window->frame, .rows = args->input->rows);
        window->pending = moved || window->pending;
        return;
    }
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    if ((right != NULL) && EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.right,
                                      .x = args->input->x, .y = args->input->y))
    {
        const int moved = EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = right,
                                     .pane = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window),
                                     .frame = &window->frame, .rows = args->input->rows);
        window->pending = moved || window->pending;
        return;
    }
    // Over the tabs row, the row moves along its side_menu, GUI_TABS_STEP pixels a row of a notch. A turn toward the
    // reader and the sideways wheel's turn to the right move it to the right. The column down the side moves down
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.tabs_row, .x = args->input->x,
                   .y = args->input->y))
    {
        const long long step = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TABS_STEP,
                                          .scale = window->frame.scale);
        const long long units = (long long)args->input->wheel_down + (long long)args->input->wheel_across;
        EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window,
                   .pixels = (long long)window->frame.tabs_left +
                             ((units * step * (long long)GUI_SCROLL_NOTCH_ROWS) / (long long)WHEEL_UNITS));
        return;
    }
    if (EMBED_CALL(gui_suggest_x.holds, GuiSuggestXCfg, .suggest_read = &window->suggest, .x = args->input->x,
                   .y = args->input->y))
    {
        servers_panels_wheel(&(ServersPanelsCfg){.rows = args->input->rows});
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        return;
    }
    // over a terminal's pane, its view
    unsigned int pane = 0u;
    if (EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .terminal_read = &window->terminal, .frame = &window->frame,
                   .glyphs = (Glyphs *)&window->glyphs, .x = args->input->x, .y = args->input->y,
                   .index = &pane) == CLI_HIT_TERMINAL)
    {
        terminal_tabs_wheel(&(TerminalTabsCfg){.view = pane, .notches = args->input->rows});
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    // over the preview, its items, the view beside them led along and taken anew
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.preview, .x = args->input->x,
                   .y = args->input->y))
    {
        if (EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &window->frame, .rows = args->input->rows))
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0);
        }
        return;
    }
    // over the view that is over the editor, its rows
    if (EMBED_CALL(window_work.wheel, WorkCfg, .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window),
                   .frame = &window->frame, .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y,
                   .rows = args->input->rows))
    {
        window->pending = 1;
        return;
    }
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if ((key != NULL) && (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.editor,
                                     .x = args->input->x, .y = args->input->y) ||
                          EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.map,
                                     .x = args->input->x, .y = args->input->y)))
    {
        // a change on display within its settle time stops the wheel, and the text stays under it
        if (!EMBED_CALL(gui_change_peek.settled, GuiChangePeekCfg, .x = 0))
        {
            return;
        }
        EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = window);
        // The wheel's turn, a part of a notch retained, moves where the scroll goes by GUI_SCROLL_NOTCH_ROWS lines a
        // notch. With Shift down, or on the sideways wheel, it moves across
        int line = 0;
        float cell = 0.0f;
        EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
        const double notch = (double)GUI_SCROLL_NOTCH_ROWS * (double)line / (double)WHEEL_UNITS;
        const int sideways = (args->input->mods & MOD_SHIFT) != 0u;
        const double down = sideways ? 0.0 : (double)args->input->wheel_down * notch;
        const double across =
            ((double)args->input->wheel_across + (sideways ? (double)args->input->wheel_down : 0.0)) * notch;
        // the scroll's move ends any flick, and the turn's speed starts the next one where the flick is on
        const double flick_before = window->flick_down;
        EMBED_CALL(window_scroll_to, GuiWindowCtx, .window = window, .on = 1, .down = window->scroll_down_to + down,
                   .across = window->scroll_across_to + across);
        const unsigned long long now_ms = clock_milliseconds();
        const unsigned long long gap_ms = now_ms - window->wheel_turned_ms;
        window->wheel_turned_ms = now_ms;
        // A turn in a run gives its speed over the time since the last turn, and the run's speed leans to it. A turn
        // after the gap starts a run of its own, its time the gap
        const int run = (gap_ms < GUI_FLICK_GAP_MS) && (gap_ms != 0ULL);
        const double speed = down / (double)(run ? gap_ms : GUI_FLICK_GAP_MS);
        const double leaned = run ? ((0.6 * speed) + (0.4 * flick_before)) : speed;
        const double size = (leaned < 0.0) ? -leaned : leaned;
        window->flick_down = (window->flick_scroll && !sideways && (size >= GUI_FLICK_START)) ? leaned : 0.0;
    }
}

// A press of the right button on a view of the work that takes it, as the plot of the Graph does. The press holds the
// view until the release of the right button, and the menu of the press goes nowhere. Elsewhere the menu comes
EMBED_INLINE void window_work_right_press(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    window->work_menu_skipped = 0;
    if (window->work_dragged)
    {
        return;
    }
    GuiWindowHit pressed = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->input->x, .y = args->input->y,
               .hit = &pressed);
    if (pressed.hit != CLI_HIT_WORK)
    {
        return;
    }
    const unsigned int answer = EMBED_CALL(window_work.right_press, WorkCfg,
                                           .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window),
                                           .frame = &window->frame, .glyphs = &window->glyphs, .index = pressed.index,
                                           .x = pressed.x, .y = pressed.y, .mods = args->input->mods, .clicks = 1u);
    if (answer == WORK_PASSED)
    {
        return;
    }
    window->work_dragged = 1;
    window->work_right = 1;
    window->work_menu_skipped = 1;
    if ((answer == WORK_CURSOR) || (answer == WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = answer == WORK_EDITED);
    }
    window->pending = 1;
}

// A press of the middle button. On an editor's tab it closes the tab. On a terminal's tab it ends the tab's shell and
// closes the tab, each as its × does. In the editor's text or gutter it starts the autoscroll, and elsewhere it does
// nothing
EMBED_INLINE void window_middle_press(const GuiWindowCtx *args)
{
    GuiWindowHit pressed = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = args->window, .x = args->x, .y = args->y, .hit = &pressed);
    // the minimap is the text's too: a middle press on the part of it that shows starts the autoscroll
    const Rect map = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->window->frame.map_whole,
                                .other = args->window->frame.map);
    const int on_map = (pressed.hit == CLI_HIT_NONE) &&
                       EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = map, .x = args->x, .y = args->y);
    if ((pressed.hit == CLI_HIT_EDITOR) || (pressed.hit == CLI_HIT_GUTTER) || on_map)
    {
        args->window->autoscroll = 1;
        args->window->autoscroll_x = args->x;
        args->window->autoscroll_y = args->y;
        args->window->autoscroll_pointer_x = args->x;
        args->window->autoscroll_pointer_y = args->y;
        args->window->autoscroll_dragged = 0;
        args->window->autoscroll_stepped_ms = clock_milliseconds();
    }
    else if ((pressed.hit == CLI_HIT_TAB) || (pressed.hit == CLI_HIT_TAB_CLOSE))
    {
        pressed.hit = CLI_HIT_TAB_CLOSE;
        EMBED_CALL(window_pressed, GuiWindowCtx, .window = args->window, .hit = &pressed, .on = 0);
    }
    else if (pressed.hit == CLI_HIT_TERMINAL_TAB)
    {
        pressed.hit = CLI_HIT_TERMINAL_TAB_CLOSE;
        EMBED_CALL(window_pressed, GuiWindowCtx, .window = args->window, .hit = &pressed, .on = 0);
    }
}

// The terminal's height for its top edge dragged to y, in the page's pixels. It stays between its least and its max
// as the frame lays it out, and goes to the terminal where it moved
EMBED_INLINE void window_terminal_drag(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->frame;
    const int foot = frame->terminal.y + frame->terminal.height;
    const int scale = (frame->scale > 0) ? frame->scale : SCALE_ONE;
    // a height in the frame's pixels comes back to the page's at the scale
    const int asked = ((foot - args->y) * SCALE_ONE) / scale;
    // the window's height in the page's pixels, of which the panel takes no more than its share and what leaves the
    // views their least
    const int window_height = ((int)frame->height * SCALE_ONE) / scale;
    const int share = (window_height * TERMINAL_MAX_PERCENT) / 100;
    const int leaves = window_height - TERMINAL_SHELL_MIN;
    const int max = (share < leaves) ? share : leaves;
    const int bounded = (asked < max) ? asked : max;
    const int height = (bounded > TERMINAL_MIN) ? bounded : TERMINAL_MIN;
    // the height is not negative
    if ((unsigned int)height != window->terminal_height)
    {
        window->terminal_height = (unsigned int)height;
        terminal_tabs_height(&(TerminalTabsCfg){.height = (unsigned int)height});
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
}

// The preview's share of the editor's width for its left edge dragged to x, in thousandths of the editor and the
// preview together. The frame keeps each side its least width. The editor and the preview take their new sizes at once
EMBED_INLINE void window_preview_drag(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->frame;
    const int right = frame->preview.x + frame->preview.width;
    const int whole = right - frame->editor.x;
    if (whole <= 0)
    {
        return;
    }
    const int asked = (int)(((long long)(right - args->x) * 1000LL) / (long long)whole);
    const int bounded = (asked < 999) ? asked : 999;
    const int share = (bounded > 1) ? bounded : 1;
    if (share == frame->preview_share)
    {
        return;
    }
    window->frame.preview_share = share;
    // the share is between 1 and 999, which an unsigned int holds
    EMBED_CALL(cli_preview.share_set, CliPreviewCfg, .share = (unsigned int)share, .save = 0);
    EMBED_CALL(frame_displayed.preview, FrameDisplayedCfg, .frame = &window->frame, .displayed = frame->preview_mode);
    if (window->chrome.stage != NULL)
    {
        window->chrome.stages_stale = 1;
        EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
    }
    EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
    window->pending = 1;
}

// The file as a grid of lines by cells, and the editor's view a window on it. Along one of its scrollbars, down or
// `on` across: the grid's whole, the part the view shows and the first line or cell column in view. The grid's width
// is the widest line the view showed, and no less than the cells in view after the first
static void window_editor_bar_numbers(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const ViewFrame *const frame = window->editor.frame;
    *args->total_out = 0ULL;
    *args->displayed_out = 0ULL;
    *args->first_out = 0ULL;
    if (frame == NULL)
    {
        return;
    }
    if (args->on)
    {
        const unsigned long long reach = frame->left + window->columns;
        *args->total_out = (frame->widest > reach) ? frame->widest : reach;
        *args->displayed_out = window->columns;
        *args->first_out = frame->left;
        return;
    }
    *args->total_out = frame->lines;
    *args->displayed_out = window->rows;
    *args->first_out = frame->top;
}

// the editor's scrollbar down `on` 0 or across `on` 1 arranged where the frame puts it: the one across runs under
// the text alone, from the gutter's right edge
static void window_editor_bar_layout(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (!args->on)
    {
        // The controls' box comes down over the editor's top right corner. The bar down the editor's side starts under
        // the box where the box is over it, and the box is never under the bar's thumb
        Rect down = window->frame.editor_bar;
        const Rect box = window->frame.controls_pane;
        const int box_foot = box.y + box.height;
        if ((box.width > 0) && (box.height > 0) && (box.x < down.x + down.width) && (box.x + box.width > down.x) &&
            (box_foot > down.y) && (box_foot < down.y + down.height))
        {
            down.height -= box_foot - down.y;
            down.y = box_foot;
        }
        EMBED_CALL(window_scrollbar.layout, ScrollbarCfg, .bar = &window->editor_down, .rect = down, .across = 0,
                   .scale = window->frame.scale);
        return;
    }
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell =
        EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = &window->glyphs, .size = size);
    const int gutter = EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                  .editor_read = &window->editor, .cell = cell, .scale = window->frame.scale);
    const Rect bar = window->frame.editor_bar_across;
    const int from = (gutter < bar.width) ? gutter : bar.width;
    EMBED_CALL(window_scrollbar.layout, ScrollbarCfg, .bar = &window->editor_across,
               .rect = (Rect){bar.x + from, bar.y, bar.width - from, bar.height}, .across = 1,
               .scale = window->frame.scale);
}

// The view's first line `row` put down, or `on` across its first cell column. A thumb's drag, `edited` 1, puts the view
// there at the next frame. An arrow and the track ease the scroll there
EMBED_INLINE void window_editor_bar_send(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    int line = 0;
    float cell = 0.0f;
    EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
    if (args->on)
    {
        // across the scroll counts from the grid's first cell column, and the column is where it goes
        EMBED_CALL(window_scroll_to, GuiWindowCtx, .window = window, .on = !args->edited,
                   .down = window->scroll_down_to, .across = (double)args->row * (double)cell);
        return;
    }
    if (args->edited)
    {
        // a thumb's drag puts the view at its line at the next frame
        window->scroll_drag_top = args->row;
        EMBED_CALL(window_scroll_to, GuiWindowCtx, .window = window, .on = 1, .down = window->scroll_down_to,
                   .across = window->scroll_across_to);
        return;
    }
    // an arrow and the track move where the scroll goes down by the lines between the top and their line
    const ViewFrame *const frame = window->editor.frame;
    const double from = (frame != NULL) ? (double)frame->top : 0.0;
    EMBED_CALL(window_scroll_to, GuiWindowCtx, .window = window, .on = 1,
               .down = window->scroll_down_to + (((double)args->row - from) * (double)line),
               .across = window->scroll_across_to);
}

// A press at x, y on the editor's scrollbar down, `on` 0, or across, 1. An arrow moves the view one line or one cell,
// and the track a view's length. The thumb begins a drag, kept where the press took it. It returns 1 where the press
// was on the scrollbar
EMBED_INLINE int window_editor_bar_press(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const Scrollbar *const bar = args->on ? &window->editor_across : &window->editor_down;
    unsigned long long total = 0ULL;
    unsigned long long displayed = 0ULL;
    unsigned long long first = 0ULL;
    EMBED_CALL(window_editor_bar_numbers, GuiWindowCtx, .window_read = window, .on = args->on, .total_out = &total,
               .displayed_out = &displayed, .first_out = &first);
    const unsigned int hit = EMBED_CALL(window_scrollbar.hit, ScrollbarCfg, .bar_read = bar, .total = total,
                                        .displayed = displayed, .first = first, .x = args->x, .y = args->y);
    if (hit == SCROLLBAR_NONE)
    {
        return 0;
    }
    if (hit == SCROLLBAR_THUMB)
    {
        const Rect thumb = EMBED_CALL(window_scrollbar.thumb, ScrollbarCfg, .bar_read = bar, .total = total,
                                      .displayed = displayed, .first = first);
        window->editor_bar_dragged = args->on ? 2u : 1u;
        window->editor_bar_grab = args->on ? (args->x - thumb.x) : (args->y - thumb.y);
        window->pending = 1;
        return 1;
    }
    const unsigned long long page = (displayed != 0ULL) ? displayed : 1ULL;
    unsigned long long moved;
    if (hit == SCROLLBAR_UP)
    {
        moved = (first > 0ULL) ? first - 1ULL : 0ULL;
    }
    else if (hit == SCROLLBAR_DOWN)
    {
        moved = first + 1ULL;
    }
    else if (hit == SCROLLBAR_ABOVE)
    {
        moved = (first > page) ? first - page : 0ULL;
    }
    else
    {
        moved = first + page;
    }
    EMBED_CALL(window_editor_bar_send, GuiWindowCtx, .window = window, .on = args->on, .row = moved);
    return 1;
}

// the thumb of the scrollbar a press took dragged to x, y, the view's first line or cell column where it puts it
EMBED_INLINE void window_editor_bar_drag(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int across = window->editor_bar_dragged == 2u;
    const Scrollbar *const bar = across ? &window->editor_across : &window->editor_down;
    unsigned long long total = 0ULL;
    unsigned long long displayed = 0ULL;
    unsigned long long first = 0ULL;
    EMBED_CALL(window_editor_bar_numbers, GuiWindowCtx, .window_read = window, .on = across, .total_out = &total,
               .displayed_out = &displayed, .first_out = &first);
    unsigned long long wanted = first;
    EMBED_CALL(window_scrollbar.first_at, ScrollbarCfg, .bar_read = bar, .total = total, .displayed = displayed,
               .x = args->x - (across ? window->editor_bar_grab : 0),
               .y = args->y - (across ? 0 : window->editor_bar_grab), .first_out = &wanted);
    if (wanted != first)
    {
        EMBED_CALL(window_editor_bar_send, GuiWindowCtx, .window = window, .on = across, .row = wanted, .edited = 1);
    }
}

// The tabs are in one side_menu, and the tabs row is a window on it. Along the row's scrollbar: the side_menu's
// width, the row's width and the pixels of the side_menu left of the row. The column down the side counts the same
// along its height
static void window_tabs_bar_numbers(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const int whole = EMBED_CALL(gui_tabs_glyphs.whole, GuiTabsGlyphsCfg, .glyphs = (Glyphs *)&window->glyphs,
                                 .frame = &window->frame);
    const int width = window->frame.tabs_down ? window->frame.tabs.height : window->frame.tabs.width;
    // each count is 0 or more, and the change to unsigned retains its value
    *args->total_out = (whole > 0) ? (unsigned long long)whole : 0ULL;
    *args->displayed_out = (width > 0) ? (unsigned long long)width : 0ULL;
    *args->first_out = (window->frame.tabs_left > 0) ? (unsigned long long)window->frame.tabs_left : 0ULL;
}

// The tabs row's scrollbar hangs below the row, over the editor's top, a scrollbar's thickness tall, as the page hangs
// it. The editor does not move for it. The column's scrollbar goes down the column's right edge, over its tabs
static void window_tabs_bar_layout(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int bar =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = SCROLLBAR_WIDTH, .scale = window->frame.scale);
    const Rect row = window->frame.tabs_row;
    const Rect tabs = window->frame.tabs;
    EMBED_CALL(window_scrollbar.layout, ScrollbarCfg, .bar = &window->tabs_bar,
               .rect = window->frame.tabs_down ? (Rect){tabs.x + tabs.width - bar, tabs.y, bar, tabs.height}
                                               : (Rect){tabs.x, row.y + row.height, tabs.width, bar},
               .across = !window->frame.tabs_down, .scale = window->frame.scale);
}

// the tabs row moved to show the side_menu from `pixels`, retained between the side_menu's start and its end less the
// row's width
EMBED_INLINE void window_tabs_slide(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    unsigned long long whole = 0ULL;
    unsigned long long width = 0ULL;
    unsigned long long left = 0ULL;
    EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = window, .total_out = &whole,
               .displayed_out = &width, .first_out = &left);
    // the side_menu and the row are pixels on the screen, and each fits in an int
    const long long max = (whole > width) ? (long long)(whole - width) : 0LL;
    const long long below_max = (args->pixels > max) ? max : args->pixels;
    const long long wanted = (args->pixels < 0LL) ? 0LL : below_max;
    if (wanted != (long long)left)
    {
        window->frame.tabs_left = (int)wanted;
        window->pending = 1;
    }
}

// The tabs row retained on the side_menu. When the tab displayed changes, the row moves the least that shows that tab
// whole, as the page scrolls the tab displayed into sight
static void window_tabs_follow(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    long long left = window->frame.tabs_left;
    const int displayed = editor_view_displayed();
    if (displayed != window->tabs_displayed_seen)
    {
        window->tabs_displayed_seen = displayed;
        if (displayed >= 0)
        {
            // the tab displayed is a place among the tabs, 0 or more
            const Rect tab = EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &window->glyphs,
                                        .frame = &window->frame, .at = (unsigned int)displayed);
            const Rect row = window->frame.tabs;
            // the column moves along its height as the row moves along its width
            const int down = window->frame.tabs_down;
            const int start = down ? tab.y : tab.x;
            const int end = down ? (tab.y + tab.height) : (tab.x + tab.width);
            const int row_start = down ? row.y : row.x;
            const int row_end = down ? (row.y + row.height) : (row.x + row.width);
            if (start < row_start)
            {
                left -= row_start - start;
            }
            else if (end > row_end)
            {
                left += end - row_end;
            }
        }
    }
    EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window, .pixels = left);
}

// A press at x, y on the tabs row's scrollbar. An arrow moves the row by GUI_TABS_STEP pixels, the track by the row's
// width, and the thumb begins a drag. It returns 1 where the press was on the scrollbar
EMBED_INLINE int window_tabs_bar_press(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    unsigned long long whole = 0ULL;
    unsigned long long width = 0ULL;
    unsigned long long left = 0ULL;
    EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = window, .total_out = &whole,
               .displayed_out = &width, .first_out = &left);
    if (window->frame.tabs_share < FIXED_ONE)
    {
        return 0;
    }
    const unsigned int hit = EMBED_CALL(window_scrollbar.hit, ScrollbarCfg, .bar_read = &window->tabs_bar,
                                        .total = whole, .displayed = width, .first = left, .x = args->x, .y = args->y);
    if (hit == SCROLLBAR_NONE)
    {
        return 0;
    }
    if (hit == SCROLLBAR_THUMB)
    {
        const Rect thumb = EMBED_CALL(window_scrollbar.thumb, ScrollbarCfg, .bar_read = &window->tabs_bar,
                                      .total = whole, .displayed = width, .first = left);
        window->editor_bar_dragged = 3u;
        window->editor_bar_grab = window->frame.tabs_down ? (args->y - thumb.y) : (args->x - thumb.x);
        window->pending = 1;
        return 1;
    }
    const long long step =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TABS_STEP, .scale = window->frame.scale);
    // the row's width is pixels on the screen, and it fits in a long long
    const long long page = (long long)width;
    const long long from = (long long)left;
    const long long moved = (hit == SCROLLBAR_UP)      ? from - step
                            : (hit == SCROLLBAR_DOWN)  ? from + step
                            : (hit == SCROLLBAR_ABOVE) ? from - page
                                                       : from + page;
    EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window, .pixels = moved);
    return 1;
}

// the tabs row's thumb dragged to x, the row moved to show the side_menu where the thumb puts it
EMBED_INLINE void window_tabs_bar_drag(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    unsigned long long whole = 0ULL;
    unsigned long long width = 0ULL;
    unsigned long long left = 0ULL;
    EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = window, .total_out = &whole,
               .displayed_out = &width, .first_out = &left);
    unsigned long long wanted = left;
    // the grab holds along the bar's own way, across the row or down the column
    const int down = window->frame.tabs_down;
    EMBED_CALL(window_scrollbar.first_at, ScrollbarCfg, .bar_read = &window->tabs_bar, .total = whole,
               .displayed = width, .x = down ? args->x : (args->x - window->editor_bar_grab),
               .y = down ? (args->y - window->editor_bar_grab) : args->y, .first_out = &wanted);
    // the side_menu is pixels on the screen, and the place fits in a long long
    EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window, .pixels = (long long)wanted);
}

// the tip gone, as a press, a key, the pointer's leave or the focus's loss takes it
EMBED_INLINE void window_tip_cleared(const GuiWindowCtx *args)
{
    args->window->pending = EMBED_CALL(tip_pointer.point, TipPointCfg, .tip = &args->window->tip, .label = NULL,
                                       .time_ms = clock_milliseconds()) ||
                            args->window->pending;
}

static void window_press(const InputHandlerCfg *args)
{
    WindowWindow *window = args->window;
    const Input *input = args->input;
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window = window);
    // the press after the one that started the autoscroll ends it, whichever button, and does nothing else
    if (window->autoscroll)
    {
        window->autoscroll = 0;
        return;
    }
    // A press on a row of the quick open chooses it, and the box takes a press on the rest of it. A press off the box
    // closes it, and the press goes on to what is under it
    unsigned int quick_row = 0u;
    const unsigned int quick_hit = EMBED_CALL(gui_quick.hit, GuiQuickCfg, .frame = &window->frame, .x = input->x,
                                              .y = input->y, .index_out = &quick_row);
    if (quick_hit == CLI_HIT_QUICK_ROW)
    {
        CliQuickChoice choice = {CLI_QUICK_CHOSE_NONE, "", {0ULL, 0ULL}, 0, "", ""};
        if (EMBED_CALL(gui_quick.press, GuiQuickCfg, .at = quick_row, .choice_out = &choice))
        {
            EMBED_CALL(window_quick_chosen, GuiWindowCtx, .window = window, .choice = &choice);
        }
        window->pending = 1;
        return;
    }
    if (quick_hit == CLI_HIT_QUICK_BOX)
    {
        return;
    }
    if (quick_hit == CLI_HIT_QUICK_OUTSIDE)
    {
        EMBED_CALL(cli_quick.close, CliQuickCfg, .at = 0u);
        window->pending = 1;
    }
    // a press off the rename box closes it; the press goes on to what is under it
    if (window->rename.open &&
        !EMBED_CALL(gui_rename.hit, GuiRenameCfg, .rename_read = &window->rename, .x = input->x, .y = input->y))
    {
        EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->rename);
        window->pending = 1;
    }
    if (window->remote.open &&
        !EMBED_CALL(gui_rename.hit, GuiRenameCfg, .rename_read = &window->remote, .x = input->x, .y = input->y))
    {
        EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->remote);
        window->pending = 1;
    }
    if (window->words.open &&
        !EMBED_CALL(gui_rename.hit, GuiRenameCfg, .rename_read = &window->words, .x = input->x, .y = input->y))
    {
        EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->words);
        window->pending = 1;
    }
    if (input->button == BUTTON_MIDDLE)
    {
        EMBED_CALL(window_middle_press, GuiWindowCtx, .window = window, .x = input->x, .y = input->y);
        return;
    }
    if (input->button == BUTTON_RIGHT)
    {
        EMBED_CALL(window_menus_away, GuiWindowCtx, .window = window, .x = input->x, .y = input->y);
        EMBED_CALL(window_work_right_press, GuiWindowCtx, .window = window, .input = input);
        return;
    }
    if (EMBED_CALL(window_terminal_grip, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y))
    {
        window->terminal_gripped = 1;
        window->terminal_height = 0u;
        return;
    }
    if (EMBED_CALL(window_preview_grip, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y))
    {
        window->preview_gripped = 1;
        return;
    }
    // A press in the top band while the claim retains the bar away shows the bar at once, with no rest and no slide.
    // The press then goes to the bar's title under it, and not to the editor under the band. The bar displayed is lower
    // than the band, and the window reads the press at the middle of the titles' row
    Input aimed;
    if (EMBED_CALL(gui_chrome.top_band, GuiChromeCfg, .chrome = &window->chrome, .frame = &window->frame,
                   .palette = window->palette, .menubar = &window->menubar, .glyphs = &window->glyphs, .x = input->x,
                   .y = input->y, .time_ms = clock_milliseconds()))
    {
        window->pending = 1;
        if (window->menubar.titles > 0u)
        {
            const Rect row = window->menubar.title[0].rect;
            aimed = *input;
            aimed.y = (input->y < row.y) ? (row.y + (row.height / 2)) : input->y;
            input = &aimed;
        }
    }
    const unsigned int hit = EMBED_CALL(cli_window_input.hit, GuiWindowInputCfg, .window_read = window, .input = input);
    // the control's bead flattens with the press the system acts on at the release
    (void)EMBED_CALL(gui_chrome.press, GuiChromeCfg, .chrome = &window->chrome, .frame_read = &window->frame,
                     .hit = hit, .x = input->x, .y = input->y, .time_ms = clock_milliseconds());
    if (hit != HIT_CLIENT)
    {
        return;
    }
    // A press on the tabs row's scrollbar moves the row over the side_menu of tabs. A press on either of the editor's
    // scrollbars moves the view over the file's grid. Neither press goes anywhere else
    if (EMBED_CALL(window_tabs_bar_press, GuiWindowCtx, .window = window, .x = input->x, .y = input->y))
    {
        return;
    }
    if (!EMBED_CALL(window_work.is_open, WorkCfg,
                    .work_read = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window)) &&
        (EMBED_CALL(window_editor_bar_press, GuiWindowCtx, .window = window, .on = 0, .x = input->x, .y = input->y) ||
         EMBED_CALL(window_editor_bar_press, GuiWindowCtx, .window = window, .on = 1, .x = input->x, .y = input->y)))
    {
        return;
    }
    // A press on the second split gives it the keys first. The editor then takes that half, and the press goes on to
    // the editor there
    if (!EMBED_CALL(window_work.is_open, WorkCfg,
                    .work_read = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window)) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.split, .x = input->x,
                   .y = input->y))
    {
        EMBED_CALL(window_split_move, GuiWindowCtx, .window = window);
    }
    GuiWindowHit pressed = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y, .hit = &pressed);
    // a press anywhere takes the keys from the displayed pane's field, the right pane's field and the Definitions
    // pane's field. The field's own action takes them back
    EMBED_CALL(window_pane, GuiWindowCtx, .window = window)->keys = 0;
    EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window)->keys = 0;
    window->definitions_pane.keys = 0;
    // A press on the map goes to that part of the text, and can begin the slider's drag. The top comes from what the
    // map shows
    unsigned long long top = 0ULL;
    if ((pressed.hit == CLI_HIT_NONE) &&
        EMBED_CALL(gui_minimap_position_scale.press, GuiMinimapPositionScaleCfg, .map = &window->minimap,
                   .place = window->frame.map_whole, .clip = window->frame.map, .scale = window->frame.scale,
                   .editor = &window->editor,
                   .on_screen = EMBED_CALL(window_on_screen, GuiWindowCtx, .window_read = window), .x = input->x,
                   .y = input->y, .top = &top))
    {
        pressed.hit = CLI_HIT_MAP;
        pressed.row = top;
    }
    EMBED_CALL(window_clicks_counted, GuiWindowCtx, .window = window, .input = input);
    const unsigned long long now_ms = clock_milliseconds();
    window->dragging = (pressed.hit == CLI_HIT_EDITOR) || (pressed.hit == CLI_HIT_GUTTER);
    window->terminal_dragged = (pressed.hit == CLI_HIT_TERMINAL) ? (pressed.index + 1u) : 0u;
    window->moved = pressed;
    // a press on a tool flattens its bead whatever the press does after
    if (pressed.hit == CLI_HIT_TOOL)
    {
        // the tools are fewer than an int counts
        EMBED_CALL(gui_chrome.tool_press, GuiChromeCfg, .chrome = &window->chrome, .frame_read = &window->frame,
                   .at = (int)pressed.index, .time_ms = now_ms);
    }
    // a press on the icon a preview shows ends the preview with its pane located and does nothing else
    if (EMBED_CALL(window_sides.press, SidesCfg, .sides = &window->chrome.sides, .side_menu = &window->chrome.side_menu,
                   .frame = &window->frame, .x = input->x, .y = input->y))
    {
        return;
    }
    EMBED_CALL(window_pressed, GuiWindowCtx, .window = window, .hit = &pressed,
               .on = EMBED_CALL(window_shift, GuiWindowCtx, .input = input), .input = input);
}

// The tip for the button the pointer at x, y is on, read from `hit`. A tool's label and keys go over its button, and a
// control's name over it. The terminal's new and split buttons and a terminal tab's close show theirs at the pointer.
// No tip shows elsewhere. The controls are on no hit, and this asks for their rectangles
EMBED_INLINE int window_tip_point(const GuiWindowCtx *args)
{
    static const char *const s_control_labels[WINDOW_CONTROLS] = {"window.minimize", "window.maximize", "window.close"};
    WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->frame;
    const GuiWindowHit *const hit = args->hit;
    const char *label = NULL;
    const char *keys = NULL;
    Rect anchor = {args->x, args->y, 1, 1};
    int beside = 0;
    const unsigned int control =
        EMBED_CALL(window_controls.hit, ControlsCfg, .frame = frame, .x = args->x, .y = args->y);
    if ((hit->hit == CLI_HIT_TOOL) && (hit->index < g_tools_count))
    {
        // a side_menu tool's tip is at its right, off the side_menu, where it covers no tool
        label = command_line_message(g_tools[hit->index].label);
        keys = EMBED_CALL(window_command_keys, GuiWindowCtx, .name = g_tools[hit->index].command);
        anchor = EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &window->chrome.side_menu,
                            .frame = frame, .at = hit->index);
        beside = 1;
    }
    else if ((hit->hit == CLI_HIT_BAR_TOOL) && (hit->index < g_top_menu_tools_count))
    {
        label = command_line_message(g_top_menu_tools[hit->index].label);
        keys = EMBED_CALL(window_command_keys, GuiWindowCtx, .name = g_top_menu_tools[hit->index].name);
        anchor = EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = frame, .which = hit->index);
    }
    else if (hit->hit == CLI_HIT_READER_TOOL)
    {
        // the reader's button's label and keys, whose texts last while the reader's menus do
        CommandLineItem item;
        const char *icon = NULL;
        if (EMBED_CALL(reader_menus.toolbar_item, ReaderMenusCfg, .at = hit->index, .item = &item, .icon_out = &icon))
        {
            label = item.label;
            keys = item.keys;
            anchor = EMBED_CALL(gui_reader_bar.button, GuiReaderBarCfg, .frame = frame, .at = hit->index);
        }
    }
    else if (control < WINDOW_CONTROLS)
    {
        label = command_line_message(s_control_labels[control]);
        anchor = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = control);
    }
    else if (hit->hit == CLI_HIT_WORDMARK)
    {
        label = "orior";
        anchor =
            EMBED_CALL(wordmark_frame.logo_square, WordmarkFrameCfg, .frame = frame, .now_ms = clock_milliseconds());
    }
    else if ((hit->hit == CLI_HIT_TERMINAL_NEW) || (hit->hit == CLI_HIT_TERMINAL_SPLIT))
    {
        // the label and keys of the catalog row of the button's command
        CommandLineItem item;
        if (menus_named(
                &(MenusCfg){.name = (hit->hit == CLI_HIT_TERMINAL_NEW) ? TERMINAL_NEW_COMMAND : TERMINAL_SPLIT_COMMAND,
                            .item = &item}))
        {
            label = command_line_message(item.label);
            keys = item.keys;
        }
    }
    else if (hit->hit == CLI_HIT_TERMINAL_TAB_CLOSE)
    {
        label = command_line_message("window-notice.close-terminal-tip");
    }
    return EMBED_CALL(tip_pointer.point, TipPointCfg, .tip = &window->tip, .label = label, .keys = keys,
                      .anchor = anchor, .beside = beside, .time_ms = clock_milliseconds());
}

// The keys go to what the pointer moved onto, as the focus follows it. The editor and its gutter take them, and a
// terminal's screen takes them. A pane's rows take them from both. The rest of the window leaves them where they are
static void window_focus_follow(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const unsigned int hit = args->hit->hit;
    const unsigned int terminal_hit = EMBED_CALL(window_terminal_hit, GuiWindowCtx, .hit = args->hit);
    const int editor = (hit == CLI_HIT_EDITOR) || (hit == CLI_HIT_GUTTER);
    const int pane = (hit == CLI_HIT_PANE_ROW) || (hit == CLI_HIT_FOOT_ROW) || (hit == CLI_HIT_DEFINITIONS_ROW) ||
                     (hit == CLI_HIT_RIGHT_ROW);
    if ((terminal_hit != TERMINAL_HIT_PANE) && !editor && !pane)
    {
        return;
    }
    if (terminal_tabs_keys_follow(&(TerminalTabsPressCfg){.hit = terminal_hit, .index = args->hit->index}))
    {
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    if (editor != window->editing)
    {
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = editor);
    }
}

static void window_move(const InputHandlerCfg *args)
{
    WindowWindow *window = args->window;
    // The autoscroll reads the pointer's place at each move, and the next frame scrolls by its distance. A move past
    // the rest pixels either way makes the hold a drag, which its button's release ends
    if (window->autoscroll)
    {
        window->autoscroll_pointer_x = args->input->x;
        window->autoscroll_pointer_y = args->input->y;
        if ((EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->input->y - window->autoscroll_y) != 0) ||
            (EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->input->x - window->autoscroll_x) != 0))
        {
            window->autoscroll_dragged = 1;
        }
        return;
    }
    if (window->editor_bar_dragged == 3u)
    {
        EMBED_CALL(window_tabs_bar_drag, GuiWindowCtx, .window = window, .x = args->input->x, .y = args->input->y);
        return;
    }
    if (window->editor_bar_dragged != 0u)
    {
        EMBED_CALL(window_editor_bar_drag, GuiWindowCtx, .window = window, .x = args->input->x, .y = args->input->y);
        return;
    }
    if (window->terminal_gripped)
    {
        EMBED_CALL(window_terminal_drag, GuiWindowCtx, .window = window, .y = args->input->y);
        return;
    }
    if (window->preview_gripped)
    {
        EMBED_CALL(window_preview_drag, GuiWindowCtx, .window = window, .x = args->input->x);
        return;
    }
    // a press that holds a view of the work gives it each move, as the drag of a bone in the skeleton editor
    if (window->work_dragged)
    {
        const unsigned int answer =
            EMBED_CALL(window_work.moved, WorkCfg, .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window),
                       .frame = &window->frame, .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y,
                       .mods = args->input->mods);
        if ((answer == WORK_CURSOR) || (answer == WORK_EDITED))
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = answer == WORK_EDITED);
            window->pending = 1;
        }
        return;
    }
    // a drag that began in a terminal's pane goes on with its choice in it, the pointer clamped to its rows and columns
    if (window->terminal_dragged != 0u)
    {
        GuiWindowHit moved = {CLI_HIT_TERMINAL, 0u, window->terminal_dragged - 1u, 0ULL, 0ULL};
        if (EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .terminal_read = &window->terminal,
                       .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .view = moved.index,
                       .x = args->input->x, .y = args->input->y, .row = &moved.row, .column = &moved.column) &&
            ((moved.row != window->moved.row) || (moved.column != window->moved.column)))
        {
            window->moved = moved;
            const TerminalTabsPressCfg pointed = {TERMINAL_HIT_PANE, moved.index, moved.row, moved.column,
                                                  window->clicks,    0,           0};
            if (terminal_tabs_pointer(&pointed))
            {
                EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
            }
        }
        return;
    }
    // The claim, the strip's marks and the side pane's waits follow the pointer. The side pane's preview that the
    // pointer left goes back
    const unsigned int chrome = EMBED_CALL(
        gui_chrome.move, GuiChromeCfg, .chrome = &window->chrome, .frame = &window->frame, .palette = window->palette,
        .menubar = &window->menubar, .glyphs = &window->glyphs, .menu_open = menus_levels() > 0u, .x = args->input->x,
        .y = args->input->y, .time_ms = clock_milliseconds());
    window->pending = ((chrome & GUI_CHROME_OWED) != 0u) || window->pending;
    if ((chrome & GUI_CHROME_SIDES) != 0u)
    {
        EMBED_CALL(window_sides_positioned, GuiWindowCtx, .window = window);
    }
    // the marks the pointer leaves on the menu bar's titles are the window's own
    window->pending =
        EMBED_CALL(gui_menubar_glyphs_frame_x.move, GuiMenubarGlyphsFrameXCfg, .menubar = &window->menubar,
                   .glyphs = &window->glyphs, .frame = &window->frame, .x = args->input->x, .y = args->input->y) ||
        window->pending;
    const GuiPaneTable *const table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
    const int pane_moved =
        (table != NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = table,
                   .pane = EMBED_CALL(window_pane, GuiWindowCtx, .window = window), .frame = &window->frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
    const int foot_moved =
        (foot != NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = foot,
                   .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window), .frame = &window->frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    const GuiPaneTable *const definitions = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window);
    const int definitions_moved =
        (definitions != NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = definitions, .pane = &window->definitions_pane,
                   .frame = &window->frame, .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    const int right_moved =
        (right != NULL) &&
        EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = right,
                   .pane = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window), .frame = &window->frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    window->pending = pane_moved || foot_moved || definitions_moved || right_moved || window->pending;
    // the slider dragged goes to the part of the text it is over, as a press on the map does
    unsigned long long top = 0ULL;
    if (EMBED_CALL(gui_minimap_position_scale.drag, GuiMinimapPositionScaleCfg, .map = &window->minimap,
                   .y = args->input->y, .top = &top))
    {
        if ((window->editor.frame != NULL) && (top != window->editor.frame->top))
        {
            GuiWindowHit dragged = {CLI_HIT_MAP, 0u, 0u, top, 0ULL};
            EMBED_CALL(window_view_scroll, GuiWindowCtx, .window = window, .hit = &dragged);
        }
        return;
    }
    GuiWindowHit moved = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->input->x, .y = args->input->y,
               .hit = &moved);
    // A gripped column line follows the pointer across the editor's cells. The column before it is as wide as the
    // cells from its offset to the pointer, one at the least
    if (window->column_drag != 0u)
    {
        const ViewFrame *const frame = window->editor.frame;
        if ((moved.hit == CLI_HIT_EDITOR) && (frame != NULL) && (frame->table != 0u) &&
            (window->column_drag <= frame->column_count))
        {
            const unsigned long long from = frame->column_offset[window->column_drag - 1u];
            const unsigned long long width = (moved.column > from) ? moved.column - from : 1ULL;
            // a column's width in cells is far inside what an unsigned int represents
            const ViewInput sized = {
                .type = VIEW_COLUMN, .column = window->column_drag - 1u, .columns = (unsigned int)width};
            EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &sized, .edited = 0);
        }
        return;
    }
    // the tip follows the button the pointer is on, before the hit's own test, as the controls share one hit
    window->pending = EMBED_CALL(window_tip_point, GuiWindowCtx, .window = window, .hit = &moved, .x = args->input->x,
                                 .y = args->input->y) ||
                      window->pending;
    // a pointer that moved on no cell and no row brings nothing new
    if ((moved.hit == window->moved.hit) && (moved.level == window->moved.level) &&
        (moved.index == window->moved.index) && (moved.row == window->moved.row) &&
        (moved.column == window->moved.column))
    {
        return;
    }
    window->moved = moved;
    // where the keys follow the pointer, they go to what it moved onto while no button holds a drag or a menu is open
    if (window->focus_follows && !window->dragging && (menus_levels() == 0u))
    {
        EMBED_CALL(window_focus_follow, GuiWindowCtx, .window = window, .hit = &moved);
    }
    // the bar's tool the pointer is on lights
    const unsigned int top_menu_tool = (moved.hit == CLI_HIT_BAR_TOOL) ? moved.index : TOP_MENU_TOOL_NONE;
    if (top_menu_tool != window->chrome.top_menu_tool_pointed)
    {
        window->chrome.top_menu_tool_pointed = top_menu_tool;
        window->pending = 1;
    }
    // and so does the reader's toolbar's button. Its index is a button among the items, which an int counts
    const int reader_tool = (moved.hit == CLI_HIT_READER_TOOL) ? (int)moved.index : -1;
    if (reader_tool != window->reader_bar_pointed)
    {
        window->reader_bar_pointed = reader_tool;
        window->pending = 1;
    }
    // the menus mark the title or the row the pointer moved onto
    if (moved.hit == CLI_HIT_MENU_TITLE)
    {
        menus_title_move(&(MenusCfg){.at = moved.index});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
    else if (moved.hit == CLI_HIT_MENU_ROW)
    {
        menus_row_move(&(MenusCfg){.level = moved.level, .at = moved.index});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
    // a drag in the editor chooses in it; else the panels follow the pointer
    if (window->dragging)
    {
        const ViewInput pointed = {.type = VIEW_POINTER,
                                   .pointer = VIEW_POINTER_MOVED,
                                   .row = moved.row,
                                   .column = moved.column,
                                   .clicks = window->clicks,
                                   .gutter = moved.hit == CLI_HIT_GUTTER};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &pointed, .edited = 0);
        return;
    }
    const ServersPanelsPointerCfg pointer = {moved.hit == CLI_HIT_EDITOR, moved.row, moved.column,
                                             moved.hit == CLI_HIT_HOVER_BOX};
    servers_panels_pointer(&pointer);
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
}

static void window_leave(const InputHandlerCfg *args)
{
    WindowWindow *window = args->window;
    // the window's own pointer, while a test moves it, does not leave with the system's cursor
    if (window->pointer_own)
    {
        return;
    }
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window = window);
    EMBED_CALL(gui_chrome.leave, GuiChromeCfg, .chrome = &window->chrome, .frame_read = &window->frame,
               .time_ms = clock_milliseconds());
    window->pending = 1;
}

static void window_release(const InputHandlerCfg *args)
{
    WindowWindow *window = args->window;
    // The middle button let go ends the autoscroll where the pointer dragged while it ran, in the window or out of it.
    // It leaves a click's scroll to run, and it ends no drag of the left button's
    if (args->input->button == BUTTON_MIDDLE)
    {
        if (window->autoscroll && window->autoscroll_dragged)
        {
            window->autoscroll = 0;
        }
        return;
    }
    // The right button let go ends the hold of a view of the work that its press began. It ends no other press
    if (args->input->button == BUTTON_RIGHT)
    {
        if (window->work_right)
        {
            window->work_dragged = 0;
            window->work_right = 0;
            EMBED_CALL(window_work.released, WorkCfg,
                       .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window), .frame = &window->frame,
                       .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
            window->pending = 1;
        }
        return;
    }
    if (window->editor_bar_dragged != 0u)
    {
        window->editor_bar_dragged = 0u;
        window->pending = 1;
    }
    // a bead let go springs back where a press flattened it, on the side_menu, on the bar or on the tabs
    EMBED_CALL(gui_chrome.release, GuiChromeCfg, .chrome = &window->chrome, .frame_read = &window->frame,
               .buttons_more = &window->tab_buttons, .time_ms = clock_milliseconds());
    window->terminal_gripped = 0;
    if (window->work_dragged && !window->work_right)
    {
        window->work_dragged = 0;
        EMBED_CALL(window_work.released, WorkCfg, .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window),
                   .frame = &window->frame, .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    }
    // the window saves the share that the drag of the preview's edge left once, at the release
    if (window->preview_gripped)
    {
        window->preview_gripped = 0;
        EMBED_CALL(cli_preview.share_set, CliPreviewCfg, .share = (unsigned int)window->frame.preview_share, .save = 1);
    }
    if (window->terminal_dragged != 0u)
    {
        GuiWindowHit released = {CLI_HIT_TERMINAL, 0u, window->terminal_dragged - 1u, 0ULL, 0ULL};
        (void)EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .terminal_read = &window->terminal,
                         .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .view = released.index,
                         .x = args->input->x, .y = args->input->y, .row = &released.row, .column = &released.column);
        window->terminal_dragged = 0u;
        const TerminalTabsPressCfg pointed = {
            TERMINAL_HIT_PANE, released.index, released.row, released.column, window->clicks, 0, 1};
        if (terminal_tabs_pointer(&pointed))
        {
            EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        }
    }
    if (window->minimap.dragging)
    {
        window->minimap.dragging = 0;
        window->pending = 1;
    }
    if (window->column_drag != 0u)
    {
        window->column_drag = 0u;
        window->pending = 1;
    }
    if (window->dragging)
    {
        window->dragging = 0;
        GuiWindowHit released = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
        EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->input->x, .y = args->input->y,
                   .hit = &released);
        const ViewInput pointed = {.type = VIEW_POINTER,
                                   .pointer = VIEW_POINTER_UP,
                                   .row = released.row,
                                   .column = released.column,
                                   .clicks = window->clicks,
                                   .gutter = released.hit == CLI_HIT_GUTTER};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &pointed, .edited = 0);
    }
}

// The keys that the input of the fonts takes while it composes, by name in the order of their bytes. Then the kind
// of each (font_input.h)
#define WINDOW_INPUT_KEYS 9u
static const char *const s_input_key_names[WINDOW_INPUT_KEYS] = {"Backspace", "Down",   "Enter", "Escape", "Left",
                                                                 "PageDown",  "PageUp", "Right", "Up"};
static const unsigned int s_input_key_kinds[WINDOW_INPUT_KEYS] = {
    FONT_INPUT_BACK,      FONT_INPUT_DOWN,    FONT_INPUT_ENTER, FONT_INPUT_ESCAPE, FONT_INPUT_LEFT,
    FONT_INPUT_PAGE_DOWN, FONT_INPUT_PAGE_UP, FONT_INPUT_RIGHT, FONT_INPUT_UP};

// The key `name` given to the input of the fonts that is on, by a binary search of the names. 1 where the input takes
// it, and the window draws again
EMBED_INLINE int window_input_keyed(const GuiWindowCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = WINDOW_INPUT_KEYS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = s_input_key_names[middle],
                                     .other_pointer = args->name);
        if (order == 0)
        {
            const unsigned int answer =
                EMBED_CALL(plugins_font.input_key, PluginsFontCfg, .kind = s_input_key_kinds[middle]);
            args->window->pending = args->window->pending || (answer != 0u);
            return (answer & FONT_INPUT_TAKEN) != 0u;
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return 0;
}

// The text `name`, `row` bytes, given to the input of the fonts that is on. A space and a printable byte of ASCII go to
// it, one key at a time. 1 where the input takes it, and the window draws again
EMBED_INLINE int window_input_typed(const GuiWindowCtx *args)
{
    const char byte = args->name[0];
    if ((args->row != 1ULL) || (byte < ' ') || (byte > '~'))
    {
        return 0;
    }
    const unsigned int answer = EMBED_CALL(plugins_font.input_key, PluginsFontCfg,
                                           .kind = (byte == ' ') ? FONT_INPUT_SPACE : FONT_INPUT_TYPED, .byte = byte);
    args->window->pending = args->window->pending || (answer != 0u);
    return (answer & FONT_INPUT_TAKEN) != 0u;
}

static void window_key(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    // a key that comes clears the text of the last key, and this key can end a chord
    window->chord_ended = 0;
    // While a chord's first stroke waits, the system repeats only that stroke as the reader holds it. The chord waits
    // on
    if (args->input->repeat && (window->chord[0] != '\0'))
    {
        return;
    }
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window = window);
    notices_key(&(NoticesCfg){.name = args->input->name, .editing = window->editing});
    // the input of the fonts takes its keys while it composes, before any part of the window
    if (!window->chrome.wordmark.exists &&
        EMBED_CALL(window_input_keyed, GuiWindowCtx, .window = window, .name = args->input->name))
    {
        return;
    }
    EMBED_CALL(window_key_take, GuiWindowCtx, .window = window, .name = args->input->name,
               .on = window->chrome.wordmark.exists);
}

// The keys gone to another window: the menus open close, and the caret stands still until the keys come back.
static void window_blur(const InputHandlerCfg *args)
{
    args->window->blurred = 1;
    // a chord's first stroke waits no longer
    args->window->chord[0] = '\0';
    args->window->pending = 1;
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_menus_close, GuiWindowCtx, .window = args->window);
    // the changed tabs saved as the window loses the focus while auto save is on
    if (args->window->autosave)
    {
        args->window->edited_ms = 0ULL;
        EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = args->window);
    }
}

// The focus come to the main window or to Preferences' window: the signal moves to the edge of the one that holds it.
// On the main window, the caret's blink begins again after the input rest.
static void window_focus(const InputHandlerCfg *args)
{
    // the reader can change menus.json while the window is in the back
    EMBED_CALL(window_reader_menus_read, GuiWindowCtx, .window = args->window);
    args->window->blurred = 0;
    args->window->caret_blink_start_ms = clock_milliseconds() + GUI_CARET_INPUT_REST_MS;
    args->window->preferences_view.preferences.focused = 0;
    args->window->pending = 1;
    args->window->preferences_view.pending = 1;
}

// The menu of the tab at `at` built as the menus' own rows, as tabs.js gives it. The rows are Close, Close others,
// Close All, a line and Copy path, and one tab alone has no Close others. Returns 1, or 0 where no view is at `at`
EMBED_INLINE int window_tab_menu(const GuiWindowCtx *args)
{
    // the rows run with the view's key, copied into the window thread's own buffer, which is while the menu does
    static char s_menu_key[NAME_MAX_LEN];
    const char *const key = s_menu_key;
    if (!editor_view_key(&(ViewAtCfg){.at = args->at, .key_out = s_menu_key}))
    {
        return 0;
    }
    // the rows the list's Tab popup gives, each run with the view's key
    menus_own_begin();
    return menus_popup(&(MenusCfg){.word = "tab", .item_args = key});
}

// The side_menu's menu built as the menus' own rows from the catalog's items. On the tool `at`, these are Dock a Tool
// Window, An Icon on the Strip and Open a Pane, each run with the tool's name. Off the tools, An Icon on the Strip asks
// for a tool's name, and so brings back an icon that the strip hides
EMBED_INLINE int window_strip_menu(const GuiWindowCtx *args)
{
    static const char *const s_items[] = {"tool-dock", "strip-icon", "pane-open"};
    menus_own_begin();
    if (args->at >= g_tools_count)
    {
        return menus_own_named(&(MenusCfg){.command = "strip-icon", .item_args = ""});
    }
    for (unsigned int each = 0u; each < sizeof(s_items) / sizeof(s_items[0]); each += 1u)
    {
        (void)menus_own_named(&(MenusCfg){.command = s_items[each], .item_args = g_tools[args->at].name});
    }
    return 1;
}

// The editor's menu built as the menus' own rows from the catalog's items. First Go to Definition, Peek Definition,
// Find All References, Rename Symbol, Select All Occurrences, Quick Fix and Format Document. Then a line, and Cut, Copy
// and Paste. Then a line, and Select All, Find, Replace and Go to Line/Column. Then a line, and Save and the Command
// Palette. Returns 1, or 0 where no view is on display
static int window_editor_menu(const GuiWindowCtx *args)
{
    static const char *const s_items[] = {"definition",
                                          "peek-definition",
                                          "find-all-references",
                                          "rename",
                                          "all-occurrences",
                                          "quick-fix",
                                          "format",
                                          "-",
                                          "cut",
                                          "copy",
                                          "paste",
                                          "-",
                                          "select-all",
                                          "find",
                                          "replace",
                                          "line",
                                          "-",
                                          "save",
                                          "palette"};
    if (args->window_read->editor.frame == NULL)
    {
        return 0;
    }
    menus_own_begin();
    for (unsigned int at = 0u; at < sizeof(s_items) / sizeof(s_items[0]); at += 1u)
    {
        if (s_items[at][0] == '-')
        {
            menus_own_line();
        }
        else
        {
            (void)menus_own_named(&(MenusCfg){.command = s_items[at], .item_args = ""});
        }
    }
    return 1;
}

// The system's gesture for a menu. The open menus close first, and the menu of what is at the pointer opens there. No
// menu opens on an open menu. The terminal's panel gives its own for every place on it. Then a tab's, the side_menu's,
// the editor's, and the displayed pane's table's for a row of it or for the pane off its rows
static void window_menu(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    const int x = args->input->x;
    const int y = args->input->y;
    // the menu of a right press that a view of the work took goes nowhere
    if (window->work_menu_skipped && (args->input->button == BUTTON_RIGHT))
    {
        window->work_menu_skipped = 0;
        return;
    }
    GuiWindowHit asked = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = x, .y = y, .hit = &asked);
    if (asked.hit == CLI_HIT_MENU_ROW)
    {
        return;
    }
    EMBED_CALL(window_menus_close, GuiWindowCtx, .window = window);
    int built = 0;
    if ((asked.hit >= CLI_HIT_TERMINAL) && (asked.hit <= CLI_HIT_TERMINAL_PANEL))
    {
        menus_own_open(&(MenusCfg){
            .rows = terminal_tabs_menu(), .count = TERMINAL_MENU_ROWS, .place = MENU_PLACE_POINT, .x = x, .y = y});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    if ((asked.hit == CLI_HIT_TAB) || (asked.hit == CLI_HIT_TAB_CLOSE))
    {
        built = EMBED_CALL(window_tab_menu, GuiWindowCtx, .at = asked.index);
    }
    else if (asked.hit == CLI_HIT_TAB_GROUP)
    {
        built = EMBED_CALL(window_group_menu, GuiWindowCtx, .at = asked.index);
    }
    else if (asked.hit == CLI_HIT_TOOL)
    {
        built = EMBED_CALL(window_strip_menu, GuiWindowCtx, .at = asked.index);
    }
    else if ((asked.hit == CLI_HIT_NONE) &&
             EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.side_menu, .x = x, .y = y))
    {
        built = EMBED_CALL(window_strip_menu, GuiWindowCtx, .at = g_tools_count);
    }
    else if ((asked.hit == CLI_HIT_EDITOR) || (asked.hit == CLI_HIT_GUTTER))
    {
        built = EMBED_CALL(window_editor_menu, GuiWindowCtx, .window_read = window);
    }
    else if (asked.hit == CLI_HIT_WORK)
    {
        built = EMBED_CALL(window_work.menu, WorkCfg,
                           .work_read = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window),
                           .frame = &window->frame, .glyphs = &window->glyphs, .index = asked.index, .x = x, .y = y);
    }
    else if ((asked.hit == CLI_HIT_PANE_ROW) || (asked.hit == CLI_HIT_PANE_ACTION) ||
             ((asked.hit == CLI_HIT_NONE) &&
              EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.side, .x = x, .y = y)))
    {
        built = EMBED_CALL(
            gui_pane.menu, GuiPaneCfg, .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
            .row = (asked.hit == CLI_HIT_PANE_ROW) ? asked.index : GUI_PANE_OFF_ROWS, .root = command_line_root());
    }
    else if ((asked.hit == CLI_HIT_RIGHT_ROW) || (asked.hit == CLI_HIT_RIGHT_ACTION) ||
             ((asked.hit == CLI_HIT_NONE) &&
              (EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window) != NULL) &&
              EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.right, .x = x, .y = y)))
    {
        built = EMBED_CALL(
            gui_pane.menu, GuiPaneCfg, .table = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window),
            .row = (asked.hit == CLI_HIT_RIGHT_ROW) ? asked.index : GUI_PANE_OFF_ROWS, .root = command_line_root());
    }
    else if ((asked.hit == CLI_HIT_FOOT_ROW) || (asked.hit == CLI_HIT_FOOT_ACTION) ||
             ((asked.hit == CLI_HIT_NONE) &&
              (EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window) != NULL) &&
              EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.terminal, .x = x, .y = y)))
    {
        built = EMBED_CALL(
            gui_pane.menu, GuiPaneCfg, .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
            .row = (asked.hit == CLI_HIT_FOOT_ROW) ? asked.index : GUI_PANE_OFF_ROWS, .root = command_line_root());
    }
    if (built)
    {
        menus_own_open(
            &(MenusCfg){.rows = NULL, .count = menus_own_count(), .place = MENU_PLACE_POINT, .x = x, .y = y});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
}

void window_text(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    notices_input();
    // while the name's pane is no view takes the text. The text of the key that ended a chord goes nowhere
    if (window->chrome.wordmark.exists || window->chord_ended)
    {
        window->chord_ended = 0;
        return;
    }
    // The quick open and the rename box take all text while one is open. The box of the far tree and the box of a
    // command's words do too
    if (EMBED_CALL(gui_quick.text, GuiQuickCfg, .text = args->input->text, .length = args->input->size,
                   .now_ms = clock_milliseconds()) ||
        EMBED_CALL(gui_rename.text, GuiRenameCfg, .rename = &window->rename, .text = args->input->text,
                   .length = args->input->size) ||
        EMBED_CALL(gui_rename.text, GuiRenameCfg, .rename = &window->remote, .text = args->input->text,
                   .length = args->input->size) ||
        EMBED_CALL(gui_rename.text, GuiRenameCfg, .rename = &window->words, .text = args->input->text,
                   .length = args->input->size))
    {
        window->pending = 1;
        return;
    }
    if (terminal_tabs_text(&(TerminalTabsCfg){.bytes = args->input->text, .length = args->input->size}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    // The view over the editor takes the text while it is there. A view that moved the cursor of the tab's view, or
    // changed its text, has the view taken anew
    const int answer = EMBED_CALL(
        window_work.text, WorkCfg, .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window),
        .frame = &window->frame, .glyphs = &window->glyphs, .text = args->input->text, .length = args->input->size);
    if ((answer == (int)WORK_CURSOR) || (answer == (int)WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = answer == (int)WORK_EDITED);
    }
    if (answer != 0)
    {
        window->pending = 1;
        return;
    }
    // the displayed pane's field, the side's, the foot's, the right's or the Definitions pane's, takes the text while
    // it has the keys
    if (EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_pane, GuiWindowCtx, .window = window), .text = args->input->text,
                   .length = args->input->size, .root = command_line_root()) ||
        EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window), .text = args->input->text,
                   .length = args->input->size, .root = command_line_root()) ||
        EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window), .text = args->input->text,
                   .length = args->input->size, .root = command_line_root()) ||
        EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                   .pane = &window->definitions_pane, .text = args->input->text, .length = args->input->size,
                   .root = command_line_root()))
    {
        window->pending = 1;
        return;
    }
    // the input of the fonts that is on takes the text that goes to the view
    if (EMBED_CALL(window_input_typed, GuiWindowCtx, .window = window, .name = args->input->text,
                   .row = args->input->size))
    {
        return;
    }
    const ViewInput typed = {.type = VIEW_TEXT, .text = args->input->text, .length = args->input->size};
    EMBED_CALL(window_macro_recorded, GuiWindowCtx, .window = window, .key = "text", .name = args->input->text,
               .row = args->input->size);
    EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
    servers_panels_text(&(ServersPanelsCfg){.text = args->input->text, .length = args->input->size});
    EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &typed, .edited = 1);
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
}

// The mouse's own motion while the window reads raw input, added up for the door's read. The window's parts take no
// relative motion, and a game's surface reads it
static void window_relative(const InputHandlerCfg *args)
{
    args->window->relative_x += args->input->x;
    args->window->relative_y += args->input->y;
}

// what answers each table of input, in the main window and in Preferences' window
static const InputHandlers s_window_handlers = {{[INPUT_RELATIVE] = window_relative,
                                                 [INPUT_MOVED] = window_move,
                                                 [INPUT_DOWN] = window_press,
                                                 [INPUT_UP] = window_release,
                                                 [INPUT_LEFT] = window_leave,
                                                 [INPUT_WHEEL] = window_wheel,
                                                 [INPUT_KEY] = window_key,
                                                 [INPUT_TEXT] = window_text,
                                                 [INPUT_MENU] = window_menu,
                                                 [INPUT_BLUR] = window_blur,
                                                 [INPUT_FOCUS] = window_focus}};
static void window_input_called(const GuiWindowInputTypeCfg *args)
{
    WindowWindow *window = args->window;
    const Input *input = args->input;
    window->input_ms = clock_milliseconds();
    EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &s_window_handlers, .window = window, .input = input);
    notices_commanded();
    // The pointer the input names follows each input with a place, in the shape the window is in after the input. A
    // leave takes it off the window, but the window's own pointer stays while a test drives it
    const int placed = (input->type == INPUT_MOVED) || (input->type == INPUT_DOWN) || (input->type == INPUT_UP) ||
                       (input->type == INPUT_WHEEL);
    if (input->hand != 0u)
    {
        if (placed || (input->type == INPUT_LEFT))
        {
            EMBED_CALL(window_hand_track, GuiWindowCtx, .window = window, .hand = input->hand, .x = input->x,
                       .y = input->y, .on = placed);
        }
    }
    else if (placed)
    {
        EMBED_CALL(window_pointer_track, GuiWindowCtx, .window = window, .x = input->x, .y = input->y, .on = 1);
    }
    else if ((input->type == INPUT_LEFT) && !window->pointer_own)
    {
        EMBED_CALL(window_pointer_track, GuiWindowCtx, .window = window, .on = 0);
    }
}

void gui_window_input(const GuiWindowInputTypeCfg *args)
{
    window_frames_taken();
    window_input_called(args);
    window_frames_given();
}

static void window_preferences_input_called(const GuiWindowInputTypeCfg *args)
{
    // the main window draws its border again as the focus goes to Preferences
    args->window->pending = (args->input->type == INPUT_FOCUS) || args->window->pending;
    EMBED_CALL(gui_preferences_view.input, GuiPreferencesViewCfg, .view = &args->window->preferences_view,
               .input = args->input);
}

void gui_window_preferences_input(const GuiWindowInputTypeCfg *args)
{
    window_frames_taken();
    window_preferences_input_called(args);
    window_frames_given();
}

// A tab's file as a notebook. The tab stays a view of the file's text, and the notebook's model
// opens under the same key. The notebook view shows over the editor while the tab with a model shows. A save puts the
// model's text into the view first, and the view writes the file as it writes any file. Open As Text puts the model's
// text into the view and closes the model

// what the model's open reads from the text of the tab's view
typedef struct
{
    const char *key;
    const char *path;
    VerbaLinea *err_msg;
    int opened;
} WindowNotebookOpen;

// the text of the view, opened as the model under the view's key
static void window_notebook_text_opened(const EachTextLengthCfg *args)
{
    WindowNotebookOpen *const open = args->context;
    open->opened = EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = open->key,
                              .path = open->path, .text = args->text, .size = args->length, .err_msg = open->err_msg);
}

// The model's text written over the whole text of the view under the key `context`, as one step that undo takes back.
// The replacement runs from the first line to the last line's end
static void window_notebook_text_put(const EachTextLengthCfg *args)
{
    const char *const key = args->context;
    DocumentMarks marks;
    if (!document_marks(key, &marks))
    {
        return;
    }
    const unsigned long long last = (marks.lines > 0ULL) ? marks.lines - 1ULL : 0ULL;
    unsigned long long units = 0ULL;
    (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = key, .line = last, .count = &units,
                     .dst = NULL, .capacity = 0ULL, .from = 0ULL);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                     .input = &(ViewInput){.type = VIEW_REPLACE,
                                           .text = args->text,
                                           .length = args->length,
                                           .from = (Position){0ULL, 0ULL},
                                           .to = (Position){last, units}},
                     .err_msg = &err_msg);
}

// The text of the model under `key` put into its view where the model has changes the view does not hold. 1, or 0
// with a notice where the model's text could not go
static int window_notebook_put(const GuiWindowCtx *args)
{
    if (!EMBED_CALL(cli_notebook_cells_save.dirty, CliNotebookCellsSaveCfg, .key = args->key))
    {
        return 1;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // the view's key outlives the call, as the callback reads it as its context
    if (!EMBED_CALL(cli_notebook_cells_save.save, CliNotebookCellsSaveCfg, .key = args->key, .err_msg = &err_msg,
                    .each = window_notebook_text_put, .context = (void *)(embed_word)args->key))
    {
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : args->key, .failed = 1});
        return 0;
    }
    return 1;
}

// whether the tab under `key` has changes not saved: in its text, or in the notebook open under its key
static int window_tab_changed(const GuiWindowCtx *args)
{
    return EMBED_CALL(view_table.modified, ViewCfg, .key = args->key) ||
           EMBED_CALL(cli_notebook_cells_save.dirty, CliNotebookCellsSaveCfg, .key = args->key);
}

// The model under `key` closed with its view, as its tab closes. The model's changes go with it, as a tab's text
// changes go with the tab
static void window_notebook_closed(const GuiWindowCtx *args)
{
    if (!EMBED_CALL(cli_notebook_cells_open.is_open, CliNotebookCellsOpenCfg, .key = args->key))
    {
        return;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = gui_notebook_shown(), .other = args->key, .cap = NAME_MAX_LEN}) &&
        (args->window->work.open == &gui_notebook_table))
    {
        EMBED_CALL(window_work.close, WorkCfg, .work = &args->window->work, .frame = &args->window->frame);
    }
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = args->key);
}

// The step of the models, and the view that follows the tab on display. The notebook view opens over the tab whose
// key has a model, where no other view is over the editor. It closes where the tab on display has no model
static void window_notebook_follow(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = NULL))
    {
        window->pending = 1;
    }
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const int modeled =
        (key != NULL) && EMBED_CALL(cli_notebook_cells_open.is_open, CliNotebookCellsOpenCfg, .key = key);
    const int shown = args->window->work.open == &gui_notebook_table;
    const int same = shown && modeled &&
                     cellul.eq(&(CatenaFinitaCfg){.src = gui_notebook_shown(), .other = key, .cap = NAME_MAX_LEN});
    if (modeled && !same && ((args->window->work.open == NULL) || shown))
    {
        gui_notebook_show(key);
        EMBED_CALL(window_work.open, WorkCfg, .work = &args->window->work, .table = &gui_notebook_table,
                   .frame = &window->frame);
        window->pending = 1;
    }
    else if (!modeled && shown)
    {
        EMBED_CALL(window_work.close, WorkCfg, .work = &args->window->work, .frame = &window->frame);
        window->pending = 1;
    }
}

// The tab under `key`, the file at `value` from the tree's top, opened as a notebook from its view's text: 1. A text
// that reads as no notebook stays as text, with why in a notice: 0
EMBED_INLINE int window_notebook_opened(const GuiWindowCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    WindowNotebookOpen open = {args->key, args->value, &err_msg, 0};
    const int read = EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key,
                                .each = window_notebook_text_opened, .context = &open);
    if (!read || !open.opened)
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-open-file"),
            .failed = 1});
        return 0;
    }
    return 1;
}

// Open As with `words`, `count` of them: the tab's key, then `text`, `notebook`, `skeleton` or `game`. Without it the
// tab opens as a notebook, or as text where it is one. A key that no tab has is a file's path from the tree's top. Its
// view's key is the key, and the file opens in a tab first. 1 where the tab opened as asked, 2 where the command
// refused with a notice
EMBED_INLINE int window_notebook_open_as(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    VerbaLinea line = {key, sizeof(key), 0ULL};
    const unsigned int named = EMBED_CALL(window_tab_at, GuiWindowCtx, .name = args->words[0]);
    if (named >= editor_view_count())
    {
        mmgr_line_put(&line, VIEW_KEY_HEAD);
    }
    mmgr_line_put(&line, args->words[0]);
    (void)mmgr_line_finish(&line);
    // a file that no tab has opens in a tab of its own first
    if ((named >= editor_view_count()) && (EMBED_CALL(window_tab_at, GuiWindowCtx, .name = key) >= editor_view_count()))
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = args->words[0], .place = NULL);
    }
    const unsigned int at = EMBED_CALL(window_tab_at, GuiWindowCtx, .name = key);
    if ((at >= editor_view_count()) || !view_path_at(&(ViewAtCfg){.at = at, .path_out = path}))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window-notice.cannot-open-file"), .failed = 1});
        return 2;
    }
    const int modeled = EMBED_CALL(cli_notebook_cells_open.is_open, CliNotebookCellsOpenCfg, .key = key);
    const int notebook =
        (args->count > 1u) ? EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "notebook") : !modeled;
    const int skeleton =
        (args->count > 1u) && (EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "skeleton") ||
                               EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "game"));
    if ((args->count > 1u) && !notebook && !skeleton &&
        !EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "text"))
    {
        // a word that is none of them: the box of the words opens for a person, else a notice names the words it takes
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = args->name) ? 1 : 2;
    }
    // the tab is a notebook or text, one of the two at a time, and a skeleton or a game also opens in r2d
    int done = 1;
    if (notebook && !modeled)
    {
        done = EMBED_CALL(window_notebook_opened, GuiWindowCtx, .key = key, .value = path);
    }
    else if (!notebook && modeled)
    {
        done = EMBED_CALL(window_notebook_put, GuiWindowCtx, .key = key);
        if (done)
        {
            EMBED_CALL(window_notebook_closed, GuiWindowCtx, .window = window, .key = key);
            EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
        }
    }
    // a skeleton or a game opens in r2d, a program of its own, and the tab stays a view of its text
    done = done && (!skeleton || EMBED_CALL(window_r2d_started, GuiWindowCtx, .window = window, .name = path));
    if ((int)at != editor_view_displayed())
    {
        EMBED_CALL(window_tab_show, GuiWindowCtx, .window = window, .at = at);
    }
    EMBED_CALL(window_notebook_follow, GuiWindowCtx, .window = window);
    return done ? 1 : 2;
}

// whether `name` is a notebook's command: Open As, or a row of a cell's menu or of the kernels' menu
static int window_notebook_is(const GuiWindowCtx *args)
{
    return EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "tab-open-as") ||
           EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "notebook-kernel") ||
           EMBED_CALL(cli_notebook_edit_menu.named, CliNotebookEditMenuCfg, .menu_word = args->name);
}

// The notebook's command `name` with its `words`, `count` of them. Open As opens a tab as text or as a notebook. A row
// of a cell's menu runs with the notebook's key, and a row of the kernels' menu with the kernel's name. 1 where it ran,
// 2 where it refused with a notice
static int window_notebook_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    window->pending = 1;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-open-as"))
    {
        return (args->count == 0u)
                   ? (EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name) ? 1 : 2)
                   : EMBED_CALL(window_notebook_open_as, GuiWindowCtx, .window = window, .name = name,
                                .words = args->words, .count = args->count);
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "notebook-kernel"))
    {
        if ((args->count != 0u) && EMBED_CALL(cli_notebook_kernel_pick.pick, CliNotebookKernelPickCfg,
                                              .key = gui_notebook_shown(), .name = args->words[0], .err_msg = &err_msg))
        {
            return 1;
        }
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : name, .failed = 1});
        return 2;
    }
    const char *const key = (args->count != 0u) ? args->words[0] : gui_notebook_shown();
    return EMBED_CALL(cli_notebook_edit_menu.command, CliNotebookEditMenuCfg, .key = key, .cell = CLI_NOTEBOOK_NONE,
                      .output = CLI_NOTEBOOK_NONE, .menu_word = name)
               ? 1
               : 2;
}

// The window's own pointer, which a command drives, and the shape of the pointer. It also finds
// what the pixel under the pointer is on.

EMBED_INLINE unsigned int window_pointer_shape(const GuiWindowCtx *args);

// The input `input` put last on the queue of the inputs the window's own pointer drives. The view's thread takes them
// as the system's own after the step. Returns 1, or 0 where the queue is full
EMBED_INLINE int window_driven_put(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (window->driven_count >= WINDOW_DRIVEN)
    {
        return 0;
    }
    window->driven[window->driven_count] = *args->input;
    window->driven[window->driven_count].hand = args->hand;
    window->driven_count += 1u;
    return 1;
}

// the number the word `name` writes, a pixel or a count
static int window_word_number(const GuiWindowCtx *args)
{
    unsigned long long end = 0ULL;
    // a pixel of the client and a count of notches are far inside what an int represents
    return (int)EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = args->name, .at = 0ULL, .size = POOL_BYTES,
                           .end = &end);
}

// the button the word `name` names: the middle, the right, or the left for any other word and for none
EMBED_INLINE unsigned int window_word_button(const GuiWindowCtx *args)
{
    if (args->name == NULL)
    {
        return BUTTON_LEFT;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "middle"))
    {
        return BUTTON_MIDDLE;
    }
    return EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "right") ? BUTTON_RIGHT : BUTTON_LEFT;
}

// The hand named `name`, counted from 1, 0 where there is none. A hand in use under that name answers. Else the first
// hand not in use answers, taken for the name where `make` is 1 and the name fits
EMBED_INLINE unsigned int window_hand_named(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    unsigned int free_hand = 0u;
    for (unsigned int at = 0u; at < WINDOW_HANDS; at += 1u)
    {
        const GuiHand *const hand = &window->hands[at];
        if (hand->used && EMBED_CALL(window_is, GuiWindowCtx, .name = hand->name, .key = args->name))
        {
            return at + 1u;
        }
        if (!hand->used && (free_hand == 0u))
        {
            free_hand = at + 1u;
        }
    }
    if (!args->make || (free_hand == 0u))
    {
        return 0u;
    }
    GuiHand *const hand = &window->hands[free_hand - 1u];
    VerbaLinea name = {hand->name, sizeof(hand->name), 0ULL};
    mmgr_line_put(&name, args->name);
    if (mmgr_line_finish(&name) == 0ULL)
    {
        return 0u;
    }
    hand->used = 1;
    hand->shown = 0;
    hand->x = 0;
    hand->y = 0;
    hand->shape = POINTER_ARROW;
    return free_hand;
}

// The hand `hand`, counted from 1, put at x, y in the shape the window is in there where `on`, or taken off the window.
// The view's thread moves its surface, and the frame draws nothing for it
static void window_hand_track(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if ((args->hand == 0u) || (args->hand > WINDOW_HANDS))
    {
        return;
    }
    GuiHand *const hand = &window->hands[args->hand - 1u];
    if (!hand->used)
    {
        return;
    }
    if (args->on)
    {
        hand->x = args->x;
        hand->y = args->y;
        hand->shape = EMBED_CALL(window_pointer_shape, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y);
    }
    hand->shown = args->on;
    window->pending = 1;
}

// Find the row of `table_read` in the pane `at` whose text is `name`. Put its rectangle into `rect_out` and return 1.
// If the row is out of view, scroll the pane to it first. Return 0 if no row has that text.
EMBED_INLINE int window_pane_row_named(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const GuiPaneTable *const table = args->table_read;
    GuiPane *const pane = &window->panes[args->at];
    const GuiPaneCfg shape = {.table = table,
                              .pane_read = pane,
                              .frame = &window->frame,
                              .glyphs = &window->glyphs,
                              .root = command_line_root()};
    const unsigned int count = (table->rows != NULL) ? table->rows(&shape) : 0u;
    const unsigned long long wanted = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = PATH_MAX_LEN});
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        unsigned long long length = 0ULL;
        GuiPaneCfg each = shape;
        each.row = row;
        each.length_out = &length;
        const char *const text = gui_pane.row_text(&each);
        if ((text == NULL) || (length != wanted) ||
            (memor.cmp(&(MemoriaCfg){.src = text, .other = args->name, .bytes = length}) != 0))
        {
            continue;
        }
        const Rect region = gui_pane.region(&shape);
        const int top = gui_pane.rows_top(&shape);
        Rect rect = gui_pane.row_rect(&each);
        if ((rect.y < top) || (rect.y + rect.height > region.y + region.height))
        {
            pane->scroll = row;
            rect = gui_pane.row_rect(&each);
            window->pending = 1;
        }
        *args->rect_out = rect;
        return 1;
    }
    return 0;
}

// Find the control of the type `key` with the name `name`, as the pointer command's `to` names one. Put its
// rectangle into `rect_out` and return 1. Return 0 if the window has no such control.
//
// The types are a strip tool, a bar tool, a menu, an item, a tab, a window control, the grip, a row and an action. A
// tool and a tab go by name, and a menu by its title. An item goes by the command it runs, to the next control on the
// way to it. That is its menu's title, the row whose items hold it, or its own row.
//
// A window control is minimize, maximize or close. The grip is the foot panel's top line. A row of the side pane or the
// foot pane goes by its text, and a pane head's action by its label.
EMBED_INLINE int window_control_rect(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->frame;
    const char *const type = args->key;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "tool"))
    {
        const unsigned int at = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = name);
        if (at == g_tools_count)
        {
            return 0;
        }
        *args->rect_out = EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &window->chrome.side_menu,
                                     .frame = frame, .at = at);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "bar"))
    {
        for (unsigned int which = 0u; which < g_top_menu_tools_count; which += 1u)
        {
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = g_top_menu_tools[which].name))
            {
                *args->rect_out = EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = frame, .which = which);
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "item"))
    {
        return EMBED_CALL(gui_menubar_item.item_rect, GuiMenubarItemCfg, .menubar = &window->menubar,
                          .scale = frame->scale, .command = name, .rect_out = args->rect_out);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "menu"))
    {
        for (unsigned int at = 0u; at < window->menubar.titles; at += 1u)
        {
            const char *const title = menu_title_text(
                &(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = window->menubar.title[at].menu})});
            if ((title != NULL) && EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = title))
            {
                *args->rect_out = window->menubar.title[at].rect;
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "tab"))
    {
        for (unsigned int at = 0u; at < editor_view_count(); at += 1u)
        {
            unsigned long long length = 0ULL;
            const char *const tab = EMBED_CALL(gui_tabs.tab_name, GuiTabsCfg, .at = at, .length = &length);
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = tab))
            {
                *args->rect_out = EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &window->glyphs,
                                             .frame = frame, .at = at);
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "control"))
    {
        static const char *const s_controls[CONTROL_NONE] = {
            [CONTROL_MINIMIZE] = "minimize", [CONTROL_MAXIMIZE] = "maximize", [CONTROL_CLOSE] = "close"};
        for (unsigned int which = 0u; which < CONTROL_NONE; which += 1u)
        {
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = s_controls[which]))
            {
                *args->rect_out = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = which);
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "grip"))
    {
        if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->terminal))
        {
            return 0;
        }
        *args->rect_out = (Rect){frame->terminal.x, frame->terminal.y, frame->terminal.width, 1};
        return 1;
    }
    const int row = EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "row");
    if (!row && !EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "action"))
    {
        return 0;
    }
    // Try the side pane first, then the foot pane, then the pane of the side at the right.
    const GuiPaneTable *const tables[3] = {EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                                           EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
                                           EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window)};
    const int indexes[3] = {window->chrome.side_menu.displayed, window->chrome.side_menu.foot,
                            window->chrome.side_menu.right};
    for (unsigned int part = 0u; part < 3u; part += 1u)
    {
        const GuiPaneTable *const table = tables[part];
        const int index = indexes[part];
        if ((table == NULL) || (index < 0))
        {
            continue;
        }
        // The tool shown is one of the tools.
        const unsigned int at = (unsigned int)index;
        if (row)
        {
            if (EMBED_CALL(window_pane_row_named, GuiWindowCtx, .window = window, .table_read = table, .at = at,
                           .name = name, .rect_out = args->rect_out))
            {
                return 1;
            }
            continue;
        }
        const unsigned int which = EMBED_CALL(gui_pane.action_named, GuiPaneCfg, .table = table, .name = name);
        if (which == 0u)
        {
            continue;
        }
        const Rect rect = EMBED_CALL(gui_pane.action_rect, GuiPaneCfg, .table = table, .pane_read = &window->panes[at],
                                     .frame = frame, .glyphs = (Glyphs *)&window->glyphs, .which = which,
                                     .root = command_line_root());
        if (rect.width != 0)
        {
            *args->rect_out = rect;
            return 1;
        }
    }
    return 0;
}

// Step each glide that is under way. Move its pointer toward its control by the distance its speed covers since the
// last step. Queue a move at the place it reaches. End the glide when it arrives.
static void window_glide_step(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const unsigned long long now_ms = clock_milliseconds();
    for (unsigned int hand = 0u; hand <= WINDOW_HANDS; hand += 1u)
    {
        GuiGlide *const glide = &window->glide[hand];
        if (!glide->active)
        {
            continue;
        }
        const unsigned long long since_ms = (now_ms > glide->last_ms) ? (now_ms - glide->last_ms) : 0ULL;
        // A frame's milliseconds and a speed in pixels a second are small whole numbers.
        const float covered =
            ((float)glide->speed * (float)((since_ms < GLIDE_STALL_MS) ? since_ms : GLIDE_STALL_MS)) / 1000.0f;
        glide->last_ms = now_ms;
        // The glide's deadline brings the next step. A step owes a frame only where its move changes what shows
        if (covered <= 0.0f)
        {
            continue;
        }
        const float across = (float)glide->to_x - glide->x;
        const float down = (float)glide->to_y - glide->y;
        const float left = arith_hypot_f32(across, down);
        if (left <= covered)
        {
            glide->x = (float)glide->to_x;
            glide->y = (float)glide->to_y;
            glide->active = 0;
        }
        else
        {
            glide->x += (across * covered) / left;
            glide->y += (down * covered) / left;
        }
        // Round the place to the client's pixel.
        (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                         .input =
                             &(Input){.type = INPUT_MOVED, .x = (int)(glide->x + 0.5f), .y = (int)(glide->y + 0.5f)});
    }
}

// The window's own pointer, or a hand, driven by the words of the interface's `pointer` command. `--as` and a name
// first drive the hand of that name, made where there is none. Without them the words drive the window's own
// pointer. Each input goes on the queue the view's thread takes as the system's own, in the order the words give.
//
// The words are one of these:
// - x y: a move to the client's pixel x, y.
// - press, release or click, and a button: the button pressed, let go, or both where the pointer is. The word names
//   the left, middle or right button, and the left one where the words give none.
// - drag and places, x y each: the left button pressed where the pointer is, and a move to each place. Then the
//   button goes up at the last place.
// - wheel, down or up, and a count: the wheel turned that many notches where the pointer is, one where no count is.
// - to, a type and a name: a move to the middle of the control that the name finds. Add --speed and pixels a second
//   for a speed other than the glide's own. The pointer goes there one frame at a time, or at once if the speed is 0.
//
//   The types are a strip `tool`, a `bar` tool, a `menu`, a `tab`, a window `control`, the foot panel's `grip`, a
//   `row` and an `action`. A tool and a tab go by name, and a menu by its title. A control is minimize, maximize or
//   close. A `row` of the side pane or the foot pane goes by its text, and the pane scrolls the row into view. An
//   `action` of a pane head goes by its label: Start, Stop, field.
// - off: a hand taken away, its surface off the screen and its name free.
//
// The result is 1, or 0 where the words are none of these, or no hand is free for a new name. It is also 0 where the
// queue cannot take all of the inputs
static int window_pointer_drive(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const *words = args->words;
    unsigned int count = args->count;
    unsigned int hand = 0u;
    if ((count >= 2u) && EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "--as"))
    {
        hand = EMBED_CALL(window_hand_named, GuiWindowCtx, .window = window, .name = words[1], .make = 1);
        if (hand == 0u)
        {
            return 0;
        }
        words += 2;
        count -= 2u;
    }
    if (count == 0u)
    {
        return 0;
    }
    if (hand == 0u)
    {
        window->pointer_own = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "off"))
    {
        window->hands[hand - 1u].used = 0;
        window->hands[hand - 1u].shown = 0;
        window->pending = 1;
        return 1;
    }
    // the pointer is where the last input on the queue puts it, as the view's thread has not taken it yet
    const Input *last = NULL;
    for (unsigned int at = window->driven_count; (at > 0u) && (last == NULL); at -= 1u)
    {
        last = (window->driven[at - 1u].hand == hand) ? &window->driven[at - 1u] : NULL;
    }
    // the place a hand is at where nothing drove it yet: the pointer's for the first hand, the hand's own for the rest
    const int resting_x = (hand == 0u) ? window->pointer.x : window->hands[hand - 1u].x;
    const int resting_y = (hand == 0u) ? window->pointer.y : window->hands[hand - 1u].y;
    const int x = (last != NULL) ? last->x : resting_x;
    const int y = (last != NULL) ? last->y : resting_y;
    const char *const verb = words[0];
    const char *const named = (count > 1u) ? words[1] : NULL;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "to"))
    {
        if (count < 2u)
        {
            return 0;
        }
        // Join the name's words before --speed with spaces. Read the speed after it.
        char name[PATH_MAX_LEN];
        VerbaLinea line = {name, sizeof(name), 0ULL};
        unsigned int speed = GLIDE_SPEED;
        for (unsigned int at = 2u; at < count; at += 1u)
        {
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = words[at], .key = "--speed"))
            {
                // A speed is a small whole number of pixels a second.
                speed = (at + 1u < count)
                            ? (unsigned int)EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[at + 1u])
                            : speed;
                break;
            }
            if (at > 2u)
            {
                mmgr_line_ch(&line, ' ');
            }
            mmgr_line_put(&line, words[at]);
        }
        (void)mmgr_line_finish(&line);
        Rect rect = {0, 0, 0, 0};
        if (!EMBED_CALL(window_control_rect, GuiWindowCtx, .window = window, .key = named, .name = name,
                        .rect_out = &rect))
        {
            return 0;
        }
        const int to_x = rect.x + (rect.width / 2);
        const int to_y = rect.y + (rect.height / 2);
        if (speed == 0u)
        {
            return EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                              .input = &(Input){.type = INPUT_MOVED, .x = to_x, .y = to_y});
        }
        window->glide[hand] = (GuiGlide){1, to_x, to_y, speed, clock_milliseconds(), (float)x, (float)y};
        window->pending = 1;
        return 1;
    }
    const int press = EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "press");
    const int release = EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "release");
    if (press || release || EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "click"))
    {
        if ((window->driven_count + 3u) > WINDOW_DRIVEN)
        {
            return 0;
        }
        const unsigned int button = EMBED_CALL(window_word_button, GuiWindowCtx, .name = named);
        if (!release)
        {
            (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                             .input = &(Input){.type = INPUT_DOWN, .x = x, .y = y, .button = button});
        }
        if (!press)
        {
            (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                             .input = &(Input){.type = INPUT_UP, .x = x, .y = y, .button = button});
        }
        if (!press && (button == BUTTON_RIGHT))
        {
            // the release of the right button is the menu's gesture, after the release, as Windows gives it
            (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                             .input = &(Input){.type = INPUT_MENU, .x = x, .y = y, .button = button});
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "drag"))
    {
        const unsigned int places = (count - 1u) / 2u;
        if ((places == 0u) || (((count - 1u) % 2u) != 0u) || ((window->driven_count + places + 2u) > WINDOW_DRIVEN))
        {
            return 0;
        }
        (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                         .input = &(Input){.type = INPUT_DOWN, .x = x, .y = y, .button = BUTTON_LEFT});
        int to_x = x;
        int to_y = y;
        for (unsigned int place = 0u; place < places; place += 1u)
        {
            to_x = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[1u + (2u * place)]);
            to_y = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[2u + (2u * place)]);
            (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                             .input = &(Input){.type = INPUT_MOVED, .x = to_x, .y = to_y});
        }
        return EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                          .input = &(Input){.type = INPUT_UP, .x = to_x, .y = to_y, .button = BUTTON_LEFT});
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "wheel"))
    {
        const int up = (named != NULL) && EMBED_CALL(window_is, GuiWindowCtx, .name = named, .key = "up");
        if (!up && ((named == NULL) || !EMBED_CALL(window_is, GuiWindowCtx, .name = named, .key = "down")))
        {
            return 0;
        }
        const int notches = (count > 2u) ? EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[2]) : 1;
        const int rows = up ? -notches : notches;
        return EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                          .input = WHEEL_INPUT(x, y, rows, rows * WHEEL_UNITS, 0));
    }
    if (count < 2u)
    {
        return 0;
    }
    return EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                      .input = &(Input){.type = INPUT_MOVED,
                                        .x = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[0]),
                                        .y = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[1])});
}

// What the pixel at x, y is on, written into `hit`: its hit, and its place among the rows. In the editor, it is its row
// and cell
static void window_hit_read(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    GuiWindowHit *const input = args->hit;
    const int x = args->x;
    const int y = args->y;
    input->hit = CLI_HIT_NONE;
    input->x = x;
    input->y = y;
    if (EMBED_CALL(gui_suggest_x.row_at, GuiSuggestXCfg, .suggest_read = &window->suggest, .x = x, .y = y,
                   .at = &input->index))
    {
        input->hit = CLI_HIT_SUGGEST_ROW;
        return;
    }
    if (EMBED_CALL(gui_suggest_x.holds, GuiSuggestXCfg, .suggest_read = &window->suggest, .x = x, .y = y))
    {
        input->hit = CLI_HIT_SUGGEST_LIST;
        return;
    }
    if (EMBED_CALL(gui_hover_x.holds, GuiHoverXCfg, .hover_read = &window->hover, .x = x, .y = y))
    {
        input->hit = CLI_HIT_HOVER_BOX;
        return;
    }
    if (EMBED_CALL(gui_signature_x.holds, GuiSignatureXCfg, .signature_read = &window->signature, .x = x, .y = y))
    {
        input->hit = CLI_HIT_SIGNATURE_BOX;
        return;
    }
    if (EMBED_CALL(gui_change_peek.hit, GuiChangePeekCfg, .x = x, .y = y, .action_out = &input->index))
    {
        input->hit = CLI_HIT_CHANGE_PEEK;
        return;
    }
    if (EMBED_CALL(gui_reference_peek.hit, GuiReferencePeekCfg, .x = x, .y = y, .action_out = &input->level,
                   .row_out = &input->index))
    {
        input->hit = CLI_HIT_REFERENCE_PEEK;
        return;
    }
    input->hit =
        EMBED_CALL(gui_menubar_x.hit, GuiMenubarXCfg, .menubar_read = &window->menubar, .scale = window->frame.scale,
                   .x = x, .y = y, .level = &input->level, .index = &input->index);
    if (input->hit != CLI_HIT_NONE)
    {
        return;
    }
    // a tool of the bar's, before the controls
    input->index = EMBED_CALL(window_top_menu.tools_hit, TopMenuCfg, .frame = &window->frame, .x = x, .y = y);
    if (input->index < g_top_menu_tools_count)
    {
        input->hit = CLI_HIT_BAR_TOOL;
        return;
    }
    // a button of the reader's toolbar, in its row under the titles
    input->index = EMBED_CALL(gui_reader_bar.hit, GuiReaderBarCfg, .frame = &window->frame, .x = x, .y = y);
    if (input->index < EMBED_CALL(reader_menus.toolbar_count, ReaderMenusCfg, .at = 0u))
    {
        input->hit = CLI_HIT_READER_TOOL;
        return;
    }
    input->index = 0u;
    if (EMBED_CALL(wordmark_frame.holds, WordmarkFrameCfg, .wordmark_read = &window->chrome.wordmark,
                   .frame = &window->frame, .x = x, .y = y, .now_ms = clock_milliseconds()))
    {
        input->hit = CLI_HIT_WORDMARK;
        return;
    }
    // the rest of the name's pane takes a press to no view
    if (window->chrome.wordmark.exists &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.work, .x = x, .y = y))
    {
        return;
    }
    if (EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &window->chrome.side_menu,
                   .frame = &window->frame, .x = x, .y = y, .at_pointer = &input->index))
    {
        input->hit = CLI_HIT_TOOL;
        return;
    }
    // the status bar takes every press on it, those on none of its pressable items to nothing
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.status, .x = x, .y = y))
    {
        const GuiStatus status = EMBED_CALL(window_status_read, GuiWindowCtx, .window_read = window);
        input->hit =
            EMBED_CALL(gui_statusbar_x.hit, GuiStatusbarXCfg, .status = &status, .glyphs = (Glyphs *)&window->glyphs,
                       .icons = (Icons *)&window->icons, .frame = &window->frame, .x = x, .y = y);
        // a crumb as the bar positioned it, off the bar's own items
        if ((input->hit == CLI_HIT_NONE) &&
            EMBED_CALL(gui_crumbs.hit, GuiCrumbsCfg, .x = x, .y = y, .index_out = &input->index))
        {
            input->hit = CLI_HIT_STATUS_CRUMB;
        }
        return;
    }
    // The panel at the foot takes every press on it. It goes to the footer tool's pane head's action or row where one
    // is in it, else to the terminal's parts. A press on none of them does nothing
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.terminal, .x = x, .y = y))
    {
        const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
        if (foot == NULL)
        {
            input->hit = EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .terminal_read = &window->terminal,
                                    .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y,
                                    .index = &input->index, .row = &input->row, .column = &input->column);
            return;
        }
        const GuiPane *const pane = EMBED_CALL(window_foot_pane_read, GuiWindowCtx, .window_read = window);
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = foot, .pane_read = pane,
                                  .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = CLI_HIT_FOOT_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = foot, .pane_read = pane, .frame = &window->frame, .x = x,
                            .y = y, .row_pointer = &input->index))
        {
            input->hit = CLI_HIT_FOOT_ROW;
        }
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.side, .x = x, .y = y))
    {
        // the pane's head's action where the pixel is on one, else its row
        const GuiPaneTable *const table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
        if (table == NULL)
        {
            return;
        }
        const GuiPane *const pane = EMBED_CALL(window_pane_read, GuiWindowCtx, .window_read = window);
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = pane,
                                  .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = CLI_HIT_PANE_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_read = pane, .frame = &window->frame,
                            .x = x, .y = y, .row_pointer = &input->index))
        {
            input->hit = CLI_HIT_PANE_ROW;
        }
        return;
    }
    // the Definitions pane's column takes every press on it. A press on its head is the head's action, and a press on
    // a row is the row's
    const GuiPaneTable *const definitions = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window);
    if ((definitions != NULL) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.definitions, .x = x, .y = y))
    {
        input->index =
            EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = definitions, .pane_read = &window->definitions_pane,
                       .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = CLI_HIT_DEFINITIONS_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = definitions, .pane_read = &window->definitions_pane,
                            .frame = &window->frame, .x = x, .y = y, .row_pointer = &input->index))
        {
            input->hit = CLI_HIT_DEFINITIONS_ROW;
        }
        return;
    }
    // the side at the right takes every press on it while a tool's pane is in it. A press on its head is the head's
    // action, and a press on a row is the row's
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    if ((right != NULL) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.right, .x = x, .y = y))
    {
        const GuiPane *const pane = EMBED_CALL(window_right_pane_read, GuiWindowCtx, .window_read = window);
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = right, .pane_read = pane,
                                  .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = CLI_HIT_RIGHT_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = right, .pane_read = pane, .frame = &window->frame,
                            .x = x, .y = y, .row_pointer = &input->index))
        {
            input->hit = CLI_HIT_RIGHT_ROW;
        }
        return;
    }
    int closing = 0;
    int grouped = 0;
    if (EMBED_CALL(gui_tabs_glyphs_frame_count.hit, GuiTabsGlyphsFrameCountCfg, .glyphs = (Glyphs *)&window->glyphs,
                   .frame = &window->frame, .x = x, .y = y, .at_pointer = &input->index, .closing = &closing,
                   .grouped = &grouped))
    {
        input->hit = grouped ? CLI_HIT_TAB_GROUP : (closing ? CLI_HIT_TAB_CLOSE : CLI_HIT_TAB);
        return;
    }
    // the view over the editor takes every pixel of the editor and the map while it is there
    const unsigned int work =
        EMBED_CALL(window_work.hit, WorkCfg,
                   .work_read = (window->floated_part == GUI_FLOATED_WORK) ? &s_work_away : &window->work,
                   .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y);
    if (work != WORK_OUTSIDE)
    {
        input->hit = CLI_HIT_WORK;
        input->index = work;
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.preview, .x = x, .y = y))
    {
        input->hit = CLI_HIT_PREVIEW;
        return;
    }
    if (window->editor.frame == NULL)
    {
        return;
    }
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell =
        EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = (Glyphs *)&window->glyphs, .size = size);
    // the sticky rows are over the editor's top, and a press on them is theirs before the rows under them
    if (EMBED_CALL(gui_editor_position_cell_scale.sticky_at, GuiEditorPositionCellScaleCfg,
                   .editor_read = &window->editor, .place = window->frame.editor, .cell = cell,
                   .scale = window->frame.scale, .x = x, .y = y, .row = &input->row))
    {
        input->hit = CLI_HIT_STICKY;
    }
    else if (EMBED_CALL(gui_editor_position_cell_scale.cell_at, GuiEditorPositionCellScaleCfg,
                        .editor_read = &window->editor, .place = window->frame.editor, .cell = cell,
                        .scale = window->frame.scale, .x = x, .y = y, .row = &input->row, .column = &input->column))
    {
        input->hit = CLI_HIT_EDITOR;
    }
    else if (EMBED_CALL(gui_editor_position_cell_scale.row_at, GuiEditorPositionCellScaleCfg,
                        .editor_read = &window->editor, .place = window->frame.editor, .cell = cell,
                        .scale = window->frame.scale, .x = x, .y = y, .row = &input->row))
    {
        input->hit = CLI_HIT_GUTTER;
    }
}

// The compass of the autoscroll for the pointer at x, y. It is at rest inside the rest pixels each way. Else it is the
// compass with the arrow lit the way the pointer lies from the press point.
//
// A way is one of eight. A distance across less than 0.414 of the distance down is north or south. That figure is the
// tangent of an eighth of a half turn. The same test the other way gives east or west, and any other way is a diagonal
EMBED_INLINE unsigned int window_autoscroll_compass(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const int across = EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->x - window->autoscroll_x);
    const int down = EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->y - window->autoscroll_y);
    if ((across == 0) && (down == 0))
    {
        return POINTER_MOVE;
    }
    // a pointer's distance from the press point is a few thousand pixels at the most, far inside an int
    const long long wide = (across < 0) ? -(long long)across : (long long)across;
    const long long tall = (down < 0) ? -(long long)down : (long long)down;
    if ((wide * 1000LL) <= (tall * 414LL))
    {
        return (down < 0) ? POINTER_GLIDE_N : POINTER_GLIDE_S;
    }
    if ((tall * 1000LL) <= (wide * 414LL))
    {
        return (across < 0) ? POINTER_GLIDE_W : POINTER_GLIDE_E;
    }
    if (down < 0)
    {
        return (across < 0) ? POINTER_GLIDE_NW : POINTER_GLIDE_NE;
    }
    return (across < 0) ? POINTER_GLIDE_SW : POINTER_GLIDE_SE;
}

// Return 1 if the pixel at x, y is on the terminal's top edge, which drags its height. The edge is the panel's top
// line and the grip's reach on each side of it.
static int window_terminal_grip(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window_read->frame;
    const int reach =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TERMINAL_GRIP, .scale = frame->scale);
    return !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->terminal) &&
           EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                      .rect = (Rect){frame->terminal.x, frame->terminal.y - reach, frame->terminal.width, 2 * reach},
                      .x = args->x, .y = args->y);
}

// Return 1 if the pixel at x, y is on the left edge of the preview beside the text, which drags its width. The edge is
// the preview's left line and the grip's reach on each side of it.
static int window_preview_grip(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window_read->frame;
    const int reach =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = PREVIEW_GRIP, .scale = frame->scale);
    return (frame->preview_mode == FRAME_PREVIEW_BESIDE) &&
           !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->preview) &&
           EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                      .rect = (Rect){frame->preview.x - reach, frame->preview.y, 2 * reach, frame->preview.height},
                      .x = args->x, .y = args->y);
}

// The pointer's shape on the main window at x, y. The compass while the autoscroll runs, and the shape of the
// border, a corner or a control where the pixel is on one. Then a drag's own shape. The arrow left and right shows
// while a drag moves a table's column line, and the beam while a drag moves the editor's choice.
//
// Else it is the text beam where a press puts the caret. The arrow up and down stands on the terminal's top edge, and
// the arrow left and right on the preview's left edge. It is the hand on a part a press acts on, and elsewhere the
// arrow, with the hourglass while the busy circle shows
EMBED_INLINE unsigned int window_pointer_shape(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    if (window->autoscroll)
    {
        return EMBED_CALL(window_autoscroll_compass, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y);
    }
    const Input at = {.type = INPUT_MOVED, .x = args->x, .y = args->y};
    const unsigned int border =
        EMBED_CALL(gui_chrome.pointer_shape, GuiChromeCfg,
                   .hit = EMBED_CALL(cli_window_input.hit, GuiWindowInputCfg, .window_read = window, .input = &at));
    if (border != POINTER_SHAPES)
    {
        return border;
    }
    if (window->column_drag != 0u)
    {
        return POINTER_RESIZE_EW;
    }
    if (window->dragging)
    {
        return POINTER_TEXT;
    }
    if (window->terminal_gripped ||
        EMBED_CALL(window_terminal_grip, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y))
    {
        return POINTER_RESIZE_NS;
    }
    if (window->preview_gripped ||
        EMBED_CALL(window_preview_grip, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y))
    {
        return POINTER_RESIZE_EW;
    }
    GuiWindowHit hit = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y, .hit = &hit);
    // each hit's shape, the arrow for a hit not named
    static const unsigned char s_hit_shapes[CLI_HIT_REFERENCE_PEEK + 1u] = {
        [CLI_HIT_EDITOR] = POINTER_TEXT,
        [CLI_HIT_TERMINAL] = POINTER_TEXT,
        [CLI_HIT_QUICK_BOX] = POINTER_TEXT,
        [CLI_HIT_TERMINAL_PANEL] = POINTER_RESIZE_NS,
        [CLI_HIT_MENU_TITLE] = POINTER_HAND,
        [CLI_HIT_MENU_ROW] = POINTER_HAND,
        [CLI_HIT_TAB] = POINTER_HAND,
        [CLI_HIT_TAB_CLOSE] = POINTER_HAND,
        [CLI_HIT_TOOL] = POINTER_HAND,
        [CLI_HIT_PANE_ROW] = POINTER_HAND,
        [CLI_HIT_PANE_ACTION] = POINTER_HAND,
        [CLI_HIT_SUGGEST_ROW] = POINTER_HAND,
        [CLI_HIT_WORDMARK] = POINTER_HAND,
        [CLI_HIT_TERMINAL_TAB] = POINTER_HAND,
        [CLI_HIT_TERMINAL_TAB_CLOSE] = POINTER_HAND,
        [CLI_HIT_TERMINAL_NEW] = POINTER_HAND,
        [CLI_HIT_TERMINAL_SPLIT] = POINTER_HAND,
        [CLI_HIT_STATUS_NOTICE] = POINTER_HAND,
        [CLI_HIT_STATUS_SILENCE] = POINTER_HAND,
        [CLI_HIT_STATUS_FOCUS] = POINTER_HAND,
        [CLI_HIT_FOOT_ROW] = POINTER_HAND,
        [CLI_HIT_FOOT_ACTION] = POINTER_HAND,
        [CLI_HIT_QUICK_ROW] = POINTER_HAND,
        [CLI_HIT_STATUS_CRUMB] = POINTER_HAND,
        [CLI_HIT_CHANGE_PEEK] = POINTER_HAND,
        [CLI_HIT_STICKY] = POINTER_HAND,
        [CLI_HIT_BAR_TOOL] = POINTER_HAND,
        [CLI_HIT_DEFINITIONS_ROW] = POINTER_HAND,
        [CLI_HIT_DEFINITIONS_ACTION] = POINTER_HAND,
        [CLI_HIT_RIGHT_ROW] = POINTER_HAND,
        [CLI_HIT_RIGHT_ACTION] = POINTER_HAND,
        [CLI_HIT_TAB_GROUP] = POINTER_HAND,
        [CLI_HIT_READER_TOOL] = POINTER_HAND,
        [CLI_HIT_REFERENCE_PEEK] = POINTER_HAND,
    };
    const unsigned int shape = (hit.hit <= CLI_HIT_REFERENCE_PEEK) ? s_hit_shapes[hit.hit] : POINTER_ARROW;
    return ((shape == POINTER_ARROW) && window->busy.displayed) ? POINTER_BUSY : shape;
}

// The main window's pointer put at x, y in the shape it is in there where `on`, or taken off the window at its last
// place. A pointer that changed owes a draw of its move alone
static void window_pointer_track(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int x = args->on ? args->x : window->pointer.x;
    const int y = args->on ? args->y : window->pointer.y;
    const unsigned int shape =
        args->on ? EMBED_CALL(window_pointer_shape, GuiWindowCtx, .window_read = window, .x = x, .y = y)
                 : window->pointer.shape;
    // the view's thread moves the pointer's own surface to the place: the frame draws nothing for it
    (void)EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &window->pointer, .x = x, .y = y,
                     .shape = shape, .shown = args->on);
}

static int window_pointer_surface_called(const GuiWindowPointerCfg *args)
{
    Pointer *const pointer = args->pointer;
    const Input *const input = args->input;
    if (input->type == INPUT_LEFT)
    {
        return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = pointer->x,
                          .y = pointer->y, .shape = pointer->shape, .shown = 0);
    }
    const int placed = (input->type == INPUT_MOVED) || (input->type == INPUT_DOWN) || (input->type == INPUT_UP) ||
                       (input->type == INPUT_WHEEL);
    if (!placed)
    {
        return 0;
    }
    const unsigned int border = EMBED_CALL(gui_chrome.pointer_shape, GuiChromeCfg, .hit = args->hit);
    return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = input->x, .y = input->y,
                      .shape = (border != POINTER_SHAPES) ? border : POINTER_ARROW, .shown = 1);
}

int gui_window_pointer_surface(const GuiWindowPointerCfg *args)
{
    window_frames_taken();
    const int answer = window_pointer_surface_called(args);
    window_frames_given();
    return answer;
}

// whether Shift is down on the input
static int window_shift(const GuiWindowCtx *args)
{
    return (args->input->mods & MOD_SHIFT) != 0u;
}

// The right button pressed or the wheel turned at x, y. Away from the open menus it closes them, as menu.js closes them
// on any press or wheel outside them. On a menu, or on the bar's titles while the bar's menu is open, it does nothing
static void window_menus_away(const GuiWindowCtx *args)
{
    if (menus_levels() == 0u)
    {
        return;
    }
    GuiWindowHit pressed = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = args->window, .x = args->x, .y = args->y, .hit = &pressed);
    if ((pressed.hit != CLI_HIT_MENU_ROW) && ((pressed.hit != CLI_HIT_MENU_TITLE) || (menus_open_title() < 0)))
    {
        EMBED_CALL(window_menus_close, GuiWindowCtx, .window = args->window);
    }
}

// The press a terminal's part names, its place among the terminal's hits, which go in the order the window's go. It is
// 0 for a press on none of the terminal's parts
static unsigned int window_terminal_hit(const GuiWindowCtx *args)
{
    const unsigned int hit = args->hit->hit;
    return ((hit >= CLI_HIT_TERMINAL) && (hit <= CLI_HIT_TERMINAL_PANEL))
               ? (TERMINAL_HIT_PANE + (hit - CLI_HIT_TERMINAL))
               : 0u;
}

// the view displayed scrolled to put the line `row` of `hit` at its top
static void window_view_scroll(const GuiWindowCtx *args)
{
    const ViewInput scrolled = {.type = VIEW_SCROLL, .top = args->hit->row};
    EMBED_CALL(window_view_input, GuiWindowCtx, .window = args->window, .view_input = &scrolled, .edited = 0);
}

// Preferences and the settings of the window. The source preferences_view.c holds Preferences.
// This file
// gives it the calls of the window. It applies each setting as it changes, and reads the settings that orior's folder
// saved.

// whether `name` is `key`
static int window_is(const GuiWindowCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->key, .cap = LABEL_MAX_LEN});
}

static unsigned int window_words_split(const GuiWindowCtx *args)
{
    VerbaLinea line = {args->value_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->name);
    const unsigned long long length = mmgr_line_finish(&line);
    char *const end = args->value_out + length;
    char *word = args->value_out;
    unsigned int count = 0u;
    while ((word < end) && (count < GUI_WINDOW_WORDS))
    {
        // The word lies inside the copy, and the search stops at the copy's end. The call takes the byte found as its
        // offset from the word, which the call may write
        const char *const found = cellul.chr(&(CatenaFinitaCfg){
            .src = word, .cap = (unsigned long long)(end - word), .byte = (unsigned char)args->byte});
        char *const stop = (found != NULL) ? (word + (found - word)) : end;
        *stop = '\0';
        if (stop != word)
        {
            args->words_out[count] = word;
            count += 1u;
        }
        word = stop + 1;
    }
    return count;
}

// The box of the question that a command asked and no view shows yet. Its label names the words, and its empty field
// shows an example of them. Enter runs the command with the words typed, a space between two of them
static void window_question_shown(const GuiWindowCtx *args)
{
    const CliViewQuestion *const question = cli_view_commands_question_taken();
    if (question != NULL)
    {
        EMBED_CALL(gui_rename.open_empty, GuiRenameCfg, .rename = &args->window->words, .text = NULL,
                   .label = question->label, .hint = question->hint);
        args->window->pending = 1;
    }
}

static int window_words_ask(const GuiWindowCtx *args)
{
    const int asked = EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    window_question_shown(args);
    return asked;
}

static int window_words_rest_ask(const GuiWindowCtx *args)
{
    const int asked =
        EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name, .given = args->words[0]);
    window_question_shown(args);
    return asked;
}

// The docks of the tools and the icons of the strip taken from the CLI. Where `on`, the view runs. Then the pane of a
// tool whose dock changed leaves its old part and shows in the new one
static void window_layout_taken(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    int changed = window->frame.strip_hidden != cli_view_layout_hidden();
    window->frame.strip_hidden = cli_view_layout_hidden();
    for (unsigned int at = 0u; at < g_tools_count; at += 1u)
    {
        const unsigned int dock = EMBED_CALL(cli_view_layout.dock, CliViewLayoutCfg, .at = at);
        if (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &window->chrome.side_menu, .at = at) ==
            dock)
        {
            continue;
        }
        changed = 1;
        const int shown = args->on && EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = at);
        if (shown)
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
        }
        // a pane collapsed at the left is no longer the side's tool. The tools are fewer than an int counts
        if (args->on && (window->chrome.side_menu.displayed == (int)at))
        {
            window->chrome.side_menu.displayed = SIDE_MENU_NONE;
            window->chrome.side_menu.collapsed = 0;
            EMBED_CALL(window_side, GuiWindowCtx, .window = window);
        }
        EMBED_CALL(window_side_menu.dock_set, SideMenuCfg, .side_menu = &window->chrome.side_menu, .at = at,
                   .dock = dock);
        if (shown)
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
        }
    }
    // a slide under way takes stages made from the frame as it is now
    window->chrome.stages_stale = window->chrome.stages_stale || (args->on && changed);
}

// Preferences opened, or closed where it is open. As it opens, its rows take the settings as orior's folder has them
static void window_preferences_turned(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    EMBED_CALL(window_preferences_toggle, GuiWindowCtx, .window = window);
    char folder[PATH_MAX_LEN];
    if (window->preferences_view.preferences.displayed &&
        EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        StateEntries fresh = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
        EMBED_CALL(gui_preferences_view.rows_read, GuiPreferencesViewCfg, .view = &window->preferences_view,
                   .entries = &fresh);
        state_entries_release(&(StateEntriesCfg){.entries = &fresh});
    }
}

// What a command of the CLI asked of the zoom and the panes. A pane that shows already stays. The side pane goes away
// where it shows, and comes back with the tool that it had
static void window_wish_done(const GuiWindowCtx *args, const CliViewWish *asked)
{
    WindowWindow *const window = args->window;
    const CliViewWish wish = *asked;
    if (wish.preferences)
    {
        window_preferences_turned(args);
    }
    if (wish.zoom != CLI_VIEW_ZOOM_NONE)
    {
        const int out = (wish.zoom == CLI_VIEW_ZOOM_OUT) ? -1 : 0;
        EMBED_CALL(gui_preferences_view.zoom_stepped, GuiPreferencesViewCfg, .view = &window->preferences_view,
                   .by = (wish.zoom == CLI_VIEW_ZOOM_IN) ? 1 : out);
    }
    if ((wish.pane == CLI_VIEW_PANE_NONE) || (wish.tool >= g_tools_count))
    {
        return;
    }
    // the tools are fewer than an int counts, and the tool on display is among them where it is not negative
    const int displayed = window->chrome.side_menu.displayed;
    if (wish.pane == CLI_VIEW_PANE_SIDE)
    {
        const int left = (displayed >= 0) && (EMBED_CALL(cli_view_layout.dock, CliViewLayoutCfg,
                                                         .at = (unsigned int)displayed) == TOOL_DOCK_LEFT);
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window,
                   .at = left ? (unsigned int)displayed : wish.tool);
        return;
    }
    if (displayed != (int)wish.tool)
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = wish.tool);
    }
    else if (wish.pane == CLI_VIEW_PANE_SHOWN)
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
    }
    if (wish.pane == CLI_VIEW_PANE_KEYS)
    {
        window->panes[wish.tool].keys = 1;
    }
}

// Opens the file that a command of the CLI left. Where it does not open, the CLI can give another. The cursor of a
// step to a problem then goes past the files that do not open
static void window_opens_done(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    for (const CliViewOpen *open = cli_view_opens_taken(); open != NULL; open = cli_view_opens_taken())
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open->path,
                   .place = open->placed ? &open->place : NULL);
        char opened[PATH_MAX_LEN];
        const int displayed = editor_view_displayed();
        // a far file opens as its text comes, and the view on display is among the views where it is not negative
        if (cellul.eq(&(CatenaFinitaCfg){.src = window->remote_opening, .other = open->path, .cap = PATH_MAX_LEN}) ||
            ((displayed >= 0) && view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = opened}) &&
             cellul.eq(&(CatenaFinitaCfg){.src = opened, .other = open->path, .cap = PATH_MAX_LEN})))
        {
            return;
        }
        cli_view_opens_failed();
    }
}

// What the window does past its own copy of a switch, as the CLI turns the switch of the setting `key`
static void window_switch_shown(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    static const char *const s_frame[] = {GUI_WINDOW_TOOLBAR_KEY, GUI_WINDOW_SYSTEM_TITLE_KEY,
                                          GUI_WINDOW_SIDE_TABS_KEY};
    static const char *const s_claim[] = {GUI_WINDOW_STRIP_EDGE_KEY, GUI_WINDOW_PANES_AUTO_KEY};
    static const char *const s_rows[] = {GUI_WINDOW_HIDE_COMMENTS_KEY, GUI_WINDOW_WORD_WRAP_KEY};
    static const char *const s_hints[] = {GUI_WINDOW_TYPE_HINTS_KEY, GUI_WINDOW_PARAMETER_HINTS_KEY};
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_frame, .count = 3u))
    {
        // a slide under way takes stages made from the frame as it is now
        window->chrome.stages_stale = 1;
    }
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_claim, .count = 2u))
    {
        // the claim follows the switch at once, and a rest at the left edge brings the strip back
        EMBED_CALL(window_autohide, GuiWindowCtx, .window = window, .on = window->editing);
    }
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_rows, .count = 2u))
    {
        // the rows on display change, and the views build their frames again
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
    }
    if (EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->key, .words = s_hints, .count = 2u))
    {
        EMBED_CALL(window_hints_want, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SIDE_TABS_KEY))
    {
        // the tabs scroll to the tab on display in their new place
        window->tabs_displayed_seen = -2;
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_STICKY_KEY))
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SCHEME_SYSTEM_KEY))
    {
        EMBED_CALL(window_scheme_apply, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FLICK_KEY))
    {
        window->flick_down = window->flick_scroll ? window->flick_down : 0.0;
    }
}

// What a command of the CLI left for the window to show. That is its question, the setting that it saved, and the view
// that it opened over the editor. It is also what the command asked of the zoom and the panes
static void window_view_result_shown(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    static const WorkTable *const s_over[4] = {
        [CLI_VIEW_OVER_CHANGES] = &gui_diffview_table,
        [CLI_VIEW_OVER_CONFLICTS] = &gui_mergeview_table,
        [CLI_VIEW_OVER_REVIEW] = &gui_reviewview_table,
    };
    window_question_shown(args);
    const CliViewWish wish = cli_view_commands_wish_taken();
    // the history of a file goes with the command that turns it off, before the next frame draws it
    window->editor.history = cli_line_history();
    // a pane on display follows its dock first, and the setting of that dock then finds it there
    EMBED_CALL(window_layout_taken, GuiWindowCtx, .window = window, .on = 1);
    char key[NAME_MAX_LEN];
    char value[PATH_MAX_LEN];
    if (EMBED_CALL(cli_view_settings.taken, CliViewSettingsCfg, .key_out = key, .value_out = value))
    {
        EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window = window, .key = key, .value = value);
        EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = key, .value = value);
        EMBED_CALL(window_switch_shown, GuiWindowCtx, .window = window, .key = key);
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = wish.layout);
    }
    window_wish_done(args, &wish);
    window_opens_done(args);
    const unsigned int over = cli_view_commands_over_taken();
    if (over != CLI_VIEW_OVER_NONE)
    {
        EMBED_CALL(window_work.open, WorkCfg, .work = &args->window->work, .table = s_over[over],
                   .frame = &window->frame);
    }
    window->pending = 1;
}

// the setting `key` saved as `value` in orior's folder, or taken out where `value` is NULL
static void window_setting_save(const GuiWindowCtx *args)
{
    EMBED_CALL(cli_view_settings.save, CliViewSettingsCfg, .key = args->key, .value = args->value);
}

// The frame laid out again at the zoom and the palette, with the system's scale and the window's size kept. A color or
// a zoom reaches the ground, the frame and the view through it
EMBED_INLINE void window_preferences_layout(const GuiWindowCtx *args)
{
    WindowWindow *window = args->window;
    (void)EMBED_CALL(gui_window_width.resize, GuiWindowWidthCfg, .window = window, .width = window->frame.width,
                     .height = window->frame.height, .system_scale = window->system_scale);
    window->pending = 1;
    EMBED_CALL(gui_preferences_view.layout, GuiPreferencesViewCfg, .view = &window->preferences_view);
}

// The settings the window now draws with: the opacities and less motion, and Preferences owes a frame. Where `on` is
// 1, a zoom or a color changed, and the frame lays out again. That layout moves what a menu is on
static void window_settings_layout(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const GuiPreferenceValues *const values = &window->preferences_view.values;
    EMBED_CALL(palette_own_bar_percent.opacity_layout, PaletteOwnBarPercentCfg, .own = &window->palette_own,
               .bar_percent = values->bar_percent, .editor_percent = values->editor_percent);
    EMBED_CALL(window_motion_layout, GuiWindowCtx, .window = window);
    window->preferences_view.pending = 1;
    if ((window->frame.width != 0u) && args->on)
    {
        window_preferences_layout(args);
    }
    window->pending = 1;
}

// Preferences' window opens where it is not open, and closes where it is open
static void window_preferences_toggle(const GuiWindowCtx *args)
{
    EMBED_CALL(gui_preferences_view.toggle, GuiPreferencesViewCfg, .view = &args->window->preferences_view);
}

// The setting `key` at the text `value` taken into what the window draws with. These are the zoom, the language of the
// messages, the bar's and the editor's opacity, and less motion. Then a color of `color.`, and a command's own keys of
// `keys.`. The key of any other setting is the CLI's alone and changes nothing here
static void window_setting_apply(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    // the CLI holds each switch, and the window keeps the copy that it draws with
    (void)EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = args->key, .value = args->value);
    if (EMBED_CALL(gui_preferences_view.setting_apply, GuiPreferencesViewCfg, .view = &window->preferences_view,
                   .key = args->key, .value = args->value))
    {
        // the lattice of each window follows its setting
        if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_PREFERENCES_LATTICE_KEY))
        {
            EMBED_CALL(window_motion_layout, GuiWindowCtx, .window = window);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_STICKY_KEY))
    {
        view_sticky_set(&(ViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FUZZY_KEY))
    {
        cli_quick_fuzzy_set(&(CliQuickCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_COLUMN_KEY))
    {
        s_window_column_mode = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
        window->editor.column = s_window_column_mode;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SMOOTH_KEY))
    {
        window->scroll_smooth = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_TOOLBAR_KEY))
    {
        EMBED_CALL(frame_displayed.toolbar, FrameDisplayedCfg, .frame = &window->frame,
                   .displayed = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
        EMBED_CALL(window_reader_bar_follow, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FOCUS_FOLLOWS_KEY))
    {
        window->focus_follows = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PAST_ENDS_KEY))
    {
        view_past_ends_set(&(ViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PAIRS_KEY))
    {
        window->editor.pairs = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
        window->editor.colored_palette = NULL;
        window->beside.colored_palette = NULL;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FLICK_KEY))
    {
        window->flick_scroll = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_HIDE_COMMENTS_KEY))
    {
        view_comments_hidden_set(&(ViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_WORD_WRAP_KEY))
    {
        view_word_wrap_set(&(ViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_WHITESPACE_KEY))
    {
        window->editor.whitespace = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_MARGIN_KEY))
    {
        window->editor.margin_line = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PANES_AUTO_KEY))
    {
        window->chrome.autohide_wanted = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_STRIP_EDGE_KEY))
    {
        // the window makes the strip's claim as it begins
        window->chrome.strip_edge = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SIDE_TABS_KEY))
    {
        EMBED_CALL(frame_displayed.tabs_down, FrameDisplayedCfg, .frame = &window->frame,
                   .displayed = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SYSTEM_TITLE_KEY))
    {
        // the view's thread orders the system's decorations before the first frame shows
        window->chrome.system_title = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
        EMBED_CALL(frame_displayed.controls, FrameDisplayedCfg, .frame = &window->frame,
                   .displayed = !window->chrome.system_title);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SCHEME_KEY))
    {
        // the themes, read after the settings, take the palette of the scheme
        window->scheme_chosen =
            EMBED_CALL(window_is, GuiWindowCtx, .name = args->value, .key = "light") ? SCHEME_LIGHT : SCHEME_DARK;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SCHEME_SYSTEM_KEY))
    {
        window->scheme_follows = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_TYPE_HINTS_KEY))
    {
        window->type_hints = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PARAMETER_HINTS_KEY))
    {
        window->parameter_hints = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_AUTOSAVE_KEY))
    {
        window->autosave = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_AUTOSAVE_AFTER_KEY))
    {
        EMBED_CALL(window_autosave_after_apply, GuiWindowCtx, .window = window, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FORMAT_ON_SAVE_KEY))
    {
        window->format_on_save = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_TRIM_KEY))
    {
        window->trim = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FINAL_NEWLINE_KEY))
    {
        window->final_newline = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_OPERATOR_KEY))
    {
        window->operator_next_line = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_DOC_MARGIN_KEY))
    {
        // the margin's columns, or the view's own where the setting reads `none` or no number
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = 32ULL});
        unsigned long long end = 0ULL;
        const unsigned long long columns =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = args->value, .at = 0ULL, .size = size, .end = &end);
        view_fill_set(&(ViewAtCfg){.columns = ((size != 0ULL) && (end == size)) ? columns : 0ULL});
    }
    else if (EMBED_CALL(cli_view_layout.setting, CliViewLayoutCfg, .key = args->key, .value = args->value))
    {
        // the CLI read the dock or the icon of a tool
        EMBED_CALL(window_layout_taken, GuiWindowCtx, .window = window, .on = 0);
    }
}

// the settings orior's folder saved, the CLI's `entries`, taken over the window's defaults one at a time
static void window_settings_read(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    window->scroll_smooth = 1;
    window->chrome.autohide_wanted = 1;
    window->chrome.strip_edge = 0;
    cli_view_layout_begin();
    cli_view_switches_begin();
    EMBED_CALL(window_layout_taken, GuiWindowCtx, .window = window, .on = 0);
    window->scheme_chosen = SCHEME_DARK;
    window->scheme_follows = 0;
    window->type_hints = 0;
    window->parameter_hints = 0;
    window->editor.whitespace = 0;
    window->autosave = 0;
    window->autosave_ms = GUI_WINDOW_AUTOSAVE_DEFAULT_MS;
    view_sticky_set(&(ViewAtCfg){.on = 1});
    view_fill_set(&(ViewAtCfg){.columns = 0ULL});
    window->operator_next_line = 0;
    EMBED_CALL(gui_preferences_view.settings_read, GuiPreferencesViewCfg, .view = &window->preferences_view,
               .entries = args->entries);
    if (window->themes.cell != NULL)
    {
        EMBED_CALL(window_themes_read, GuiWindowCtx, .window = window, .entries = args->entries);
    }
    else if (window_scheme(window) != SCHEME_DARK)
    {
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    }
    EMBED_CALL(window_hints_want, GuiWindowCtx, .window = window);
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
}

// the window of a call of Preferences
EMBED_INLINE WindowWindow *window_of_preferences(const GuiPreferencesViewCfg *args)
{
    // Explicit cast reads the context as the window that window_preferences_begin gave
    return (WindowWindow *)args->view->context;
}

static void window_program_applied(const GuiPreferencesViewCfg *args)
{
    EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window_of_preferences(args), .key = args->key,
               .value = args->value);
}

static int window_program_run(const GuiPreferencesViewCfg *args)
{
    return EMBED_CALL(window_command_run, GuiWindowCtx, .window = window_of_preferences(args), .name = args->name,
                      .words = args->words, .count = args->count);
}

static void window_program_layout(const GuiPreferencesViewCfg *args)
{
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window_of_preferences(args), .on = args->on);
}

// the color of `change` put into the chosen theme, where a theme is the chosen one
static int window_program_colored(const GuiPreferencesViewCfg *args)
{
    WindowWindow *const window = window_of_preferences(args);
    if ((window->themes.cell == NULL) || (window->theme_chosen >= window->themes.count))
    {
        return 0;
    }
    EMBED_CALL(window_theme_colored, GuiWindowCtx, .window = window, .change = args->change);
    return 1;
}

// the token `name` of the plugin `key` made `color` in the palette of the window, where the displayed file is of that
// plugin
static void window_program_tokened(const GuiPreferencesViewCfg *args)
{
    WindowWindow *const window = window_of_preferences(args);
    if (!cellul.eq(&(CatenaFinitaCfg){.src = window->tokens_id, .other = args->key, .cap = sizeof(window->tokens_id)}))
    {
        return;
    }
    for (unsigned int at = 0u; at < window->palette_own.colors.token_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = window->palette_own.token[at].name, .other = args->name, .cap = PALETTE_TOKEN_NAME}))
        {
            window->palette_own.token[at].color = args->color;
        }
    }
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
}

static const GuiPreferencesProgram s_window_program = {
    .applied = window_program_applied,
    .run = window_program_run,
    .layout = window_program_layout,
    .colored = window_program_colored,
    .tokened = window_program_tokened,
    .command = "preferences",
};

static int window_preferences_begin(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    GuiPreferencesView *const view = &window->preferences_view;
    view->glyphs = &window->glyphs;
    view->palette_own = &window->palette_own;
    view->chrome = &window->chrome;
    view->program = &s_window_program;
    view->context = window;
    return EMBED_CALL(gui_preferences_view.begin, GuiPreferencesViewCfg, .view = view);
}

static void window_preferences_resize_called(const GuiWindowWidthCfg *args)
{
    EMBED_CALL(gui_preferences_view.resize, GuiPreferencesViewCfg, .view = &args->window->preferences_view,
               .width = args->width, .height = args->height, .system_scale = args->system_scale);
}

void gui_window_preferences_resize(const GuiWindowWidthCfg *args)
{
    window_frames_taken();
    window_preferences_resize_called(args);
    window_frames_given();
}

static void window_preferences_hits_called(const GuiWindowHitsCfg *args)
{
    EMBED_CALL(gui_preferences_view.hits, GuiPreferencesViewCfg, .view_read = &args->window->preferences_view,
               .hits = args->hits);
}

void gui_window_preferences_hits(const GuiWindowHitsCfg *args)
{
    window_frames_taken();
    window_preferences_hits_called(args);
    window_frames_given();
}

static unsigned int window_preferences_hit_called(const GuiWindowInputCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_table.preferences_hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return EMBED_CALL(gui_chrome.hit_of, GuiChromeCfg, .hits_read = &hits, .x = args->input->x, .y = args->input->y);
}

unsigned int gui_window_preferences_hit(const GuiWindowInputCfg *args)
{
    window_frames_taken();
    const unsigned int answer = window_preferences_hit_called(args);
    window_frames_given();
    return answer;
}

static void window_preferences_draw_called(const GuiWindowCfg *args)
{
    EMBED_CALL(gui_preferences_view.draw, GuiPreferencesViewCfg, .view = &args->window->preferences_view);
}

void gui_window_preferences_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_preferences_draw_called(args);
    window_frames_given();
}

static void window_preferences_close_called(const GuiWindowCfg *args)
{
    if (args->window->preferences_view.preferences.displayed)
    {
        EMBED_CALL(window_preferences_toggle, GuiWindowCtx, .window = args->window);
    }
}

void gui_window_preferences_close(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_preferences_close_called(args);
    window_frames_given();
}

static void window_preferences_given_called(const GuiWindowCfg *args)
{
    EMBED_CALL(gui_preferences_view.given, GuiPreferencesViewCfg, .view = &args->window->preferences_view);
}

void gui_window_preferences_given(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_preferences_given_called(args);
    window_frames_given();
}

// The profiler's commands. Profile File runs the Python file in the editor under the profiler, here
// or on another machine, and Stop Profiling stops it. The Profile pane's rows open a function's file, and zoom in and
// out

// the profiler's commands that the window runs here
static const char *const s_window_profile_commands[] = {
    "profile", "profile-remote", "stop-profile", "profile-open", "profile-zoom", "profile-zoom-out", "profile-whole"};

// The Profile pane shown at the work's foot where it is not
EMBED_INLINE void window_profile_shown(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "profile");
    // the tools are fewer than an int counts
    if ((tool < g_tools_count) && (window->chrome.side_menu.foot != (int)tool))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
    }
    window->pending = 1;
}

// The file in the editor profiled, on the machine that `key` names as `user@host:folder` where it is not NULL. 1
// where the profile began, else 0 with a notice that tells why
EMBED_INLINE int window_profile_started(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char path[PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    if (!EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window, .value_out = path, .row_out = &row))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("profile.no-file"), .failed = 1});
        return 0;
    }
    char language[NAME_MAX_LEN];
    if (!EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = language) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = language, .other = "python", .cap = 8ULL}))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("profile.python-only"), .failed = 1});
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int started = EMBED_CALL(cli_profile_pane.start, CliProfilePaneCfg, .root = command_line_root(), .path = path,
                                   .remote = args->key, .err_msg = &err_msg);
    if (!started)
    {
        (void)mmgr_line_finish(&err_msg);
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
    }
    EMBED_CALL(window_profile_shown, GuiWindowCtx, .window = window);
    return started;
}

// A function of the Profile pane, which `words`, `count` of them, name, opened at its line. 1, or 0 with a notice that
// tells why
EMBED_INLINE int window_profile_opened(const GuiWindowCtx *args)
{
    CliProfilePaneRow row;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_profile_pane.function, CliProfilePaneCfg, .words = args->words, .count = args->count,
                    .row = &row, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
        return 0;
    }
    if (!row.placed)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("profile.file-outside"), .failed = 1});
        return 0;
    }
    const Position place = {row.line, 0ULL};
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = row.path, .place = &place);
    return 1;
}

static int window_profile_is(const GuiWindowCtx *args)
{
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_window_profile_commands,
                      .count = sizeof(s_window_profile_commands) / sizeof(s_window_profile_commands[0]));
}

static int window_profile_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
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
            notice_post(&(NoticesCfg){.text = command_line_message("profile.not-running"), .failed = 1});
            return 2;
        }
        EMBED_CALL(cli_profile_pane.stop, CliProfilePaneCfg, .root = command_line_root());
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
    char why[ERR_MSG_MAX_LEN];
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
        EMBED_CALL(cli_profile_pane.whole, CliProfilePaneCfg, .root = command_line_root());
    }
    if (!done)
    {
        (void)mmgr_line_finish(&err_msg);
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
        return 2;
    }
    EMBED_CALL(window_profile_shown, GuiWindowCtx, .window = window);
    return 1;
}

// R2d, the skeleton editor and the game editor of reddo2d, started on a file. R2d is a program of its
// own with its own window. It reads and writes the file itself, and keeps its own undo. Tab starts it beside the
// program of tab and lets it go: no link joins the two

// The path of r2d, beside the program of tab, into `path`, sized for PATH_MAX_LEN. 1, or 0 where it does not fit
static int window_r2d_program(char *path)
{
    if (!EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = path,
                    .capacity_bytes = PATH_MAX_LEN))
    {
        return 0;
    }
    const unsigned long long folder =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}), .set = "/\\");
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    line.at = folder;
    mmgr_line_put(&line, "r2d");
    mmgr_line_put(&line, g_system_facts.program_end);
    return mmgr_line_finish(&line) != 0ULL;
}

static int window_r2d_started(const GuiWindowCtx *args)
{
    const char *const root = command_line_root();
    char program[PATH_MAX_LEN];
    // r2d opens at the width of the window of tab
    char pixels[16];
    VerbaLinea wide = mmgr_line_over(pixels, sizeof(pixels));
    mmgr_line_decimal(&wide, args->window->frame.width, 1u);
    (void)mmgr_line_finish(&wide);
    const PlatformSetting settings[2u] = {{"ORIOR_ROOT", root}, {"ORIOR_R2D_WIDTH", pixels}};
    const char *const words[3u] = {program, args->name, NULL};
    unsigned int id = 0u;
    // r2d starts outside the job of tab, which ends each process in it, and thus r2d runs on after tab lets it go
    const int started = (root != NULL) && window_r2d_program(program) &&
                        EMBED_CALL(words_id_internal.started_outside, WordsIdCtx, .words = words, .id = &id,
                                   .settings = settings, .count = 2u);
    if (!started)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window-notice.cannot-open-file"), .failed = 1});
    }
    return started;
}

// The View menu's switches and tool views, the breakpoints and the debugger, the marks, the print and
// the PDF of a TeX file. Also the line history, the workspace's folders, the clone of a repository, the trust and the
// jobs.

// The View menu's switches and tool views. A switch takes `on` or `off` as its word, and turns from where it is
// without one. It goes into its setting and takes effect at once. A tool view opens the side_menu tool it names. It
// closes the tool where the tool shows.
//
// The place of the side_menu tool named `name`, the count where none is
static unsigned int window_tool_named(const GuiWindowCtx *args)
{
    return EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = args->name);
}

// the switch's next state from its word and where it is `on`
static int window_switch_next(const GuiWindowCtx *args)
{
    return EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words, .count = args->count,
                      .on = args->on);
}

static void window_hints_want(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window;
    servers_panels_hints_want(&(ServersPanelsCfg){.hints = (window->type_hints ? HINTS_TYPES : 0u) |
                                                           (window->parameter_hints ? HINTS_PARAMETERS : 0u)});
}

// whether `name` is one of the View menu's commands the window runs here
static int window_view_is(const GuiWindowCtx *args)
{
    static const char *const s_view_switches[] = {
        "edit-view",     "run-view",      "debug-view",       "profile-view",       "containers-view",
        "database-view", "comms-view",    "pane-open",        "pane-show",          "float",
        "solo",          POOL_BUDGET_KEY, "find-slow-plugin", GUI_WINDOW_SCHEME_KEY};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_view_switches,
                      .count = sizeof(s_view_switches) / sizeof(s_view_switches[0]));
}

// the main window's tool by the words: a tool by its name, `jobs` the Runs tool, `window` no name. With no name it is
// the tool in the side, else the tool in the panel. The count where none is
EMBED_INLINE unsigned int window_solo_named(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const char *const word = (args->count != 0u) ? args->words[0] : "";
    if ((args->count != 0u) && !EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "window"))
    {
        const int jobs = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "jobs");
        return EMBED_CALL(window_tool_named, GuiWindowCtx, .name = jobs ? "runs" : word);
    }
    // the tools displayed are among the tools
    if ((window->chrome.side_menu.displayed >= 0) && !window->chrome.side_menu.collapsed)
    {
        return (unsigned int)window->chrome.side_menu.displayed;
    }
    if (window->chrome.side_menu.foot >= 0)
    {
        return (unsigned int)window->chrome.side_menu.foot;
    }
    return window->terminal.panel.open ? EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "terminal")
                                       : g_tools_count;
}

// The editor given its room back, and the side free to collapse at rest again
EMBED_INLINE void window_solo_ended(const GuiWindowCtx *args)
{
    args->window->chrome.sides.held = 0;
    EMBED_CALL(frame_displayed.solo, FrameDisplayedCfg, .frame = &args->window->frame, .displayed = FRAME_SOLO_OFF);
    // a slide under way takes stages made from the frame as it is now
    args->window->chrome.stages_stale = 1;
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = args->window);
    args->window->pending = 1;
}

// View, Show Only a Tool Window. The tool takes the whole inside, and the editor gets no room. A side tool's pane then
// stays. The command again for the same tool, or with no word, gives the editor its room back.
//
// With the word `window`, the tool floats in a window of its own, and the main window minimizes
static int window_solo_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int alone =
        ((args->count != 0u) && EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "window")) ||
        ((args->count > 1u) && EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "window"));
    const int worded =
        (args->count != 0u) && !EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "window");
    if (!alone && !worded && (window->frame.solo != FRAME_SOLO_OFF))
    {
        EMBED_CALL(window_solo_ended, GuiWindowCtx, .window = window);
        return 1;
    }
    const unsigned int named =
        EMBED_CALL(window_solo_named, GuiWindowCtx, .window_read = window, .words = args->words, .count = args->count);
    const int terminal =
        (named < g_tools_count) && EMBED_CALL(window_is, GuiWindowCtx, .name = g_tools[named].name, .key = "terminal");
    if ((named == g_tools_count) || g_tools[named].menu ||
        ((EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_tools[named].name) == NULL) && !terminal))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("view.tool-window-needed"), .failed = 1});
        return 1;
    }
    // the part that the tool's pane is in, as the tool docks; the terminal is in the panel at the foot
    const unsigned int dock =
        EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &window->chrome.side_menu, .at = named);
    const int left = dock == TOOL_DOCK_LEFT;
    int region = left ? FRAME_SOLO_SIDE : FRAME_SOLO_FOOT;
    region = (dock == TOOL_DOCK_RIGHT) ? FRAME_SOLO_RIGHT : region;
    // the tools' count is far inside what an int represents
    const int floated = window->floated_tool == (int)named;
    const int shown =
        !floated && (left ? ((window->chrome.side_menu.displayed == (int)named) && !window->chrome.side_menu.collapsed)
                          : EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = named));
    const int again = !alone && (window->frame.solo == region) && shown;
    if (window->frame.solo != FRAME_SOLO_OFF)
    {
        EMBED_CALL(window_solo_ended, GuiWindowCtx, .window = window);
    }
    if (again)
    {
        return 1;
    }
    if (alone)
    {
        if (!floated)
        {
            EMBED_CALL(window_floated_set, GuiWindowCtx, .window = window, .at = named);
        }
        window->minimized_asked += 1u;
        return 1;
    }
    // the tool comes back from its own window, and shows in the main window where it does not
    if (floated)
    {
        EMBED_CALL(window_floated_set, GuiWindowCtx, .window = window, .at = g_tools_count);
    }
    if (!EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = named) ||
        (left && window->chrome.side_menu.collapsed))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = named);
    }
    window->chrome.sides.held = region == FRAME_SOLO_SIDE;
    EMBED_CALL(frame_displayed.solo, FrameDisplayedCfg, .frame = &window->frame, .displayed = region);
    window->chrome.stages_stale = 1;
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    window->pending = 1;
    return 1;
}

// View, Memory Budget. The window's pool takes the MiB of the first word at the next start, and the setting holds them.
// With no word, the window asks for one. A number past the bounds is a refusal that names the bounds
static int window_budget_run(const GuiWindowCtx *args)
{
    if (args->count == 0u)
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = args->window, .name = args->name);
    }
    const char *const word = args->words[0];
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long mib =
        text_text_number(&(TextAtSizeCfg){.text = word, .at = 0ULL, .size = size, .end = &end});
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea said = {text, sizeof(text), 0ULL};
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
        return 1;
    }
    char value[24];
    VerbaLinea number = {value, sizeof(value), 0ULL};
    mmgr_line_decimal(&number, mib, 1u);
    (void)mmgr_line_finish(&number);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = POOL_BUDGET_KEY, .value = value);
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

// the most plugins that the notice of Find the Slow Plugin names
#define WINDOW_SLOW_PLUGINS_NAMED 5u

// View, Find the Slow Plugin. A notice names the plugins whose code took the most milliseconds since orior started,
// slowest first. The records go on a temporary cell, which the call gives back before it returns
static int window_slow_plugins_run(void)
{
    const unsigned long long bytes = (unsigned long long)CLI_SCRIPTS_TIMED * sizeof(CliScriptsTimed);
    // Explicit cast reads the temporary cell as the records of time
    CliScriptsTimed *const timed = (CliScriptsTimed *)g_platform_guard->temporary_buf_alloc(bytes, g_view_owner);
    unsigned long long untimed = 0ULL;
    const unsigned int count =
        (timed != NULL) ? EMBED_CALL(cli_scripts.timed, CliScriptsCfg, .timed_out = timed, .untimed_out = &untimed)
                        : 0u;
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea said = {text, sizeof(text), 0ULL};
    mmgr_line_put(&said, command_line_message((count != 0u) ? "view.slow-plugins" : "view.slow-plugins-none"));
    const unsigned int named = (count < WINDOW_SLOW_PLUGINS_NAMED) ? count : WINDOW_SLOW_PLUGINS_NAMED;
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

// the View menu's commands with their `words`, `count` of them: 1 where one ran, 0 where `name` is none of them
static int window_view_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_SCHEME_KEY))
    {
        // A scheme that the reader names takes the place of the system's. With no word, the scheme that shows turns
        // to the other. A word that names no scheme is a refusal
        const int named = args->count != 0u;
        const int light = named ? EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "light")
                                : (window_scheme(window) == SCHEME_DARK);
        if (named && !light && !EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "dark"))
        {
            return 0;
        }
        window->scheme_chosen = light ? SCHEME_LIGHT : SCHEME_DARK;
        window->scheme_follows = 0;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_SCHEME_KEY, .value = light ? "light" : "dark");
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_SCHEME_SYSTEM_KEY, .value = "false");
        (void)EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = GUI_WINDOW_SCHEME_SYSTEM_KEY,
                         .value = "false");
        EMBED_CALL(window_scheme_apply, GuiWindowCtx, .window = window);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "find-slow-plugin"))
    {
        return window_slow_plugins_run();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = POOL_BUDGET_KEY))
    {
        return EMBED_CALL(window_budget_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                          .count = args->count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "solo"))
    {
        return EMBED_CALL(window_solo_run, GuiWindowCtx, .window = window, .words = args->words, .count = args->count);
    }
    // A tool by its name, the first word, in a window of its own, `jobs` the Runs tool. With no word it is the tool in
    // the side, else the tool in the panel. The floated tool goes back to the main window as the command names it
    // again. It also goes back to a command with no word and no tool in the main window.
    //
    // The word `work` floats the view over the editor, and `preview` the preview. Each goes back as the command names
    // it again
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "float"))
    {
        const char *const word = (args->count != 0u) ? args->words[0] : "";
        const unsigned int part =
            EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "work")
                ? GUI_FLOATED_WORK
                : (EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "preview") ? GUI_FLOATED_PREVIEW
                                                                                       : GUI_FLOATED_TOOL);
        if (part != GUI_FLOATED_TOOL)
        {
            EMBED_CALL(window_floated_part_set, GuiWindowCtx, .window = window,
                       .at = (window->floated_part == part) ? GUI_FLOATED_TOOL : part);
            return 1;
        }
        const int jobs = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "jobs");
        unsigned int named = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = jobs ? "runs" : word);
        if ((args->count == 0u) && (window->chrome.side_menu.displayed >= 0))
        {
            // the tool displayed is among the tools
            named = (unsigned int)window->chrome.side_menu.displayed;
        }
        else if ((args->count == 0u) && (window->chrome.side_menu.foot >= 0))
        {
            // the tool in the panel is among the tools
            named = (unsigned int)window->chrome.side_menu.foot;
        }
        else if ((args->count == 0u) && (window->floated_tool >= 0))
        {
            // the floated tool is among the tools
            named = (unsigned int)window->floated_tool;
        }
        // a tool floats with its pane, or the terminal with its tabs and screens
        if ((named == g_tools_count) || g_tools[named].menu ||
            ((EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_tools[named].name) == NULL) &&
             !EMBED_CALL(window_is, GuiWindowCtx, .name = g_tools[named].name, .key = "terminal")))
        {
            notice_post(&(NoticesCfg){.text = command_line_message("view.tool-window-needed"), .failed = 1});
            return 1;
        }
        // the tools' count is far inside what an int represents
        const int back = window->floated_tool == (int)named;
        EMBED_CALL(window_floated_set, GuiWindowCtx, .window = window, .at = back ? g_tools_count : named);
        return 1;
    }
    // A tool by its name, the first word. Open a Pane shows it, and Show or Hide a Pane turns it as the second word
    // asks. A tool that already is as asked stays
    const int open = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "pane-open");
    if (open || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "pane-show"))
    {
        const unsigned int named =
            (args->count != 0u) ? EMBED_CALL(window_tool_named, GuiWindowCtx, .name = args->words[0]) : g_tools_count;
        if (args->count == 0u)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        if ((named == g_tools_count) || g_tools[named].menu)
        {
            notice_post(&(NoticesCfg){.text = command_line_message("view.tool-window-needed"), .failed = 1});
            return 0;
        }
        const int shown = EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = named);
        const int wanted = open || EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words + 1,
                                              .count = args->count - 1u, .on = shown);
        if (wanted != shown)
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = named);
        }
        return 1;
    }
    // a tool view: the tool whose command is `name`
    unsigned int at = 0u;
    while ((at < g_tools_count) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = g_tools[at].command, .other = name, .cap = LABEL_MAX_LEN}))
    {
        at += 1u;
    }
    if (at == g_tools_count)
    {
        return 0;
    }
    EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
    return 1;
}

// The displayed view's file under the tree into `value_out`, sized for PATH_MAX_LEN, and its cursor's line from 0
// into `row`. 1, or 0 where the window shows no file's view
static int window_displayed_place(const GuiWindowCtx *args)
{
    const int displayed = editor_view_displayed();
    const ViewFrame *const frame = args->window_read->editor.frame;
    // the view displayed is among the views where it is not negative
    if ((displayed < 0) || (frame == NULL) ||
        !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = args->value_out}))
    {
        return 0;
    }
    *args->row_out = frame->cursor.line;
    return 1;
}

// The breakpoints' JSON written to the tree's file `name` where `on`, else read from it in place of the table's. 1, or
// 0 with why into `value_out`, sized for ERR_MSG_MAX_LEN. The text is in a cell of the temporary tier for this
// call alone
EMBED_INLINE int window_breakpoints_filed(const GuiWindowCtx *args)
{
    VerbaLinea err_msg = {args->value_out, ERR_MSG_MAX_LEN, 0ULL};
    const char *const root = command_line_root();
    char full[PATH_MAX_LEN];
    if ((root == NULL) || !EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = root, .relative = args->name,
                                      .joined = full, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        return 0;
    }
    if (args->on)
    {
        // a quote can double each text, and each breakpoint and file has its own marks
        const unsigned long long one =
            (2ULL * (PATH_MAX_LEN + CLI_BREAKPOINT_CONDITION + CLI_BREAKPOINT_HITS + CLI_BREAKPOINT_LOG)) + 96ULL;
        const unsigned long long bytes = ((unsigned long long)cli_breakpoints_count() * one) + 16ULL;
        char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_view_owner);
        VerbaLinea json = {text, bytes, 0ULL};
        if (text != NULL)
        {
            EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &json);
        }
        const unsigned long long length = (text != NULL) ? mmgr_line_finish(&json) : 0ULL;
        const int written =
            (length != 0ULL) && EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                           .path = full, .bytes = text, .size = length);
        g_platform_guard->buf_release(text, g_view_owner);
        if (!written)
        {
            command_line_message_put(&(MessageCfg){.id = "window-runs.cannot-write",
                                                   .out = &err_msg,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){args->name},
                                                   .count = 1u});
            (void)mmgr_line_finish(&err_msg);
        }
        return written;
    }
    unsigned long long size = 0ULL;
    // the file's bytes read as its text
    char *const text = (char *)EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                          .size_pointer = &size, .owner = g_view_owner);
    const int read = (text != NULL) && EMBED_CALL(cli_breakpoints.read, CliBreakpointsCfg, .text = text, .size = size,
                                                  .err_msg = &err_msg);
    // A tree with no top returns above, and the read gives no reason of its own. Thus the reason is empty here
    if ((text == NULL) && (err_msg.at == 0ULL)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        command_line_message_put(&(MessageCfg){.id = "requests-ready.cannot-read",
                                               .out = &err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
    }
    (void)mmgr_line_finish(&err_msg);
    g_platform_guard->buf_release(text, g_view_owner);
    return read;
}

// The breakpoint commands with their `words`, `count` of them. Toggle Breakpoint turns one at the cursor's line. Edit
// Breakpoint and Add Logpoint set one at a file's line, counted from 1, with its condition, hit count and
// message. Remove Breakpoint takes one out. Export and Import Breakpoints write and read their JSON at a file of the
// tree, breakpoints.json at its top where the words name none. 1 where `name` is one of them
static int window_breakpoint_run(const GuiWindowCtx *args)
{
    const char *const name = args->name;
    const char *const *const words = args->words;
    const unsigned int count = args->count;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int done = 1;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint"))
    {
        char path[PATH_MAX_LEN];
        unsigned long long row = 0ULL;
        if (!EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = args->window, .value_out = path,
                        .row_out = &row))
        {
            return 1;
        }
        // a line of a file is far inside what an unsigned int counts
        done = EMBED_CALL(cli_breakpoints.toggle, CliBreakpointsCfg, .path = path, .line = (unsigned int)row,
                          .err_msg = &err_msg) >= 0;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-edit") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "add-logpoint") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-remove"))
    {
        const char *stop = NULL;
        const unsigned long long line =
            (count >= 2u) ? cellul.to_ulong(&(TransfiguroCfg){.src = words[1], .end = &stop}) : 0ULL;
        // the whole word is the number, as Attach to Process reads its process's
        const int placed = (stop != NULL) && (stop != words[1]) && (*stop == '\0') && (line > 0ULL);
        if (!placed)
        {
            notice_post(&(NoticesCfg){.text = command_line_message("window-runs.type-file-path-line"), .failed = 1});
            return 1;
        }
        // the words' line counts from 1, and a line of a file is far inside what an unsigned int counts
        const unsigned int at = (unsigned int)(line - 1ULL);
        const int message = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "add-logpoint");
        if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-remove"))
        {
            // a line with no breakpoint has none to take out, and that is no failure
            (void)EMBED_CALL(cli_breakpoints.remove, CliBreakpointsCfg, .path = words[0], .line = at,
                             .err_msg = &err_msg);
        }
        else
        {
            done = EMBED_CALL(cli_breakpoints.set, CliBreakpointsCfg, .path = words[0], .line = at,
                              .condition = (!message && (count > 2u)) ? words[2] : "",
                              .hits = (!message && (count > 3u)) ? words[3] : "",
                              .log = message ? ((count > 2u) ? words[2] : "") : ((count > 4u) ? words[4] : ""),
                              .err_msg = &err_msg);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "export-breakpoints") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "import-breakpoints"))
    {
        done = EMBED_CALL(window_breakpoints_filed, GuiWindowCtx, .name = (count != 0u) ? words[0] : "breakpoints.json",
                          .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "export-breakpoints"),
                          .value_out = why);
        err_msg.at = done ? 0ULL : cellul.len(&(CatenaFinitaCfg){.src = why, .cap = sizeof(why)});
    }
    else
    {
        return 0;
    }
    if (!done)
    {
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL)
                                              ? why
                                              : command_line_message("window-notice.cannot-set-breakpoint"),
                                  .failed = 1});
    }
    args->window->pending = 1;
    return 1;
}

// the most texts of the Debug pane's options, its exceptions and the patterns that a step skips. Then the bytes of a
// list of the sessions or of the machine's processes
#define WINDOW_DEBUG_OPTION_TEXTS 48u
#define WINDOW_DEBUG_LISTED (1ULL << 20u)

typedef struct
{
    const Json *json;
    unsigned int node;
    const char *name;
} WindowRunsJsonCtx;

// the member `name` of the object `node` of `json` as a whole number, 0 where it is no number
EMBED_INLINE unsigned long long window_json_whole(const WindowRunsJsonCtx *args)
{
    const unsigned int member = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                           .object = args->node, .name = args->name);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = member,
                    .type = CFG_JSON_NUMBER))
    {
        return 0ULL;
    }
    return cellul.to_ulong(&(TransfiguroCfg){.src = args->json->text + args->json->node[member].text});
}

// The session that the JSON object `value` starts. The session stops at the tree's breakpoints and the Debug pane's
// exceptions. It steps as the pane's Stepping says, and sends its events to the Debug pane, which shows.
//
// The session's number goes into `row_out` where that is not NULL. 1, or 0 with a notice that tells why the session
// did not start. The request's JSON is in a cell of the temporary tier for this call alone. The pane keeps `value` for
// Restart, except where `on` says that the session attaches below one that the reader began
static int window_debug_begin(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    // the breakpoints' JSON, the start and the options around them: a quote can double each text
    const unsigned long long one =
        (2ULL * (PATH_MAX_LEN + CLI_BREAKPOINT_CONDITION + CLI_BREAKPOINT_HITS + CLI_BREAKPOINT_LOG)) + 96ULL;
    const unsigned long long options = 2ULL * WINDOW_DEBUG_OPTION_TEXTS * (NAME_MAX_LEN + 3u);
    const unsigned long long bytes = ((unsigned long long)cli_breakpoints_count() * one) +
                                     cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = ERR_MSG_MAX_LEN}) +
                                     options + 256ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_view_owner);
    if (text == NULL)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("debug.no-memory"), .failed = 1});
        return 0;
    }
    VerbaLinea request = {text, bytes, 0ULL};
    mmgr_line_put(&request, "{\"start\":");
    mmgr_line_put(&request, args->value);
    mmgr_line_put(&request, ",\"options\":{\"breakpoints\":");
    EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &request);
    EMBED_CALL(debug_pane_commands.options, DebugPaneCommandCfg, .out = &request);
    mmgr_line_put(&request, "}}");
    const unsigned long long length = mmgr_line_finish(&request);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // what the session is, its number first; a long list of its filters cuts off its end, which the call does not read
    char started[ERR_MSG_MAX_LEN];
    VerbaLinea out = {started, sizeof(started), 0ULL};
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    // The cell takes the breakpoints, the options and the start whole, and each start is shorter than the length's
    // cap. Thus the request always fits
    const unsigned int root = (length != 0ULL) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                                  ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = text, .size = length, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &err_msg, .owner = g_view_owner)
                                  : JSON_NONE;
    const int begun =
        (root != JSON_NONE) &&
        EMBED_CALL(debug_root.start, DebugRootCfg, .root = command_line_root(), .json = &json,
                   .start = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                       .object = root, .name = "start"),
                   .options = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                         .object = root, .name = "options"),
                   .sink = EMBED_CALL(debug_pane_view.sink, DebugPaneViewCfg, .root = command_line_root()), .out = &out,
                   .err_msg = &err_msg);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    g_platform_guard->buf_release(text, g_view_owner);
    if (!begun)
    {
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL)
                                              ? why
                                              : command_line_message("window-notice.debug-not-started"),
                                  .failed = 1});
        return 0;
    }
    // the session's number follows `{"id":`, the first member that its record writes
    if ((args->row_out != NULL) && (out.at > 6ULL))
    {
        started[(out.at < sizeof(started)) ? out.at : (sizeof(started) - 1u)] = '\0';
        *args->row_out = cellul.to_ulong(&(TransfiguroCfg){.src = started + 6});
    }
    if (!args->on)
    {
        EMBED_CALL(debug_pane_bar.started, DebugPaneBarCfg, .root = command_line_root(), .start = args->value);
    }
    EMBED_CALL(window_debug_shown, GuiWindowCtx, .window = window, .at = DEBUG_VIEW_FRAMES);
    return 1;
}

// The Debug pane shown at the work's foot where it is not, with its view `at` on display
static void window_debug_shown(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "debug");
    // the tools are fewer than an int counts
    // the side menu always has its debug tool
    if ((tool < g_tools_count) && (window->chrome.side_menu.foot != (int)tool)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
    }
    EMBED_CALL(debug_pane_view.view_set, DebugPaneViewCfg, .view = args->at);
    window->pending = 1;
}

// The session that Debug File with Its C started, whose native code a session of its own attaches to once the session
// reports its process. 0 for none
static unsigned long long s_window_debug_mixed;

// The file `name` of the tree, or the displayed view's where it is NULL, debugged in a session of its language. Record
// and Debug File records the run as it goes, where `key` is `record`. Debug File with Its C, where `on` is 1, also
// attaches to the native code of its process. 1 where the session began, else 0 with a notice that tells why
static int window_debug_started(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char path[PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    VerbaLinea named = {path, sizeof(path), 0ULL};
    if (args->name != NULL)
    {
        mmgr_line_put(&named, args->name);
    }
    if (((args->name != NULL) && (mmgr_line_finish(&named) == 0ULL)) ||
        ((args->name == NULL) &&
         !EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window, .value_out = path, .row_out = &row)))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("debug.no-file"), .failed = 1});
        return 0;
    }
    char language[NAME_MAX_LEN];
    if (!EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = language))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("debug.no-plugin"), .failed = 1});
        return 0;
    }
    const int record =
        (args->key != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = args->key, .other = "record", .cap = 8ULL});
    if ((record || args->on) && !cellul.eq(&(CatenaFinitaCfg){.src = language, .other = "python", .cap = 8ULL}))
    {
        notice_post(&(NoticesCfg){.text = record ? command_line_message("window-notice.record-debug-python")
                                                 : command_line_message("window-notice.debug-c-python"),
                                  .failed = 1});
        return 0;
    }
    char start[(2ULL * PATH_MAX_LEN) + (2ULL * NAME_MAX_LEN) + 64ULL];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, record ? "{\"type\":\"record\",\"path\":" : "{\"type\":\"file\",\"path\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &object, .text = path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)}));
    mmgr_line_put(&object, ",\"language\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &object, .text = language,
               .length = cellul.len(&(CatenaFinitaCfg){.src = language, .cap = sizeof(language)}));
    mmgr_line_ch(&object, '}');
    unsigned long long session = 0ULL;
    const int begun =
        (mmgr_line_finish(&object) != 0ULL) &&
        EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = window, .value = start, .row_out = &session);
    s_window_debug_mixed = (begun && args->on) ? session : s_window_debug_mixed;
    return begun;
}

// The session that Debug File with Its C started, followed until it reports its process. Then a session of its own
// attaches to the native code of that process, and the call follows it no more. The call also lets go a session that
// ended before it reported one
static void window_debug_mixed_follow(const GuiWindowCtx *args)
{
    if (s_window_debug_mixed == 0ULL)
    {
        return;
    }
    char *const listed = g_platform_guard->temporary_buf_alloc(WINDOW_DEBUG_LISTED, g_view_owner);
    if (listed == NULL)
    {
        return;
    }
    VerbaLinea out = {listed, WINDOW_DEBUG_LISTED, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    debug_sessions(&(DebugOutErrMsgIdStepCfg){.out = &out, .err_msg = &err_msg});
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = mmgr_line_ok(&out)
                                  ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = listed, .size = out.at, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &err_msg, .owner = g_view_owner)
                                  : JSON_NONE;
    int found = 0;
    unsigned long long process = 0ULL;
    for (unsigned int at = 0u;
         (root != JSON_NONE) && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                            .array = root, .index = at) != JSON_NONE);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                            .array = root, .index = at);
        if (EMBED_CALL(window_json_whole, WindowRunsJsonCtx, .json = &json, .node = one, .name = "id") ==
            s_window_debug_mixed)
        {
            found = 1;
            process = EMBED_CALL(window_json_whole, WindowRunsJsonCtx, .json = &json, .node = one, .name = "process");
        }
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    g_platform_guard->buf_release(listed, g_view_owner);
    if (!found)
    {
        s_window_debug_mixed = 0ULL;
        return;
    }
    if (process == 0ULL)
    {
        return;
    }
    char start[160];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, "{\"type\":\"process\",\"pid\":");
    mmgr_line_decimal(&object, process, 1u);
    mmgr_line_put(&object, ",\"language\":\"c\",\"parent\":");
    mmgr_line_decimal(&object, s_window_debug_mixed, 1u);
    mmgr_line_ch(&object, '}');
    s_window_debug_mixed = 0ULL;
    // the 160 bytes hold the object's 60 and two numbers of 20 digits at most
    if (mmgr_line_finish(&object) != 0ULL) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        (void)EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = args->window, .value = start, .row_out = NULL,
                         .on = 1);
    }
}

// Attach to Process: with no words, a menu of the machine's processes at the editor's top, a row each, which attaches
// to its process. With a number, a session of `language` attaches to that process. The language is Python where the
// words name none and the process's program is Python, else C. 1, or 0 where the session did not start
EMBED_INLINE int window_attach_process(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char *const listed = g_platform_guard->temporary_buf_alloc(WINDOW_DEBUG_LISTED, g_view_owner);
    if (listed == NULL)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window-runs.window-cannot-get-memory"), .failed = 1});
        return 0;
    }
    VerbaLinea out = {listed, WINDOW_DEBUG_LISTED, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    debug_processes(&(DebugOutErrMsgIdStepCfg){.out = &out, .err_msg = &err_msg});
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = mmgr_line_ok(&out)
                                  ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = listed, .size = out.at, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &err_msg, .owner = g_view_owner)
                                  : JSON_NONE;
    unsigned long long wanted = 0ULL;
    const char *end = NULL;
    if (args->count != 0u)
    {
        wanted = cellul.to_ulong(&(TransfiguroCfg){.src = args->words[0], .end = &end});
    }
    char language[NAME_MAX_LEN] = "c";
    if (args->count == 0u)
    {
        menus_own_begin();
    }
    for (unsigned int at = 0u;
         (root != JSON_NONE) && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                            .array = root, .index = at) != JSON_NONE);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                            .array = root, .index = at);
        const unsigned long long pid =
            EMBED_CALL(window_json_whole, WindowRunsJsonCtx, .json = &json, .node = one, .name = "pid");
        unsigned long long name_length = 0ULL;
        const char *const program =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = one, .name = "name"),
                       .length_pointer = &name_length);
        if (args->count == 0u)
        {
            // the row's label is the process's number, then its program's name; its word is the number
            char label[NAME_MAX_LEN + 32u];
            VerbaLinea line = {label, sizeof(label), 0ULL};
            char number[32];
            VerbaLinea numbered = {number, sizeof(number), 0ULL};
            mmgr_line_decimal(&numbered, pid, 1u);
            (void)mmgr_line_finish(&numbered);
            mmgr_line_put(&line, number);
            mmgr_line_put(&line, "  ");
            mmgr_line_put_n(&line, (program != NULL) ? program : "", name_length);
            (void)mmgr_line_finish(&line);
            menus_own_row(
                &(MenusCfg){.item = &(CommandLineItem){label, "attach-process", "", number, "", "", 0, 0, 0, 0, 0u}});
        }
        else if ((pid == wanted) && (program != NULL) &&
                 cellul.has(&(CatenaFinitaCfg){
                     .src = program, .cap = name_length, .other = "python", .other_cap = sizeof("python"), .ci = 1}))
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = language, .src = "python", .cap = sizeof(language)});
        }
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    g_platform_guard->buf_release(listed, g_view_owner);
    if (args->count == 0u)
    {
        if (menus_own_count() == 0u)
        {
            notice_post(&(NoticesCfg){.text = command_line_message("debug.no-process"), .failed = 1});
            return 0;
        }
        menus_own_open(&(MenusCfg){.rows = NULL,
                                   .count = menus_own_count(),
                                   .place = MENU_PLACE_POINT,
                                   .x = window->frame.editor.x,
                                   .y = window->frame.editor.y});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return 1;
    }
    // the read of the number always sets its end
    if ((end == NULL) || (end == args->words[0]) || (*end != '\0')) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/6
    {
        notice_post(&(NoticesCfg){.text = command_line_message("debug.process-id-needed"), .failed = 1});
        return 0;
    }
    char start[64u + NAME_MAX_LEN * 2u];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, "{\"type\":\"process\",\"pid\":");
    mmgr_line_put(&object, args->words[0]);
    mmgr_line_put(&object, ",\"language\":");
    const char *const chosen = (args->count > 1u) ? args->words[1] : language;
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &object, .text = chosen,
               .length = cellul.len(&(CatenaFinitaCfg){.src = chosen, .cap = NAME_MAX_LEN}));
    mmgr_line_ch(&object, '}');
    return (mmgr_line_finish(&object) != 0ULL) &&
           EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = window, .value = start, .row_out = NULL);
}

// Attach to Address: the words are host:port, then the folder of the tree on that machine. The session attaches to the
// debugger that listens at the address. The text after the last colon is the port where it is all digits, else the
// start has no port and the session says so. With no words, the box asks for them. 1, or 0 where the session did not
// start
EMBED_INLINE int window_attach_address(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (args->count == 0u)
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = "attach-address");
    }
    const char *const address = args->words[0];
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = address, .cap = PATH_MAX_LEN});
    const char *const colon = cellul.chr_last(&(CatenaFinitaCfg){.src = address, .cap = length, .byte = ':'});
    // the host is the text before the last colon, or the whole text where it has no colon
    const embed_word host_length = (colon != NULL) ? (embed_word)(colon - address) : length;
    const char *const port = (colon != NULL) ? (colon + 1) : "";
    const embed_word port_length = length - host_length - ((colon != NULL) ? 1u : 0u);
    // a port of the protocol has five digits at most
    const int port_given =
        (port_length != 0u) && (port_length <= 5u) &&
        (cellul.span(&(CatenaFinitaCfg){.src = port, .cap = port_length, .other = "0123456789"}) == port_length);
    char start[64u + (PATH_MAX_LEN * 2u)];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, "{\"type\":\"address\",\"host\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &object, .text = address,
               .length = host_length);
    if (port_given)
    {
        mmgr_line_put(&object, ",\"port\":");
        mmgr_line_put_n(&object, port, port_length);
    }
    if (args->count > 1u)
    {
        mmgr_line_put(&object, ",\"remote\":");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &object, .text = args->words[1],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->words[1], .cap = PATH_MAX_LEN}));
    }
    mmgr_line_ch(&object, '}');
    return (mmgr_line_finish(&object) != 0ULL) &&
           EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = window, .value = start, .row_out = NULL);
}

// whether `name` is one of the Run menu's sessions or the Debug pane's commands that window_debug_run takes
static int window_debug_is(const GuiWindowCtx *args)
{
    static const char *const s_sessions[] = {"debug",      "record",         "debug-mixed",
                                             "test-debug", "attach-process", "attach-address"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_sessions,
                      .count = sizeof(s_sessions) / sizeof(s_sessions[0])) ||
           (EMBED_CALL(debug_pane_bar.named, DebugPaneBarCfg, .name = args->name) < DEBUG_STEPS) ||
           EMBED_CALL(debug_pane_commands.command_is, DebugPaneCommandCfg, .name = args->name);
}

// The Run menu's sessions and the Debug pane's commands. Debug File, Record and Debug File and Debug File with Its C
// debug a file. A test's Debug debugs the test, and Attach to Process attaches to a process. The pane's own commands
// ask for their words where they have too few, then write to the pane's console, which shows. 1 where the command ran,
// 2 where its part refused it, and 0 where `name` is none of them
static int window_debug_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : NULL;
    int ran = 1;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "debug") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "record") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "debug-mixed"))
    {
        ran = EMBED_CALL(window_debug_started, GuiWindowCtx, .window = window, .name = first, .key = name,
                         .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "debug-mixed"));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "test-debug"))
    {
        if (first == NULL)
        {
            ran = EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        else
        {
            char start[64u + (2u * NAME_MAX_LEN)];
            VerbaLinea object = {start, sizeof(start), 0ULL};
            mmgr_line_put(&object, "{\"type\":\"test\",\"id\":");
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &object, .text = first,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = first, .cap = NAME_MAX_LEN}));
            mmgr_line_ch(&object, '}');
            ran = (mmgr_line_finish(&object) != 0ULL) &&
                  EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = window, .value = start, .row_out = NULL);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "attach-process"))
    {
        ran = EMBED_CALL(window_attach_process, GuiWindowCtx, .window = window, .words = args->words,
                         .count = args->count);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "attach-address"))
    {
        ran = EMBED_CALL(window_attach_address, GuiWindowCtx, .window = window, .words = args->words,
                         .count = args->count);
    }
    else if (EMBED_CALL(debug_pane_bar.named, DebugPaneBarCfg, .name = name) == DEBUG_STEP_RESTART)
    {
        // Restart stops the session followed, then begins the start that the pane keeps again. With no start kept,
        // the step gives the reason to the console
        DebugBarItem item;
        const int enabled =
            EMBED_CALL(debug_pane_bar.item, DebugPaneBarCfg, .at = DEBUG_STEP_RESTART, .item = &item) && item.enabled;
        if (!enabled)
        {
            ran = EMBED_CALL(debug_pane_bar.step_run, DebugPaneBarCfg, .root = command_line_root(), .name = name);
            EMBED_CALL(window_debug_shown, GuiWindowCtx, .window = window, .at = DEBUG_VIEW_CONSOLE);
        }
        else
        {
            char start[ERR_MSG_MAX_LEN];
            VerbaLinea kept = {start, sizeof(start), 0ULL};
            mmgr_line_put(&kept, EMBED_CALL(debug_pane_bar.start, DebugPaneBarCfg, .root = NULL));
            (void)mmgr_line_finish(&kept);
            // Stop acts only on a session that the pane follows
            (void)EMBED_CALL(debug_pane_bar.run, DebugPaneBarCfg, .root = command_line_root(), .at = DEBUG_STEP_STOP);
            ran = EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = window, .value = start, .row_out = NULL);
        }
    }
    else if (EMBED_CALL(debug_pane_bar.named, DebugPaneBarCfg, .name = name) < DEBUG_STEPS)
    {
        // a step of the Debug pane's bar, or the reason that it cannot act now in the pane's console
        ran = EMBED_CALL(debug_pane_bar.step_run, DebugPaneBarCfg, .root = command_line_root(), .name = name);
        if (!ran)
        {
            EMBED_CALL(window_debug_shown, GuiWindowCtx, .window = window, .at = DEBUG_VIEW_CONSOLE);
        }
    }
    else if (EMBED_CALL(debug_pane_commands.command_is, DebugPaneCommandCfg, .name = name))
    {
        if (args->count < EMBED_CALL(debug_pane_commands.least, DebugPaneCommandCfg, .name = name))
        {
            window->pending = 1;
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name) ? 1 : 2;
        }
        // Open Disassembly View with no session reads the cursor's line of the file on display
        char path[PATH_MAX_LEN];
        unsigned long long row = 0ULL;
        const int placed =
            EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window, .value_out = path, .row_out = &row);
        char whole[PATH_MAX_LEN];
        if (placed)
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = path, .value_out = whole);
        }
        // a line of a file is far inside an unsigned int
        ran = EMBED_CALL(debug_pane_commands.command, DebugPaneCommandCfg, .root = command_line_root(), .name = name,
                         .words = args->words, .count = args->count, .path = placed ? whole : NULL,
                         .line = (unsigned int)row);
        EMBED_CALL(window_debug_shown, GuiWindowCtx, .window = window, .at = DEBUG_VIEW_CONSOLE);
    }
    else
    {
        return 0;
    }
    window->pending = 1;
    return ran ? 1 : 2;
}

// The marked files' commands with their `words`, `count` of them. Mark File turns the displayed file's mark, and the
// tab's Mark File its file's. Move Up and Let Go move or let go a file's mark. Marked File 1 to 9 open the file at that
// place. Marked Files lists the marks in a menu at the editor's top, a row each, which opens its file. 1 where `name`
// is one of them
static int window_marks_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : NULL;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char path[PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-file") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-mark"))
    {
        const int named = (first != NULL) || EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window,
                                                        .value_out = path, .row_out = &row);
        if (named && (EMBED_CALL(cli_marks.toggle, CliMarksCfg, .path = (first != NULL) ? first : path,
                                 .err_msg = &err_msg) < 0))
        {
            notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL)
                                                  ? why
                                                  : command_line_message("window-notice.cannot-mark-file"),
                                      .failed = 1});
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-up") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-let-go"))
    {
        if (first != NULL)
        {
            (void)(EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-up")
                       ? EMBED_CALL(cli_marks.up, CliMarksCfg, .path = first, .err_msg = &err_msg)
                       : EMBED_CALL(cli_marks.let_go, CliMarksCfg, .path = first, .err_msg = &err_msg));
        }
        return 1;
    }
    // Marked File 1 to 9: the digit after `mark-` is the place, counted from 1
    if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "mark-", .cap = LABEL_MAX_LEN}) && (name[5] >= '1') &&
        (name[5] <= '9') && (name[6] == '\0'))
    {
        // the digit's place is 0 to 8, far inside what an unsigned int counts
        if (EMBED_CALL(cli_marks.at, CliMarksCfg, .at = (unsigned int)(name[5] - '1'), .path_out = path))
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = path, .place = NULL);
        }
        return 1;
    }
    if (!EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "marked-files"))
    {
        return 0;
    }
    if (cli_marks_count() == 0u)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("marks.none"), .failed = 0});
        return 1;
    }
    menus_own_begin();
    for (unsigned int at = 0u; EMBED_CALL(cli_marks.at, CliMarksCfg, .at = at, .path_out = path); at += 1u)
    {
        // the row's label is its place, counted from 1, then its path
        char label[PATH_MAX_LEN + 8u];
        VerbaLinea line = {label, sizeof(label), 0ULL};
        mmgr_line_decimal(&line, at + 1u, 1u);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, path);
        (void)mmgr_line_finish(&line);
        menus_own_row(&(MenusCfg){.item = &(CommandLineItem){label, "file-open", "", path, "", "", 0, 0, 0, 0, 0u}});
    }
    menus_own_open(&(MenusCfg){.rows = NULL,
                               .count = menus_own_count(),
                               .place = MENU_PLACE_POINT,
                               .x = window->frame.editor.x,
                               .y = window->frame.editor.y});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    return 1;
}

// Toggle Bookmark turns the bookmark of the displayed file's cursor line. Bookmarks… lists every bookmarked line of
// the tree in a menu at the editor's top, a row each, which opens its file at the line. 1 where `name` is one of them
static int window_bookmarks_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    char path[PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "bookmark"))
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        // a line of a file is far inside what an unsigned int counts
        if (EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window, .value_out = path,
                       .row_out = &row) &&
            (EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = path, .line = (unsigned int)row,
                        .err_msg = &err_msg) < 0))
        {
            (void)mmgr_line_finish(&err_msg);
            notice_post(&(NoticesCfg){.text = why, .failed = 1});
        }
        return 1;
    }
    if (!EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "bookmarks"))
    {
        return 0;
    }
    if (cli_bookmarks_count() == 0u)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("bookmarks.none"), .failed = 0});
        return 1;
    }
    menus_own_begin();
    unsigned int line = 0u;
    for (unsigned int at = 0u;
         EMBED_CALL(cli_bookmarks.at, CliBookmarksCfg, .at = at, .path_out = path, .line_out = &line); at += 1u)
    {
        // the row's label and its word are the path, a colon and the line from 1, which the open reads as its place
        char place[PATH_MAX_LEN + 16u];
        VerbaLinea placed = {place, sizeof(place), 0ULL};
        mmgr_line_put(&placed, path);
        mmgr_line_ch(&placed, ':');
        mmgr_line_decimal(&placed, (unsigned long long)line + 1ULL, 1u);
        (void)mmgr_line_finish(&placed);
        menus_own_row(&(MenusCfg){.item = &(CommandLineItem){place, "file-open", "", place, "", "", 0, 0, 0, 0, 0u}});
    }
    menus_own_open(&(MenusCfg){.rows = NULL,
                               .count = menus_own_count(),
                               .place = MENU_PLACE_POINT,
                               .x = window->frame.editor.x,
                               .y = window->frame.editor.y});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    return 1;
}

// Print and Print Here for the displayed file. Print opens the print's form over the editor, its path the file's own
// with .pdf after it where the form has none. Print Here prints with the form's settings, and a notice tells where the
// PDF went or why it failed. 1 where `name` is one of them
static int window_print_run(const GuiWindowCtx *args)
{
    const int here = EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "print-here");
    if (!here && !EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "print"))
    {
        return 0;
    }
    char path[PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if ((key == NULL) || !EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = args->window,
                                     .value_out = path, .row_out = &row))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("print.no-file"), .failed = 1});
        return 1;
    }
    char whole[PATH_MAX_LEN];
    VerbaLinea pdf = {whole, sizeof(whole), 0ULL};
    mmgr_line_put(&pdf, (command_line_root() != NULL) ? command_line_root() : "");
    mmgr_line_ch(&pdf, '/');
    mmgr_line_put(&pdf, path);
    mmgr_line_put(&pdf, ".pdf");
    EMBED_CALL(gui_printform_set, GuiPrintformCfg, .key = key, .title = path,
               .path = (mmgr_line_finish(&pdf) != 0ULL) ? whole : NULL);
    if (!here)
    {
        EMBED_CALL(window_work.open, WorkCfg, .work = &args->window->work, .table = &gui_printform_table,
                   .frame = &args->window->frame);
        return 1;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int printed = EMBED_CALL(gui_printform_print, GuiPrintformCfg, .err_msg = &err_msg);
    notice_post(&(NoticesCfg){
        .text = printed
                    ? whole
                    : ((mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.print-failed")),
        .failed = !printed});
    return 1;
}

// whether `name` is a command that the quick open reads, each with the box it opens
static int window_quick_is(const GuiWindowCtx *args)
{
    static const char *const s_quick_commands[] = {
        "palette", "file", "symbol", "line", "symbol-in-workspace", "quick-open", "quick-open-recent"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_quick_commands,
                      .count = sizeof(s_quick_commands) / sizeof(s_quick_commands[0]));
}

// The formatter's line width of the editor's file read again where the file is not the one it is for. The file's
// language comes from its extension, and the width from the project's settings for that language's formatter. A file
// with no formatter, or no file, has no width
static void window_margin_step(const GuiWindowCtx *args)
{
    static char s_margin_path[PATH_MAX_LEN];
    GuiEditor *const editor = &args->window->editor;
    const char *const path = (editor->path != NULL) ? editor->path : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = s_margin_path, .other = path, .cap = PATH_MAX_LEN}))
    {
        return;
    }
    VerbaLinea retained = {s_margin_path, sizeof(s_margin_path), 0ULL};
    mmgr_line_put(&retained, path);
    (void)mmgr_line_finish(&retained);
    editor->margin = 0u;
    const char *const root = command_line_root();
    if ((path[0] == '\0') || (root == NULL))
    {
        return;
    }
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = path, .joined = full);
    char language[NAME_MAX_LEN];
    unsigned int width = 0u;
    if (EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = full, .id = language) &&
        EMBED_CALL(cli_format_path_language.width, CliFormatPathLanguageCfg, .path = full, .language = language,
                   .width = &width))
    {
        editor->margin = width;
    }
    args->window->pending = 1;
}

// Whether `name` is one of the File menu's commands. They make a folder or a repository in the tree, and open a folder
// or a cloned repository in a window of its own. They begin a project from a template, and keep the tree as one. Then
// come the trust question, and auto save as a switch and setting. Then the plugins read again and the tree's
// environment set. Last, a file or a folder from another place added beside the tree or taken away, and the code
// page of a zip's names
static int window_file_is(const GuiWindowCtx *args)
{
    static const char *const s_file_commands[] = {"create-file",     "create-folder",   "create-repository",
                                                  "open-file",       "open-folder",     "open-folder-window",
                                                  "create-project",  "retain-template", "manage-workspace-trust",
                                                  "auto-save-delay", "reload-plugins",  "environment",
                                                  "open-remote",     "open-repository", "add-file",
                                                  "add-folder",      "file-remove",     "open-workspace",
                                                  "file-names"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_file_commands,
                      .count = sizeof(s_file_commands) / sizeof(s_file_commands[0]));
}

// the path `name` as a whole path into `value_out`, sized PATH_MAX_LEN: as it is where it starts at a root, else
// under the tree's top. Another path with no tree open is empty, as machine_full makes it
static void window_path_whole(const GuiWindowCtx *args)
{
    const char *const name = args->name;
    const int whole = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = name) != 0ULL;
    const char *const root = command_line_root();
    VerbaLinea line = {args->value_out, PATH_MAX_LEN, 0ULL};
    if (whole || (root != NULL))
    {
        mmgr_line_put(&line, whole ? "" : root);
        mmgr_line_put(&line, whole ? "" : "/");
        mmgr_line_put(&line, name);
    }
    (void)mmgr_line_finish(&line);
}

// a notice of the message with the ID `key`, with `name` in its place {name}. The notice is a failure where `on` is 1
static void window_joined_notice(const GuiWindowCtx *args)
{
    char said[ERR_MSG_MAX_LEN + 256u];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = args->key,
                                           .out = &line,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){args->name},
                                           .count = 1u});
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = args->on});
}

// a notice of the failure with the message ID `key`, with why, `name`, in its place {name}
static void window_failed_notice(const GuiWindowCtx *args)
{
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = args->key, .name = args->name, .on = 1);
}

// The folder `at` of the workspace file at `name`, a file in the .code-workspace form. That is the `path` of the item
// `at` of its `folders` array, a whole path or one from the file's own folder. It goes into `value_out`, sized for
// PATH_MAX_LEN. 1, or 0 where the file has no such folder
static int window_workspace_folder(const GuiWindowCtx *args)
{
    Json json;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int top =
        EMBED_CALL(json_tree_err_msg.json_file_alloc, JsonTreeErrMsgCfg, .json = &json, .path = args->name,
                   .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_view_owner);
    const unsigned int folders = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                            .object = top, .name = "folders");
    const unsigned int item = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                         .array = folders, .index = args->at);
    unsigned long long length = 0ULL;
    const char *const path = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = &json, .object = item, .name = "path"),
                                        .length_pointer = &length);
    char given[PATH_MAX_LEN];
    VerbaLinea given_line = {given, sizeof(given), 0ULL};
    if (path != NULL)
    {
        mmgr_line_put_n(&given_line, path, length);
    }
    int found = (path != NULL) && (length != 0ULL) && (mmgr_line_finish(&given_line) != 0ULL);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    if (found)
    {
        VerbaLinea line = {args->value_out, PATH_MAX_LEN, 0ULL};
        // a path that is not whole starts at the workspace file's own folder, the file's path to its last separator
        if (EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = given) == 0ULL)
        {
            const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = PATH_MAX_LEN});
            mmgr_line_put_n(
                &line, args->name,
                whole - cellul.span_not_last(&(CatenaFinitaCfg){.src = args->name, .cap = whole, .other = "/\\"}));
        }
        mmgr_line_put(&line, given);
        found = mmgr_line_finish(&line) != 0ULL;
    }
    return found;
}

// The folders after the first of the workspace file that ORIOR_WORKSPACE names, each beside the tree as a mount. The
// window that Open Workspace starts reads them as it starts. A folder that is not there gets a notice
static void window_workspace_mounted(void)
{
    char workspace[PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_WORKSPACE",
                    .value_out = workspace, .capacity = sizeof(workspace)) ||
        (workspace[0] == '\0'))
    {
        return;
    }
    char folder[PATH_MAX_LEN];
    for (unsigned int at = 1u;
         EMBED_CALL(window_workspace_folder, GuiWindowCtx, .name = workspace, .at = at, .value_out = folder); at += 1u)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        char mounted[NAME_MAX_LEN];
        if (!EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = folder, .err_msg = &err_msg,
                        .name_out = mounted))
        {
            why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-cannot-add-workspace",
                       .name = why);
        }
    }
}

// The file that ORIOR_FILE names, opened in `window` as it starts. Open in New Window starts the window with it
static void window_file_started(const GuiWindowCtx *args)
{
    char file[PATH_MAX_LEN];
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_FILE",
                   .value_out = file, .capacity = sizeof(file)) &&
        (file[0] != '\0'))
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = file, .place = NULL);
    }
}

// This program started again on the tree at `name`, a window of its own. Where `value` is not NULL, it is the workspace
// file that the window reads its other folders from. Where `count` is 1, the first of `words` is a file that the window
// opens at its start. 1, or 0 with a notice
static int window_folder_window_open(const GuiWindowCtx *args)
{
    char program[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                    .capacity_bytes = sizeof(program)))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window.no-executable"), .failed = 1});
        return 0;
    }
    // The program starts with no words, and thus no window on the tree takes its start. The start takes out a setting
    // with no value, and the new window does not get this window's setting
    const char *const words[2] = {program, NULL};
    const PlatformSetting settings[3] = {{"ORIOR_ROOT", args->name},
                                         {"ORIOR_WORKSPACE", args->value},
                                         {"ORIOR_FILE", (args->count != 0u) ? args->words[0] : NULL}};
    PlatformProgram spawned;
    if (!EMBED_CALL(words_err_msg_internal.spawn, WordsErrMsgCtx, .words = words, .folder = args->name,
                    .settings = settings, .count = 3u, .detached = 1, .spawned = &spawned, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-could-not-open", .name = why);
        return 0;
    }
    return 1;
}

// This program started again on the far tree that the first word names, in a window of its own in the remote mode. The
// word is `user@host:folder`, `docker:container:folder` or `wsl:distribution:folder`. 1, or 0 with a notice
static int window_remote_window_open(const GuiWindowCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliLinkAddress address;
    if (args->count == 0u)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("remote.address-needed"), .failed = 1});
        return 0;
    }
    if (!EMBED_CALL(cli_link_text.address_parse, CliLinkTextCfg, .text = args->words[0], .address_out = &address,
                    .err_msg = &err_msg) ||
        (address.way == CLI_LINK_LOCAL))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("remote.address-needed"), .failed = 1});
        return 0;
    }
    char program[PATH_MAX_LEN];
    if (!EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                    .capacity_bytes = sizeof(program)))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window.no-executable"), .failed = 1});
        return 0;
    }
    const char *const words[2] = {program, NULL};
    const PlatformSetting settings[1] = {{"ORIOR_REMOTE", args->words[0]}};
    PlatformProgram spawned;
    if (!EMBED_CALL(words_err_msg_internal.spawn, WordsErrMsgCtx, .words = words, .settings = settings, .count = 1u,
                    .detached = 1, .spawned = &spawned, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-could-not-open", .name = why);
        return 0;
    }
    return 1;
}

// the folder `name` picked by the reader where no word named one, into `value_out`: 1, or 0 where the reader chose none
static int window_folder_wanted(const GuiWindowCtx *args)
{
    if (args->count != 0u)
    {
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = args->words[0], .value_out = args->value_out);
        return 1;
    }
    return EMBED_CALL(path_capacity_internal.file_pick, PathCapacityCtx, .path_out = args->value_out,
                      .capacity_bytes = PATH_MAX_LEN, .type = PICK_FOLDER);
}

// A file of orior's own outside the tree, at the whole path `name`, opened in a tab. The file goes beside the tree as a
// mount, and the tab opens it as `@` and the mount's name. A file mounted before keeps its name. The call posts a
// notice where it cannot mount the file
static void window_own_file_open(const GuiWindowCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char mounted[NAME_MAX_LEN + 1u];
    mounted[0] = '@';
    if (!EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = args->name, .err_msg = &err_msg,
                    .name_out = mounted + 1))
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-cannot-open-file", .name = why);
        return;
    }
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = mounted, .place = NULL);
}

// the places of the ring of the ended threads as a shift
#define GUI_WINDOW_ENDS_SHIFT 2u

// The ended threads of the clone and the picker: a ticket ring of embedded_types over its places, behind its
// turnstiles. A thread pushes its record under the next ticket as its last act, and the window's step pops them in
// order. The wake moves at each pop. The window's thread alone reads and writes the next ticket that it pops
static EmbedTicketRingSlot s_end_slots[1u << GUI_WINDOW_ENDS_SHIFT];
static EmbedTicketRing s_ends = {.mask = (1u << GUI_WINDOW_ENDS_SHIFT) - 1u, .slots = s_end_slots};
static EmbedTurnstiles s_end_turnstiles;
static embed_atomic_u32 s_end_ticket;
static embed_u32 s_end_taken;
static Wake s_end_wake = WAKE_INIT;

// The record `record` pushed on the ring of the ended threads under the next ticket. The thread waits while the place
// of the ticket holds the ticket of one lap before. Then the window wakes
static void window_end_pushed(void *record)
{
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_end_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_end_wake);
        // A clone and a picker each push one record and start no other until the step takes it. Thus two records
        // wait at most, and the ring's four places always hold room
        if (ticket_order_room(&s_ends, ticket)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_end_wake, // GCOVR_EXCL_LINE
                   .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the address of the record as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)record;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, record, &found);
    if (s_window_woken != NULL)
    {
        s_window_woken();
    }
}

// The record of the next ended thread on the ring, which the window's step pops, and its place released. The record, or
// NULL where no thread ended
static void *window_end_taken(void)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_ends, s_end_taken, &stamp))
    {
        return NULL;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_end_turnstiles, address, &s_ends, stamp,
                     &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_end_turnstiles, &s_ends, stamp,
                     &found);
    s_end_taken += 1u;
    // the thread that waits for the room of its place
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_end_wake);
    return popped;
}

// The clone of File, Open, Repository, on a thread of its own: the address, and the folder that it clones into. Also
// why it failed, whether it cloned, its thread, and whether it is out until the step takes it. The window's thread
// alone reads and writes `out`. It writes the rest only while the clone is not out. The clone's thread writes `why`
// and `cloned`, and then pushes the record
typedef struct
{
    char url[PATH_MAX_LEN];
    char target[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    int cloned;
    Thread thread;
    int out;
} GuiWindowClone;

static GuiWindowClone s_clone;

// a line of the progress of git, which the window does not show
static void window_clone_line(const EachLineEndedCfg *args)
{
    (void)args;
}

// the clone run on its own thread, with its record pushed on the ring of the ended threads as its last act
static void window_clone_run(void *context)
{
    GuiWindowClone *const clone = (GuiWindowClone *)context;
    VerbaLinea err_msg = {clone->why, sizeof(clone->why), 0ULL};
    clone->cloned = EMBED_CALL(cli_git_err_msg.clone, CliGitErrMsgCfg, .url = clone->url, .target = clone->target,
                               .progress_line = window_clone_line, .context = NULL, .err_msg = &err_msg);
    clone->why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
    window_end_pushed(clone);
}

// The repository at the address `name` cloned into its own folder under the repositories' folder of orior. Then it
// opens in a window of its own. A clone made before opens as it is. The clone runs on a thread of its own, and
// window_runs_ended_step opens it. 1, or 0 with a notice
static int window_clone_open(const GuiWindowCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (s_clone.out)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("git.clone-running"), .failed = 1});
        return 0;
    }
    char parent[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_git_err_msg_folder.opened_parent, CliGitErrMsgFolderCfg, .folder = parent,
                    .err_msg = &err_msg) ||
        !EMBED_CALL(cli_git_err_msg_folder.clone_folder, CliGitErrMsgFolderCfg, .url = args->name, .parent = parent,
                    .folder = s_clone.target, .err_msg = &err_msg))
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-cannot-clone-repository",
                   .name = why);
        return 0;
    }
    char git[PATH_MAX_LEN];
    VerbaLinea git_line = {git, sizeof(git), 0ULL};
    mmgr_line_put(&git_line, s_clone.target);
    mmgr_line_put(&git_line, "/.git");
    if ((mmgr_line_finish(&git_line) != 0ULL) &&
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git))
    {
        return EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = s_clone.target);
    }
    // the copy cuts a text past its room and counts what it kept. Thus the length, read up to the room, says whether
    // the address fits
    if (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = sizeof(s_clone.url)}) == sizeof(s_clone.url))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("git.url-too-long"), .failed = 1});
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_clone.url, .src = args->name, .cap = sizeof(s_clone.url)});
    s_clone.thread = (Thread){window_clone_run, &s_clone};
    s_clone.out = 1;
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_clone.thread))
    {
        s_clone.out = 0;
        notice_post(&(NoticesCfg){.text = command_line_message("git.clone-not-started"), .failed = 1});
        return 0;
    }
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "window-runs.window-clones-repository-into",
               .name = s_clone.target, .on = 0);
    return 1;
}

// The system's picker for a command of File with no words, on a thread of its own. It holds the command, the kind of
// pick, the path that the user chose, and whether the user chose one. Then its thread, and whether it is out until the
// step takes it. The window's thread alone reads and writes `out`. It writes the rest only while the picker is not out.
// The picker's thread writes the path and `chosen`, and then pushes the record
typedef struct
{
    char name[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned int type;
    int chosen;
    Thread thread;
    int out;
} GuiWindowPick;

static GuiWindowPick s_pick;

// the picker run on its own thread, with its record pushed on the ring of the ended threads as its last act
static void window_pick_run(void *context)
{
    GuiWindowPick *const pick = (GuiWindowPick *)context;
    pick->chosen = EMBED_CALL(path_capacity_internal.file_pick, PathCapacityCtx, .path_out = pick->path,
                              .capacity_bytes = sizeof(pick->path), .type = pick->type);
    window_end_pushed(pick);
}

// The system's picker opened for the command `name` of File, with the kind of pick in `at`. The window goes on while
// the picker is open, and window_runs_ended_step runs the command on the path that the user chose. 1, or 0 with a
// notice
static int window_pick_open(const GuiWindowCtx *args)
{
    if (s_pick.out)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window-runs.system-s-picker-open"), .failed = 1});
        return 0;
    }
    // a command's name past its room would run another command, and so it runs none
    if (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = sizeof(s_pick.name)}) == sizeof(s_pick.name))
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_pick.name, .src = args->name, .cap = sizeof(s_pick.name)});
    s_pick.type = args->at;
    s_pick.thread = (Thread){window_pick_run, &s_pick};
    s_pick.out = 1;
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_pick.thread))
    {
        s_pick.out = 0;
        notice_post(&(NoticesCfg){.text = command_line_message("dialog.picker-failed"), .failed = 1});
        return 0;
    }
    return 1;
}

static void window_runs_ended_step(const GuiWindowCtx *args)
{
    for (const void *record = window_end_taken(); record != NULL; record = window_end_taken())
    {
        // The clone's end opens the repository in its own window, or tells why it failed
        if (record == &s_clone)
        {
            s_clone.out = 0;
            if (s_clone.cloned)
            {
                (void)EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = s_clone.target);
            }
            else
            {
                EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-cannot-clone-repository",
                           .name = s_clone.why);
            }
        }
        // The picker's end runs its command on the path that the user chose. A picker that the user closed with no
        // path ends with no notice. The clone and the picker alone push their records, and so this record is the
        // picker's
        else if (record == &s_pick) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            s_pick.out = 0;
            if (s_pick.chosen)
            {
                const char *const words[1] = {s_pick.path};
                (void)EMBED_CALL(window_file_run, GuiWindowCtx, .window = args->window, .name = s_pick.name,
                                 .words = words, .count = 1u);
                args->window->pending = 1;
            }
        }
    }
}

// the trust question asked in the dialog: Trust or Do not trust, the answer taken at the next tick
static int window_trust_ask(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const s_labels[2] = {command_line_message("window-runs.trust"),
                                     command_line_message("window-runs.do-not-trust")};
    int trusted = 0;
    const int answered = cli_trust_answer(&(CliTrustTreeCfg){.tree = command_line_root(), .trusted = &trusted});
    const char *const body = !answered
                                 ? command_line_message("window-runs.trust-ask")
                                 : command_line_message(trusted ? "window-runs.trust-on" : "window-runs.trust-off");
    if (!EMBED_CALL(gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .window = window,
                    .owner =
                        (window->preferences_view.preferences.displayed && window->preferences_view.preferences.focused)
                            ? VIEW_PREFERENCES
                            : VIEW_MAIN,
                    .title = command_line_message("window-runs.trust-project"), .body = body, .labels = s_labels,
                    .count = 2u, .preferred = (answered && !trusted) ? 1u : 0u, .held = 0, .error = 0))
    {
        return 0;
    }
    window->trust_asked = 1;
    return 1;
}

// The trust question's answer, taken once the dialog ends. Trust or Do not trust goes into the store for the tree, and
// a close stores nothing
static void window_trust_answered(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (!window->trust_asked || (window->dialog_answer.type == DIALOG_NOTHING))
    {
        return;
    }
    const DialogChange answer = window->dialog_answer;
    window->trust_asked = 0;
    window->dialog_answer = (DialogChange){DIALOG_NOTHING, DIALOG_BUTTONS_MAX};
    if (answer.type != DIALOG_ANSWERED)
    {
        return;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_trust_folder.answer_set, CliTrustFolderCfg, .folder = command_line_root(),
                    .trusted_value = answer.button == 0u, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.answer-could-not-retained", .name = why);
        return;
    }
    notice_post(&(NoticesCfg){.text = (answer.button == 0u) ? command_line_message("window-notice.trusted")
                                                            : command_line_message("window-notice.not-trusted"),
                              .failed = 0});
    window->pending = 1;
}

// A script plugin's question of a right asked in the dialog: Allow or Do not allow. The window asks only while no
// dialog shows and no trust question waits. A dialog that does not open refuses the calls of that right
static void window_rights_ask(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (window->rights_asked || window->trust_asked || window->dialog.displayed)
    {
        return;
    }
    char title[NAME_MAX_LEN + 64u];
    char body[512];
    VerbaLinea titled = {title, sizeof(title), 0ULL};
    VerbaLinea bodied = {body, sizeof(body), 0ULL};
    if (!EMBED_CALL(cli_scripts_question_table.question, CliScriptsQuestionCfg, .title = &titled, .body = &bodied))
    {
        return;
    }
    (void)mmgr_line_finish(&titled);
    (void)mmgr_line_finish(&bodied);
    const char *const s_labels[2] = {command_line_message("window-runs.allow"),
                                     command_line_message("window-runs.do-not-allow")};
    window->rights_asked = EMBED_CALL(
        gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .window = window,
        .owner = (window->preferences_view.preferences.displayed && window->preferences_view.preferences.focused)
                     ? VIEW_PREFERENCES
                     : VIEW_MAIN,
        .title = title, .body = body, .labels = s_labels, .count = 2u, .preferred = 1u, .held = 0, .error = 0);
    if (!window->rights_asked)
    {
        EMBED_CALL(cli_scripts_question_table.answered, CliScriptsQuestionCfg, .answer = CLI_SCRIPTS_UNASKED);
    }
}

// The question's answer, taken once the dialog ends. Allow or Do not allow goes into the plugin's store, and a close
// stores nothing. Each call that waits on the right gets its answer
static void window_rights_answered(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (!window->rights_asked || (window->dialog_answer.type == DIALOG_NOTHING))
    {
        return;
    }
    const DialogChange answer = window->dialog_answer;
    window->rights_asked = 0;
    window->dialog_answer = (DialogChange){DIALOG_NOTHING, DIALOG_BUTTONS_MAX};
    const unsigned int given = (answer.type != DIALOG_ANSWERED) ? CLI_SCRIPTS_UNASKED
                               : (answer.button == 0u)          ? CLI_SCRIPTS_ALLOWED
                                                                : CLI_SCRIPTS_REFUSED;
    EMBED_CALL(cli_scripts_question_table.answered, CliScriptsQuestionCfg, .answer = given);
    EMBED_CALL(gui_preferences_view.rights_read, GuiPreferencesViewCfg, .view = &window->preferences_view);
    window->pending = 1;
}

// A script plugin's open, taken where one waits: the file opened in the editor at the place that the plugin named
static void window_plugin_opened(const GuiWindowCtx *args)
{
    char path[PATH_MAX_LEN];
    Position place = {0ULL, 0ULL};
    if (!EMBED_CALL(cli_scripts_window.opened, CliScriptsWindowCfg, .path_out = path, .line_out = &place.line,
                    .column_out = &place.col))
    {
        return;
    }
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = path, .place = &place);
    args->window->pending = 1;
}

// the Run pane's row commands run here: whether `name` is one
static int window_jobs_is(const GuiWindowCtx *args)
{
    static const char *const s_jobs_commands[] = {
        "stop",          "job-start",   "job-stop",        "job-edit",
        "job-copy-path", "output-copy", "output-copy-all", "output-select-all"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_jobs_commands,
                      .count = sizeof(s_jobs_commands) / sizeof(s_jobs_commands[0]));
}

// The Run menu's Stop stops the displayed run where it goes on.
//
// A job's commands with its id as the first of `words`, `count` of them. Start chooses the job, saves the tabs and
// starts it. Stop chooses it and stops its run. Edit opens the job's file, and Copy path copies the file's path.
//
// A line's Copy copies the line of the row that the word numbers. Copy all copies each line of the displayed run, each
// ended. Select all selects each line of the displayed run, and Copy then copies them all. 1 where one ran, 0 where
// the window refused it with a notice
static int window_jobs_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "stop"))
    {
        return EMBED_CALL(job_runs_run.stop, JobRunsRunCfg, .root = command_line_root());
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-select-all"))
    {
        job_runs_select_all();
        if (!job_runs_selected())
        {
            notice_post(&(NoticesCfg){.text = command_line_message("runs.none-shown"), .failed = 1});
        }
        window->pending = 1;
        return job_runs_selected();
    }
    // Copy of a line while Select all holds the lines copies each line, as Copy all does
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-copy-all") ||
        (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-copy") && job_runs_selected()))
    {
        // the lines go in a cell of the temporary tier for this call alone
        PlatformText text;
        platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
        const unsigned int rows = EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u);
        for (unsigned int row = 0u; (text.cell != NULL) && (row < rows); row += 1u)
        {
            JobRunLine line;
            if (EMBED_CALL(job_runs_row.line, JobRunsRowCfg, .row_at = row, .line_out = &line))
            {
                mmgr_line_put_n(&text.line, line.text, line.length);
                mmgr_line_ch(&text.line, '\n');
            }
        }
        const unsigned long long length = (text.cell != NULL) ? mmgr_line_finish(&text.line) : 0ULL;
        if (length != 0ULL)
        {
            (void)command_line_clipboard_text_write(&(SizeTextCtx){.size = length, .text = platform_text_bytes(&text)});
        }
        platform_text_ended(&text);
        if (length == 0ULL)
        {
            notice_post(&(NoticesCfg){.text = command_line_message("runs.nothing-to-copy"), .failed = 1});
        }
        return length != 0ULL;
    }
    if (args->count == 0u)
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
    }
    const char *const first = args->words[0];
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-copy"))
    {
        const char *stop = NULL;
        const unsigned long long row = cellul.to_ulong(&(TransfiguroCfg){.src = first, .end = &stop});
        JobRunLine line;
        // the row's number is far inside what an unsigned int counts where the store has such a row
        if ((stop == first) || (row > 0xffffffffULL) ||
            !EMBED_CALL(job_runs_row.line, JobRunsRowCfg, .row_at = (unsigned int)row, .line_out = &line))
        {
            notice_post(&(NoticesCfg){.text = command_line_message("runs.not-output-line"), .failed = 1});
            return 0;
        }
        (void)command_line_clipboard_text_write(&(SizeTextCtx){.size = line.length, .text = line.text});
        return 1;
    }
    const int copy_path = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "job-copy-path");
    char path[PATH_MAX_LEN];
    path[0] = '\0';
    // the job already chosen keeps its form, the values typed in it among them
    const int chosen_already = cellul.eq(&(CatenaFinitaCfg){
        .src = EMBED_CALL(job_runs_run.chosen, JobRunsRunCfg, .root = NULL), .other = first, .cap = PATH_MAX_LEN});
    if (!EMBED_CALL(job_runs_row.choose, JobRunsRowCfg, .id = first, .path_out = path,
                    .chosen_stays = copy_path || chosen_already))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("jobs.unknown-id"), .failed = 1});
        return 0;
    }
    if (copy_path)
    {
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = path);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "job-edit"))
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = path, .place = NULL);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "job-stop"))
    {
        return EMBED_CALL(job_runs_run.stop, JobRunsRunCfg, .root = command_line_root());
    }
    window_save_all(window);
    return EMBED_CALL(job_runs_run.start, JobRunsRunCfg, .root = command_line_root());
}

// The keys, the start and the step of the window, and the frame that it draws.

// The catalog's item of the keys `name` runs its command, where these keys are not the ones a command passed on, as
// `keyed` says. A person pressed the keys, and a command that needs its words asks for them. 1 where the window ran
// the command. A command with no branch in the window gives 0, and its keys go on
EMBED_INLINE int window_keyed_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    CommandLineItem item;
    if (args->keyed || !menus_keyed(&(MenusCfg){.name = args->name, .item = &item}))
    {
        return 0;
    }
    EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 1);
    const int ran =
        EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = item.command, .item = &item, .keyed = 1);
    EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 0);
    return ran != 0;
}

// The key `name` taken, `on` where the name's pane is and no view takes it. The menu key and Shift+F10 open the
// terminal's menu at its key field while the panel takes the keys. They open the view's menu under the caret while the
// editor has them. The panel takes the keys ahead of the window while no menu is open. Then the menus' keys, a
// command's own, a tool's, the panels' and else the view's
static void window_key_take(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    // The quick open takes every key while it is open, and the keys of its commands open it. A choice opens its file
    // or runs its command
    CliQuickChoice choice = {CLI_QUICK_CHOSE_NONE, "", {0ULL, 0ULL}, 0, "", ""};
    if (!window->rename.open && !window->remote.open && !window->words.open &&
        EMBED_CALL(gui_quick.key, GuiQuickCfg, .frame = &window->frame, .name = name, .root = command_line_root(),
                   .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .now_ms = clock_milliseconds(),
                   .choice_out = &choice))
    {
        EMBED_CALL(window_quick_chosen, GuiWindowCtx, .window = window, .choice = &choice);
        window->pending = 1;
        return;
    }
    // the rename box takes every key while it is open
    if (window->rename.open)
    {
        const unsigned int answer = EMBED_CALL(gui_rename.key, GuiRenameCfg, .rename = &window->rename, .name = name);
        if (answer == GUI_RENAME_ACCEPTS)
        {
            EMBED_CALL(window_rename_accepted, GuiWindowCtx, .window = window);
        }
        else if (answer == GUI_RENAME_CLOSES)
        {
            EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->rename);
        }
        window->pending = 1;
        return;
    }
    // The box of a command's words takes every key while it is open. Enter closes it and runs the command with the
    // words typed. The command can open the box again, and for that reason the box closes first
    if (window->words.open)
    {
        const unsigned int answer = EMBED_CALL(gui_rename.key, GuiRenameCfg, .rename = &window->words, .name = name);
        if ((answer == GUI_RENAME_ACCEPTS) || (answer == GUI_RENAME_CLOSES))
        {
            // the words that the command had, then the words typed after a space
            char typed[2u * NAME_MAX_LEN];
            char command[LABEL_MAX_LEN];
            VerbaLinea typed_line = {typed, sizeof(typed), 0ULL};
            const CliViewQuestion *const question = cli_view_commands_question();
            if (question->given[0] != '\0')
            {
                mmgr_line_put(&typed_line, question->given);
                mmgr_line_ch(&typed_line, ' ');
            }
            mmgr_line_put(&typed_line, window->words.text);
            (void)mmgr_line_finish(&typed_line);
            memor.cpy(&(MemoriaCfg){.dst = command, .src = question->command, .bytes = sizeof(command)});
            // the pattern the box opened with, still whole, is no words the reader typed
            const int typed_some = !window->words.selected;
            EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->words);
            if ((answer == GUI_RENAME_ACCEPTS) && typed_some)
            {
                char copied[PATH_MAX_LEN];
                const char *words[GUI_WINDOW_WORDS];
                const unsigned int count = EMBED_CALL(window_words_split, GuiWindowCtx, .name = typed,
                                                      .value_out = copied, .words_out = words, .byte = ' ');
                EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 1);
                (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = command, .words = words,
                                 .count = count);
                EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 0);
            }
        }
        window->pending = 1;
        return;
    }
    // the box of the far tree takes every key while it is open, and Enter opens the tree that it names
    if (window->remote.open)
    {
        const unsigned int answer = EMBED_CALL(gui_rename.key, GuiRenameCfg, .rename = &window->remote, .name = name);
        if (answer == GUI_RENAME_ACCEPTS)
        {
            const char *const words[1] = {window->remote.text};
            (void)EMBED_CALL(window_remote_window_open, GuiWindowCtx, .words = words, .count = 1u);
        }
        if ((answer == GUI_RENAME_ACCEPTS) || (answer == GUI_RENAME_CLOSES))
        {
            EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->remote);
        }
        window->pending = 1;
        return;
    }
    // The first stroke of a chord waits for the next, as Ctrl+K of Ctrl+K V. The next stroke joins it after a space,
    // and the two go on as one key. A chord that names no command does nothing. The last stroke types text only with no
    // Ctrl and no Alt down. Only then does the window drop the text that comes after it
    if ((menus_levels() == 0u) && !args->on && (window->chord[0] != '\0'))
    {
        char joined[2u * GUI_WINDOW_CHORD];
        VerbaLinea line = {joined, sizeof(joined), 0ULL};
        mmgr_line_put(&line, window->chord);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, name);
        window->chord[0] = '\0';
        window->chord_ended =
            !cellul.has(&(CatenaFinitaCfg){
                .src = name, .cap = GUI_WINDOW_CHORD, .other = "Mod+", .other_cap = sizeof("Mod+")}) &&
            !cellul.has(
                &(CatenaFinitaCfg){.src = name, .cap = GUI_WINDOW_CHORD, .other = "Alt+", .other_cap = sizeof("Alt+")});
        window->pending = 1;
        if (mmgr_line_finish(&line) != 0ULL)
        {
            EMBED_CALL(window_key_take, GuiWindowCtx, .window = window, .name = joined, .keyed = args->keyed);
        }
        return;
    }
    // A key's name from the system fits the chord's bytes, and a longer name starts no chord. A tap of the shift key
    // starts no chord: the quick open reads two taps at its own pace, in cli_quick_shift
    if ((menus_levels() == 0u) && !args->on &&
        (cellul.len(&(CatenaFinitaCfg){.src = name, .cap = GUI_WINDOW_CHORD}) < GUI_WINDOW_CHORD) &&
        !EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "Shift") &&
        menus_chord_first(&(MenusCfg){.name = name}))
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.src = name, .cap = sizeof(window->chord), .dst = window->chord});
        window->pending = 1;
        return;
    }
    const int menu_key = (menus_levels() == 0u) && !args->on &&
                         (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "ContextMenu") ||
                          EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "Shift+F10"));
    if (menu_key && terminal_tabs_checked(&(TerminalTabsCfg){.name = "terminal-keys"}))
    {
        menus_own_open(&(MenusCfg){.rows = terminal_tabs_menu(),
                                   .count = TERMINAL_MENU_ROWS,
                                   .place = MENU_PLACE_TERMINAL_KEYS,
                                   .x = 0,
                                   .y = 0});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    if (menu_key && window->editing && EMBED_CALL(window_editor_menu, GuiWindowCtx, .window_read = window))
    {
        const Rect caret =
            EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg, .editor_read = &window->editor,
                       .glyphs = &window->glyphs, .place = window->frame.editor, .scale = window->frame.scale);
        menus_own_open(&(MenusCfg){.rows = NULL,
                                   .count = menus_own_count(),
                                   .place = MENU_PLACE_POINT,
                                   .x = caret.x,
                                   .y = caret.y + caret.height});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    // the panel gives a key that the catalog binds to its menu's command back as that command's ID. The window runs it
    // as it runs any command
    const char *terminal_command = NULL;
    if ((menus_levels() == 0u) && !args->on &&
        terminal_tabs_key(&(TerminalTabsCfg){.name = name, .command_out = &terminal_command}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    if (terminal_command != NULL)
    {
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = terminal_command);
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    CommandLineItem chosen;
    int chose = 0;
    if (command_line_menus_key(&(MenusCfg){.name = name, .chosen = &chosen, .chose = &chose}))
    {
        EMBED_CALL(window_menu_chosen, GuiWindowCtx, .window = window, .on = chose, .item = &chosen);
        return;
    }
    if (args->on)
    {
        return;
    }
    // A notebook over the editor takes its own keys first, as Shift+Enter runs a cell. Then the catalog's item of the
    // keys runs, where the window has a branch for its command. The keys of every other command go to the cell in the
    // edit, as its view undoes, copies and pastes
    const int notebook = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window)->open == &gui_notebook_table;
    if (notebook &&
        EMBED_CALL(cli_notebook_edit_key.key, CliNotebookEditKeyCfg, .key = gui_notebook_shown(), .pressed = name))
    {
        window->pending = 1;
        return;
    }
    if (notebook && EMBED_CALL(window_keyed_run, GuiWindowCtx, .window = window, .name = name, .keyed = args->keyed))
    {
        return;
    }
    // The view over the editor takes its keys, and Escape closes it where the view passes Escape. A view that moved the
    // cursor of the tab's view, or changed its text, has the view taken anew
    const int answer =
        EMBED_CALL(window_work.key, WorkCfg, .work = EMBED_CALL(window_work_here, GuiWindowCtx, .window = window),
                   .frame = &window->frame, .glyphs = &window->glyphs, .name = name);
    if ((answer == (int)WORK_CURSOR) || (answer == (int)WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = answer == (int)WORK_EDITED);
    }
    if (answer != 0)
    {
        window->pending = 1;
        return;
    }
    // the reference peek takes its keys while it is open on the view displayed, ahead of the panes
    {
        GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0, 0};
        const int peeked =
            EMBED_CALL(gui_reference_peek.key, GuiReferencePeekCfg, .name = name,
                       .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .open_out = &open);
        if (peeked == GUI_REFERENCE_PEEK_OPEN)
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path, .place = &open.place);
        }
        if (peeked != GUI_REFERENCE_PEEK_NONE)
        {
            window->pending = 1;
            return;
        }
    }
    // the displayed pane's field, the side's, the foot's, the right's or the Definitions pane's, takes the key while it
    // has the keys
    if (EMBED_CALL(
            gui_pane.key, GuiPaneCfg, .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
            .pane = EMBED_CALL(window_pane, GuiWindowCtx, .window = window), .name = name, .root = command_line_root(),
            .save_all = window_save_all, .command_run = window_pane_command, .context = window) ||
        EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window), .name = name,
                   .root = command_line_root(), .save_all = window_save_all, .command_run = window_pane_command,
                   .context = window) ||
        EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = window), .name = name,
                   .root = command_line_root(), .save_all = window_save_all, .command_run = window_pane_command,
                   .context = window) ||
        EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                   .pane = &window->definitions_pane, .name = name, .root = command_line_root(),
                   .save_all = window_save_all, .command_run = window_pane_command, .context = window))
    {
        window->pending = 1;
        return;
    }
    // the notebook tried the catalog above
    if (!notebook && EMBED_CALL(window_keyed_run, GuiWindowCtx, .window = window, .name = name, .keyed = args->keyed))
    {
        return;
    }
    // a retained macro bound to the keys plays once
    const char *const macro = EMBED_CALL(window_macro_keyed, GuiWindowCtx, .name = name);
    if (macro != NULL)
    {
        const char *const words[1] = {macro};
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = "macro-play", .words = words,
                         .count = 1u);
        return;
    }
    // the change peek takes Escape while it is, ahead of the panels
    if (EMBED_CALL(gui_change_peek.key, GuiChangePeekCfg, .name = name))
    {
        window->pending = 1;
        return;
    }
    if (servers_panels_key(&(ServersPanelsCfg){.name = name}))
    {
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        window->pending = 1;
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
        return;
    }
    // the pages of a PDF file have no text for the key to move in, and it moves them
    if (EMBED_CALL(cli_preview_scroll.key, CliPreviewScrollCfg, .name = name))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0);
        return;
    }
    const ViewInput keyed = {.type = EDITOR_VIEW_KEY, .name = name};
    EMBED_CALL(window_macro_recorded, GuiWindowCtx, .window = window, .key = "key", .name = name,
               .row = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = GUI_WINDOW_MACRO_BYTES}));
    EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
    EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &keyed, .edited = 1);
}

// from any of the walk's threads: the walk colored lines, the frame, the map and the names taken again as the view's
// thread wakes
static void window_colored(void)
{
    EMBED_ATOMIC_STORE(&s_window_colored, 1u);
    if (s_window_woken != NULL)
    {
        s_window_woken();
    }
}

// What the name does in this session: it is on the first start in it, and goes home on any start after. The session on
// disk is `seconds logon`, and the boot time reads a few seconds either way from one start to the next
EMBED_INLINE void window_wordmark_read(const GuiWindowCtx *args)
{
    char logon[GUI_WINDOW_LOGON_MAX_LEN];
    EMBED_CALL(capacity_logon_internal.logon_by_name, CapacityLogonCtx, .logon = logon,
               .capacity_bytes = sizeof(logon));
    const unsigned long long booted = booted_seconds();
    char saved_text[GUI_WINDOW_LOGON_MAX_LEN + 64u];
    const char *const saved = state_entry_value(&(StateEntryCfg){
        .entries = args->entries, .key = GUI_WINDOW_WORDMARK_KEY, .out = saved_text, .capacity = sizeof(saved_text)});
    int same = 0;
    if (saved != NULL)
    {
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = POOL_BYTES});
        unsigned long long end = 0ULL;
        const unsigned long long then =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = saved, .at = 0ULL, .size = size, .end = &end);
        const unsigned long long apart = (then > booted) ? (then - booted) : (booted - then);
        same = (end < size) && (saved[end] == ' ') && (apart < GUI_WINDOW_SESSION_SECONDS) &&
               cellul.eq(&(CatenaFinitaCfg){.src = saved + end + 1ULL, .other = logon, .cap = sizeof(logon)});
    }
    if (same)
    {
        EMBED_CALL(wordmark_still_table.land, WordmarkStillCfg, .wordmark = &args->window->chrome.wordmark);
    }
    else
    {
        EMBED_CALL(wordmark_frame.are, WordmarkFrameCfg, .wordmark = &args->window->chrome.wordmark,
                   .now_ms = clock_milliseconds());
    }
    char text[GUI_WINDOW_LOGON_MAX_LEN + 32u];
    VerbaLinea now = {text, sizeof(text), 0ULL};
    mmgr_line_decimal(&now, booted, 1u);
    mmgr_line_ch(&now, ' ');
    mmgr_line_put(&now, logon);
    if (mmgr_line_finish(&now) != 0ULL)
    {
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_WORDMARK_KEY, .value = text);
    }
}

// the side_menu's group saved displayed, the tool of that name where its window is the side
EMBED_INLINE void window_group_read(const GuiWindowCtx *args)
{
    char group_text[64];
    const char *const group = state_entry_value(&(StateEntryCfg){
        .entries = args->entries, .key = GUI_WINDOW_GROUP_KEY, .out = group_text, .capacity = sizeof(group_text)});
    for (unsigned int at = 0u; (group != NULL) && (at < g_tools_count); at += 1u)
    {
        if ((EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &args->window->chrome.side_menu,
                        .at = at) == TOOL_DOCK_LEFT) &&
            cellul.eq(&(CatenaFinitaCfg){.src = g_tools[at].name, .other = group, .cap = 32ULL}))
        {
            // the tools are fewer than an int counts
            args->window->chrome.side_menu.displayed = (int)at;
        }
    }
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = args->window, .event = GUI_PANE_DISPLAYED);
}

static void window_ground_step(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    window->pending =
        EMBED_CALL(gui_ground.shown, GuiGroundCfg, .ground = &window->chrome.background_fill) || window->pending;
    window->preferences_view.pending =
        EMBED_CALL(gui_ground.shown, GuiGroundCfg, .ground = &window->preferences_view.ground) ||
        window->preferences_view.pending;
    window->dialog_pending =
        EMBED_CALL(gui_ground.shown, GuiGroundCfg, .ground = &window->dialog_ground) || window->dialog_pending;
}

static void window_start_called(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    s_window = window;
    s_window_woken = args->woken;
    gui_ground_waking(args->woken);
    window->view_displayed = -1;
    window->split_displayed_seen = -1;
    window->split_beside_seen = -1;
    window->beside_sized = -1;
    const char *const root = command_line_root();
    window->title = command_line_tree_name();
    EMBED_CALL(document_colored.colors_to, DocumentColoredCfg, .colored = window_colored, .threaded = 1);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg);
    menus_answers(
        &(MenusOpenCfg){.disabled = window_item_disabled, .checked = window_item_checked, .fill = window_menus_fill});
    EMBED_CALL(window_reader_menus_read, GuiWindowCtx, .window = window);
    servers_problems_begin(args->woken);
    EMBED_CALL(cli_scripts_window.begin, CliScriptsWindowCfg, .woken = args->woken);
    EMBED_CALL(cli_notebook_cells_step.begin, CliNotebookCellsStepCfg, .woken = args->woken);
    servers_panels_begin(&(ServersPanelsCfg){.root = root});
    char folder[PATH_MAX_LEN];
    // The entries of orior's folder, read for this call. The modules restore from them, and each copies what it keeps.
    // The entries go back before the call returns
    StateEntries entries_read = {NULL, g_view_owner, 0u};
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        entries_read = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    }
    const StateEntries *const entries = &entries_read;
    EMBED_CALL(window_macro_bindings_read, GuiWindowCtx, .entries = entries);
    EMBED_CALL(cli_view_layout.status_read, CliViewLayoutCfg, .entries = entries);
    window_workspace_mounted();
    EMBED_CALL(cli_tests_pane.begin, CliTestsPaneCfg, .woken = args->woken, .entries = entries);
    EMBED_CALL(cli_runs_pane.begin, CliRunsPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_search_pane.begin, CliSearchPaneCfg, .woken = args->woken, .entries = entries);
    EMBED_CALL(cli_git_log.begin, CliGitLogCfg, .woken = args->woken, .entries = entries);
    EMBED_CALL(cli_changes.begin, CliGitChangesCfg, .woken = args->woken);
    EMBED_CALL(cli_pane_commands.views, CliPaneCommandsCfg, .save_all = window_save_all,
               .file_reread = window_file_reread, .context = args->window);
    EMBED_CALL(cli_preview.begin, CliPreviewCfg, .entries = entries);
    EMBED_CALL(cli_crumbs.begin, CliCrumbsCfg, .entries = entries);
    EMBED_CALL(job_runs_woken.begin, JobRunsWokenCfg, .woken = args->woken);
    EMBED_CALL(debug_pane_view.begin, DebugPaneViewCfg, .root = root, .woken = args->woken);
    EMBED_CALL(cli_profile_pane.begin, CliProfilePaneCfg, .woken = args->woken);
    EMBED_CALL(cli_containers_pane.begin, CliContainersPaneCfg, .woken = args->woken);
    EMBED_CALL(comms_pane.begin, CommsPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_db_pane.begin, CliDbPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_breakpoints.begin, CliBreakpointsCfg, .root = root, .entries = entries);
    EMBED_CALL(cli_marks.begin, CliMarksCfg, .root = root, .entries = entries);
    EMBED_CALL(cli_bookmarks.begin, CliBookmarksCfg, .root = root, .entries = entries);
    EMBED_CALL(cli_comments.begin, CliCommentsCfg, .root = root, .entries = entries);
    EMBED_CALL(cli_forge_comments.begin, CliForgeCommentsCfg, .woken = args->woken);
    EMBED_CALL(cli_diff_view_option_on.begin, CliDiffViewOptionOnCfg, .entries = entries);
    EMBED_CALL(window_settings_read, GuiWindowCtx, .window = window, .entries = entries);
    EMBED_CALL(window_wordmark_read, GuiWindowCtx, .window = window, .entries = entries);
    notices_restore(&(NoticesCfg){.entries = entries});
    terminal_tabs_restore(&(TerminalTabsCfg){.entries = entries, .root = root, .woken = s_window_woken});
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = window, .starting = 1);
    if (root != NULL)
    {
        EMBED_CALL(window_group_read, GuiWindowCtx, .window = window, .entries = entries);
        view_session_restore(root, entries, window->rows, window->columns);
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries_read});
    // the command the window started with, run as the menus run it
    const Outcome *const launch = command_line_launched();
    if (launch->command[0] != '\0')
    {
        const char *words[LAUNCH_ARGS];
        for (unsigned int at = 0u; at < launch->args; at += 1u)
        {
            words[at] = EMBED_CALL(command_line_table.launch_arg, CommandLineCfg, .launch = launch, .at = at);
        }
        (void)window_command_named(launch->command, words, launch->args);
    }
    EMBED_CALL(window_file_started, GuiWindowCtx, .window = window);
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
    // the strip's switch, read with the settings, makes its claim
    EMBED_CALL(window_autohide, GuiWindowCtx, .window = window, .on = window->editing);
    // the pane in sight collapses a rest after the window begins, where the pointer never comes to it
    EMBED_CALL(window_sides.settle, SidesCfg, .sides = &window->chrome.sides, .time_ms = clock_milliseconds());
    if (window->chrome.wordmark.exists && !window->chrome.wordmark.tree_read)
    {
        EMBED_CALL(wordmark_still_table.tree_read, WordmarkStillCfg, .wordmark = &window->chrome.wordmark);
    }
    window->pending = 1;
}

void gui_window_start(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_start_called(args);
    window_frames_given();
}

// a command of the command line run, with each notice that it posts shown at once as its answer
static int window_command_asked(const char *command, const char *const *words, unsigned int count)
{
    notices_command();
    const int ran = window_command_named(command, words, count);
    notices_commanded();
    return ran;
}

static void window_step_called(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    // each command owes the frame that window_command_named gives it
    (void)reach_take(&(ReachCfg){.run = window_command_asked});
    EMBED_CALL(window_glide_step, GuiWindowCtx, .window = window);
    // The door's read of the relative motion, kept as it came. It answers the counts added up since the last read, and
    // the counts start again. A count of a mouse moved for years is far inside 20 digits
    if (window->relative_read_held)
    {
        char counts[48];
        VerbaLinea line = {counts, sizeof(counts), 0ULL};
        mmgr_line_decimal_signed(&line, window->relative_x);
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal_signed(&line, window->relative_y);
        (void)mmgr_line_finish(&line);
        window->relative_x = 0LL;
        window->relative_y = 0LL;
        window->relative_read_held = 0;
        reach_held_answer(&(ReachCfg){.done = 1, .text = counts});
    }
    // a door macro command's answer, given once its steps are all answered or its text is ready
    if (window->macro_held)
    {
        char text[ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        int done = 0;
        if (EMBED_CALL(cli_door_macro.step, CliDoorMacroCfg, .out = &line, .done = &done))
        {
            (void)mmgr_line_finish(&line);
            window->macro_held = 0;
            reach_held_answer(&(ReachCfg){.done = done, .text = text});
        }
        window->pending = 1;
    }
    // a sessions command's answer, given once the module has every host's line
    if (window->sessions_held)
    {
        char text[ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        int done = 0;
        if (EMBED_CALL(cli_sessions.step, CliSessionsCfg, .out = &line, .done = &done))
        {
            (void)mmgr_line_finish(&line);
            window->sessions_held = 0;
            reach_held_answer(&(ReachCfg){.done = done, .text = text});
        }
        window->pending = 1;
    }
    if (cli_scripts_marks_step())
    {
        window->pending = 1;
    }
    if (servers_problems_step())
    {
        window->chrome.side_menu.problems_marked = servers_problems_counts().errors != 0u;
        window->pending = 1;
    }
    if (servers_panels_step())
    {
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        window->pending = 1;
    }
    if (terminal_tabs_step())
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
    }
    EMBED_CALL(window_notebook_follow, GuiWindowCtx, .window = window);
    window->pending = notices_step() || window->pending;
    if (menus_rest())
    {
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
    if (EMBED_ATOMIC_LOAD(&s_window_colored) != 0u)
    {
        EMBED_ATOMIC_STORE(&s_window_colored, 0u);
        // The colorer colored more lines, or a worker's answer landed for the view, as the bracket pair does. The text
        // does not change. Where the colors moved, the runs, the map's colors, the crumbs and the outline can change,
        // and the whole frame draws. Where they did not, the frame alone moved, and the editor's part draws
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 1);
        EMBED_CALL(window_frame_telemetry, GuiWindowCtx, .window = window, .key = "colored");
        if (window->recolored)
        {
            EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW, .on = 1);
            window->pending = 1;
        }
    }
    // a run of tests reported on its own thread: the pane drawn anew
    window->pending = EMBED_CALL(cli_tests_pane.changed, CliTestsPaneCfg, .at = 0u) || window->pending;
    const unsigned long long now_ms = clock_milliseconds();
    // the query runs listed and the opened live runs read on their beats, and the side_menu's Runs mark goes with them
    if (EMBED_CALL(cli_runs_pane.step, CliRunsPaneCfg, .root = command_line_root(), .now_ms = now_ms,
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = &gui_runs_table)))
    {
        EMBED_CALL(cli_runs_pane.marks, CliRunsPaneCfg, .live_out = &window->chrome.side_menu.runs_live,
                   .panicked_out = &window->chrome.side_menu.runs_panicked);
        window->pending = 1;
    }
    // the explorer's folders listed again as the watch reports entries that came and went
    if (cli_files_explorer_changed())
    {
        cli_files_explorer_refresh();
        window->pending = 1;
    }
    // In the remote mode a far file's text that came opens its view. A save that the far imp refused goes out as a
    // failure's notice
    if (command_line_remote() && cli_remote_views_changed())
    {
        char opening[PATH_MAX_LEN];
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = opening, .src = window->remote_opening, .cap = sizeof(opening)});
        window->remote_opening[0] = '\0';
        if (opening[0] != '\0')
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = opening, .place = NULL);
        }
        char refused[ERR_MSG_MAX_LEN];
        if (cli_remote_views_refused(refused))
        {
            notice_post(&(NoticesCfg){.text = refused, .failed = 1});
        }
        window->pending = 1;
    }
    // The Search pane's query runs as its rest passes, or as the watch marks what it found stale. The Git pane's graph
    // and the Changes read again the same way while each is in sight
    window->pending =
        EMBED_CALL(cli_search_pane.step, CliSearchPaneCfg, .root = command_line_root(), .now_ms = now_ms) ||
        window->pending;
    // the quick open's rows asked for again while the read of the tree runs
    window->pending = EMBED_CALL(cli_quick.again, CliQuickCfg, .now_ms = now_ms) || window->pending;
    // A statement that the Database pane ran on its thread adopted as it ends. Its grid then opens over the editor. The
    // grid reads the rows the view reaches
    window->pending = EMBED_CALL(cli_db_pane.step, CliDbPaneCfg, .now_ms = now_ms) || window->pending;
    static int s_db_running;
    const int db_running = EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u);
    if (s_db_running && !db_running)
    {
        EMBED_CALL(window_work.open, WorkCfg, .work = &args->window->work, .table = &gui_dbgrid_table,
                   .frame = &window->frame);
        window->pending = 1;
    }
    s_db_running = db_running;
    window->pending = EMBED_CALL(cli_db_grid_step.step, CliDbGridStepCfg, .now_ms = now_ms) || window->pending;
    // Git Blame follows the displayed view
    window->pending = cli_line_history_step() || window->pending;
    window->editor.history = cli_line_history();
    // the displayed file's path, which the editor's rows read their breakpoints by
    static char s_editor_path[PATH_MAX_LEN];
    unsigned long long editor_row = 0ULL;
    window->editor.path = EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window,
                                     .value_out = s_editor_path, .row_out = &editor_row)
                              ? s_editor_path
                              : NULL;
    EMBED_CALL(window_margin_step, GuiWindowCtx, .window = window);
    window->pending = EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = command_line_root(), .now_ms = now_ms,
                                 .on = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                                  .table_read = &gui_git_table)) ||
                      window->pending;
    window->pending = EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = command_line_root(),
                                 .on = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                                  .table_read = &gui_changes_table)) ||
                      window->pending;
    EMBED_CALL(window_runs_ended_step, GuiWindowCtx, .window = window);
    EMBED_CALL(window_ground_step, GuiWindowCtx, .window = window);
    // the edits that a server asked the window to write, taken and written into the tree's views
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const int written = servers_edits_take(&(ServersEditsCfg){
            .root = command_line_root(), .rows = window->rows, .columns = window->columns, .err_msg = &err_msg});
        if (written < 0)
        {
            why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-step.language-server-s-edits", .name = why);
        }
        else if (written > 0)
        {
            EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
        }
    }
    // what the jobs' runs reported on their threads, taken into the Run pane's rows, and the pane in the foot goes with
    // its last row
    if (EMBED_CALL(job_runs_woken.step, JobRunsWokenCfg, .woken = NULL))
    {
        if (EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window) == &gui_run_table)
        {
            EMBED_CALL(gui_run_pane.follow, GuiPaneCfg, .table = &gui_run_table,
                       .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window), .frame = &window->frame);
        }
        window->pending = 1;
    }
    // the Profile pane's reports read as the profile run writes them
    window->pending = EMBED_CALL(cli_profile_pane.step, CliProfilePaneCfg, .now_ms = now_ms) || window->pending;
    // the Review pane's pull request comments taken as a read or an act ends
    EMBED_CALL(window_comments_step, GuiWindowCtx, .window = window);
    // the Containers pane's list taken as a read or an act ends
    window->pending = EMBED_CALL(cli_containers_pane.step, CliContainersPaneCfg, .kind = 0u) || window->pending;
    // the Debug pane's events read as its sessions' adapters report them
    window->pending =
        EMBED_CALL(debug_pane_view.step, DebugPaneViewCfg, .root = command_line_root(), .now_ms = now_ms) ||
        window->pending;
    // a session of Debug File with Its C followed until it reports its process, then its native code attached
    EMBED_CALL(window_debug_mixed_follow, GuiWindowCtx, .window = window);
    // the Comms pane listed again as the comms layer moves while in sight, and a send's answer taken in
    window->pending = EMBED_CALL(comms_pane.step, CommsPaneCfg, .root = command_line_root(), .now_ms = now_ms,
                                 .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                                         .table_read = &gui_comms_table)) ||
                      window->pending;
    // the split laid out again where the views of its halves moved
    EMBED_CALL(window_split_follow, GuiWindowCtx, .window = window);
    // the definitions read again where the word under the cursor moved
    EMBED_CALL(window_definitions_follow, GuiWindowCtx, .window = window);
    // The preview's rectangle laid out again where its mode or its share moved, and the editor's size passed on. Its
    // items step for the view displayed in it, and its rectangle draws anew where they moved.
    //
    // A floated preview leaves no preview in the main window, and its items step at the floated window's size. The
    // preview turned off goes back from the floated window
    {
        // a mode is one of three
        const int mode = (int)EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = now_ms);
        if ((window->floated_part == GUI_FLOATED_PREVIEW) && (mode == (int)CLI_PREVIEW_OFF))
        {
            EMBED_CALL(window_floated_part_set, GuiWindowCtx, .window = window, .at = GUI_FLOATED_TOOL);
        }
        const int floats = window->floated_part == GUI_FLOATED_PREVIEW;
        const int preview_mode = floats ? (int)CLI_PREVIEW_OFF : mode;
        const WindowFrame *const shown = floats ? &window->floated_frame : &window->frame;
        // a share is below a thousand
        const int preview_share = (int)EMBED_CALL(cli_preview.share_get, CliPreviewCfg, .now_ms = now_ms);
        if ((preview_mode != window->frame.preview_mode) || (preview_share != window->frame.preview_share))
        {
            window->frame.preview_share = preview_share;
            EMBED_CALL(frame_displayed.preview, FrameDisplayedCfg, .frame = &window->frame, .displayed = preview_mode);
            if (window->chrome.stage != NULL)
            {
                window->chrome.stages_stale = 1;
                EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
            }
            EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
            window->pending = 1;
        }
        // a step that moved the items draws the preview's rectangle alone, as a change of the frame
        if (EMBED_CALL(cli_preview.step, CliPreviewCfg, .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u),
                       .root = command_line_root(), .now_ms = now_ms, .width_px = shown->preview.width,
                       .height_px = shown->preview.height, .scale = shown->scale))
        {
            window->floated_pending = window->floated_pending || floats;
            if (!floats)
            {
                EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = window->frame.preview);
            }
        }
    }
    // The RAM readout reads the working set on every tick, and a change the readout shows, a tenth of a megabyte,
    // draws it. Nothing here sets a deadline, and an idle window draws no frame for it
    ProcessMemory measured;
    const unsigned long long was = window->memory_bytes;
    window->memory_bytes = EMBED_CALL(pid_internal.process_memory, PidCtx, .pid = process_own(), .memory = &measured)
                               ? measured.working
                               : 0ULL;
    // a readout that changes draws the status bar alone, as a change of the frame, and not a whole frame
    if ((window->memory_bytes / MEMORY_TENTH) != (was / MEMORY_TENTH))
    {
        EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = window->frame.status);
    }
    // The pages of the cellblock no cell holds go back to the system, and the working set then reads the live cells.
    // The release runs on a tick that runs for another reason, at most once in MEMORY_MS. It closes the cellblock
    // and walks every free page. Thus it runs only where the working set grew by MEMORY_GROWN after the last
    // release. A working set that did not grow holds no pages that a take touched again. It also waits for
    // MEMORY_MS without input: a take in use touches its pages again, and each page given back faults in once more
    window->memory_released_bytes =
        (window->memory_bytes < window->memory_released_bytes) ? window->memory_bytes : window->memory_released_bytes;
    // The overseer's tick on this, the main thread. The tick reads each process that it watches and applies its
    // limits. A changed state draws the dots again. Each half blink also draws them while a dot blinks
    const int overseen =
        EMBED_CALL(cli_overseer.tick, CliOverseerCfg, .now_ms = now_ms, .telemetry = window->telemetry);
    const unsigned long long blink = now_ms / CLI_OVERSEER_BLINK_MS;
    window->pending = overseen || ((blink != window->dots_blink) && cli_overseer_blinking()) || window->pending;
    window->dots_blink = blink;
    if (now_ms >= window->memory_due_ms)
    {
        if (window->telemetry)
        {
            pool_telemetry_log();
        }
        if ((now_ms >= window->input_ms + MEMORY_MS) &&
            (window->memory_bytes >= window->memory_released_bytes + MEMORY_GROWN))
        {
            pool_idle_released();
            window->memory_released_bytes =
                EMBED_CALL(pid_internal.process_memory, PidCtx, .pid = process_own(), .memory = &measured)
                    ? measured.working
                    : 0ULL;
        }
        window->memory_due_ms = now_ms + MEMORY_MS;
    }
    EMBED_CALL(busy_running.work, BusyRunningCfg, .busy = &window->busy, .running = servers_problems_checking(),
               .now_ms = clock_milliseconds());
}

void gui_window_step(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_step_called(args);
    window_frames_given();
}

// The panels over the editor drawn inside the work's inside. The hover goes under its word, and nothing shows where
// the word's line left the rows. The completion goes under the prefix's first cell, and the signature over the
// cursor's row
EMBED_INLINE void window_panels_draw(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window->frame;
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = frame->scale);
    const float cell =
        EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = &args->window->glyphs, .size = size);
    Rect anchor;
    const HoverPanel *const hover = args->window->hover.panel;
    args->window->hover.rect = (Rect){0, 0, 0, 0};
    if ((hover != NULL) && EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                                      .editor_read = &args->window->editor, .place = frame->editor, .cell = cell,
                                      .scale = frame->scale, .line = hover->line, .col = hover->from, .rect = &anchor))
    {
        EMBED_CALL(gui_hover_raster.draw, GuiHoverRasterCfg, .hover = &args->window->hover,
                   .raster = args->window->raster, .glyphs = &args->window->glyphs, .palette = args->window->palette,
                   .anchor = anchor, .bounds = frame->inside, .scale = frame->scale);
    }
    const CompletionPanel *const completions = args->window->suggest.panel;
    args->window->suggest.rect = (Rect){0, 0, 0, 0};
    args->window->suggest.list = (Rect){0, 0, 0, 0};
    if ((completions != NULL) &&
        EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                   .editor_read = &args->window->editor, .place = frame->editor, .cell = cell, .scale = frame->scale,
                   .line = completions->line, .col = completions->from, .rect = &anchor))
    {
        EMBED_CALL(gui_suggest_raster.draw, GuiSuggestRasterCfg, .suggest = &args->window->suggest,
                   .raster = args->window->raster, .glyphs = &args->window->glyphs, .palette = args->window->palette,
                   .anchor = anchor, .bounds = frame->inside, .scale = frame->scale);
    }
    args->window->signature.rect = (Rect){0, 0, 0, 0};
    if ((args->window->signature.panel != NULL) && (args->window->editor.frame != NULL) &&
        EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                   .editor_read = &args->window->editor, .place = frame->editor, .cell = cell, .scale = frame->scale,
                   .line = args->window->editor.frame->cursor.line, .col = args->window->editor.frame->cursor.col,
                   .rect = &anchor))
    {
        EMBED_CALL(gui_signature_raster.draw, GuiSignatureRasterCfg, .signature = &args->window->signature,
                   .raster = args->window->raster, .glyphs = &args->window->glyphs, .palette = args->window->palette,
                   .anchor = anchor, .bounds = frame->inside, .scale = frame->scale);
    }
    // the rename box over the name's cell, where the name's line is among the rows
    if (args->window->rename.open &&
        EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                   .editor_read = &args->window->editor, .place = frame->editor, .cell = cell, .scale = frame->scale,
                   .line = args->window->rename.from.line, .col = args->window->rename.from.col, .rect = &anchor))
    {
        EMBED_CALL(gui_rename.draw, GuiRenameCfg, .rename = &args->window->rename, .raster = args->window->raster,
                   .glyphs = &args->window->glyphs, .palette = args->window->palette, .anchor = anchor,
                   .bounds = frame->inside, .scale = frame->scale);
    }
    // The box of the far tree at the top of the work, a quarter of its width in. Its line is as tall as a line of code
    if (args->window->remote.open)
    {
        const int line =
            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = frame->scale);
        const Rect top = {frame->inside.x + (frame->inside.width / 4), frame->inside.y + line, 0, line};
        EMBED_CALL(gui_rename.draw, GuiRenameCfg, .rename = &args->window->remote, .raster = args->window->raster,
                   .glyphs = &args->window->glyphs, .palette = args->window->palette, .anchor = top,
                   .bounds = frame->inside, .scale = frame->scale);
    }
    // the box of a command's words where the far tree's box goes
    if (args->window->words.open)
    {
        const int line =
            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = frame->scale);
        const Rect top = {frame->inside.x + (frame->inside.width / 4), frame->inside.y + line, 0, line};
        EMBED_CALL(gui_rename.draw, GuiRenameCfg, .rename = &args->window->words, .raster = args->window->raster,
                   .glyphs = &args->window->glyphs, .palette = args->window->palette, .anchor = top,
                   .bounds = frame->inside, .scale = frame->scale);
    }
    // the quick open over every part, near the top of the work
    EMBED_CALL(gui_quick.draw, GuiQuickCfg, .raster = args->window->raster, .glyphs = &args->window->glyphs,
               .palette = args->window->palette, .frame = frame, .pointed = -1);
}

// what the status bar shows, from the view displayed, the editor's frame as last taken, the notices and the window's
// own
static GuiStatus window_status_read(const GuiWindowCtx *args)
{
    const ViewFrame *const displayed = args->window_read->editor.frame;
    const int at = editor_view_displayed();
    // the view displayed is among the views: its path copied into the window thread's own buffer, which the status
    // reads
    static char s_status_path[PATH_MAX_LEN];
    char key[NAME_MAX_LEN];
    const int named = (at >= 0) && view_path_at(&(ViewAtCfg){.at = (unsigned int)at, .path_out = s_status_path}) &&
                      editor_view_key(&(ViewAtCfg){.at = (unsigned int)at, .key_out = key});
    // the notice on show: its first line copied into the window thread's own buffer, which the status reads
    static char s_status_notice[PATH_MAX_LEN];
    const int noticed = notice_displayed(&(NoticesCfg){.text_out = s_status_notice});
    const Position none = {0ULL, 0ULL};
    const Position cursor = (displayed != NULL) ? displayed->cursor : none;
    const Position anchor = (displayed != NULL) ? displayed->anchor : none;
    // the layout that the CLI holds, copied into the record that the bar draws from
    static GuiStatusLayout s_status_layout;
    const CliStatusLayout *const layout = cli_view_layout_status();
    _Static_assert(sizeof(s_status_layout.order) == sizeof(layout->order), "the bar has the items of the CLI's layout");
    memor.cpy(&(MemoriaCfg){.dst = s_status_layout.order, .src = layout->order, .bytes = sizeof(layout->order)});
    s_status_layout.hidden = layout->hidden;
    return (GuiStatus){named ? s_status_path : "",
                       displayed != NULL,
                       cursor.line,
                       cursor.col,
                       anchor.line,
                       anchor.col,
                       named && EMBED_CALL(editor_document.crlf, DocumentCfg, .key = key),
                       (displayed != NULL) ? displayed->indent_tabs : -1,
                       (displayed != NULL) ? displayed->indent_size : 4u,
                       args->window_read->memory_bytes,
                       noticed ? s_status_notice : "",
                       command_line_notice_failed(),
                       notices_focused(),
                       notices_waiting(),
                       &s_status_layout,
                       args->window_read->plugin_badge,
                       g_gui_status_items,
                       g_gui_status_items_count,
                       NULL};
}

// The view drawn: the tabs row, the editor with the map beside it, and the side where one is on display. Each goes on
// the ground where the base put it, and the panels go over them
EMBED_INLINE void window_view_draw(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window->frame;
    const Palette *const palette = args->window->palette;
    Raster *const raster = args->window->raster;
    EMBED_CALL(window_tabs_follow, GuiWindowCtx, .window = args->window);
    // the tabs' beads bake one a frame, and the window owes a frame while any waits
    args->window->pending =
        (EMBED_CALL(gui_tabs_glyphs_frame.draw, GuiTabsGlyphsFrameCfg, .raster = raster,
                    .glyphs = &args->window->glyphs, .palette = palette, .frame = frame,
                    .buttons = &args->window->tab_buttons, .time_ms = clock_milliseconds()) != 0u) ||
        args->window->pending;
    // The ink of the caret's blink, before the editor draws. The other cursors' carets take it with the text, and the
    // view's own caret takes it last
    args->window->caret_color = EMBED_CALL(window_caret_color, GuiWindowCtx, .window_read = args->window);
    args->window->editor.caret_color = args->window->caret_color;
    // The view over the editor drawn in its place, else the editor. The displayed file's diagnostics get a line under
    // them on the rows drawn, and the map goes beside it
    Work *const work = EMBED_CALL(window_work_here, GuiWindowCtx, .window = args->window);
    if (EMBED_CALL(window_work.is_open, WorkCfg, .work_read = work))
    {
        EMBED_CALL(window_work.draw, WorkCfg, .work_read = work, .frame = frame, .raster = raster,
                   .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = palette);
    }
    else
    {
        // the token names' colors retained for the editor's text and the map, read again only where the names change
        EMBED_CALL(gui_editor_palette.colors_retain, GuiEditorPaletteCfg, .editor = &args->window->editor,
                   .palette = palette);
        EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .editor = &args->window->editor,
                   .raster = raster, .glyphs = &args->window->glyphs, .palette = palette, .place = frame->editor,
                   .notch = (frame->controls_pane_share > 0) ? frame->controls_pane : (Rect){0, 0, 0, 0},
                   .radius = frame->radius, .scale = frame->scale,
                   .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u));
        // the second split's view in its half, with no caret and no scrollbars
        if (args->window->beside.frame != NULL)
        {
            EMBED_CALL(gui_editor_palette.colors_retain, GuiEditorPaletteCfg, .editor = &args->window->beside,
                       .palette = palette);
            EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .editor = &args->window->beside,
                       .raster = raster, .glyphs = &args->window->glyphs, .palette = palette, .place = frame->split,
                       .notch = (frame->controls_pane_share > 0) ? frame->controls_pane : (Rect){0, 0, 0, 0},
                       .radius = frame->radius, .scale = frame->scale,
                       .key = EMBED_CALL(window_beside_key, GuiWindowCtx, .window = args->window));
        }
        const unsigned int code_size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                                .pixels = GUI_CODE_SIZE, .scale = frame->scale);
        EMBED_CALL(gui_problems_path_raster.underlined, GuiProblemsPathRasterCfg, .editor = &args->window->editor,
                   .raster = raster, .palette = palette, .place = frame->editor,
                   .cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = &args->window->glyphs,
                                      .size = code_size),
                   .scale = frame->scale);
        EMBED_CALL(gui_minimap_position.draw, GuiMinimapPositionCfg, .map = &args->window->minimap, .raster = raster,
                   .palette = palette, .editor = &args->window->editor, .place = frame->map_whole, .clip = frame->map,
                   .scale = frame->scale,
                   .on_screen = EMBED_CALL(window_on_screen, GuiWindowCtx, .window_read = args->window));
        // the editor's scrollbars, down its right side and across its foot, each where the view is on the grid
        for (int across = 0; across <= 1; across += 1)
        {
            EMBED_CALL(window_editor_bar_layout, GuiWindowCtx, .window = args->window, .on = across);
            unsigned long long total = 0ULL;
            unsigned long long displayed = 0ULL;
            unsigned long long first = 0ULL;
            EMBED_CALL(window_editor_bar_numbers, GuiWindowCtx, .window_read = args->window, .on = across,
                       .total_out = &total, .displayed_out = &displayed, .first_out = &first);
            EMBED_CALL(window_scrollbar.draw, ScrollbarCfg,
                       .bar_read = across ? &args->window->editor_across : &args->window->editor_down, .raster = raster,
                       .palette = palette, .total = total, .displayed = displayed, .first = first,
                       .pointed = args->window->editor_bar_dragged == (across ? 2u : 1u));
        }
    }
    // the preview beside the text or over the editor's rectangle, as its mode positions the frame
    EMBED_CALL(gui_preview.draw, GuiPreviewCfg, .raster = raster, .glyphs = &args->window->glyphs, .palette = palette,
               .frame = frame);
    // The tabs row's scrollbar hangs over the editor's top while the row holds more tabs than it shows. It is
    // only while the row is whole
    if (frame->tabs_share >= FIXED_ONE)
    {
        EMBED_CALL(window_tabs_bar_layout, GuiWindowCtx, .window = args->window);
        unsigned long long whole = 0ULL;
        unsigned long long width = 0ULL;
        unsigned long long left = 0ULL;
        EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = args->window, .total_out = &whole,
                   .displayed_out = &width, .first_out = &left);
        // the band the row grows down by takes the row's own ground, as the page's row does
        if (EMBED_CALL(window_scrollbar.needed, ScrollbarCfg, .total = whole, .displayed = width))
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                       .rect = args->window->tabs_bar.rect, .color = palette->surface);
        }
        EMBED_CALL(window_scrollbar.draw, ScrollbarCfg, .bar_read = &args->window->tabs_bar, .raster = raster,
                   .palette = palette, .total = whole, .displayed = width, .first = left,
                   .pointed = args->window->editor_bar_dragged == 3u);
    }
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->side) &&
        (args->window->chrome.side_menu.displayed >= 0))
    {
        // the tool displayed is among the tools; its pane drawn where it is as it slides, the side its rectangle moved
        // by its way gone
        const Tool *const tool = EMBED_CALL(window_tool, GuiWindowCtx, .window_read = args->window);
        WindowFrame slid = *frame;
        slid.side = frame->side_pane;
        EMBED_CALL(gui_pane.draw, GuiPaneCfg,
                   .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = args->window),
                   .pane_read = EMBED_CALL(window_pane, GuiWindowCtx, .window = args->window), .frame = &slid,
                   .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = palette,
                   .title = command_line_message(tool->label),
                   .tree = (args->window->title != NULL) ? args->window->title : "",
                   .cursor_line =
                       (args->window->editor.frame != NULL) ? args->window->editor.frame->cursor.line : 0ULL);
    }
    // the Definitions pane in its column at the right, where the column shows
    const GuiPaneTable *const definitions =
        EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = args->window);
    if (definitions != NULL)
    {
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = definitions, .pane_read = &args->window->definitions_pane,
                   .frame = frame, .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons,
                   .palette = palette, .title = command_line_message("tool.definitions"),
                   .tree = (args->window->title != NULL) ? args->window->title : "",
                   .cursor_line =
                       (args->window->editor.frame != NULL) ? args->window->editor.frame->cursor.line : 0ULL);
    }
    // the pane of the tool docked at the right, in the side at the right
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = args->window);
    if (right != NULL)
    {
        // the tool at the right is among the tools
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = right,
                   .pane_read = EMBED_CALL(window_right_pane, GuiWindowCtx, .window = args->window), .frame = frame,
                   .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = palette,
                   .title = command_line_message(g_tools[args->window->chrome.side_menu.right].label),
                   .tree = (args->window->title != NULL) ? args->window->title : "",
                   .cursor_line =
                       (args->window->editor.frame != NULL) ? args->window->editor.frame->cursor.line : 0ULL);
    }
    // The panel drawn where it is as it arrives, its rectangle and its views' moved down by its way left. It is the
    // footer tool's pane where one is in it, else the terminal
    WindowFrame arriving = *frame;
    arriving.terminal = frame->terminal_drawn;
    arriving.terminal_views = frame->terminal_views_drawn;
    const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window);
    if (foot != NULL)
    {
        // the footer tool is among the tools
        EMBED_CALL(
            gui_pane.draw, GuiPaneCfg, .table = foot,
            .pane_read = EMBED_CALL(window_foot_pane_read, GuiWindowCtx, .window_read = args->window),
            .frame = &arriving, .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons,
            .palette = palette, .title = command_line_message(g_tools[args->window->chrome.side_menu.foot].label),
            .tree = (args->window->title != NULL) ? args->window->title : "",
            .cursor_line = (args->window->editor.frame != NULL) ? args->window->editor.frame->cursor.line : 0ULL);
    }
    else
    {
        EMBED_CALL(gui_terminal.draw, GuiTerminalCfg, .terminal_read = &args->window->terminal, .frame = &arriving,
                   .glyphs = &args->window->glyphs, .raster = raster, .palette = palette);
    }
    // the change peek over the editor, under the lines of the change the CLI shows
    {
        const unsigned int peek_size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                                .pixels = GUI_CODE_SIZE, .scale = frame->scale);
        EMBED_CALL(gui_change_peek.draw, GuiChangePeekCfg, .raster = raster, .glyphs = &args->window->glyphs,
                   .icons = &args->window->icons, .palette = palette, .editor_read = &args->window->editor,
                   .place = frame->editor, .bounds = frame->inside,
                   .cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = &args->window->glyphs,
                                      .size = peek_size),
                   .scale = frame->scale);
        // the reference peek over the editor, under the line it opened on
        EMBED_CALL(gui_reference_peek.draw, GuiReferencePeekCfg, .raster = raster, .glyphs = &args->window->glyphs,
                   .icons = &args->window->icons, .palette = palette, .editor_read = &args->window->editor,
                   .place = frame->editor, .bounds = frame->inside,
                   .cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = &args->window->glyphs,
                                      .size = peek_size),
                   .scale = frame->scale, .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u));
    }
    window_panels_draw(args);
}

static void window_draw_called(const GuiWindowCfg *args)
{
    const WindowFrame *const frame = &args->window->frame;
    const Palette *const palette = args->window->palette;
    Raster *const raster = args->window->raster;
    // A frame with a clip draws again only the frame's changes, and the caret and the circle are as they were
    // outside it
    const Rect clip = raster->clip;
    const int clipped = (clip.width > 0) && (clip.height > 0);
    args->window->pending = 0;
    if (!clipped)
    {
        // a whole frame draws every change
        args->window->caret_alone = 0;
        args->window->busy_alone = 0;
        args->window->damage = (Rect){0, 0, 0, 0};
    }
    if (raster->pixels == NULL)
    {
        return;
    }
    // The base: the lattice, the glass sheet about the work, the grounds of the work's parts and the panes that slid
    // in. While the large name is there, the view does not draw and the lattice shows through the work
    const int view_displayed = !args->window->chrome.wordmark.exists;
    const unsigned long long now_ms = clock_milliseconds();
    const int based_anew = EMBED_CALL(gui_chrome.ground, GuiChromeCfg, .chrome = &args->window->chrome,
                                      .frame_read = frame, .palette = palette, .raster = raster, .time_ms = now_ms);
    // the theme's image over the editor's ground, where the base drew anew and the view shows
    if (view_displayed && based_anew)
    {
        EMBED_CALL(window_theme_image_draw, GuiWindowCtx, .window = args->window);
    }
    // the base of a whole frame kept, and the corners of the panes rounded on the glass table
    EMBED_CALL(gui_chrome.panes, GuiChromeCfg, .chrome = &args->window->chrome, .frame_read = frame, .palette = palette,
               .raster = raster, .time_ms = now_ms);
    // The work's inside: the tabs row, the editor with the map beside it, and the side where one is on display. Each
    // goes on the ground where the base put it
    if (view_displayed)
    {
        EMBED_CALL(window_view_draw, GuiWindowCtx, .window = args->window);
    }
    // The work's outline, the strip, the bar with its title and tools, the controls and the status bar. While
    // Preferences' window holds the focus, the signal is on its sheet's outline and the work's head and left take the
    // right's line
    const GuiStatus status = EMBED_CALL(window_status_read, GuiWindowCtx, .window_read = args->window);
    EMBED_CALL(gui_chrome.parts, GuiChromeCfg, .chrome = &args->window->chrome, .frame_read = frame, .palette = palette,
               .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons,
               .title = args->window->title, .top_tools = g_top_menu_tools,
               .marked = ((notices_waiting() != 0u) || notice_displayed(&(NoticesCfg){.text_out = NULL}))
                             ? TOP_MENU_TOOL_NOTIFICATIONS
                             : TOP_MENU_TOOL_NONE,
               .focused = !(args->window->preferences_view.preferences.displayed &&
                            args->window->preferences_view.preferences.focused),
               .status = &status, .time_ms = now_ms);
    EMBED_CALL(gui_reader_bar.draw, GuiReaderBarCfg, .frame = frame, .raster = raster, .glyphs = &args->window->glyphs,
               .icons = &args->window->icons, .palette = palette, .pointed = args->window->reader_bar_pointed);
    EMBED_CALL(gui_menubar_glyphs_frame.titles_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &args->window->menubar,
               .raster = raster, .glyphs = &args->window->glyphs, .palette = palette, .frame = frame);
    // the large name as it is or goes, the funnel over the whole window, and the eye over the bar and the side_menu
    EMBED_CALL(gui_chrome.wordmark, GuiChromeCfg, .chrome = &args->window->chrome, .frame_read = frame,
               .palette = palette, .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons,
               .time_ms = now_ms);
    // the menus open go over every part, and the tip over them
    EMBED_CALL(gui_menubar_glyphs_frame.menus_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &args->window->menubar,
               .raster = raster, .glyphs = &args->window->glyphs, .palette = palette, .frame = frame);
    // the frame's size is pixels, well inside an int
    EMBED_CALL(tip_raster.draw, TipRasterCfg, .tip = &args->window->tip, .raster = raster,
               .glyphs = &args->window->glyphs, .palette = palette,
               .bounds = (Rect){0, 0, (int)frame->width, (int)frame->height}, .scale = frame->scale);
    // The caret last, at the ink its blink is at, where no panel or menu lies over it. It draws over the frame whole,
    // and its blink's flips draw it again alone. No caret shows while the view does not draw
    const Rect caret =
        EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg, .editor_read = &args->window->editor,
                   .glyphs = &args->window->glyphs, .place = frame->editor, .scale = frame->scale);
    // A clipped frame draws the caret only where the clip holds the caret and the caret drawn last. The caret writes
    // its pixels itself and saves those under it, and outside the clip it is as it was
    const Rect caret_in = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = caret, .other = clip);
    const Rect drawn = args->window->editor.caret_rect;
    const Rect drawn_in = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = drawn, .other = clip);
    const int caret_held = (caret_in.width == caret.width) && (caret_in.height == caret.height);
    const int drawn_held =
        !args->window->editor.caret_saved || ((drawn_in.width == drawn.width) && (drawn_in.height == drawn.height));
    const int caret_reached = !clipped || (caret_held && drawn_held);
    if (caret_reached && view_displayed && !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = caret) &&
        !EMBED_CALL(window_caret_cover, GuiWindowCtx, .window_read = args->window, .caret = caret))
    {
        (void)EMBED_CALL(gui_editor_raster.caret_draw, GuiEditorRasterCfg, .editor = &args->window->editor,
                         .raster = raster, .palette = palette, .caret = caret);
        args->window->caret_alone = 0;
    }
    else if (!clipped)
    {
        args->window->editor.caret_saved = 0;
    }
    // The busy circle over all of it, the pixels under it saved for its stages' steps. A clipped frame draws it only
    // where the clip holds it
    if (!clipped || !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                                .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                                   .one = args->window->busy.under_rect, .other = clip)))
    {
        EMBED_CALL(busy_frame.draw, BusyFrameCfg, .now_ms = clock_milliseconds(), .busy = &args->window->busy,
                   .raster = raster, .palette = palette, .frame = frame);
    }
}

void gui_window_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_draw_called(args);
    window_frames_given();
}

static Rect window_damage_draw_called(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    Raster *const back = window->raster;
    Raster *const displayed = (window->displayed != NULL) ? window->displayed : back;
    const Rect damage = window->damage;
    window->damage = (Rect){0, 0, 0, 0};
    if (displayed->pixels == NULL)
    {
        return (Rect){0, 0, 0, 0};
    }
    // a raster's sides are far inside what an int represents
    const Rect cut = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = damage,
                                .other = (Rect){0, 0, (int)displayed->width, (int)displayed->height});
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = cut))
    {
        return cut;
    }
    // the frame drawn as a whole frame is, on the raster displayed, every write cut to the changes
    window->raster = displayed;
    displayed->clip = cut;
    gui_window_draw(args);
    displayed->clip = (Rect){0, 0, 0, 0};
    window->raster = back;
    return cut;
}

Rect gui_window_damage_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    const Rect answer = window_damage_draw_called(args);
    window_frames_given();
    return answer;
}

static void window_hits_called(const GuiWindowHitsCfg *args)
{
    const WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->frame;
    ViewHits *const hits = args->hits;
    // the menu bar's titles and its open menus are the client's, not the caption's
    unsigned int clients = 0u;
    for (unsigned int at = 0u; at < window->menubar.titles; at += 1u)
    {
        hits->client[clients] = window->menubar.title[at].rect;
        clients += 1u;
    }
    const unsigned int levels = menus_levels();
    for (unsigned int level = 0u; (level < levels) && (level < MENUBAR_MENU_LEVELS); level += 1u)
    {
        hits->client[clients] = window->menubar.menu_rect[level];
        clients += 1u;
    }
    hits->clients = clients;
    // the window's sizes, the controls, the eye, the bar's tools and the caption
    EMBED_CALL(gui_chrome.hits, GuiChromeCfg, .chrome_read = &window->chrome, .frame_read = frame, .hits = hits,
               .time_ms = clock_milliseconds());
    // the reader's toolbar row is the client's, its buttons and the room between them
    hits->client[hits->clients] = frame->reader_bar;
    hits->clients += 1u;
}

void gui_window_hits(const GuiWindowHitsCfg *args)
{
    window_frames_taken();
    window_hits_called(args);
    window_frames_given();
}

static unsigned int window_hit_called(const GuiWindowInputCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_table.hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return EMBED_CALL(gui_chrome.hit_of, GuiChromeCfg, .hits_read = &hits, .x = args->input->x, .y = args->input->y);
}

unsigned int gui_window_hit(const GuiWindowInputCfg *args)
{
    window_frames_taken();
    const unsigned int answer = window_hit_called(args);
    window_frames_given();
    return answer;
}

// The panels, the views' input, the tabs and their saves, and the places that Back and Forward go
// to. Also the file that opens, the tools that show, and the menus' items.

// The panels read again from the servers' panels: the hover, the completion and the signature. A panel that came or
// went owes a frame. A caller that changed a panel displayed owes the frame itself.
static void window_panels_take(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int hovered = window->hover.panel != NULL;
    const int suggested = window->suggest.panel != NULL;
    const int signature_displayed = window->signature.panel != NULL;
    window->hover.panel =
        servers_panels_hover(&(ServersPanelsCfg){.hover_out = &window->hover_panel}) ? &window->hover_panel : NULL;
    window->suggest.panel = servers_panels_completion(&(ServersPanelsCfg){.panel = &window->completion_panel})
                                ? &window->completion_panel
                                : NULL;
    window->signature.panel = servers_panels_signature();
    window->pending = ((window->hover.panel != NULL) != hovered) || ((window->suggest.panel != NULL) != suggested) ||
                      ((window->signature.panel != NULL) != signature_displayed) || window->pending;
}

// Every panel over the editor hidden. Where no panel shows, nothing changes and the window owes no frame
static void window_panels_hide(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window;
    if ((window->hover.panel == NULL) && (window->suggest.panel == NULL) && (window->signature.panel == NULL))
    {
        servers_panels_hide();
        return;
    }
    servers_panels_hide();
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = args->window);
}

// Whether the editor takes the keys, set as `on` asks, and never while no view is on display. The claim comes or goes
// with it. The pages of a PDF file have no text to write, thus the chrome stays around them
static void window_editing(const GuiWindowCtx *args)
{
    const int displayed = editor_view_displayed();
    char path[PATH_MAX_LEN];
    args->window->editing = args->on && (displayed >= 0);
    // a view on display has a place that is not below 0
    const int pages = args->window->editing &&
                      view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}) &&
                      (EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = path) == CLI_PREVIEW_PDF);
    EMBED_CALL(window_autohide, GuiWindowCtx, .window = args->window, .on = args->window->editing && !pages);
    args->window->pending = 1;
}

// the menus open positioned again where they now are, a frame owed
static void window_menus_positioned(const GuiWindowCtx *args)
{
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = &args->window->menubar,
               .glyphs = &args->window->glyphs, .frame = &args->window->frame);
    args->window->pending = 1;
}

// the session of the views saved in orior's folder, and the side_menu's group where the tool displayed has the side
EMBED_INLINE void window_session_save(const GuiWindowCtx *args)
{
    view_session_save(&(ViewAtCfg){.root = command_line_root()});
    const int tool = args->window->chrome.side_menu.displayed;
    // the tool displayed is among the tools
    if ((tool >= 0) &&
        (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &args->window->chrome.side_menu,
                    .at = (unsigned int)tool) == TOOL_DOCK_LEFT))
    {
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_GROUP_KEY, .value = g_tools[tool].name);
    }
}

// another view displayed, or none: the panels hidden, its frame built, the editor let go of the keys where none is, the
// session saved
static void window_displayed(const GuiWindowCtx *args)
{
    EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = args->window, .edited = 1);
    if (editor_view_displayed() < 0)
    {
        EMBED_CALL(window_editing, GuiWindowCtx, .window = args->window, .on = 0);
    }
    EMBED_CALL(window_session_save, GuiWindowCtx, .window = args->window);
}

// The frame's telemetry line to the error stream: `frame <key> <view> line <cursor line> runs <count>`. Then up to
// eight of the cursor's row's runs as column:name, where `key` names what moved the frame. The harness reads it as it
// drives the window
static void window_frame_telemetry(const GuiWindowCtx *args)
{
    const ViewFrame *const frame = args->window->editor.frame;
    const char *const view = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if (!args->window->telemetry || (frame == NULL) || (view == NULL))
    {
        return;
    }
    const int on_frame = (frame->cursor.line >= frame->from) && ((frame->cursor.line - frame->from) < frame->count);
    // a row of the frame is far fewer than an int counts
    const unsigned int row = on_frame ? (unsigned int)(frame->cursor.line - frame->from) : 0u;
    // the cursor's row's runs read from the document by the row's line
    const unsigned long long row_line = on_frame ? frame->row[row].number : 0ULL;
    const unsigned int runs = on_frame ? EMBED_CALL(document_line_run_table.count, DocumentLineRunCfg,
                                                    .key = frame->key, .line = row_line, .mirrored = 1)
                                       : 0u;
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "frame ");
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, view);
    mmgr_line_put(&line, " line ");
    mmgr_line_decimal(&line, frame->cursor.line, 1u);
    mmgr_line_put(&line, " runs ");
    mmgr_line_decimal(&line, runs, 1u);
    for (unsigned int at = 0u; (at < runs) && (at < 8u); at += 1u)
    {
        unsigned int column = 0u;
        unsigned int name = 0u;
        (void)EMBED_CALL(document_line_run_table.read, DocumentLineRunCfg, .key = frame->key, .line = row_line,
                         .mirrored = 1, .run = at, .column = &column, .name = &name);
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal(&line, column, 1u);
        mmgr_line_ch(&line, ':');
        mmgr_line_decimal(&line, name, 1u);
    }
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
               .length = mmgr_line_finish(&line));
}

// the UTF-16 units of `length` bytes of `text`, a character past the basic plane two of them
EMBED_INLINE unsigned long long window_units(const GuiWindowCtx *args)
{
    unsigned long long units = 0ULL;
    for (unsigned long long at = 0ULL; at < args->row;)
    {
        unsigned long long step = 0ULL;
        const unsigned int character = EMBED_CALL(platform_text_at.character, TextAtCfg, .text = args->name, .at = at,
                                                  .size = args->row, .length = &step);
        units += (character >= 0x10000u) ? 2ULL : 1ULL;
        at += (step != 0ULL) ? step : 1ULL;
    }
    return units;
}

// The block of Column Selection Mode set. The cursor goes at `place`. The anchor goes at the unit of `place` on the
// line `row`, and the selection runs between
EMBED_INLINE void window_block_set(const GuiWindowCtx *args)
{
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                     .input = &(ViewInput){.type = VIEW_POSITION, .row = args->row, .column = args->place->col},
                     .err_msg = &err_msg);
    (void)EMBED_CALL(
        view_input_table.input, ViewInputCfg, .key = key,
        .input = &(ViewInput){.type = VIEW_POSITION, .row = args->place->line, .column = args->place->col, .shift = 1},
        .err_msg = &err_msg);
}

// A block's copy into the clipboard: each line's span of the block as UTF-8, the lines joined by a line end. Where
// `on`, the block's spans then go, as Cut takes them. The text is in a cell of the temporary tier for this call alone
EMBED_INLINE void window_block_copied(const GuiWindowCtx *args)
{
    const ViewFrame *const frame = args->window_read->editor.frame;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const unsigned long long first =
        (frame->anchor.line < frame->cursor.line) ? frame->anchor.line : frame->cursor.line;
    const unsigned long long last = (frame->anchor.line < frame->cursor.line) ? frame->cursor.line : frame->anchor.line;
    const unsigned long long low = (frame->anchor.col < frame->cursor.col) ? frame->anchor.col : frame->cursor.col;
    const unsigned long long high = (frame->anchor.col < frame->cursor.col) ? frame->cursor.col : frame->anchor.col;
    // a unit takes 3 bytes of UTF-8 at most, and each line its end
    const unsigned long long bytes = ((last - first + 1ULL) * (((high - low) * 3ULL) + 1ULL)) + 1ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_view_owner);
    unsigned short *const units =
        g_platform_guard->temporary_buf_alloc(((high - low) + 1ULL) * sizeof(unsigned short), g_view_owner);
    if ((text != NULL) && (units != NULL))
    {
        VerbaLinea out = {text, bytes, 0ULL};
        for (unsigned long long line = first; line <= last; line += 1ULL)
        {
            unsigned long long count = 0ULL;
            (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = key, .line = line, .count = &count,
                             .dst = units, .capacity = high - low, .from = low);
            const unsigned long long taken =
                (count > low) ? (((count - low) < (high - low)) ? (count - low) : (high - low)) : 0ULL;
            EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .units = units, .count = taken,
                       .out = &out);
            mmgr_line_put(&out, (line < last) ? "\n" : "");
        }
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = (mmgr_line_finish(&out) != 0ULL) ? text : "");
    }
    g_platform_guard->buf_release(units, g_view_owner);
    g_platform_guard->buf_release(text, g_view_owner);
}

// The input `view_input` taken by the block of Column Selection Mode, a selection across lines while the mode is on.
// Text typed goes over each line's span, with spaces before it on a line shorter than the block's left. Backspace and
// Delete take a block's spans, or one unit before or after a block of no width. Copy and Cut take the block's spans
// into the clipboard. The edits go in as one step, and the block then stands after the text typed. 1 where the block
// took the input
EMBED_INLINE int window_column_input(const GuiWindowCtx *args)
{
    const ViewInput *const input = args->view_input;
    const ViewFrame *const frame = args->window_read->editor.frame;
    if (!s_window_column_mode || (frame == NULL) || (frame->anchor.line == frame->cursor.line))
    {
        return 0;
    }
    const int typed = input->type == VIEW_TEXT;
    const int keyed = input->type == EDITOR_VIEW_KEY;
    const int back = keyed && EMBED_CALL(window_is, GuiWindowCtx, .name = input->name, .key = "Backspace");
    const int forward = keyed && EMBED_CALL(window_is, GuiWindowCtx, .name = input->name, .key = "Delete");
    const int copy = keyed && EMBED_CALL(window_is, GuiWindowCtx, .name = input->name, .key = "Mod+C");
    const int cut = keyed && EMBED_CALL(window_is, GuiWindowCtx, .name = input->name, .key = "Mod+X");
    if (!typed && !back && !forward && !copy && !cut)
    {
        return 0;
    }
    if (copy || cut)
    {
        EMBED_CALL(window_block_copied, GuiWindowCtx, .window_read = args->window_read);
        if (copy)
        {
            return 1;
        }
    }
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const unsigned long long first =
        (frame->anchor.line < frame->cursor.line) ? frame->anchor.line : frame->cursor.line;
    const unsigned long long last = (frame->anchor.line < frame->cursor.line) ? frame->cursor.line : frame->anchor.line;
    const unsigned long long low = (frame->anchor.col < frame->cursor.col) ? frame->anchor.col : frame->cursor.col;
    const unsigned long long high = (frame->anchor.col < frame->cursor.col) ? frame->cursor.col : frame->anchor.col;
    const unsigned long long length = typed ? input->length : 0ULL;
    // the edits and each line's text, spaces then what the reader typed, in one cell of the temporary tier
    const unsigned long long lines = last - first + 1ULL;
    const unsigned long long text_bytes = typed ? (lines * (low + length + 1ULL)) : 1ULL;
    Edit *const edits = g_platform_guard->temporary_buf_alloc((lines * sizeof(Edit)) + text_bytes, g_view_owner);
    if (edits == NULL)
    {
        return 1;
    }
    char *const texts = (char *)(edits + lines);
    unsigned long long used = 0ULL;
    unsigned int count = 0u;
    for (unsigned long long line = first; line <= last; line += 1ULL)
    {
        unsigned long long size = 0ULL;
        (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = key, .line = line, .count = &size,
                         .dst = NULL, .capacity = 0ULL, .from = 0ULL);
        unsigned long long from = (low < size) ? low : size;
        unsigned long long to = (high < size) ? high : size;
        // a block of no width takes one unit before it or after it, where the line has one there
        if ((low == high) && back)
        {
            from = ((low > 0ULL) && (low <= size)) ? low - 1ULL : from;
        }
        if ((low == high) && forward)
        {
            to = (low < size) ? low + 1ULL : to;
        }
        if (!typed && (from == to))
        {
            continue;
        }
        const unsigned long long pad = (typed && (size < low)) ? (low - size) : 0ULL;
        char *const text = texts + used;
        memor.set(&(MemoriaCfg){.dst = text, .val = ' ', .bytes = pad});
        memor.cpy(&(MemoriaCfg){.dst = text + pad, .src = typed ? input->text : "", .bytes = length});
        used += pad + length;
        // the lines are no more than the view holds, which an unsigned int counts
        edits[count] = (Edit){(Position){line, from}, (Position){line, to}, text, pad + length};
        count += 1u;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int applied = (count == 0u) || EMBED_CALL(cli_view_edits.apply, CliViewEditsCfg, .key = key, .edit = edits,
                                                    .count = count, .err_msg = &err_msg);
    g_platform_guard->buf_release(edits, g_view_owner);
    if (!applied)
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-edit"),
            .failed = 1});
        return 1;
    }
    // the block stands after the text typed, or where its spans went
    const unsigned long long at = typed
                                      ? low + EMBED_CALL(window_units, GuiWindowCtx, .name = input->text, .row = length)
                                      : (((low == high) && back && (low > 0ULL)) ? low - 1ULL : low);
    const Position end = {last, at};
    EMBED_CALL(window_block_set, GuiWindowCtx, .row = first, .place = &end);
    return 1;
}

// `view_input` passed to the view displayed, its frame built anew; `edited` where it can edit the text
static void window_view_input(const GuiWindowCtx *args)
{
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if (key == NULL)
    {
        return;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(window_column_input, GuiWindowCtx, .window_read = args->window, .view_input = args->view_input))
    {
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = args->view_input,
                         .err_msg = &err_msg);
    }
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = args->window, .edited = args->edited);
    if (args->edited)
    {
        EMBED_CALL(window_frame_telemetry, GuiWindowCtx, .window = args->window, .key = "edit");
    }
}

// the view at `at` displayed, the one displayed before it saved
static void window_tab_show(const GuiWindowCtx *args)
{
    if (args->at < editor_view_count())
    {
        view_show(&(ViewAtCfg){.at = args->at});
        EMBED_CALL(window_displayed, GuiWindowCtx, .window = args->window);
    }
}

// The view at `at` closed and its text let go, as tabs.js closes one. A view with changes not saved closes on a second
// close. The view after it comes on display where it was the one on display
static void window_tab_close(const GuiWindowCtx *args)
{
    char key[NAME_MAX_LEN];
    if (!editor_view_key(&(ViewAtCfg){.at = args->at, .key_out = key}))
    {
        return;
    }
    if (EMBED_CALL(window_tab_changed, GuiWindowCtx, .key = key) && !view_closing(&(ViewAtCfg){.at = args->at}))
    {
        view_closing_set(&(ViewAtCfg){.at = args->at, .closing = 1});
        args->window->pending = 1;
        return;
    }
    EMBED_CALL(window_notebook_closed, GuiWindowCtx, .window = args->window, .key = key);
    view_file_close(&(ViewAtCfg){.at = args->at});
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = args->window);
}

// Every view closed once, the last first, and those before it stay where they were. A changed one stays, and its close
// waits on a second
static void window_tabs_close(const GuiWindowCtx *args)
{
    for (unsigned int at = editor_view_count(); at > 0u; at -= 1u)
    {
        EMBED_CALL(window_tab_close, GuiWindowCtx, .window = args->window, .at = at - 1u);
    }
}

// The view under `key`, the file at the whole path `value`, made ready for its file as the settings ask. It gets a
// format where Format On Save is on and a formatter formats its language. The blanks at its lines' ends go where the
// setting for them is on and the file is not Markdown. In Markdown, two spaces at a line's end break the line. A line
// end goes after its last line where Insert Final Newline is on. A failure goes out as a notice, and the save goes on
EMBED_INLINE void window_save_tidy(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window;
    char language[NAME_MAX_LEN];
    char program[NAME_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int known = EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = args->value, .id = language);
    if (window->format_on_save && known &&
        EMBED_CALL(cli_format_language.program_get, CliFormatLanguageCfg, .language = language, .program = program) &&
        !EMBED_CALL(cli_view_format_table.format, CliViewFormatCfg, .key = args->key, .full = args->value,
                    .language = language, .err_msg = &err_msg))
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-format"),
            .failed = 1});
        err_msg.at = 0ULL;
    }
    const int markdown = known && EMBED_CALL(window_is, GuiWindowCtx, .name = language, .key = "markdown");
    if ((window->trim || window->final_newline) &&
        !EMBED_CALL(cli_view_tidy_table.tidy, CliViewTidyCfg, .key = args->key, .trim = window->trim && !markdown,
                    .final_newline = window->final_newline, .err_msg = &err_msg))
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-clean-up"),
            .failed = 1});
    }
}

// The view at `at` saved to its file as the tree writes every file, and its close waits no more. The save is a break
// for the notices in the queue, or a failed write goes out as a failure's notice. `on` 1 is auto save's write, which
// writes the text as it is. A save of the reader's own makes the text ready for its file first, as the settings ask
static void window_tab_save(const GuiWindowCtx *args)
{
    char key[NAME_MAX_LEN];
    char relative[PATH_MAX_LEN];
    const char *const root = command_line_root();
    if (!editor_view_key(&(ViewAtCfg){.at = args->at, .key_out = key}) ||
        !view_path_at(&(ViewAtCfg){.at = args->at, .path_out = relative}) || (root == NULL) ||
        (EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = relative) == CLI_PREVIEW_PDF))
    {
        // a PDF file shows its pages, and its view has no text to save
        return;
    }
    // Git Blame reads the saved file again at the next step
    cli_line_history_stale();
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = relative, .joined = full);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    view_closing_set(&(ViewAtCfg){.at = args->at, .closing = 0});
    // a notebook open under the key gives the view its text first, and a text that cannot go stops the save
    if (!EMBED_CALL(window_notebook_put, GuiWindowCtx, .key = key))
    {
        return;
    }
    if (!args->on)
    {
        EMBED_CALL(window_save_tidy, GuiWindowCtx, .window = args->window, .key = key, .value = full);
    }
    // Local History: the file as it is before the write, and as written, stored as its snapshots after the save
    unsigned long long before_size = 0ULL;
    const unsigned char *const before = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                                   .size_pointer = &before_size, .owner = g_view_owner);
    if (EMBED_CALL(view_save_table.save, ViewSaveCfg, .key = key, .full = full, .err_msg = &err_msg))
    {
        command_line_notices_break();
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = args->window, .event = GUI_PANE_SAVED);
        unsigned long long size = 0ULL;
        const unsigned char *const written = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                                        .size_pointer = &size, .owner = g_view_owner);
        if (written != NULL)
        {
            char history_why[ERR_MSG_MAX_LEN];
            VerbaLinea history_msg = {history_why, sizeof(history_why), 0ULL};
            (void)EMBED_CALL(cli_history_before.save, CliHistoryBeforeCfg, .root = root, .path = relative,
                             .before = (const char *)before, .before_size = before_size, .text = (const char *)written,
                             .size = size, .err_msg = &history_msg);
        }
        g_platform_guard->buf_release((void *)(embed_word)written, g_view_owner);
    }
    else
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-save-file"),
            .failed = 1});
    }
    g_platform_guard->buf_release((void *)(embed_word)before, g_view_owner);
    args->window->pending = 1;
}

// every view with changes not saved saved, `on` 1 for auto save's writes
static void window_tabs_save(const GuiWindowCtx *args)
{
    const unsigned int count = editor_view_count();
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) &&
            EMBED_CALL(window_tab_changed, GuiWindowCtx, .key = key))
        {
            EMBED_CALL(window_tab_save, GuiWindowCtx, .window = args->window, .at = at, .on = args->on);
        }
    }
}

static void window_save_all(void *context)
{
    EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = (WindowWindow *)context);
}

static int window_pane_command(void *context, const char *name, const char *const *words, unsigned int count)
{
    return EMBED_CALL(window_command_run, GuiWindowCtx, .window = (WindowWindow *)context, .name = name, .words = words,
                      .count = count) == 1;
}

// The view open on the file at `path` closed and the file opened again, its cursor where it was. The view reads the
// file as the disk now has it, and the view on display before stays on display
static void window_file_reread(void *context, const char *path)
{
    WindowWindow *const window = (WindowWindow *)context;
    const unsigned int count = editor_view_count();
    char open[PATH_MAX_LEN];
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (!view_path_at(&(ViewAtCfg){.at = at, .path_out = open}) ||
            !editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = open, .other = path, .cap = PATH_MAX_LEN}))
        {
            continue;
        }
        const int displayed = editor_view_displayed();
        Position cursor = {0ULL, 0ULL};
        Position anchor = {0ULL, 0ULL};
        (void)view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor, .anchor = &anchor});
        view_file_close(&(ViewAtCfg){.at = at});
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)view_file_open(command_line_root(), path, window->rows, window->columns, &cursor, &err_msg);
        // The view opened again is last. Where the one on display before was another and lay past the view closed, it
        // is one place nearer the front
        if ((displayed >= 0) && ((unsigned int)displayed != at))
        {
            view_show(
                &(ViewAtCfg){.at = (displayed > (int)at) ? (unsigned int)(displayed - 1) : (unsigned int)displayed});
        }
        EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
        return;
    }
}

// the places that Back and Forward go to, at most, the oldest let go past them
#define GUI_WINDOW_PLACES 32u

// One place that Back and Forward go to: a file of the tree and the cursor's place in it
typedef struct
{
    char path[PATH_MAX_LEN];
    Position place;
} WindowPlace;

// The places in a ring: the place in the ring of the oldest, how many there are, and the place that the window is at.
// Back and Forward open their place with `going` set, and an open with it set records nothing
static WindowPlace s_places[GUI_WINDOW_PLACES];
static unsigned int s_places_first;
static unsigned int s_places_count;
static unsigned int s_places_at;
static int s_places_going;

// the place `at` among the places, as its record in the ring
EMBED_INLINE WindowPlace *window_place_slot(const GuiWindowCtx *args)
{
    return &s_places[(s_places_first + args->at) % GUI_WINDOW_PLACES];
}

// the view displayed's file and cursor written into the place `at` among the places, where the window shows a file
EMBED_INLINE void window_place_write(const GuiWindowCtx *args)
{
    WindowPlace *const slot = EMBED_CALL(window_place_slot, GuiWindowCtx, .at = args->at);
    unsigned long long line = 0ULL;
    if (EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = args->window_read, .value_out = slot->path,
                   .row_out = &line))
    {
        slot->place = (Position){line, args->window_read->editor.frame->cursor.col};
    }
}

// A jump from the place the window was at to the place it now is. The call records it after the place before. The
// places after it go, as a browser's history lets them go, and the oldest goes where the ring is full
EMBED_INLINE void window_place_jumped(const GuiWindowCtx *args)
{
    if (s_places_count == 0u)
    {
        s_places_count = 1u;
        s_places_at = 0u;
    }
    s_places_count = s_places_at + 1u;
    if (s_places_count == GUI_WINDOW_PLACES)
    {
        s_places_first = (s_places_first + 1u) % GUI_WINDOW_PLACES;
        s_places_count -= 1u;
    }
    s_places_at = s_places_count;
    s_places_count += 1u;
    EMBED_CALL(window_place_write, GuiWindowCtx, .window_read = args->window_read, .at = s_places_at);
}

// The window gone to the place before the one it is at, or where `on` is 1 the one after. The place it leaves keeps
// its cursor as it is now. 1, or 0 where there is none that way
static int window_place_go(const GuiWindowCtx *args)
{
    if (s_places_count == 0u)
    {
        return 0;
    }
    const unsigned int to = args->on ? (s_places_at + 1u) : ((s_places_at > 0u) ? (s_places_at - 1u) : s_places_count);
    // a place where the window showed no file is none to go to
    const WindowPlace *const slot =
        (to < s_places_count) ? EMBED_CALL(window_place_slot, GuiWindowCtx, .at = to) : NULL;
    if ((slot == NULL) || (slot->path[0] == '\0'))
    {
        return 0;
    }
    EMBED_CALL(window_place_write, GuiWindowCtx, .window_read = args->window, .at = s_places_at);
    s_places_at = to;
    const Position place = slot->place;
    s_places_going = 1;
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = slot->path, .place = &place);
    s_places_going = 0;
    return 1;
}

// The file at `name` opened as a view and on display, its cursor at `place` where it is not NULL. Else the cursor goes
// where the path's line and column put it. A file refused goes out as a failure's notice. The open records the place
// it left and the place it came to, for Back and Forward, but where they open it
static void window_file_open(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (!s_places_going)
    {
        // the place the window leaves, kept where the window is at among the places
        if (s_places_count == 0u)
        {
            s_places_count = 1u;
            s_places_at = 0u;
            s_places[s_places_first].path[0] = '\0';
        }
        EMBED_CALL(window_place_write, GuiWindowCtx, .window_read = window, .at = s_places_at);
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int opened =
        view_file_open(command_line_root(), args->name, window->rows, window->columns, args->place, &err_msg);
    // The far imp sends the file's text, and the window opens the file again as the text comes
    if (opened == VIEW_FILE_WAITS)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){
            .dst = window->remote_opening, .src = args->name, .cap = sizeof(window->remote_opening)});
        return;
    }
    if (opened < 0)
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.cannot-open-file"),
            .failed = 1});
        return;
    }
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
    if (!s_places_going)
    {
        EMBED_CALL(window_place_jumped, GuiWindowCtx, .window_read = window);
    }
}

// What a pane's row opens. A file that git holds in conflict opens in the merge's view, as Git's Conflicts opens it.
// Any other file opens in a tab at the row's place where it has one
static void window_pane_opened(const GuiWindowCtx *args)
{
    const GuiPaneOpen *const open = args->open;
    if (open->conflicted)
    {
        const char *const words[1] = {open->path};
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = args->window, .name = "conflicts", .words = words,
                         .count = 1u);
        return;
    }
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = open->path,
               .place = open->placed ? &open->place : NULL);
}

// The tool `at` of the side_menu on display, or hidden where it shows. Then the terminal's panel opened or closed
// beside the side tool that shows, and the footer tool's pane in it goes. Then a footer tool's pane on display in the
// panel at the foot, the terminal closed where it was open, or hidden where it shows. Last, the explorer listed as it
// shows
static void window_tool_toggle(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if ((args->at >= g_tools_count) || g_tools[args->at].menu)
    {
        return;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = g_tools[args->at].name, .other = "terminal", .cap = 16ULL}))
    {
        window->chrome.side_menu.foot = SIDE_MENU_NONE;
        (void)terminal_tabs_command(&(TerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u});
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
        return;
    }
    const GuiPaneTable *const table = EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_tools[args->at].name);
    const unsigned int dock =
        EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &window->chrome.side_menu, .at = args->at);
    if ((table != NULL) && (dock == TOOL_DOCK_RIGHT))
    {
        // the tool's pane in the side at the right, or gone where it shows there; the tools are fewer than an int
        // counts
        window->chrome.side_menu.right =
            (window->chrome.side_menu.right == (int)args->at) ? SIDE_MENU_NONE : (int)args->at;
        EMBED_CALL(frame_displayed.right, FrameDisplayedCfg, .frame = &window->frame,
                   .displayed = window->chrome.side_menu.right >= 0);
        // a slide under way takes stages made from the frame as it is now
        window->chrome.stages_stale = 1;
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
        EMBED_CALL(window_side, GuiWindowCtx, .window = window);
        return;
    }
    if ((table != NULL) && (dock == TOOL_DOCK_BOTTOM))
    {
        // the tools are fewer than an int counts
        window->chrome.side_menu.foot =
            (window->chrome.side_menu.foot == (int)args->at) ? SIDE_MENU_NONE : (int)args->at;
        if (window->terminal.panel.open && (window->chrome.side_menu.foot >= 0))
        {
            (void)terminal_tabs_command(&(TerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u});
        }
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = window);
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
        return;
    }
    // a side tool's pane displayed, or collapsed where it shows; another tool's window displayed or hidden; the tools
    // are fewer than an int counts
    if (dock == TOOL_DOCK_LEFT)
    {
        EMBED_CALL(window_sides.toggle, SidesCfg, .sides = &window->chrome.sides,
                   .side_menu = &window->chrome.side_menu, .at = args->at, .still = window->chrome.motion_still,
                   .time_ms = clock_milliseconds());
    }
    else
    {
        window->chrome.side_menu.displayed = (window->chrome.side_menu.displayed == (int)args->at) ? -1 : (int)args->at;
        window->chrome.side_menu.collapsed = 0;
    }
    EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
    EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = window);
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
    EMBED_CALL(window_session_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_side, GuiWindowCtx, .window = window);
}

// whether the tool `at` of the side_menu shows: the terminal's panel open, or the tool's pane or window on display
static int window_tool_shown(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    if (args->at >= g_tools_count)
    {
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = g_tools[args->at].name, .other = "terminal", .cap = 16ULL}))
    {
        return window->terminal.panel.open;
    }
    // A side tool shows while its pane is in the work, and a side tool marked on display with its pane collapsed does
    // not. The tools are fewer than an int counts
    const int displayed = window->chrome.side_menu.displayed == (int)args->at;
    const int left = EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &window->chrome.side_menu,
                                .at = args->at) == TOOL_DOCK_LEFT;
    return (window->chrome.side_menu.foot == (int)args->at) || (window->chrome.side_menu.right == (int)args->at) ||
           (displayed && (!left || EMBED_CALL(window_side_show, GuiWindowCtx, .window_read = window)));
}

// The menus' rows for a list's `fill` row, built as the part's own rows. The retained macros' rows play each by its
// name, then after a line forget each, at GUI_WINDOW_FILL_MACROS of each at max. The tool windows' rows open each tool
// that has a window, with its mark where it shows. Each row has the label of its command, or the tool's own label
#define GUI_WINDOW_FILL_MACROS 11u
static void window_menus_fill(const char *name)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "tool-windows", .cap = 32ULL}))
    {
        for (unsigned int at = 0u; at < g_tools_count; at += 1u)
        {
            if (!g_tools[at].menu)
            {
                menus_own_row(
                    &(MenusCfg){.item = &(CommandLineItem){
                                    .label = command_line_message(g_tools[at].label),
                                    .command = "pane-open",
                                    .keys = EMBED_CALL(window_command_keys, GuiWindowCtx, .name = g_tools[at].command),
                                    .args = g_tools[at].name,
                                    .needs = "",
                                    .checks = "tool-shown"}});
            }
        }
        return;
    }
    if (!cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "macros", .cap = 32ULL}))
    {
        return;
    }
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return;
    }
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    CommandLineItem forget;
    const int forgets = menus_named(&(MenusCfg){.name = "macro-forget", .item = &forget});
    for (unsigned int pass = 0u; pass < (forgets ? 2u : 1u); pass += 1u)
    {
        unsigned int rows = 0u;
        for (unsigned int at = 0u; (at < entries.count) && (rows < GUI_WINDOW_FILL_MACROS); at += 1u)
        {
            char key[PATH_MAX_LEN];
            const char *const read =
                state_entry_key(&(StateEntryCfg){.entries = &entries, .at = at, .out = key, .capacity = sizeof(key)});
            if ((read == NULL) ||
                !cellul.starts(&(CatenaFinitaCfg){.src = read, .other = GUI_WINDOW_MACRO_KEY, .cap = PATH_MAX_LEN}))
            {
                continue;
            }
            const char *const macro = read + sizeof(GUI_WINDOW_MACRO_KEY) - 1u;
            if ((pass == 1u) && (rows == 0u))
            {
                menus_own_line();
            }
            // a Forget row shows the catalog's label, then the macro's name
            char label[LABEL_MAX_LEN];
            VerbaLinea line = {label, sizeof(label), 0ULL};
            mmgr_line_put(&line, (pass == 1u) ? forget.label : "");
            mmgr_line_put(&line, (pass == 1u) ? "  " : "");
            mmgr_line_put(&line, macro);
            if (mmgr_line_finish(&line) != 0ULL)
            {
                menus_own_row(
                    &(MenusCfg){.item = &(CommandLineItem){.label = label,
                                                           .command = (pass == 1u) ? "macro-forget" : "macro-play",
                                                           .keys = "",
                                                           .args = macro,
                                                           .needs = "",
                                                           .checks = ""}});
                rows += 1u;
            }
        }
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

// whether `name` is among `count` names
static int window_name_among(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->words[at], .cap = LABEL_MAX_LEN}))
        {
            return 1;
        }
    }
    return 0;
}

// whether the file on display opens as the language `name`, by the table of the plugins
EMBED_INLINE int window_displayed_language(const GuiWindowCtx *args)
{
    char path[PATH_MAX_LEN];
    char language[NAME_MAX_LEN];
    unsigned long long row = 0ULL;
    return (s_window != NULL) &&
           EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = s_window, .value_out = path,
                      .row_out = &row) &&
           EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = language) &&
           cellul.eq(&(CatenaFinitaCfg){.src = language, .other = args->name, .cap = NAME_MAX_LEN});
}

// whether the window shows the view of a file, as Go to Symbol in File reads its outline
EMBED_INLINE int window_displayed_file(const GuiWindowCtx *args)
{
    (void)args;
    char path[PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    return (s_window != NULL) && EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = s_window,
                                            .value_out = path, .row_out = &row);
}

// whether the view on display has changes against its file as the last commit has it
EMBED_INLINE int window_displayed_changes(const GuiWindowCtx *args)
{
    (void)args;
    const char *const displayed = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    unsigned int count = 0u;
    if (displayed != NULL)
    {
        (void)EMBED_CALL(cli_document_change.find, CliChangeCfg, .key = displayed, .at = 0u, .count_out = &count);
    }
    return count != 0u;
}

static int window_work_compares(const GuiWindowCtx *args)
{
    (void)args;
    return (s_window != NULL) &&
           ((s_window->work.open == &gui_diffview_table) || (s_window->work.open == &gui_mergeview_table));
}

// The reader's menus.json read again, as the window starts and as it comes back to the front. Where the reader's menus
// changed, the bar sets its titles out again. A file that is no JSON says why on the status bar, and orior's menus stay
static void window_reader_menus_read(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int changed = 0;
    if (!EMBED_CALL(reader_menus.read, ReaderMenusCfg, .changed_out = &changed, .err_msg = &err_msg) &&
        (mmgr_line_finish(&err_msg) != 0ULL))
    {
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
    }
    if (changed && (window->frame.width != 0u))
    {
        EMBED_CALL(gui_menubar_bar.titles_layout, GuiMenubarBarCfg, .menubar = &window->menubar,
                   .glyphs = &window->glyphs, .frame = &window->frame);
        window->pending = 1;
    }
    EMBED_CALL(window_reader_bar_follow, GuiWindowCtx, .window = window);
}

// The reader's toolbar row shown where menus.json gives the toolbar items and View's Toolbar is on, else taken away.
// The editor and the screens follow the row where it changed
static void window_reader_bar_follow(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int shown =
        (EMBED_CALL(reader_menus.toolbar_count, ReaderMenusCfg, .at = 0u) != 0u) && !window->frame.toolbar_hidden;
    if (shown == window->frame.reader_bar_shown)
    {
        return;
    }
    EMBED_CALL(frame_displayed.reader_bar, FrameDisplayedCfg, .frame = &window->frame, .displayed = shown);
    window->reader_bar_pointed = -1;
    // a slide under way takes stages made from the frame as it is now
    window->chrome.stages_stale = 1;
    if (window->frame.width != 0u)
    {
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    window->pending = 1;
}

// The menus' answer to whether an item is off. It is off where it needs a file open and none is, or text chosen in the
// terminal and none is. It is off where it needs the view on display changed and it is not, or any view changed and
// none is. It is off where it needs a file of SQL, of requests or of TeX on display and the file is not of it.
//
// It is off where it needs a file's view on display and none is. It is off where it needs changes, the view on display
// has none, and no diff view or merge view is over the editor. It is off where it needs a compare and no diff view or
// merge view is over the editor.
//
// Play and Retain are off with no macro recorded. A step of the Debug pane's bar is off where the bar has it off. Start
// of the Run menu is off with no job chosen, and its Stop with no displayed run that goes on. Else it is off where the
// reader can never choose it
static int window_item_disabled(const CommandLineItem *item)
{
    const char *const needs = item->needs;
    const int needs_language = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "sql") ||
                               EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "tex") ||
                               EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "http");
    const int needs_editor = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "editor") ||
                             EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "tab");
    const int needs_chosen = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "terminal-chosen");
    const int needs_displayed_changed = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "changed-active");
    const int needs_changed = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "changed");
    const int never = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "never");
    const int needs_tabs = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "tabs");
    const int needs_others = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "others");
    int changed = 0;
    const unsigned int count = editor_view_count();
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        changed = changed || (editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) &&
                              EMBED_CALL(window_tab_changed, GuiWindowCtx, .key = key));
    }
    const char *const displayed = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const int displayed_changed = (displayed != NULL) && EMBED_CALL(window_tab_changed, GuiWindowCtx, .key = displayed);
    // a step of the Debug pane's bar is off where the bar has it off
    DebugBarItem step;
    const unsigned int step_at = EMBED_CALL(debug_pane_bar.named, DebugPaneBarCfg, .name = item->command);
    const int step_off = (step_at < DEBUG_STEPS) &&
                         EMBED_CALL(debug_pane_bar.item, DebugPaneBarCfg, .at = step_at, .item = &step) &&
                         !step.enabled;
    // the Run menu's Start needs a chosen job, and its Stop a displayed run that goes on
    const int needs_job = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "job");
    const int needs_live = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "live");
    const int job_off =
        needs_job && (EMBED_CALL(job_runs_run.chosen, JobRunsRunCfg, .root = command_line_root())[0] == '\0');
    const int live_off = needs_live && !EMBED_CALL(job_runs_run.live, JobRunsRunCfg, .root = command_line_root());
    const int needs_file = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "text");
    const int needs_changes = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "changes");
    const int needs_compares = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "compares");
    const int needs_macro = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "macro");
    const int macro_off = needs_macro && ((s_window == NULL) || (s_window->macro_length == 0ULL));
    return never || step_off || job_off || live_off || macro_off || (needs_editor && (count == 0u)) ||
           (needs_file && !EMBED_CALL(window_displayed_file, GuiWindowCtx, .at = 0u)) ||
           (needs_changes && !EMBED_CALL(window_displayed_changes, GuiWindowCtx, .at = 0u) &&
            !EMBED_CALL(window_work_compares, GuiWindowCtx, .at = 0u)) ||
           (needs_compares && !EMBED_CALL(window_work_compares, GuiWindowCtx, .at = 0u)) ||
           (needs_tabs && (count == 0u)) || (needs_others && (count < 2u)) ||
           (needs_chosen && !terminal_tabs_checked(&(TerminalTabsCfg){.name = needs})) ||
           (needs_displayed_changed && !displayed_changed) || (needs_changed && !changed) ||
           (needs_language && !EMBED_CALL(window_displayed_language, GuiWindowCtx, .name = needs));
}

// The menus' answer to the state an item shows. Reduce Motion shows the saved setting or the system's wish, and Do Not
// Disturb shows while it stops the notices. Then the terminal's own
static int window_item_checked(const CommandLineItem *item)
{
    const char *const checks = item->checks;
    int on = 0;
    if ((checks != NULL) && EMBED_CALL(cli_view_switches.checked, CliViewSwitchesCfg, .name = checks, .on_out = &on))
    {
        return on;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_PREFERENCES_REDUCE_KEY))
    {
        return (s_window != NULL) && (s_window->chrome.motion_saved || s_window->chrome.motion_system);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "do-not-disturb"))
    {
        return notices_focused();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_AUTHORS_KEY))
    {
        return EMBED_CALL(cli_git_log.authors, CliGitLogCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = CLI_CRUMBS_KEY))
    {
        return EMBED_CALL(cli_crumbs.displayed, CliCrumbsCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_FUZZY_KEY))
    {
        return cli_quick_fuzzy();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "git-blame"))
    {
        return cli_line_history_on();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "split"))
    {
        return view_beside() >= 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "tool-shown"))
    {
        // a tool window's row carries the tool's name as its word
        return (s_window != NULL) && EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = s_window,
                                                .at = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = item->args));
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "parallel-tests"))
    {
        return EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "macro-recording"))
    {
        return (s_window != NULL) && s_window->macro_recording;
    }
    return terminal_tabs_checked(&(TerminalTabsCfg){.name = checks});
}

// the view whose key is `name`: its place, or the views' count where none is
static unsigned int window_tab_at(const GuiWindowCtx *args)
{
    const unsigned int count = editor_view_count();
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = key, .other = args->name, .cap = NAME_MAX_LEN}))
        {
            return at;
        }
    }
    return count;
}

// `text` put on the system's clipboard
static void window_clipboard_put(const GuiWindowCtx *args)
{
    (void)command_line_clipboard_text_write(&(SizeTextCtx){
        .size = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}), .text = args->name});
}

// The folder under the tree of the row `name`, into `value_out`, sized for PATH_MAX_LEN. That is the row itself
// where it is a folder. A file's folder is its path up to its last slash, and the tree's top where it has none. 1, or 0
// where no tree is open
static int window_row_folder(const GuiWindowCtx *args)
{
    const char *const root = command_line_root();
    if (root == NULL)
    {
        return 0;
    }
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = args->name, .joined = full);
    VerbaLinea folder = {args->value_out, PATH_MAX_LEN, 0ULL};
    const int is_folder = EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = full);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = PATH_MAX_LEN});
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = args->name, .cap = length, .byte = '/'});
    // the slash lies in the name
    mmgr_line_put_n(&folder, args->name,
                    is_folder ? length : ((slash != NULL) ? (unsigned long long)(slash - args->name) : 0ULL));
    (void)mmgr_line_finish(&folder);
    return mmgr_line_ok(&folder);
}

// The kept path pasted into the folder `name` of the tree, or into the folder of the file `name`. A path that moves
// is kept no more once it moves. The explorer lists again, and a notice tells why a paste failed
static void window_files_pasted(const GuiWindowCtx *args)
{
    if (s_window_files_clipboard[0] == '\0')
    {
        notice_post(&(NoticesCfg){.text = command_line_message("explorer.nothing-to-paste"), .failed = 1});
        return;
    }
    const char *const root = command_line_root();
    char into[PATH_MAX_LEN];
    if (!EMBED_CALL(window_row_folder, GuiWindowCtx, .name = args->name, .value_out = into))
    {
        return;
    }
    const char *const from[1] = {s_window_files_clipboard};
    char pairs[(2u * PATH_MAX_LEN) + 64u];
    VerbaLinea out = {pairs, sizeof(pairs), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(files_paste, FilesPasteCfg, .root = root, .into = into, .from = from, .count = 1u,
                    .moving = s_window_files_clipboard_moves, .out = &out, .err_msg = &err_msg))
    {
        notice_post(&(NoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.paste-failed"),
            .failed = 1});
        return;
    }
    s_window_files_clipboard[0] = s_window_files_clipboard_moves ? '\0' : s_window_files_clipboard[0];
    cli_files_explorer_refresh();
    args->window->pending = 1;
}

// The diff view opened over the editor with the file `value` on the left and the file `name` on the right, both under
// the tree. A notice tells why it did not open
static void window_files_compared(const GuiWindowCtx *args)
{
    if ((args->value == NULL) || (args->value[0] == '\0'))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("explorer.compare-not-selected"), .failed = 1});
        return;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = command_line_root(),
                   .source = CLI_DIFF_VIEW_FILES, .path = args->value, .other_path = args->name, .err_msg = &err_msg))
    {
        EMBED_CALL(window_work.open, WorkCfg, .work = &args->window->work, .table = &gui_diffview_table,
                   .frame = &args->window->frame);
        args->window->pending = 1;
        return;
    }
    notice_post(&(NoticesCfg){
        .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : command_line_message("window-notice.compare-failed"),
        .failed = 1});
}

// The themes. It reads and saves the list of themes, draws the chosen theme over the scheme's
// colors, and runs the theme commands.

// The themes: the entry's list in the window's cell, and the theme chosen drawn over the scheme's colors and the color
// settings. Then the theme commands, a Colors edit written into the chosen theme, and the chosen theme's icons for the
// explorer. Then the entry's key and the max bytes the list writes to. Last, the max bytes of one theme, shared or read
// from the clipboard. The setting that names the chosen theme is the scheme's own (window_theme_key)
#define GUI_WINDOW_THEMES_KEY "themes"
#define GUI_WINDOW_THEMES_TEXT (1ULL << 19u)
// the most bytes of the palette's colors as a plugin reads them, with the end
#define GUI_WINDOW_COLORS_TEXT (1ULL << 16u)
#define GUI_WINDOW_THEME_TEXT (1ULL << 16u)

// the chosen theme's record read out of the themes' cell into the window's, where the reader chose one
EMBED_INLINE void window_theme_displayed_read(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (window->theme_chosen < window->themes.count)
    {
        (void)EMBED_CALL(gui_themes_at.get, GuiThemesAtCfg, .themes = &window->themes, .at = window->theme_chosen,
                         .theme_out = &window->theme_displayed);
    }
}

// the chosen theme, NULL for the scheme's own colors
EMBED_INLINE const GuiTheme *window_theme_displayed(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    return ((window->themes.cell != NULL) && (window->theme_chosen < window->themes.count)) ? &window->theme_displayed
                                                                                            : NULL;
}

// The PNG file at `name` read into the raster of the theme's image. The raster sits in its part of the window's block,
// at most the largest monitor's size. 1, or 0 with a notice of why and the raster's pixels as they were
EMBED_INLINE int window_theme_image_read(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    // the largest monitor, or the window where the system tells no monitor
    const unsigned int width_max = (window->display_width != 0u) ? window->display_width : window->raster->width;
    const unsigned int height_max = (window->display_height != 0u) ? window->display_height : window->raster->height;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int read = 1;
    if (window->theme_image.pixels == NULL)
    {
        read = EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &window->theme_image, .width = width_max,
                          .height = height_max, .part = BLOCK_THEME_IMAGE) &&
               (window->theme_image.pixels != NULL);
        window->theme_image.width = 0u;
        window->theme_image.height = 0u;
        if (!read)
        {
            window->theme_image.pixels = NULL;
            command_line_message_put(&(MessageCfg){.id = "archive-path.not-enough-memory",
                                                   .out = &err_msg,
                                                   .names = (const char *const[]){"what"},
                                                   .values = (const char *const[]){args->name},
                                                   .count = 1u});
        }
    }
    Reply mapped = {NULL, 0ULL};
    if (read && !EMBED_CALL(reply_path.read, ReplyPathCfg, .path = args->name, .reply_out = &mapped))
    {
        read = 0;
        command_line_message_put(&(MessageCfg){.id = "command-line-files.cannot-read",
                                               .out = &err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
    }
    else if (read)
    {
        // a file's bytes are the bytes that the PNG holds
        const unsigned int answer = EMBED_CALL(
            formats_png.read, PngCfg, .bytes = (const unsigned char *)(const void *)mapped.text, .size = mapped.size,
            .raster = &window->theme_image, .capacity = (unsigned long long)width_max * height_max,
            .width_max = width_max, .height_max = height_max, .owner = g_view_owner);
        EMBED_CALL(reply_path.let_go, ReplyPathCfg, .path = args->name, .reply_out = &mapped);
        // the message of each answer that is no read, and the name of its value, in the order of the answers
        static const char *const s_ids[3] = {"command-line-files.cannot-read", "archive.larger-than-impero-supports",
                                             "archive-path.not-enough-memory"};
        static const char *const s_keys[3] = {"file", "name", "what"};
        _Static_assert((PNG_LARGE == PNG_UNREAD + 1u) && (PNG_NO_CELL == PNG_UNREAD + 2u),
                       "the answers of a PNG read that is no read follow each other from PNG_UNREAD");
        read = answer == PNG_READ;
        if (!read)
        {
            command_line_message_put(&(MessageCfg){.id = s_ids[answer - PNG_UNREAD],
                                                   .out = &err_msg,
                                                   .names = (const char *const[]){s_keys[answer - PNG_UNREAD]},
                                                   .values = (const char *const[]){args->name},
                                                   .count = 1u});
        }
    }
    if (!read)
    {
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : args->name, .failed = 1});
        return 0;
    }
    VerbaLinea path = {window->theme_image_path, sizeof(window->theme_image_path), 0ULL};
    mmgr_line_put(&path, args->name);
    (void)mmgr_line_finish(&path);
    return 1;
}

// The raster of the theme's image made to follow the chosen theme. The call reads the theme's image where its path is
// not the path of the raster's pixels. Where the theme has no image, the raster's pages go back to the system. A read
// that fails keeps the path, and the raster then shows nothing until the theme's image changes
EMBED_INLINE void window_theme_image_follow(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    const char *const image = (theme != NULL) ? theme->image : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = image, .other = window->theme_image_path, .cap = GUI_THEME_IMAGE}))
    {
        return;
    }
    if ((image[0] == '\0') || !EMBED_CALL(window_theme_image_read, GuiWindowCtx, .window = window, .name = image))
    {
        if (image[0] == '\0')
        {
            EMBED_CALL(block_part.given, BlockPartCfg, .part = BLOCK_THEME_IMAGE, .segment = 0u);
            window->theme_image.pixels = NULL;
        }
        window->theme_image.width = 0u;
        window->theme_image.height = 0u;
        VerbaLinea path = {window->theme_image_path, sizeof(window->theme_image_path), 0ULL};
        mmgr_line_put(&path, image);
        (void)mmgr_line_finish(&path);
    }
}

static void window_theme_image_draw(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    if ((theme == NULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = theme->image, .other = window->theme_image_path, .cap = GUI_THEME_IMAGE}))
    {
        return;
    }
    const Rect places[2] = {window->frame.editor, window->frame.split};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        EMBED_CALL(window_backdrop.draw, BackdropCfg, .raster = window->raster, .image = &window->theme_image,
                   .place = places[at], .percent = theme->image_share);
    }
}

// the place of the palette's color named `name`, the count where none is
EMBED_INLINE unsigned int window_palette_place(const GuiWindowCtx *args)
{
    const unsigned int colors =
        EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = args->window->palette);
    for (unsigned int at = 0u; at < colors; at += 1u)
    {
        char named[GUI_PREFERENCES_TEXT];
        EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = args->window->palette, .at = at, .name = named,
                   .size = sizeof(named));
        if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->name, .cap = sizeof(named)}))
        {
            return at;
        }
    }
    return colors;
}

// the row of Preferences whose key is `key` given the value `value`, where one is
static void window_preference_row_value(const GuiWindowCtx *args)
{
    GuiPreferenceValues *const values = &args->window->preferences_view.values;
    for (unsigned int at = 0u; at < values->rows; at += 1u)
    {
        GuiPreferenceRow *const row = &values->row[at];
        if (cellul.eq(&(CatenaFinitaCfg){.src = row->key, .other = args->key, .cap = sizeof(row->key)}))
        {
            VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
            mmgr_line_put(&value, args->value);
            (void)mmgr_line_finish(&value);
        }
    }
    args->window->preferences_view.pending = 1;
}

// The palette made anew: the scheme's colors and the displayed file's tokens. The color settings go over them, and the
// chosen theme's colors over those. Then the frame lays out again, and Preferences' chosen palette comes again from it.
// Last, the chosen theme's icons go to the explorer, and its image to the raster behind the editor
static void window_palette_rebuild(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    EMBED_CALL(window_theme_displayed_read, GuiWindowCtx, .window = window);
    char tokens_key[PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = tokens_key, .src = window->tokens_key, .bytes = sizeof(tokens_key)});
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &window->palette_own, .scheme = window_scheme(window));
    window->tokens_key[0] = '\0';
    EMBED_CALL(window_tokens_load, GuiWindowCtx, .window = window, .key = tokens_key);
    // the color settings read out of orior's folder for this call, and given back before it returns
    StateEntries entries = {NULL, g_view_owner, 0u};
    char folder[PATH_MAX_LEN];
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    }
    for (unsigned int each = 0u; each < entries.count; each += 1u)
    {
        char key[NAME_MAX_LEN];
        char value[GUI_PREFERENCES_TEXT];
        if ((state_entry_key(&(StateEntryCfg){.entries = &entries, .at = each, .out = key, .capacity = sizeof(key)}) !=
             NULL) &&
            cellul.starts(&(CatenaFinitaCfg){.src = key, .other = GUI_PREFERENCES_COLOR_KEY, .cap = 64ULL}) &&
            (state_entry_text(
                 &(StateEntryCfg){.entries = &entries, .at = each, .out = value, .capacity = sizeof(value)}) != NULL))
        {
            (void)EMBED_CALL(gui_preferences_view.setting_apply, GuiPreferencesViewCfg,
                             .view = &window->preferences_view, .key = key, .value = value);
        }
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    for (unsigned int at = 0u; (theme != NULL) && (at < theme->colors); at += 1u)
    {
        const unsigned int place =
            EMBED_CALL(window_palette_place, GuiWindowCtx, .window = window, .name = theme->color[at].name);
        if (place < EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = window->palette))
        {
            EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = &window->palette_own, .at = place,
                       .color = theme->color[at].color);
        }
    }
    if (window->preferences_view.preferences.palette_chosen != 0u)
    {
        const GuiPreferenceChange chosen = {.at = window->preferences_view.preferences.palette_chosen};
        EMBED_CALL(gui_preferences_view.palette_choose, GuiPreferencesViewCfg, .view = &window->preferences_view,
                   .change = &chosen);
    }
    // the accent of the last script plugin that set one, over the scheme, the settings and the theme
    Color accent = window->palette->signal;
    const unsigned int accent_at = EMBED_CALL(window_palette_place, GuiWindowCtx, .window = window, .name = "accent");
    if ((window->plugin_accent[0] != '\0') &&
        (accent_at < EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = window->palette)) &&
        EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = window->plugin_accent,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = window->plugin_accent, .cap = CLI_SCRIPTS_ACCENT}),
                   .current = accent, .color_pointer = &accent))
    {
        EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = &window->palette_own, .at = accent_at,
                   .color = accent);
    }
    EMBED_CALL(gui_explorer_theme.set, GuiExplorerThemeCfg, .theme_read = theme);
    EMBED_CALL(window_theme_image_follow, GuiWindowCtx, .window = window);
    // The palette is the same object with new colors. Thus each half of the split reads the colors of its names again
    window->editor.colored_palette = NULL;
    window->beside.colored_palette = NULL;
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
}

// The plugins' chromes taken where one changed: their badges go to the status bar, and the window draws again. Where
// the accent changed, the palette comes anew with it
static void window_plugin_chrome(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char accent[CLI_SCRIPTS_ACCENT];
    if (!EMBED_CALL(cli_scripts_window.chrome, CliScriptsWindowCfg, .badge_out = window->plugin_badge,
                    .accent_out = accent))
    {
        return;
    }
    window->pending = 1;
    if (!cellul.eq(&(CatenaFinitaCfg){.src = accent, .other = window->plugin_accent, .cap = CLI_SCRIPTS_ACCENT}))
    {
        memor.cpy(&(MemoriaCfg){.dst = window->plugin_accent, .src = accent, .bytes = sizeof(accent)});
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    }
}

// The plugins' panels taken where one changed, and the window draws again. Where a panel came that did not show
// before, the Plugins tool opens in the panel at the work's foot
static void window_plugin_panels(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const unsigned int changes = cli_scripts_panels_step();
    if (changes == 0u)
    {
        return;
    }
    window->pending = 1;
    for (unsigned int at = 0u; ((changes & CLI_SCRIPTS_PANELS_CAME) != 0u) && (at < g_tools_count); at += 1u)
    {
        // the tools are fewer than an int counts
        if (cellul.eq(&(CatenaFinitaCfg){.src = g_tools[at].name, .other = "plugins", .cap = 16ULL}) &&
            (window->chrome.side_menu.foot != (int)at))
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
        }
    }
}

// The calls of theme.colors that wait, answered with the palette's named colors. The answer is a JSON object of each
// name and its color as `#rrggbb`, or `#rrggbbaa` where the color is not opaque. The tokens of the displayed language
// stay out. Where the text has no cell or does not fit, the answer is null
static void window_plugin_colors_answered(const GuiWindowCtx *args)
{
    if (cli_scripts_window_colors_asked() == 0u)
    {
        return;
    }
    const Palette *const palette = args->window->palette;
    PlatformText out;
    platform_text_begun(&out, GUI_WINDOW_COLORS_TEXT, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long length = 0ULL;
    if (out.cell != NULL)
    {
        mmgr_line_ch(&out.line, '{');
        const unsigned int count = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = palette);
        int written = 0;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            char name[LABEL_MAX];
            EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = palette, .at = at, .name = name,
                       .size = sizeof(name));
            if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "token.", .cap = LABEL_MAX}))
            {
                continue;
            }
            char value[16];
            EMBED_CALL(palette_size_color.value_text, PaletteSizeColorCfg, .size = sizeof(value),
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
                       .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = sizeof(value)}));
        }
        mmgr_line_ch(&out.line, '}');
        length = mmgr_line_finish(&out.line);
    }
    EMBED_CALL(cli_scripts_window.colors_answered, CliScriptsWindowCfg, .colors = (length != 0ULL) ? out.cell : "null",
               .colors_length = (length != 0ULL) ? length : 4ULL);
    if (out.cell != NULL)
    {
        platform_text_ended(&out);
    }
}

// the themes written to the entry in orior's folder
EMBED_INLINE void window_themes_save(const GuiWindowCtx *args)
{
    PlatformText out;
    platform_text_begun(&out, GUI_WINDOW_THEMES_TEXT, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
    if (out.cell == NULL)
    {
        return;
    }
    EMBED_CALL(gui_themes_out.text, GuiThemesOutCfg, .themes_read = &args->window->themes, .out = &out.line);
    if (mmgr_line_finish(&out.line) != 0ULL)
    {
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_THEMES_KEY, .value = out.cell);
    }
    platform_text_ended(&out);
}

// The theme `at` chosen, the count for the scheme's own colors. Its name goes into the setting, the setting's row gets
// it, and the palette comes anew
EMBED_INLINE void window_theme_choose(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    window->theme_chosen = (args->at < window->themes.count) ? args->at : window->themes.count;
    // the record of the chosen theme read again, so that the setting gets the name of this theme
    EMBED_CALL(window_theme_displayed_read, GuiWindowCtx, .window = window);
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    const char *const name = (theme != NULL) ? theme->name : GUI_THEME_BASE_NAME;
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = window_theme_key(window), .value = name);
    EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window = window, .key = window_theme_key(window),
               .value = name);
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
}

// The theme that the setting of the scheme that shows names, chosen from the `entries`, the scheme's own colors where
// it names none. The setting's row gets its name
EMBED_INLINE void window_theme_of_scheme(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char chosen_text[NAME_MAX_LEN];
    const char *const chosen = state_entry_value(&(StateEntryCfg){.entries = args->entries,
                                                                  .key = window_theme_key(window),
                                                                  .out = chosen_text,
                                                                  .capacity = sizeof(chosen_text)});
    window->theme_chosen = (chosen != NULL) ? EMBED_CALL(gui_themes_name.find, GuiThemesNameCfg,
                                                         .themes_read = &window->themes, .name = chosen)
                                            : window->themes.count;
    EMBED_CALL(window_theme_displayed_read, GuiWindowCtx, .window = window);
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window = window, .key = window_theme_key(window),
               .value = (theme != NULL) ? theme->name : GUI_THEME_BASE_NAME);
}

// the themes read from the entries, and the one the setting names chosen, as the window starts
static void window_themes_read(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    // the themes' text read out of the entries' cell into a cell of this call
    const unsigned long long size =
        state_entry_size(&(StateEntryCfg){.entries = args->entries, .key = GUI_WINDOW_THEMES_KEY});
    char *const text_cell = ((size != STATE_NONE) && (size < GUI_WINDOW_THEMES_TEXT))
                                ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_view_owner)
                                : NULL;
    const char *const text =
        (text_cell != NULL)
            ? state_entry_value(&(StateEntryCfg){
                  .entries = args->entries, .key = GUI_WINDOW_THEMES_KEY, .out = text_cell, .capacity = size + 1ULL})
            : NULL;
    EMBED_CALL(gui_themes_text_table.read, GuiThemesTextCfg, .themes = &window->themes, .text = text,
               .size = (text != NULL) ? size : 0ULL, .owner = g_view_owner);
    g_platform_guard->buf_release(text_cell, g_view_owner);
    EMBED_CALL(window_theme_of_scheme, GuiWindowCtx, .window = window, .entries = args->entries);
    // the window made the dark scheme's palette with no theme as it began
    if ((EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window) != NULL) ||
        (window_scheme(window) != SCHEME_DARK))
    {
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    }
}

static unsigned int window_scheme(const WindowWindow *window)
{
    const int light = window->scheme_follows ? window->scheme_system_light : (window->scheme_chosen == SCHEME_LIGHT);
    return light ? SCHEME_LIGHT : SCHEME_DARK;
}

static const char *window_theme_key(const WindowWindow *window)
{
    return (window_scheme(window) == SCHEME_LIGHT) ? GUI_WINDOW_THEME_LIGHT_KEY : GUI_WINDOW_THEME_DARK_KEY;
}

static void window_scheme_apply(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    // the settings read out of orior's folder for this call, and given back before it returns
    StateEntries entries = {NULL, g_view_owner, 0u};
    char folder[PATH_MAX_LEN];
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    }
    EMBED_CALL(window_theme_of_scheme, GuiWindowCtx, .window = window, .entries = &entries);
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    window->chrome.stages_stale = 1;
    window->pending = 1;
}

// a theme of the reader's to change: the chosen one, else a new one from the scheme's colors, chosen: its place
EMBED_INLINE unsigned int window_theme_own(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (window->theme_chosen < window->themes.count)
    {
        return window->theme_chosen;
    }
    char name[GUI_THEME_NAME];
    EMBED_CALL(gui_themes_name.free_name, GuiThemesNameCfg, .themes_read = &window->themes,
               .name = GUI_THEME_BASE_NAME " 2", .name_out = name);
    const unsigned int at = EMBED_CALL(gui_themes_at_name.add, GuiThemesAtNameCfg, .themes = &window->themes,
                                       .from = window->themes.count, .name = name);
    if (at < window->themes.count)
    {
        EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = at);
    }
    return at;
}

// A color of Colors edited while a theme is the chosen one. The color goes into the theme, the themes go to disk,
// and the palette gets the color
static void window_theme_colored(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char name[GUI_PREFERENCES_TEXT];
    EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = window->palette, .at = args->change->at,
               .name = name, .size = sizeof(name));
    EMBED_CALL(gui_themes_at_color.color_set, GuiThemesAtColorCfg, .themes = &window->themes,
               .at = window->theme_chosen, .name = name, .color = args->change->color, .on = 1);
    EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = &window->palette_own, .at = args->change->at,
               .color = args->change->color);
    EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
}

// the command's `words`, `count` of them, joined by spaces into `value_out`, sized GUI_THEME_NAME
EMBED_INLINE void window_words_join(const GuiWindowCtx *args)
{
    VerbaLinea line = {args->value_out, GUI_THEME_NAME, 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&line, (at != 0u) ? " " : "");
        mmgr_line_put(&line, args->words[at]);
    }
    (void)mmgr_line_finish(&line);
}

// a notice that no theme, or no color, has the name `name`
EMBED_INLINE void window_theme_unnamed(const GuiWindowCtx *args)
{
    char said[GUI_PREFERENCES_TEXT * 2u];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = args->key,
                                           .out = &line,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){args->name},
                                           .count = 1u});
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = 1});
}

// theme-choose: the scheme's own colors by its name, or a theme by its name: 1, or 0 where none has the name
EMBED_INLINE int window_theme_chosen_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char name[GUI_THEME_NAME];
    EMBED_CALL(window_words_join, GuiWindowCtx, .words = args->words, .count = args->count, .value_out = name);
    const int base = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_THEME_BASE_NAME) ||
                     EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "dark");
    const unsigned int at =
        base ? window->themes.count
             : EMBED_CALL(gui_themes_name.find, GuiThemesNameCfg, .themes_read = &window->themes, .name = name);
    if (name[0] == '\0')
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = "theme-choose");
    }
    if (!base && (at == window->themes.count))
    {
        EMBED_CALL(window_theme_unnamed, GuiWindowCtx, .key = "window-themes.no-theme-named", .name = name);
        return 0;
    }
    EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = at);
    return 1;
}

// theme-new: a theme from the one displayed, or from the scheme's colors, under a free name, chosen: 1, or 0 where the
// themes are full
EMBED_INLINE int window_theme_new_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const GuiTheme *const displayed = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    char wanted[GUI_THEME_NAME];
    VerbaLinea line = {wanted, sizeof(wanted), 0ULL};
    mmgr_line_put(&line, (displayed != NULL) ? displayed->name : GUI_THEME_BASE_NAME);
    mmgr_line_put(&line, " 2");
    (void)mmgr_line_finish(&line);
    char name[GUI_THEME_NAME];
    EMBED_CALL(gui_themes_name.free_name, GuiThemesNameCfg, .themes_read = &window->themes, .name = wanted,
               .name_out = name);
    const unsigned int at = EMBED_CALL(gui_themes_at_name.add, GuiThemesAtNameCfg, .themes = &window->themes,
                                       .from = window->theme_chosen, .name = name);
    if (at == window->themes.count)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("themes.full"), .failed = 1});
        return 0;
    }
    EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = at);
    return 1;
}

// theme-import: a theme read from the clipboard's text, its colors those the palette names, chosen: 1, or 0 where the
// clipboard holds no theme
EMBED_INLINE int window_theme_import_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    char *const cell = g_platform_guard->temporary_buf_alloc(GUI_WINDOW_THEME_TEXT + sizeof(GuiTheme), g_view_owner);
    if (cell == NULL)
    {
        return 0;
    }
    GuiTheme *const read = (GuiTheme *)(void *)(cell + GUI_WINDOW_THEME_TEXT);
    VerbaLinea text = mmgr_line_over(cell, GUI_WINDOW_THEME_TEXT);
    (void)command_line_clipboard_text_read(&(Ctx){.text_verba_linea_pointer = &text});
    const unsigned long long length = mmgr_line_finish(&text);
    int taken = EMBED_CALL(gui_theme_text_table.read, GuiThemeTextCfg, .text = cell, .size = length, .theme_out = read,
                           .owner = g_view_owner);
    if (taken)
    {
        char name[GUI_THEME_NAME];
        EMBED_CALL(gui_themes_name.free_name, GuiThemesNameCfg, .themes_read = &window->themes, .name = read->name,
                   .name_out = name);
        const unsigned int at = EMBED_CALL(gui_themes_at_name.add, GuiThemesAtNameCfg, .themes = &window->themes,
                                           .from = window->themes.count, .name = name);
        taken = at < window->themes.count;
        for (unsigned int color = 0u; taken && (color < read->colors); color += 1u)
        {
            // the theme leaves out a color the palette does not name
            const unsigned int place =
                EMBED_CALL(window_palette_place, GuiWindowCtx, .window = window, .name = read->color[color].name);
            if (place < EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = window->palette))
            {
                EMBED_CALL(gui_themes_at_color.color_set, GuiThemesAtColorCfg, .themes = &window->themes, .at = at,
                           .name = read->color[color].name, .color = read->color[color].color, .on = 1);
            }
        }
        for (unsigned int icon = 0u; taken && (icon < read->icons); icon += 1u)
        {
            EMBED_CALL(gui_themes_at_icon.icon_set, GuiThemesAtIconCfg, .themes = &window->themes, .at = at,
                       .pattern = read->icon[icon].pattern, .mark = read->icon[icon].mark,
                       .color = read->icon[icon].color);
        }
        if (taken && (read->image[0] != '\0'))
        {
            EMBED_CALL(gui_themes_at_image.image_set, GuiThemesAtImageCfg, .themes = &window->themes, .at = at,
                       .image = read->image, .share = read->image_share);
        }
        if (taken)
        {
            EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
            EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = at);
        }
    }
    else
    {
        notice_post(&(NoticesCfg){.text = command_line_message("themes.clipboard-no-theme"), .failed = 1});
    }
    g_platform_guard->buf_release(cell, g_view_owner);
    return taken;
}

// theme-export: the theme displayed, or the scheme's own, as text on the clipboard
EMBED_INLINE void window_theme_export_run(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window;
    char *const cell = g_platform_guard->temporary_buf_alloc(GUI_WINDOW_THEME_TEXT + sizeof(GuiTheme), g_view_owner);
    if (cell == NULL)
    {
        return;
    }
    GuiTheme *const base = (GuiTheme *)(void *)(cell + GUI_WINDOW_THEME_TEXT);
    const GuiTheme *theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    if (theme == NULL)
    {
        memor.set(&(MemoriaCfg){.dst = base, .val = 0, .bytes = sizeof(*base)});
        VerbaLinea name = {base->name, sizeof(base->name), 0ULL};
        mmgr_line_put(&name, GUI_THEME_BASE_NAME);
        (void)mmgr_line_finish(&name);
        theme = base;
    }
    VerbaLinea text = mmgr_line_over(cell, GUI_WINDOW_THEME_TEXT);
    EMBED_CALL(gui_theme_out.text, GuiThemeOutCfg, .theme_read = theme, .out = &text);
    if (mmgr_line_finish(&text) != 0ULL)
    {
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = cell);
    }
    g_platform_guard->buf_release(cell, g_view_owner);
}

// theme-color <name> [color]: the palette's color `name` set to the color, or put back to the scheme's where the words
// give no color. It goes into the chosen theme where one is, else into the color's setting. Returns 1, or 0 where no
// color has the name or the value is no color
EMBED_INLINE int window_theme_color_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = (args->count != 0u) ? args->words[0] : "";
    const unsigned int place = EMBED_CALL(window_palette_place, GuiWindowCtx, .window = window, .name = name);
    if (place == EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = window->palette))
    {
        EMBED_CALL(window_theme_unnamed, GuiWindowCtx, .key = "window-themes.no-color-named", .name = name);
        return 0;
    }
    const char *const value = (args->count > 1u) ? args->words[1] : "";
    Color color = EMBED_CALL(window_palette_at.name_color, PaletteAtCfg, .palette = window->palette, .at = place);
    if ((value[0] != '\0') &&
        !EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = value,
                    .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = GUI_PREFERENCES_TEXT}),
                    .current = color, .color_pointer = &color))
    {
        EMBED_CALL(window_theme_unnamed, GuiWindowCtx, .key = "window-themes.no-color-reads", .name = value);
        return 0;
    }
    if (window->theme_chosen < window->themes.count)
    {
        EMBED_CALL(gui_themes_at_color.color_set, GuiThemesAtColorCfg, .themes = &window->themes,
                   .at = window->theme_chosen, .name = name, .color = color, .on = value[0] != '\0');
        EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    }
    else
    {
        char key[GUI_PREFERENCES_TEXT + 16u];
        VerbaLinea line = {key, sizeof(key), 0ULL};
        mmgr_line_put(&line, GUI_PREFERENCES_COLOR_KEY);
        mmgr_line_put(&line, name);
        (void)mmgr_line_finish(&line);
        char text[GUI_PREFERENCES_TEXT];
        EMBED_CALL(palette_size_color.value_text, PaletteSizeColorCfg, .color = color, .text = text,
                   .size = sizeof(text));
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = (value[0] != '\0') ? text : "");
        // the entries are as the window started: the setting applied from here on where it is a color
        EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = key,
                   .value = (value[0] != '\0') ? text : "");
    }
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    if (value[0] == '\0')
    {
        // A color put back to the scheme's: the setting's entry lasts until the next start, and the scheme's own goes
        // over it here
        const Palette *const scheme = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = window_scheme(window));
        if (place < EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = scheme))
        {
            EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = &window->palette_own, .at = place,
                       .color =
                           EMBED_CALL(palette_scheme.color, PaletteCfg, .scheme = window_scheme(window), .at = place));
            EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
        }
    }
    return 1;
}

// theme-image [file]: the PNG image `file` behind the editor in the chosen theme, or in a new theme from the scheme's
// colors. The words of a path with spaces join again, and a path that is not whole starts at the tree's folder. The
// image reads before the theme changes. The image keeps the share of the theme's image before it, else the default
// share. 1, or 0 where the image does not read or the themes are full
EMBED_INLINE int window_theme_image_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if ((args->count == 0u) || (args->words[0][0] == '\0'))
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = "theme-image");
    }
    char given[GUI_THEME_IMAGE];
    VerbaLinea words = {given, sizeof(given), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&words, (at != 0u) ? " " : "");
        mmgr_line_put(&words, args->words[at]);
    }
    char path[GUI_THEME_IMAGE];
    VerbaLinea full = {path, sizeof(path), 0ULL};
    if (mmgr_line_finish(&words) != 0ULL)
    {
        EMBED_CALL(path_join_internal.onto, PathJoinCtx, .root = command_line_root(), .path = given, .out = &full);
    }
    if (mmgr_line_finish(&full) == 0ULL)
    {
        char said[ERR_MSG_MAX_LEN];
        VerbaLinea line = {said, sizeof(said), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "archive.larger-than-impero-supports",
                                               .out = &line,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->words[0]},
                                               .count = 1u});
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&line) != 0ULL) ? said : args->words[0], .failed = 1});
        return 0;
    }
    if (!EMBED_CALL(window_theme_image_read, GuiWindowCtx, .window = window, .name = path))
    {
        return 0;
    }
    const GuiTheme *const displayed = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    const unsigned int share =
        ((displayed != NULL) && (displayed->image[0] != '\0')) ? displayed->image_share : GUI_THEME_IMAGE_SHARE;
    const unsigned int at = EMBED_CALL(window_theme_own, GuiWindowCtx, .window = window);
    if (at >= window->themes.count)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("themes.full"), .failed = 1});
        return 0;
    }
    EMBED_CALL(gui_themes_at_image.image_set, GuiThemesAtImageCfg, .themes = &window->themes, .at = at, .image = path,
               .share = share);
    EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    return 1;
}

// theme-image-share <percent>: the share of the chosen theme's image, a whole percent up to 100, with a `%` after it
// or not. A value that does not read asks for the words again. 1, or 0 where it asks
EMBED_INLINE int window_theme_image_share_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const value = (args->count != 0u) ? args->words[0] : "";
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = GUI_PREFERENCES_TEXT});
    unsigned long long end = 0ULL;
    const unsigned long long percent =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = value, .at = 0ULL, .size = size, .end = &end);
    if ((end == 0ULL) || ((end != size) && ((end + 1ULL != size) || (value[end] != '%'))) || // NOSONAR
        (percent > GUI_THEME_IMAGE_SHARE_MAX))
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = "theme-image-share");
    }
    // the percent is at most its max
    EMBED_CALL(gui_themes_at_image.image_set, GuiThemesAtImageCfg, .themes = &window->themes,
               .at = window->theme_chosen, .image = window->theme_displayed.image, .share = (unsigned int)percent);
    EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    return 1;
}

// whether `name` is one of the theme commands the window runs
static int window_theme_is(const GuiWindowCtx *args)
{
    static const char *const s_theme_commands[] = {
        "theme-choose", "theme-new",  "theme-delete",      "theme-rename", "theme-export",      "theme-import",
        "theme-color",  "theme-icon", "theme-icon-remove", "theme-image",  "theme-image-share", "theme-image-remove"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_theme_commands,
                      .count = sizeof(s_theme_commands) / sizeof(s_theme_commands[0]));
}

// the theme commands with their `words`, `count` of them: 1 where the command ran, 0 where the window refused it with
// a notice of why
static int window_theme_run(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const name = args->name;
    if (window->themes.cell == NULL)
    {
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-choose"))
    {
        return EMBED_CALL(window_theme_chosen_run, GuiWindowCtx, .window = window, .words = args->words,
                          .count = args->count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-new"))
    {
        return EMBED_CALL(window_theme_new_run, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-import"))
    {
        return EMBED_CALL(window_theme_import_run, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-export"))
    {
        EMBED_CALL(window_theme_export_run, GuiWindowCtx, .window = window);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-color"))
    {
        return EMBED_CALL(window_theme_color_run, GuiWindowCtx, .window = window, .words = args->words,
                          .count = args->count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-icon"))
    {
        if ((args->count == 0u) || (args->words[0][0] == '\0'))
        {
            notice_post(&(NoticesCfg){.text = command_line_message("themes.icon-pattern-needed"), .failed = 1});
            return 0;
        }
        const unsigned int at = EMBED_CALL(window_theme_own, GuiWindowCtx, .window = window);
        EMBED_CALL(gui_themes_at_icon.icon_set, GuiThemesAtIconCfg, .themes = &window->themes, .at = at,
                   .pattern = args->words[0], .mark = (args->count > 1u) ? args->words[1] : "",
                   .color = (args->count > 2u) ? args->words[2] : "");
        EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-image"))
    {
        return EMBED_CALL(window_theme_image_run, GuiWindowCtx, .window = window, .words = args->words,
                          .count = args->count);
    }
    // the rest change the theme displayed, and the scheme's own colors are no theme of the reader's
    if (window->theme_chosen >= window->themes.count)
    {
        char said[ERR_MSG_MAX_LEN];
        VerbaLinea line = {said, sizeof(said), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "window-themes.base-theme",
                                               .out = &line,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){GUI_THEME_BASE_NAME},
                                               .count = 1u});
        (void)mmgr_line_finish(&line);
        notice_post(&(NoticesCfg){.text = said, .failed = 1});
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-delete"))
    {
        EMBED_CALL(gui_themes_at.remove, GuiThemesAtCfg, .themes = &window->themes, .at = window->theme_chosen);
        EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
        EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = window->themes.count);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-rename"))
    {
        char wanted[GUI_THEME_NAME];
        EMBED_CALL(window_words_join, GuiWindowCtx, .words = args->words, .count = args->count, .value_out = wanted);
        const GuiTheme *const displayed = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
        if ((wanted[0] == '\0') ||
            cellul.eq(&(CatenaFinitaCfg){.src = wanted, .other = displayed->name, .cap = GUI_THEME_NAME}))
        {
            return 1;
        }
        char free_name[GUI_THEME_NAME];
        EMBED_CALL(gui_themes_name.free_name, GuiThemesNameCfg, .themes_read = &window->themes, .name = wanted,
                   .name_out = free_name);
        EMBED_CALL(gui_themes_at_name.rename, GuiThemesAtNameCfg, .themes = &window->themes, .at = window->theme_chosen,
                   .name = free_name);
        EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
        EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = window->theme_chosen);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-image-share"))
    {
        return EMBED_CALL(window_theme_image_share_run, GuiWindowCtx, .window = window, .words = args->words,
                          .count = args->count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "theme-image-remove"))
    {
        EMBED_CALL(gui_themes_at_image.image_set, GuiThemesAtImageCfg, .themes = &window->themes,
                   .at = window->theme_chosen, .image = "", .share = window->theme_displayed.image_share);
        EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
        return 1;
    }
    // theme-icon-remove
    EMBED_CALL(gui_themes_at_icon.icon_remove, GuiThemesAtIconCfg, .themes = &window->themes,
               .at = window->theme_chosen, .pattern = (args->count != 0u) ? args->words[0] : "");
    EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_theme_displayed_read, GuiWindowCtx, .window = window);
    window->pending = 1;
    return 1;
}

// whether a setting's text, `true` or `on`, switches on
static int window_setting_on(const GuiWindowCtx *args)
{
    return (args->value != NULL) && (EMBED_CALL(window_is, GuiWindowCtx, .name = args->value, .key = "true") ||
                                     EMBED_CALL(window_is, GuiWindowCtx, .name = args->value, .key = "on"));
}
