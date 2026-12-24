// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_internal.h: what the files of the window share. It holds the defines and the types of the window. It also
// holds the state that two files read, and the calls that one file makes into another (window.c)
#ifndef GUI_WINDOW_INTERNAL_H
#define GUI_WINDOW_INTERNAL_H
#include "../../../includes/arith/arith.h"
#include "../../../includes/callback_cfg/callback_cfg.h"
#include "../../../includes/command_line/command_line.h"
#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/command_line/reader_menus.h"
#include "../../../includes/comms/comms.h"
#include "../../../includes/debug/debug_pane.h"
#include "../../../includes/editor/document.h"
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
#include "../../../includes/text/text.h"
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
#include "../../cli/src/command_line/command_job.h"
#include "../../cli/src/code/line_history.h"
#include "../../cli/src/command_line/file_commands.h"
#include "../../cli/src/command_line/pane_commands.h"
#include "../../cli/src/command_line/line_commands.h"
#include "../../cli/src/command_line/project_commands.h"
#include "../../cli/src/command_line/tab_commands.h"
#include "../../cli/src/command_line/view_commands.h"
#include "../../cli/src/command_line/view_opens.h"
#include "../../cli/src/command_line/view_settings.h"
#include "../../cli/src/command_line/view_switches.h"
#include "../../cli/src/comms/link.h"
#include "../../cli/src/comms/macro.h"
#include "../../cli/src/comms/sessions.h"
#include "../../cli/src/databases/db_grid.h"
#include "../../cli/src/databases/db_pane.h"
#include "../../cli/src/preview/latex_export.h"
#include "../../cli/src/debug/breakpoints.h"
#include "../../cli/src/debug/profile_pane.h"
#include "../../cli/src/deploy/containers_pane.h"
#include "../../cli/src/editor/bookmarks.h"
#include "../../cli/src/editor/files.h"
#include "../../cli/src/editor/history.h"
#include "../../cli/src/editor/marks.h"
#include "../../cli/src/editor/view_edits.h"
#include "../../cli/src/editor/view_tidy.h"
#include "../../cli/src/machine/overseer.h"
#include "../../cli/src/machine/settings_sync.h"
#include "../../cli/src/machine/trust.h"
#include "../../cli/src/plugins/templates.h"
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
#include "window_ground.h"

// orior's repository, which a press on the name opens. Then the keys in orior's folder for the settings, the
// session's wordmark and the side_menu's group. Then the seconds two starts of one session's boot times can read
// apart. Last, the max bytes of a log in
#define GUI_WINDOW_REPOSITORY "https://github.com/dstroy0/orior"
#define GUI_WINDOW_AUTHORS_KEY "git-authors"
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

// The text `name` copied into `value_out`, sized for PATH_MAX_LEN, and split there into words at each `byte`. The
// words go into `words_out`, GUI_WINDOW_WORDS of them at max, each ended in place. A run of the byte parts no empty
// words. How many words there are, 0 where the text does not fit the copy
#define GUI_WINDOW_WORDS 8u

typedef struct
{
    WindowWindow *window;
    const WindowWindow *window_read;
    int on;
    int x;
    int y;
    const char *key;
    const char *value;
    unsigned int percent;
    const GuiPreferenceChange *change;
    Rect caret;
    Rect other;
    GuiWindowHit *hit;
    const char *name;
    const char *const *words;
    unsigned int count;
    unsigned int at;
    const Position *place;
    unsigned long long *row_out;
    const CliQuickChoice *choice;
    const GuiPaneOpen *open;
    const StateEntries *entries;
    unsigned int *percent_out;
    int edited;
    // 1 where the keys of the command's item brought it. A command that no branch takes then goes back to the keys'
    // own path, and the call passes nothing on
    int keyed;
    const ViewInput *view_input;
    int starting;
    unsigned int event;
    const CommandLineItem *item;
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
    const Input *input;
    unsigned int hand;
    int make;
    Rect *rect_out;
    const unsigned long long *stamps;
    const char **words_out;
    char byte;
    Background *ground;
    GuiPane **pane_out;
} GuiWindowCtx;
void window_text(const InputHandlerCfg *args);

// The presses in a row counted at the press `input`. A press within the time of a double press of the last, and near
// its place, counts up. Each other press counts 1
EMBED_INLINE void window_clicks_counted(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const Input *const input = args->input;
    const unsigned long long now_ms = clock_milliseconds();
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
