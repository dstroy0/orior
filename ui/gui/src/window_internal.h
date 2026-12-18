// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_internal.h: what the files of the window share. It holds the defines and the types of the window. It also
// holds the state that two files read, and the calls that one file makes into another (window.c)
#ifndef GUI_WINDOW_INTERNAL_H
#define GUI_WINDOW_INTERNAL_H
#include "../../../includes/arith/arith.h"
#include "../../../includes/window/controls.h"
#include "../../../includes/window/top_menu.h"
#include "../../cli/src/builds/builds.h"
#include "../../cli/src/builds/maven.h"
#include "../../cli/src/builds/maven_internal.h"
#include "../../cli/src/code/crumbs.h"
#include "../../cli/src/code/diff_view.h"
#include "../../cli/src/code/forge_comments.h"
#include "../../cli/src/code/git.h"
#include "../../cli/src/code/merge_view.h"
#include "../../cli/src/code/references.h"
#include "../../cli/src/code/review.h"
#include "../../cli/src/code/review_comments.h"
#include "../../../includes/callback_cfg/callback_cfg.h"
#include "../../../includes/command_line/cli_internal.h"
#include "../../cli/src/command_line/command_job.h"
#include "../../../includes/command_line/command_line.h"
#include "../../../includes/pool/pool.h"
#include "../../../includes/command_line/reader_menus.h"
#include "../../../includes/comms/comms.h"
#include "../../cli/src/comms/link.h"
#include "../../cli/src/comms/macro.h"
#include "../../cli/src/comms/sessions.h"
#include "../../cli/src/databases/db_grid.h"
#include "../../cli/src/databases/db_pane.h"
#include "../../cli/src/debug/breakpoints.h"
#include "../../../includes/debug/debug_pane.h"
#include "../../cli/src/debug/profile_pane.h"
#include "../../cli/src/deploy/containers_pane.h"
#include "../../cli/src/editor/bookmarks.h"
#include "../../../includes/editor/document.h"
#include "../../cli/src/editor/files.h"
#include "../../cli/src/editor/history.h"
#include "../../cli/src/editor/marks.h"
#include "../../cli/src/editor/view_edits.h"
#include "../../cli/src/editor/view_tidy.h"
#include "../../../includes/install/install.h"
#include "../../cli/src/machine/overseer.h"
#include "../../../includes/machine/reach.h"
#include "../../../includes/machine/report.h"
#include "../../../includes/machine/settings.h"
#include "../../cli/src/machine/settings_sync.h"
#include "../../../includes/machine/state.h"
#include "../../cli/src/machine/trust.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/plugins/plugins.h"
#include "../../cli/src/plugins/templates.h"
#include "../../cli/src/preview/preview.h"
#include "../../cli/src/remote/remote_views.h"
#include "../../../includes/runner/job_runs.h"
#include "../../cli/src/runs/qry.h"
#include "../../cli/src/scripts/scripts.h"
#include "../../cli/src/tests/testing.h"
#include "../../../includes/json_tree/json_tree.h"
#include "../../../includes/text/text.h"
#include "../../cli/src/toolchains/format.h"
#include "change_peek.h"
#include "changes.h"
#include "comms.h"
#include "crumbs.h"
#include "dbgrid.h"
#include "diffview.h"
#include "explorer.h"
#include "faces.h"
#include "git.h"
#include "gutter.h"
#include "mergeview.h"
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
#include "window.h"

// orior's repository, which a press on the name opens. Then the keys in orior's folder for the settings, the
// session's wordmark and the side_menu's group. Then the seconds two starts of one session's boot times can read
// apart. Last, the max bytes of a log in
#define GUI_WINDOW_REPOSITORY "https://github.com/dstroy0/orior"
#define GUI_WINDOW_REDUCE_KEY "reduce-motion"
#define GUI_WINDOW_LATTICE_KEY "freeze-lattice"
#define GUI_WINDOW_AUTHORS_KEY "git-authors"
#define GUI_WINDOW_ZOOM_KEY "zoom"
// the locale of the messages, a BCP 47 tag such as de or pt-BR, or system
#define GUI_WINDOW_LANGUAGE_KEY "language"
#define GUI_WINDOW_BAR_KEY "opacity.bar"
#define GUI_WINDOW_EDITOR_KEY "opacity.editor"
#define GUI_WINDOW_COLOR_KEY "color."
#define GUI_WINDOW_KEYS_KEY "keys."
#define GUI_WINDOW_WORDMARK_KEY "wordmark.session"
#define GUI_WINDOW_GROUP_KEY "panes.group"
// the View menu's switches as settings: the sticky rows, the eased scroll, the whitespace marks, the formatter's line
// width and the claim. Then the Go menu's switch of Go to File's match, and the Selection menu's Column Selection Mode
#define GUI_WINDOW_STICKY_KEY "sticky"
#define GUI_WINDOW_FUZZY_KEY "fuzzy-files"
#define GUI_WINDOW_COLUMN_KEY "column-mode"
#define GUI_WINDOW_SMOOTH_KEY "smooth-scroll"
#define GUI_WINDOW_WHITESPACE_KEY "render-whitespace"
#define GUI_WINDOW_MARGIN_KEY "margin"
#define GUI_WINDOW_PANES_AUTO_KEY "panes.auto"
// the View menu's switches of the keys that follow the pointer and of the wheel's flick, as settings
#define GUI_WINDOW_FOCUS_FOLLOWS_KEY "focus-follows"
#define GUI_WINDOW_FLICK_KEY "flick-scroll"
// the View menu's switch of the cursor past its line's end, as a setting
#define GUI_WINDOW_PAST_ENDS_KEY "past-ends"
// the View menu's switch of the lines of a comment alone, as a setting
#define GUI_WINDOW_HIDE_COMMENTS_KEY "hide-comments"
// the View menu's switch of the rows that a line wider than the editor takes, as a setting
#define GUI_WINDOW_WORD_WRAP_KEY "word-wrap"
// the View menu's switch of the colors of bracket pairs by their depth, as a setting
#define GUI_WINDOW_PAIRS_KEY "bracket-pairs"
// the View menu's switch of the bar's tools, as a setting
#define GUI_WINDOW_TOOLBAR_KEY "toolbar"
// the View menu's switch of the side_menu kept away until its edge, as a setting
#define GUI_WINDOW_STRIP_EDGE_KEY "strip-edge"
// the View menu's switch of the system's title bar, as a setting
#define GUI_WINDOW_SYSTEM_TITLE_KEY "system-title"
// the View menu's switch of the tabs down the side, as a setting
#define GUI_WINDOW_SIDE_TABS_KEY "side-tabs"
// the start of the setting that shows or hides a tool's icon on the side_menu. The tool's name follows it
#define GUI_WINDOW_STRIP_ICON_KEY "strip-icon."
// the start of the setting that docks a tool's pane at the left, the right or the bottom. The tool's name follows it
#define GUI_WINDOW_TOOL_DOCK_KEY "tool-dock."
// The View menu's scheme, `light` or `dark`, and its switch that follows the system's scheme, each as a setting. Then
// the setting that names the theme of each scheme
#define GUI_WINDOW_SCHEME_KEY "toggle-light-dark-themes"
#define GUI_WINDOW_SCHEME_SYSTEM_KEY "auto-detect-color-scheme"
// the settings of the hints in the text: the types that a server infers, and the names of the parameters
#define GUI_WINDOW_TYPE_HINTS_KEY "type-hints"
#define GUI_WINDOW_PARAMETER_HINTS_KEY "parameter-hints"
#define GUI_WINDOW_THEME_DARK_KEY "theme.dark"
#define GUI_WINDOW_THEME_LIGHT_KEY "theme.light"
// the File menu's auto save as a setting
#define GUI_WINDOW_AUTOSAVE_KEY "autosave"
// the File menu's rest before auto save writes, in seconds, as a setting
#define GUI_WINDOW_AUTOSAVE_AFTER_KEY "auto-save-delay"
#define GUI_WINDOW_FORMAT_ON_SAVE_KEY "format-on-save"
#define GUI_WINDOW_TRIM_KEY "trim"
#define GUI_WINDOW_FINAL_NEWLINE_KEY "final-newline"
// The Edit menu's settings: the continuation indents, the operator sign's line and the documentation margin. Then the
// key a kept macro goes under, with the name after it. Last, the max bytes read off the clipboard for a comparison
#define GUI_WINDOW_CONTINUATION_KEY "continuation"
#define GUI_WINDOW_OPERATOR_KEY "operator-next-line"
#define GUI_WINDOW_DOC_MARGIN_KEY "doc-margin"
#define GUI_WINDOW_MACRO_KEY "macro."
#define GUI_WINDOW_CLIPBOARD_BYTES (1u << 20u)
// the max Local History snapshots of a file read for Undo History, past what a file retains
#define GUI_WINDOW_SNAPSHOTS 128u
#define GUI_WINDOW_SESSION_SECONDS 60ULL
#define GUI_WINDOW_LOGON_MAX_LEN 128u
#define GUI_WINDOW_MESSAGE_MAX 8192u
// the scheme's opacities of the bar and the editor, in percent, where the settings keep none
#define GUI_WINDOW_BAR_PERCENT 30u
#define GUI_WINDOW_EDITOR_PERCENT 80u
// the max items one node of the Preferences menu lists
#define GUI_WINDOW_PREFERENCE_ITEMS 128u

// The text `name` copied into `value_out`, sized for CLI_PATH_MAX_LEN, and split there into words at each `byte`. The
// words go into `words_out`, GUI_WINDOW_WORDS of them at max, each ended in place. A run of the byte parts no empty
// words. How many words there are, 0 where the text does not fit the copy
#define GUI_WINDOW_WORDS 8u

typedef struct
{
    GuiWindow *window;
    const GuiWindow *window_read;
    int on;
    int x;
    int y;
    const char *key;
    const char *value;
    unsigned int percent;
    const GuiPreferenceChange *change;
    GuiRect caret;
    GuiRect other;
    GuiWindowHit *hit;
    const char *name;
    const char *const *words;
    unsigned int count;
    unsigned int at;
    const CliPosition *place;
    unsigned long long *row_out;
    const CliQuickChoice *choice;
    const GuiPaneOpen *open;
    const CliStateEntries *entries;
    unsigned int *percent_out;
    int edited;
    // 1 where the keys of the command's item brought it. A command that no branch takes then goes back to the keys'
    // own path, and the call passes nothing on
    int keyed;
    const CliViewInput *view_input;
    int starting;
    unsigned int event;
    const CliItem *item;
    const GuiPaneTable *table_read;
    char *value_out;
    unsigned int section;
    unsigned int step;
    unsigned long long row;
    long long pixels;
    double down;
    double across;
    int *line_out;
    float *cell_out;
    unsigned long long *total_out;
    unsigned long long *displayed_out;
    unsigned long long *first_out;
    double *position;
    double to;
    double share;
    const GuiInput *input;
    unsigned int hand;
    int make;
    GuiRect *rect_out;
    const unsigned long long *stamps;
    const char **words_out;
    char byte;
    GuiBackground *ground;
    GuiPane **pane_out;
} GuiWindowCtx;

// The state that more than one file reads. The file that defines each one describes it
extern GuiWindow *g_window;
extern embed_atomic_u32 g_window_colored;
extern void (*g_window_woken)(void);
extern GuiWork g_window_work;
extern int g_window_column_mode;
extern CliLineHistory *g_window_line_history;
extern char g_window_line_history_key[CLI_NAME_MAX_LEN];
extern GuiStatusLayout g_window_status_layout;
extern char g_window_files_clipboard[CLI_PATH_MAX_LEN];
extern int g_window_files_clipboard_moves;
extern char g_window_files_compared[CLI_PATH_MAX_LEN];

// The calls that one file makes into another. The file that defines each one describes it
const GuiTool *window_tool(const GuiWindowCtx *args);
const GuiPaneTable *window_pane_table(const GuiWindowCtx *args);
GuiPane *window_pane(const GuiWindowCtx *args);
const GuiPane *window_pane_read(const GuiWindowCtx *args);
const GuiPaneTable *window_foot_table(const GuiWindowCtx *args);
GuiPane *window_foot_pane(const GuiWindowCtx *args);
const GuiPane *window_foot_pane_read(const GuiWindowCtx *args);
const GuiPaneTable *window_definitions_table(const GuiWindowCtx *args);
const GuiPaneTable *window_right_table(const GuiWindowCtx *args);
GuiPane *window_right_pane(const GuiWindowCtx *args);
const GuiPane *window_right_pane_read(const GuiWindowCtx *args);
const GuiPaneTable *window_floated_table(const GuiWindowCtx *args);
void window_floated_set(const GuiWindowCtx *args);
int window_floated_terminal(const GuiWindowCtx *args);
void window_floated_layout(const GuiWindowCtx *args);
// The view over the editor and the preview in the floated window (window_floated_view.c). First the host of the views
// over the main window's editor: the window's host, or a host with no view while the view floats. Then the part `at`,
// one of GUI_FLOATED_*, set floated, with GUI_FLOATED_TOOL for none. Last, the part's frame, its draw and its input
GuiWork *window_work_here(const GuiWindowCtx *args);
void window_floated_part_set(const GuiWindowCtx *args);
void window_floated_part_frame(const GuiWindowCtx *args);
void window_floated_part_draw(const GuiWindowCtx *args);
void window_floated_part_input(const GuiWindowCtx *args);
// the main window's answer to a key and to typed text, as the floated window passes them on (window_input.c)
void window_key(const GuiInputHandlerCfg *args);
void window_text(const GuiInputHandlerCfg *args);
void window_definitions_follow(const GuiWindowCtx *args);
void window_definitions_toggle(const GuiWindowCtx *args);
int window_table_displayed(const GuiWindowCtx *args);
float window_on_screen(const GuiWindowCtx *args);
const char *window_displayed_key(const GuiWindowCtx *args);
// whether the view over the editor is the diff view or the merge view, which step from change to change
int window_work_compares(const GuiWindowCtx *args);
void window_editor_frame_read(const GuiWindowCtx *args);
const char *window_beside_key(const GuiWindowCtx *args);
void window_beside_frame_read(const GuiWindowCtx *args);
void window_beside_take(const GuiWindowCtx *args);
void window_split_follow(const GuiWindowCtx *args);
void window_split_move(const GuiWindowCtx *args);
void window_frames_taken(void);
void window_frames_given(void);
void window_terminal_take(const GuiWindowCtx *args);
void window_pane_read_event(const GuiWindowCtx *args);
void window_scroll_units(const GuiWindowCtx *args);
void window_token_each(const CliPluginColorCfg *args);
void window_tokens_load(const GuiWindowCtx *args);
void window_view_take(const GuiWindowCtx *args);
void window_damage_add(const GuiWindowCtx *args);
void window_scroll_to(const GuiWindowCtx *args);
int window_autoscroll_past(const GuiWindowCtx *args);
void window_view_resize(const GuiWindowCtx *args);
void window_autohide_layout(const GuiWindowCtx *args);
void window_autohide(const GuiWindowCtx *args);
int window_over_parts(const GuiWindowCtx *args);
int window_side_show(const GuiWindowCtx *args);
void window_terminal(const GuiWindowCtx *args);
void window_side(const GuiWindowCtx *args);
void window_sides_positioned(const GuiWindowCtx *args);
void window_menus_close(const GuiWindowCtx *args);
void window_motion_layout(const GuiWindowCtx *args);
unsigned int window_caret_color(const GuiWindowCtx *args);
int window_caret_cover(const GuiWindowCtx *args);
int window_is(const GuiWindowCtx *args);
unsigned int window_words_split(const GuiWindowCtx *args);
int window_words_ask(const GuiWindowCtx *args);
void window_setting_save(const GuiWindowCtx *args);
void window_settings_layout(const GuiWindowCtx *args);
void window_preferences_toggle(const GuiWindowCtx *args);
void window_preference_rows_read(const GuiWindowCtx *args);
void window_preference_rights_read(const GuiWindowCtx *args);
void window_zoom_stepped(const GuiWindowCtx *args);
void window_palette_choose(const GuiWindowCtx *args);
void window_color_apply(const GuiWindowCtx *args);
void window_setting_apply(const GuiWindowCtx *args);
void window_settings_read(const GuiWindowCtx *args);
void window_preferences_press(const GuiInputHandlerCfg *args);
void window_preferences_move(const GuiInputHandlerCfg *args);
void window_preferences_release(const GuiInputHandlerCfg *args);
void window_preferences_leave(const GuiInputHandlerCfg *args);
void window_preferences_wheel(const GuiInputHandlerCfg *args);
void window_preferences_key(const GuiInputHandlerCfg *args);
void window_preferences_text(const GuiInputHandlerCfg *args);
void window_preference_row_value(const GuiWindowCtx *args);
void window_palette_rebuild(const GuiWindowCtx *args);
void window_themes_read(const GuiWindowCtx *args);
// The scheme that the window shows: the system's where the window follows it, else the chosen one. Then the setting
// that names the theme of that scheme
unsigned int window_scheme(const GuiWindow *window);
const char *window_theme_key(const GuiWindow *window);
// The theme of the scheme that shows taken from its setting, and the palette made anew in that scheme. The frame and
// the stages lay out again
void window_scheme_apply(const GuiWindowCtx *args);
// the hints that the window's switches ask the panels for (window_runs.c)
void window_hints_want(const GuiWindowCtx *args);
void window_theme_colored(const GuiWindowCtx *args);
int window_theme_is(const GuiWindowCtx *args);
int window_theme_run(const GuiWindowCtx *args);
// The chosen theme's image over the editor's ground and the ground of its split, in the raster's clip. The base draws
// first, and the frame keeps both as its base (window_themes.c)
void window_theme_image_draw(const GuiWindowCtx *args);
int window_setting_on(const GuiWindowCtx *args);
unsigned int window_tool_named(const GuiWindowCtx *args);
// the dock that the word `name` names, one of GUI_TOOL_DOCK_*: `left`, `bottom` or `right`. Past the docks for any
// other word
unsigned int window_dock_named(const GuiWindowCtx *args);
int window_switch_next(const GuiWindowCtx *args);
int window_view_is(const GuiWindowCtx *args);
int window_view_run(const GuiWindowCtx *args);
int window_displayed_place(const GuiWindowCtx *args);
int window_breakpoint_run(const GuiWindowCtx *args);
int window_debug_started(const GuiWindowCtx *args);
int window_debug_begin(const GuiWindowCtx *args);
void window_debug_shown(const GuiWindowCtx *args);
void window_debug_mixed_follow(const GuiWindowCtx *args);
int window_debug_is(const GuiWindowCtx *args);
int window_debug_run(const GuiWindowCtx *args);
// whether `name` is a command of the profiler (window_profile.c)
int window_profile_is(const GuiWindowCtx *args);
// The profiler's command `name` run with its `words`, `count` of them: 1 where it ran, 2 where it refused with a
// notice
int window_profile_run(const GuiWindowCtx *args);
// whether `name` is a command of the Containers pane (window_containers.c)
int window_containers_is(const GuiWindowCtx *args);
// The Containers pane's command `name` run with its `words`, `count` of them: 1 where it ran, 2 where it refused with
// a notice
int window_containers_run(const GuiWindowCtx *args);
int window_marks_run(const GuiWindowCtx *args);
// Toggle Bookmark and Bookmarks…, the command `name` run (window_runs.c). 1 where `name` is one of them
int window_bookmarks_run(const GuiWindowCtx *args);
// The notebook of a tab (window_notebook.c). First whether `name` is one of its commands, and the command run: 1
// where it ran, 2 where it refused with a notice. Then the model's text put into the view under `key`: 1, or 0 with a
// notice. Then whether the tab under `key` has changes not saved. Then the model under `key` closed as its tab closes.
// Last, the models' step and the view that follows the tab on display
int window_notebook_is(const GuiWindowCtx *args);
int window_notebook_run(const GuiWindowCtx *args);
int window_notebook_put(const GuiWindowCtx *args);
int window_tab_changed(const GuiWindowCtx *args);
void window_notebook_closed(const GuiWindowCtx *args);
void window_notebook_follow(const GuiWindowCtx *args);
// The skeleton editor of a tab (window_skeleton.c). First the tab under `key` open as a skeleton where `on` is 1, and
// back to its text where it is 0: 1, or 0 with a notice. Then the editor of the tab under `key` closed as its tab
// closes. Then the editor's step and the view that follows the tab on display. Last, the time of the next frame of the
// play of the skeleton editor on show, 0 where none plays
int window_skeleton_set(const GuiWindowCtx *args);
void window_skeleton_closed(const GuiWindowCtx *args);
void window_skeleton_follow(const GuiWindowCtx *args);
unsigned long long window_skeleton_due_ms(void);
int window_print_run(const GuiWindowCtx *args);
// Export as PDF for the displayed TeX file, its PDF beside it (window_runs.c). 1 where `name` is the command
int window_export_run(const GuiWindowCtx *args);
int window_quick_is(const GuiWindowCtx *args);
int window_line_history_set(const GuiWindowCtx *args);
void window_margin_step(const GuiWindowCtx *args);
void window_line_history_step(const GuiWindowCtx *args);
int window_file_is(const GuiWindowCtx *args);
void window_path_whole(const GuiWindowCtx *args);
void window_joined_notice(const GuiWindowCtx *args);
void window_failed_notice(const GuiWindowCtx *args);
int window_workspace_folder(const GuiWindowCtx *args);
void window_workspace_mounted(void);
// the file that the window's start setting names, opened as the window starts
void window_file_started(const GuiWindowCtx *args);
int window_folder_window_open(const GuiWindowCtx *args);
int window_remote_window_open(const GuiWindowCtx *args);
int window_folder_wanted(const GuiWindowCtx *args);
void window_own_file_open(const GuiWindowCtx *args);
int window_clone_open(const GuiWindowCtx *args);
int window_pick_open(const GuiWindowCtx *args);
// the ends of the clone and the picker taken on the window's thread, in the order that they came (window_runs.c)
void window_runs_ended_step(const GuiWindowCtx *args);
int window_trust_ask(const GuiWindowCtx *args);
void window_trust_answered(const GuiWindowCtx *args);
void window_rights_ask(const GuiWindowCtx *args);
void window_rights_answered(const GuiWindowCtx *args);
void window_plugin_opened(const GuiWindowCtx *args);
void window_plugin_colors_answered(const GuiWindowCtx *args);
void window_plugin_chrome(const GuiWindowCtx *args);
void window_plugin_panels(const GuiWindowCtx *args);
// The ground `ground` ticked on the window's thread with the palette of `window_read`. A ground whose clock reached its
// next draw sends a paint to the grounds' thread. A ground with no next raster draws on the window's thread. The result
// is 1 where the ground shows a new drawing (window_ground.c)
int window_ground_tick(const GuiWindowCtx *args);
// The paints of the grounds of `window` that ended, shown in the step of each pass, each with a frame owed. The end of
// a paint wakes the window, and the pass that it wakes runs no tick (window_ground.c)
void window_ground_step(const GuiWindowCtx *args);
// The paint of `ground` ended, or taken back before it began. The window's thread waits for a paint that runs. The
// window then lays the ground out, gives it back or lets it go (window_ground.c)
void window_ground_settled(const GuiWindowCtx *args);
int window_jobs_is(const GuiWindowCtx *args);
int window_jobs_run(const GuiWindowCtx *args);
int window_sql_run(const GuiWindowCtx *args);
int window_act(const GuiWindowCtx *args);
const char *window_refactor_kind(const GuiWindowCtx *args);
int window_actions_open(const GuiWindowCtx *args);
int window_problem_go(const GuiWindowCtx *args);
void window_macro_bindings_read(const GuiWindowCtx *args);
void window_status_layout_read(const GuiWindowCtx *args);
int window_status_run(const GuiWindowCtx *args);
const char *window_macro_keyed(const GuiWindowCtx *args);
int window_edit_is(const GuiWindowCtx *args);
void window_macro_recorded(const GuiWindowCtx *args);
int window_edit_run(const GuiWindowCtx *args);
void window_autosave_after_apply(const GuiWindowCtx *args);
void window_autosave_step(const GuiWindowCtx *args);
int window_file_run(const GuiWindowCtx *args);
void window_panels_take(const GuiWindowCtx *args);
void window_panels_hide(const GuiWindowCtx *args);
void window_editing(const GuiWindowCtx *args);
void window_menus_positioned(const GuiWindowCtx *args);
void window_displayed(const GuiWindowCtx *args);
void window_frame_telemetry(const GuiWindowCtx *args);
void window_view_input(const GuiWindowCtx *args);
void window_tab_show(const GuiWindowCtx *args);
void window_tab_close(const GuiWindowCtx *args);
void window_tabs_close(const GuiWindowCtx *args);
void window_tab_save(const GuiWindowCtx *args);
void window_tabs_save(const GuiWindowCtx *args);
void window_save_all(void *context);
// the command `name` of the menus run for a pane with its `count` `words`: 1 where it ran
int window_pane_command(void *context, const char *name, const char *const *words, unsigned int count);
void window_file_reread(void *context, const char *path);
int window_place_go(const GuiWindowCtx *args);
void window_file_open(const GuiWindowCtx *args);
void window_pane_opened(const GuiWindowCtx *args);
int window_comments_is(const GuiWindowCtx *args);
int window_comments_run(const GuiWindowCtx *args);
// The pull request's comments taken as their job ends. A failure goes to a notice
void window_comments_step(const GuiWindowCtx *args);
void window_settings_file_open(const GuiWindowCtx *args);
void window_tool_toggle(const GuiWindowCtx *args);
int window_tool_shown(const GuiWindowCtx *args);
void window_menus_fill(const char *name);
int window_name_among(const GuiWindowCtx *args);
int window_item_disabled(const CliItem *item);
int window_item_checked(const CliItem *item);
void window_reader_menus_read(const GuiWindowCtx *args);
void window_reader_bar_follow(const GuiWindowCtx *args);
unsigned int window_tab_at(const GuiWindowCtx *args);
void window_clipboard_put(const GuiWindowCtx *args);
int window_row_folder(const GuiWindowCtx *args);
void window_files_pasted(const GuiWindowCtx *args);
void window_files_compared(const GuiWindowCtx *args);
void window_rename_accepted(const GuiWindowCtx *args);
int window_command_run(const GuiWindowCtx *args);
int window_command_named(const char *command, const char *const *words, unsigned int count);
void window_bar_tool_pressed(const GuiWindowCtx *args);
const char *window_command_keys(const GuiWindowCtx *args);
void window_menu_chosen(const GuiWindowCtx *args);
void window_quick_chosen(const GuiWindowCtx *args);
int window_word_number(const GuiWindowCtx *args);
void window_hand_track(const GuiWindowCtx *args);
void window_glide_step(const GuiWindowCtx *args);
int window_pointer_drive(const GuiWindowCtx *args);
void window_hit_read(const GuiWindowCtx *args);
int window_terminal_grip(const GuiWindowCtx *args);
int window_preview_grip(const GuiWindowCtx *args);
void window_pointer_track(const GuiWindowCtx *args);
int window_shift(const GuiWindowCtx *args);
void window_menus_away(const GuiWindowCtx *args);
unsigned int window_terminal_hit(const GuiWindowCtx *args);
void window_view_scroll(const GuiWindowCtx *args);
void window_key_take(const GuiWindowCtx *args);
GuiStatus window_status_read(const GuiWindowCtx *args);
void window_editor_bar_numbers(const GuiWindowCtx *args);
void window_editor_bar_layout(const GuiWindowCtx *args);
void window_tabs_bar_numbers(const GuiWindowCtx *args);
void window_tabs_bar_layout(const GuiWindowCtx *args);
void window_tabs_follow(const GuiWindowCtx *args);
int window_editor_menu(const GuiWindowCtx *args);

// The box of the command `name` opened for the words after the first. The first word stays before what the reader
// types. 1 where the box opened
int window_words_rest_ask(const GuiWindowCtx *args);

// The commands of the tabs' groups in window_groups.c run with `words`, `count` of them. These are tab-group,
// tab-ungroup, group-fold, group-rename, group-ungroup and group-close. 1, or 0 where `name` is none of them
int window_group_run(const GuiWindowCtx *args);

// A press on the label of the group of the tab `at`, which folds or unfolds the group
void window_group_press(const GuiWindowCtx *args);

// The label's menu as the menus' own rows: Fold, Rename, Ungroup and Close. 1, or 0 where the tab `at` has no group
int window_group_menu(const GuiWindowCtx *args);

// The presses in a row counted at the press `input`. A press within the time of a double press of the last, and near
// its place, counts up. Each other press counts 1
EMBED_INLINE void window_clicks_counted(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiInput *const input = args->input;
    const unsigned long long now_ms = cli_clock_milliseconds();
    const int adjacent = ((input->x - window->clicked_x) <= GUI_CLICK_ADJACENT) &&
                         ((window->clicked_x - input->x) <= GUI_CLICK_ADJACENT) &&
                         ((input->y - window->clicked_y) <= GUI_CLICK_ADJACENT) &&
                         ((window->clicked_y - input->y) <= GUI_CLICK_ADJACENT);
    window->clicks = (now_ms <= window->double_click_deadline_ms) && adjacent ? window->clicks + 1u : 1u;
    window->double_click_deadline_ms = now_ms + GUI_DOUBLE_CLICK_MS;
    window->clicked_x = input->x;
    window->clicked_y = input->y;
}

#endif
