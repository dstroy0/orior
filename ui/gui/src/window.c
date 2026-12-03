// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// window.c: the window on the view's thread. It finds what a pixel is on, and passes each input straight to the module
// it is for. That is the menus and the notices of the command line, the views of the editor and their files, and the
// explorer's listing. Also the servers' panels and problems, and the terminal's tabs. Each part draws what its module
// stores, read where it is.
//
// The window's own state is what moves on the screen, and the side_menu's displayed tool. Also whether the editor takes
// the keys, and the settings that it draws with. Last, the rows' scroll offsets, and the marks that the pointer leaves
// on them
#include "window.h"
#include "../../../includes/arith/arith.h"
#include "../../cli/src/builds/maven.h"
#include "../../cli/src/builds/maven_internal.h"
#include "../../cli/src/code/crumbs.h"
#include "../../cli/src/code/diff_view.h"
#include "../../cli/src/code/git.h"
#include "../../cli/src/code/references.h"
#include "../../cli/src/command_line/callback_cfg.h"
#include "../../cli/src/command_line/cli_internal.h"
#include "../../cli/src/comms/comms.h"
#include "faces.h"
#include "pages.h"

#include "../../../includes/window/controls.h"
#include "../../../includes/window/top_menu.h"
#include "../../cli/src/command_line/command_line.h"
#include "../../cli/src/command_line/pool.h"
#include "../../cli/src/comms/comms.h"
#include "../../cli/src/comms/link.h"
#include "../../cli/src/comms/macro.h"
#include "../../cli/src/comms/sessions.h"
#include "../../cli/src/databases/db_grid.h"
#include "../../cli/src/databases/db_pane.h"
#include "../../cli/src/debug/breakpoints.h"
#include "../../cli/src/debug/debug_pane.h"
#include "../../cli/src/editor/document.h"
#include "../../cli/src/editor/files.h"
#include "../../cli/src/editor/history.h"
#include "../../cli/src/editor/marks.h"
#include "../../cli/src/editor/view_edits.h"
#include "../../cli/src/editor/view_tidy.h"
#include "../../cli/src/machine/install.h"
#include "../../cli/src/machine/overseer.h"
#include "../../cli/src/machine/reach.h"
#include "../../cli/src/machine/report.h"
#include "../../cli/src/machine/settings.h"
#include "../../cli/src/machine/settings_sync.h"
#include "../../cli/src/machine/state.h"
#include "../../cli/src/machine/trust.h"
#include "../../cli/src/plugins/plugins.h"
#include "../../cli/src/plugins/templates.h"
#include "../../cli/src/preview/preview.h"
#include "../../cli/src/remote/remote_views.h"
#include "../../cli/src/runs/job_runs.h"
#include "../../cli/src/runs/qry.h"
#include "../../cli/src/scripts/scripts.h"
#include "../../cli/src/tests/testing.h"
#include "../../cli/src/text/json_tree.h"
#include "../../cli/src/text/text.h"
#include "../../cli/src/toolchains/format.h"
#include "change_peek.h"
#include "changes.h"
#include "comms.h"
#include "crumbs.h"
#include "dbgrid.h"
#include "diffview.h"
#include "explorer.h"
#include "git.h"
#include "gutter.h"
#include "preview.h"
#include "printform.h"
#include "quick.h"
#include "run.h"
#include "runs.h"

// orior's repository, which a press on the name opens. Then the keys in orior's folder for the settings, the
// session's wordmark and the side_menu's group. Then the seconds two starts of one session's boot times can read
// apart. Last, the max bytes of a log in
#define GUI_WINDOW_REPOSITORY "https://github.com/dstroy0/orior"
#define GUI_WINDOW_REDUCE_KEY "reduce-motion"
#define GUI_WINDOW_LATTICE_KEY "freeze-lattice"
#define GUI_WINDOW_AUTHORS_KEY "git-authors"
#define GUI_WINDOW_ZOOM_KEY "zoom"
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
#define GUI_WINDOW_WHITESPACE_KEY "whitespace"
#define GUI_WINDOW_MARGIN_KEY "margin"
#define GUI_WINDOW_PANES_AUTO_KEY "panes.auto"
// the File menu's auto save as a setting
#define GUI_WINDOW_AUTOSAVE_KEY "autosave"
// the File menu's rest before auto save writes, in seconds, as a setting
#define GUI_WINDOW_AUTOSAVE_AFTER_KEY "auto-save-after"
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

// The window, which the menus' answers and the walk's threads reach. Then whether the walk colored a line since the
// window last took the frame, set on the walk's threads. Last, what wakes the view's thread
static GuiWindow *s_window;

// The frames the window reads for one call: the editor's, then each terminal pane's, each in a cell of the call or
// NULL. Then how deep the window's calls run now. The cells go back as the outermost call returns
typedef struct
{
    void *cell[3];
    unsigned int depth;
} WindowFrames;
static WindowFrames s_frames;
static void window_frames_taken(void);
static void window_frames_given(void);
static embed_atomic_u32 s_colored;
static void (*s_woken)(void);
// the view located over the editor in its place, none while its table is NULL
static GuiWork s_work;
// whether Column Selection Mode is on, as its switch and the settings set it
static int s_column_mode;

static int window_begin_called(const GuiWindowWokenCfg *args)
{
    VerbaLinea *err_msg = args->err_msg;
    memor.set(&(MemoriaCfg){.dst = args->window, .val = 0, .bytes = sizeof(*args->window)});
    // the block reserved for the largest monitor before any part positions a raster: every raster the window draws is a
    // part of it
    if (!EMBED_CALL(gui_block_size.init, GuiBlockSizeCfg, .pages = &g_gui_pages, .width = args->display_width,
                    .height = args->display_height))
    {
        mmgr_line_put(err_msg, "cannot reserve the memory block of the window");
        return 0;
    }
    // the themes' cell lasts until the window ends; with none the window refuses the theme commands
    (void)EMBED_CALL(gui_themes_owner.init, GuiThemesOwnerCfg, .themes = &args->window->themes,
                     .owner = g_cli_view_owner);
    // the reader's plugins folder kept open as one of the program's own files until the window ends
    cli_plugins_watch_start();
    EMBED_CALL(gui_palette_scheme.own_init, GuiPaletteCfg, .own = &args->window->palette_own,
               .scheme = GUI_SCHEME_DARK);
    args->window->palette = &args->window->palette_own.colors;
    EMBED_CALL(gui_preferences_size.init, GuiPreferencesSizeCfg, .preferences = &args->window->preferences);
    args->window->preference_values.zoom_step = GUI_PREFERENCE_ZOOM_DEFAULT_STEP;
    args->window->raster = &args->window->framebuffer.raster[0];
    EMBED_CALL(gui_editor_table.init, GuiEditorCfg, .editor = &args->window->editor);
    EMBED_CALL(gui_menubar.init, GuiMenubarCfg, .menubar = &args->window->menubar);
    EMBED_CALL(gui_side_menu_table.init, GuiSideMenuInitCfg, .side_menu = &args->window->side_menu);
    args->window->top_menu_tool_pointed = GUI_TOP_MENU_TOOL_NONE;
    EMBED_CALL(gui_sides.init, GuiSidesCfg, .sides = &args->window->sides);
    EMBED_CALL(gui_docks.init, GuiDocksCfg, .docks = &args->window->docks);
    EMBED_CALL(gui_icons.init, GuiIconsCfg, .icons = &args->window->icons);
    for (unsigned int at = 0u; at < GUI_PANE_TOOLS; at += 1u)
    {
        EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &args->window->panes[at]);
    }
    EMBED_CALL(gui_autohide_still_table.init, GuiAutohideStillCfg, .claim = &args->window->claim,
               .now_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_wordmark_still_table.init, GuiWordmarkStillCfg, .wordmark = &args->window->wordmark);
    EMBED_CALL(gui_busy_still_table.init, GuiBusyStillCfg, .busy = &args->window->busy);
    EMBED_CALL(gui_pointer.init, GuiPointerCfg, .pointer = &args->window->pointer);
    EMBED_CALL(gui_pointer.init, GuiPointerCfg, .pointer = &args->window->preferences_pointer);
    EMBED_CALL(gui_pointer.init, GuiPointerCfg, .pointer = &args->window->dialog_pointer);
    for (unsigned int hand = 0u; hand < GUI_WINDOW_HANDS; hand += 1u)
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
    for (unsigned int hand = 0u; hand <= GUI_WINDOW_HANDS; hand += 1u)
    {
        args->window->glide[hand].active = 0;
    }
    EMBED_CALL(gui_hover.init, GuiHoverCfg, .hover = &args->window->hover);
    EMBED_CALL(gui_signature.init, GuiSignatureCfg, .signature = &args->window->signature);
    EMBED_CALL(gui_tip.init, GuiTipCfg, .tip = &args->window->tip);
    EMBED_CALL(gui_suggest.init, GuiSuggestCfg, .suggest = &args->window->suggest);
    EMBED_CALL(gui_rename.init, GuiRenameCfg, .rename = &args->window->rename);
    EMBED_CALL(gui_rename.init, GuiRenameCfg, .rename = &args->window->remote);
    EMBED_CALL(gui_rename.init, GuiRenameCfg, .rename = &args->window->words);
    if (!EMBED_CALL(gui_background.init, GuiBackgroundCfg, .background_fill = &args->window->background_fill,
                    .now_ms = cli_clock_milliseconds()) ||
        !EMBED_CALL(gui_background.init, GuiBackgroundCfg, .background_fill = &args->window->preferences_ground,
                    .now_ms = cli_clock_milliseconds()) ||
        !EMBED_CALL(gui_background.init, GuiBackgroundCfg, .background_fill = &args->window->dialog_ground,
                    .now_ms = cli_clock_milliseconds()))
    {
        mmgr_line_put(err_msg, "the lattice has no slot left for the ground");
        return 0;
    }
    // Preferences' lattice and the dialog's are still until their windows show
    EMBED_CALL(gui_background.pause, GuiBackgroundCfg, .background_fill = &args->window->preferences_ground,
               .paused = 1, .now_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_background.pause, GuiBackgroundCfg, .background_fill = &args->window->dialog_ground, .paused = 1,
               .now_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_dialog.init, GuiDialogCfg, .dialog = &args->window->dialog);
    if (!EMBED_CALL(gui_glyphs.init, GuiGlyphsCfg, .glyphs = &args->window->glyphs, .faces = &g_gui_faces,
                    .err_msg = err_msg))
    {
        return 0;
    }
    args->window->pressed = GUI_HIT_CLIENT;
    // no thumb's drag waits for a frame, and the first frame the view passes on sets where the scroll is
    args->window->scroll_drag_top = ~0ULL;
    args->window->scroll_top_sent = ~0ULL;
    args->window->display_width = args->display_width;
    args->window->display_height = args->display_height;
    return 1;
}

int gui_window_begin(const GuiWindowWokenCfg *args)
{
    window_frames_taken();
    const int answer = window_begin_called(args);
    window_frames_given();
    return answer;
}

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
} GuiWindowCtx;

EMBED_INLINE unsigned int window_pointer_shape(const GuiWindowCtx *args);
EMBED_INLINE void window_setting_apply(const GuiWindowCtx *args);
EMBED_INLINE void window_autosave_step(const GuiWindowCtx *args);
EMBED_INLINE void window_autosave_after_apply(const GuiWindowCtx *args);
EMBED_INLINE void window_trust_answered(const GuiWindowCtx *args);
EMBED_INLINE void window_rights_ask(const GuiWindowCtx *args);
EMBED_INLINE void window_rights_answered(const GuiWindowCtx *args);

void gui_window_end(const GuiWindowCfg *args)
{
    window_frames_given();
    GuiWindow *const window = args->window;
    cli_view_session_save(&(CliViewAtCfg){.root = cli_command_line_root()});
    cli_terminal_tabs_end();
    cli_servers_problems_end();
    cli_servers_panels_end();
    cli_folder_watch_stop();
    cli_plugins_languages_end();
    cli_files_explorer_end();
    cli_comms_pane_end();
    cli_door_macro_close();
    cli_sessions_close();
    cli_comms_end();
    cli_notices_end();
    EMBED_CALL(gui_explorer_theme.set, GuiExplorerThemeCfg, .theme_read = NULL);
    EMBED_CALL(gui_themes_owner.free, GuiThemesOwnerCfg, .themes = &window->themes);
    EMBED_CALL(cli_document_colored.colors_to, CliDocumentColoredCfg, .colored = NULL, .threaded = 0);
    // the window reads nothing of the views from here on: the map goes back, and the frames stay the views'
    cli_view_map_release(&(CliViewMapCfg){.key = NULL});
    window->editor.frame = NULL;
    window->minimap.lines = 0;
    window->terminal.frame[0] = NULL;
    window->terminal.frame[1] = NULL;
    window->hover.panel = NULL;
    window->suggest.panel = NULL;
    window->signature.panel = NULL;
    s_window = NULL;
    EMBED_CALL(gui_glyphs.free, GuiGlyphsCfg, .glyphs = &args->window->glyphs);
    for (unsigned int at = 0u; at < GUI_ICON_CACHE_ENTRIES; at += 1u)
    {
        if (args->window->icons.entry[at].used)
        {
            args->window->icons.entry[at].mask_bits.cover = NULL;
            args->window->icons.entry[at].used = 0;
        }
    }
    args->window->icons.count = 0u;
    args->window->wordmark.flight_first = NULL;
    args->window->wordmark.flight_span = NULL;
    args->window->wordmark.flight_cover = NULL;
    args->window->wordmark.row_sum = NULL;
    args->window->wordmark.text_color = NULL;
    args->window->wordmark.row = NULL;
    args->window->wordmark.name.cover = NULL;
    (&args->window->wordmark.under)->pixels = NULL;
    (&args->window->wordmark.under)->width = 0u;
    (&args->window->wordmark.under)->height = 0u;
    args->window->wordmark.created_em = 0u;
    args->window->wordmark.positioned_width = 0u;
    args->window->busy.cell = NULL;
    args->window->busy.cell_bytes = 0ULL;
    args->window->busy.under_saved = 0;
    args->window->busy.displayed = 0;
    EMBED_CALL(gui_buttons.init, GuiButtonsCfg, .buttons = &args->window->top_menu_buttons);
    EMBED_CALL(gui_buttons.init, GuiButtonsCfg, .buttons = &args->window->controls_buttons);
    EMBED_CALL(gui_buttons.init, GuiButtonsCfg, .buttons = &args->window->tab_buttons);
    EMBED_CALL(gui_background.free, GuiBackgroundCfg, .background_fill = &args->window->background_fill,
               .now_ms = cli_clock_milliseconds());
    args->window->stages.stage = NULL;
    args->window->stages.count = 0u;
    args->window->stage = NULL;
    args->window->base_retained.pixels = NULL;
    args->window->base_retained_whole = 0;
    args->window->preferences_raster.pixels = NULL;
    args->window->preferences_raster.width = 0u;
    args->window->preferences_raster.height = 0u;
    EMBED_CALL(gui_background.free, GuiBackgroundCfg, .background_fill = &args->window->preferences_ground,
               .now_ms = cli_clock_milliseconds());
    args->window->preferences_ground_raster.pixels = NULL;
    args->window->preferences_ground_raster.width = 0u;
    args->window->preferences_ground_raster.height = 0u;
    args->window->dialog_raster.pixels = NULL;
    args->window->dialog_raster.width = 0u;
    args->window->dialog_raster.height = 0u;
    EMBED_CALL(gui_background.free, GuiBackgroundCfg, .background_fill = &args->window->dialog_ground,
               .now_ms = cli_clock_milliseconds());
    args->window->dialog_ground_raster.pixels = NULL;
    args->window->dialog_ground_raster.width = 0u;
    args->window->dialog_ground_raster.height = 0u;
    args->window->base.tile_red_blue = NULL;
    args->window->base.tile_green = NULL;
    args->window->base.tile_remainder = NULL;
    args->window->base.width = 0u;
    args->window->base.height = 0u;
    args->window->base.positioned = 0;
    EMBED_CALL(gui_framebuffer_rings.free, GuiFramebufferRingsCfg, .framebuffer = &args->window->framebuffer);
    EMBED_CALL(gui_block_size.free, GuiBlockSizeCfg);
}

// The tool whose pane the side shows, NULL where none. Then its table of pane, NULL where it has none. Last, the
// pane's own state, one state for each tool
EMBED_INLINE const GuiTool *window_tool(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools, which are fewer than the pane states
    return (args->window_read->side_menu.displayed >= 0) ? &g_gui_tools[args->window_read->side_menu.displayed] : NULL;
}

EMBED_INLINE const GuiPaneTable *window_pane_table(const GuiWindowCtx *args)
{
    const GuiTool *const tool = window_tool(args);
    return (tool != NULL) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = tool->name) : NULL;
}

EMBED_INLINE GuiPane *window_pane(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools
    return &args->window
                ->panes[(args->window->side_menu.displayed >= 0) ? (unsigned int)args->window->side_menu.displayed
                                                                 : 0u];
}

EMBED_INLINE const GuiPane *window_pane_read(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools
    return &args->window_read->panes[(args->window_read->side_menu.displayed >= 0)
                                         ? (unsigned int)args->window_read->side_menu.displayed
                                         : 0u];
}

// The footer tool whose pane is in the panel at the work's foot, NULL where none is. Then its foot table. Last, the
// pane's own state, one state for each tool
EMBED_INLINE const GuiPaneTable *window_foot_table(const GuiWindowCtx *args)
{
    const int at = args->window_read->side_menu.foot;
    // the tool is among the tools
    const GuiPaneTable *const table =
        (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_gui_tools[at].name) : NULL;
    return ((table != NULL) && table->foot) ? table : NULL;
}

EMBED_INLINE GuiPane *window_foot_pane(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window->panes[(args->window->side_menu.foot >= 0) ? (unsigned int)args->window->side_menu.foot : 0u];
}

EMBED_INLINE const GuiPane *window_foot_pane_read(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window_read
                ->panes[(args->window_read->side_menu.foot >= 0) ? (unsigned int)args->window_read->side_menu.foot
                                                                 : 0u];
}

// Whether the pane of `table_read` is in sight. It is where its tool's window is the side's and the side is open. It is
// also where its tool's pane is in the panel at the foot
EMBED_INLINE int window_table_displayed(const GuiWindowCtx *args)
{
    return ((window_pane_table(args) == args->table_read) && !args->window_read->side_menu.collapsed) ||
           (window_foot_table(args) == args->table_read);
}

// the rows the editor shows, and the columns
EMBED_INLINE unsigned int window_rows(const GuiWindowCtx *args)
{
    const int line_height = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE,
                                       .scale = args->window_read->frame.scale);
    const int rows = (line_height > 0) ? args->window_read->frame.editor.height / line_height : 0;
    // the count takes in rows only where there is capacity for them
    return (rows > 0) ? (unsigned int)rows : 0u;
}

EMBED_INLINE unsigned int window_columns(const GuiWindowCtx *args)
{
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = args->window->frame.scale);
    const float cell = EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg,
                                  .glyphs = &args->window->glyphs, .size = size);
    const int gutter =
        EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg, .editor_read = &args->window->editor,
                   .cell = cell, .scale = args->window->frame.scale);
    const float pixel_width = (float)(args->window->frame.editor.width - gutter);
    // the count takes in columns only where there is capacity for them
    return ((cell > 0.0f) && (pixel_width > 0.0f)) ? (unsigned int)(pixel_width / cell) : 0u;
}

// the lines the editor shows, with the fraction of the last
EMBED_INLINE float window_on_screen(const GuiWindowCtx *args)
{
    const int line_height = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE,
                                       .scale = args->window_read->frame.scale);
    return (line_height > 0) ? (float)args->window_read->frame.editor.height / (float)line_height : 0.0f;
}

// the key of the view displayed, copied into the window thread's own buffer, NULL for none
static char s_displayed_key[CLI_NAME_MAX_LEN];

EMBED_INLINE const char *window_displayed_key(const GuiWindowCtx *args)
{
    (void)args;
    const int displayed = cli_view_displayed();
    // the view displayed is among the views
    return ((displayed >= 0) &&
            cli_view_key(&(CliViewAtCfg){.at = (unsigned int)displayed, .key_out = s_displayed_key}))
               ? s_displayed_key
               : NULL;
}

// The frame of the view under `key` read into a cell of this call, the cell into `*cell_out`. Returns the frame, or
// NULL where the view keeps none or no cell is there to take
static const CliViewFrame *window_frame_read(const char *key, void **cell_out)
{
    *cell_out = NULL;
    const unsigned long long bytes = cli_view_frame_bytes(&(CliViewAtCfg){.key = key});
    void *const cell = (bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(bytes, g_cli_view_owner) : NULL;
    const CliViewFrame *const frame =
        (cell != NULL) ? cli_view_frame_read(&(CliViewAtCfg){.key = key, .frame_out = cell, .capacity = bytes}) : NULL;
    if (frame == NULL)
    {
        g_platform_guard->persistent_buf_release(cell, g_cli_view_owner);
        return NULL;
    }
    *cell_out = cell;
    return frame;
}

// The editor's frame read anew for the view on display, in place of the one the call read before
EMBED_INLINE void window_editor_frame_read(const GuiWindowCtx *args)
{
    g_platform_guard->persistent_buf_release(s_frames.cell[0], g_cli_view_owner);
    s_frames.cell[0] = NULL;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    args->window->editor.frame = (key != NULL) ? window_frame_read(key, &s_frames.cell[0]) : NULL;
}

// The frame of the terminal's pane `at` read anew where the pane has one, in place of the one the call read before
EMBED_INLINE void window_terminal_frame_read(const GuiWindowCtx *args)
{
    GuiTerminal *const terminal = &args->window->terminal;
    g_platform_guard->persistent_buf_release(s_frames.cell[1u + args->at], g_cli_view_owner);
    s_frames.cell[1u + args->at] = NULL;
    terminal->frame[args->at] = terminal->framed[args->at]
                                    ? window_frame_read(terminal->view[args->at].key, &s_frames.cell[1u + args->at])
                                    : NULL;
}

// A call of the window begins: the outermost call reads the editor's frame and the terminal panes' frames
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
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        g_platform_guard->persistent_buf_release(s_frames.cell[at], g_cli_view_owner);
        s_frames.cell[at] = NULL;
    }
    if (s_window != NULL)
    {
        s_window->editor.frame = NULL;
        s_window->terminal.frame[0] = NULL;
        s_window->terminal.frame[1] = NULL;
    }
}

// The terminal read again of its tabs: the panel and its panes. Then each pane's frame of its tab's text and the table
// of its runs' tokens, taken anew in place of those it gave back
EMBED_INLINE void window_terminal_take(const GuiWindowCtx *args)
{
    GuiTerminal *const terminal = &args->window->terminal;
    terminal->panel = cli_terminal_tabs_panel();
    for (unsigned int view = 0u; view < 2u; view += 1u)
    {
        const int displayed = cli_terminal_tabs_view(&(CliTerminalTabsCfg){.view = view, .out = &terminal->view[view]});
        const char *const key = displayed ? terminal->view[view].key : NULL;
        terminal->framed[view] = (key != NULL) && (cli_view_frame_build(&(CliViewAtCfg){.key = key}) != 0ULL);
        EMBED_CALL(window_terminal_frame_read, GuiWindowCtx, .window = args->window, .at = view);
    }
    args->window->pending = 1;
}

// The columns and rows of each of the terminal's screens on display go to its tabs, where they moved. A screen that
// comes back on display passes them again as it shows
EMBED_INLINE void window_terminal_resize(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    int sized = 0;
    for (unsigned int view = 0u; view < 2u; view += 1u)
    {
        unsigned int columns = 0u;
        unsigned int rows = 0u;
        const int displayed =
            EMBED_CALL(gui_terminal.size, GuiTerminalCfg, .terminal_read = &window->terminal, .frame = &window->frame,
                       .glyphs = &window->glyphs, .view = view, .columns = &columns, .rows = &rows);
        if (displayed && ((columns != window->terminal_columns[view]) || (rows != window->terminal_rows[view])))
        {
            cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = view, .columns = columns, .rows = rows});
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

// The displayed pane's data read anew on `event`, one of the pane's events, for the tree and the view displayed. A
// pane's table reads on the events that change its data and no other. With `on` 1 only the tokens changed and the text
// did not. Then the changes against the last commit stay as the last read left them
EMBED_INLINE void window_pane_read_event(const GuiWindowCtx *args)
{
    const GuiPaneTable *const tables[2] = {EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = args->window),
                                           EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window)};
    const int displayed = cli_view_displayed();
    // the view displayed is among the views: its key and path copied out of the views table
    char displayed_key[CLI_NAME_MAX_LEN];
    char displayed_path[CLI_PATH_MAX_LEN];
    const int named = (displayed >= 0) &&
                      cli_view_key(&(CliViewAtCfg){.at = (unsigned int)displayed, .key_out = displayed_key}) &&
                      cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path});
    const char *const key = named ? displayed_key : NULL;
    const char *const path = named ? displayed_path : NULL;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (tables[at] == NULL)
        {
            continue;
        }
        EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = tables[at], .event = args->event,
                   .root = cli_command_line_root(), .key = key, .path = path);
    }
    // the view displayed or saved: its changes against the last commit, which the gutter marks, and its crumbs at the
    // cursor
    if ((args->event == GUI_PANE_VIEW) || (args->event == GUI_PANE_SAVED))
    {
        CliPosition cursor = {0ULL, 0ULL};
        if (key != NULL)
        {
            (void)cli_view_cursor(&(CliViewCursorCfg){.key = key, .cursor = &cursor, .anchor = NULL});
        }
        if (!args->on && (key != NULL) && (path != NULL))
        {
            // A worker reads the file as the last commit has it from git, and stores it beside the text. The gutter's
            // marks and the change peek use it
            cli_git_head_later(&(CliGitRootPathKeyCfg){.root = cli_command_line_root(), .path = path, .key = key});
        }
        EMBED_CALL(cli_crumbs.read, CliCrumbsCfg, .key = key, .path = path, .line = cursor.line);
    }
}

// every view with changes not saved saved, as a pane's action asks before it runs the tree's code
static void window_save_all(void *context);
static void window_file_reread(void *context, const char *path);

EMBED_INLINE void window_scroll_damage(const GuiWindowCtx *args);

// a line's height and a cell's width of the editor's code, in pixels at the frame's scale, into `line_out` and
// `cell_out`
EMBED_INLINE void window_scroll_units(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    *args->line_out =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = window->frame.scale);
    *args->cell_out = EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg,
                                 .glyphs = (GuiGlyphs *)&window->glyphs, .size = size);
}

// The scroll put where the frame the view passed on is, where the view moved on its own. A key, find or the map moved
// its top line or its first cell column. The scroll stays there, on a whole line and a whole cell
EMBED_INLINE void window_scroll_adopt(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const CliViewFrame *const frame = window->editor.frame;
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

// One color of the displayed language's palette taken as a token of the window's palette. Its value reads as the
// color settings read, and the editor's text gives the alpha the value leaves out
static void window_token_each(const CliPluginColorCfg *args)
{
    GuiPaletteOwn *const own = (GuiPaletteOwn *)args->context;
    GuiColor color = 0u;
    if (EMBED_CALL(gui_palette_text.value_read, GuiPaletteTextCfg, .text_read = args->value,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = GUI_PREFERENCES_TEXT}),
                   .current = own->colors.editor_text, .color_pointer = &color))
    {
        EMBED_CALL(gui_palette_own_name.token_add, GuiPaletteOwnNameCfg, .own = own, .name = args->name,
                   .color = color);
    }
}

// The palette of the language plugin the view under `key` opens in, loaded as the window's tokens. The window reads it
// again only as the view displayed changes. A view of no language, or none, leaves the window with no tokens
EMBED_INLINE void window_tokens_load(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = (args->key != NULL) ? args->key : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = window->tokens_key, .other = key, .cap = sizeof(window->tokens_key)}))
    {
        return;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = window->tokens_key,
                      .src = key,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = sizeof(window->tokens_key)}) + 1ULL});
    EMBED_CALL(gui_palette_own.tokens_clear, GuiPaletteOwnCfg, .own = &window->palette_own);
    window->tokens_id[0] = '\0';
    char path[CLI_PATH_MAX_LEN];
    if ((key[0] == '\0') || !EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = key, .path_out = path) ||
        (path[0] == '\0'))
    {
        return;
    }
    const int known = EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = path,
                                 .id_out = window->tokens_id);
    if (known)
    {
        (void)EMBED_CALL(cli_plugins_id_each.palette_each, CliPluginsIdEachCfg, .id = window->tokens_id,
                         .each = window_token_each, .context = &window->palette_own);
    }
    else
    {
        window->tokens_id[0] = '\0';
    }
}

EMBED_INLINE void window_view_take(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    EMBED_CALL(window_tokens_load, GuiWindowCtx, .window = window, .key = key);
    const int displayed = cli_view_displayed();
    // the rest auto save waits out starts at an edit of the text; a view that only scrolled or colored retains its text
    if (args->edited && !args->on)
    {
        window->edited_ms = cli_clock_milliseconds();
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
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const CliViewInput sized = {.type = CLI_VIEW_SIZE, .rows = window->rows, .columns = window->columns};
        if (key != NULL)
        {
            (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = &sized,
                             .err_msg = &err_msg);
        }
    }
    if (key != NULL)
    {
        (void)cli_view_frame_build(&(CliViewAtCfg){.key = key});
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
                              .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_NAME_MAX_LEN - 1u}) + 1u});
        }
        window->editor.names_count = (key != NULL) ? EMBED_CALL(cli_document_names.count, CliDocumentNamesCfg,
                                                                .key = key, .serial = &window->editor.names_serial)
                                                   : 0u;
    }
    if (args->edited || recolored || !window->minimap.lines || (key == NULL))
    {
        // the map goes again into the cell the view keeps, and the cell goes back only where no text shows
        const int placed =
            (key != NULL) && window->map_known &&
            cli_view_map_place(&(CliViewMapCfg){.key = key, .first = window->map_first, .last = window->map_last});
        if (!placed)
        {
            cli_view_map_release(&(CliViewMapCfg){.key = NULL});
        }
        window->minimap.lines = placed;
    }
    window->colors_serial = colors;
    window->colors_key[0] = '\0';
    if (key != NULL)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = window->colors_key,
                          .src = key,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_NAME_MAX_LEN - 1u}) + 1u});
    }
    window->recolored = recolored;
    // the map's lines follow the view: a frame that moved the map's first row takes the lines it now is for
    EMBED_CALL(window_map_span, GuiWindowCtx, .window = window);
    EMBED_CALL(window_scroll_adopt, GuiWindowCtx, .window = window);
    // Every frame the view answers shows the caret through the input rest. Its blink begins after the rest, and the
    // caret stays on display while the keys go.
    window->caret_blink_start_ms = cli_clock_milliseconds() + GUI_CARET_INPUT_REST_MS;
    if (args->on)
    {
        EMBED_CALL(window_scroll_damage, GuiWindowCtx, .window = window);
    }
    else
    {
        window->pending = 1;
    }
}

// The smallest rectangle that holds the rectangles `caret` and `other`, where an empty one adds nothing
EMBED_INLINE GuiRect window_rect_join(const GuiWindowCtx *args)
{
    const GuiRect add = args->caret;
    const GuiRect had = args->other;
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
    return (GuiRect){left, top, right - left, foot - top};
}

// The rectangle `caret` joined to the frame's changes, where an empty one adds nothing. Their union is the smallest
// rectangle that holds both
EMBED_INLINE void window_damage_add(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    window->damage = EMBED_CALL(window_rect_join, GuiWindowCtx, .caret = args->caret, .other = window->damage);
}

// The part of the frame a scroll changes: the editor's text and gutter, its two scrollbars and the map's column
EMBED_INLINE void window_scroll_damage(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiFrame *const frame = &window->frame;
    const GuiRect area = {frame->editor.x, frame->editor.y, frame->editor.width + frame->editor_bar.width,
                          frame->editor.height + frame->editor_bar_across.height};
    EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = area);
    EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = frame->map);
}

// The scroll sent toward `down` and `across` pixels. Across stays inside the grid, from its first cell column to where
// the widest line's last columns fill the view. Down has no bound here: the view stops the rows at the text's ends.
// With `on` 0 the scroll is there at the next frame, with no ease
EMBED_INLINE void window_scroll_to(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const CliViewFrame *const frame = window->editor.frame;
    int line = 0;
    float cell = 0.0f;
    EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
    const unsigned long long widest = (frame != NULL) ? frame->widest : 0ULL;
    const double max_across = (widest > window->columns) ? ((double)(widest - window->columns) * (double)cell) : 0.0;
    window->scroll_down_to = args->down;
    const double below_max = (args->across > max_across) ? max_across : args->across;
    window->scroll_across_to = (args->across < 0.0) ? 0.0 : below_max;
    if (!args->on)
    {
        window->scroll_down = window->scroll_down_to;
        window->scroll_across = window->scroll_across_to;
    }
    if (!window->scroll_moving)
    {
        window->scroll_stepped_ms = cli_clock_milliseconds();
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
EMBED_INLINE int window_autoscroll_past(const GuiWindowCtx *args)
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
    GuiWindow *const window = args->window;
    if (!window->autoscroll)
    {
        return;
    }
    if (window->editor.frame == NULL)
    {
        window->autoscroll = 0;
        return;
    }
    const unsigned long long now_ms = cli_clock_milliseconds();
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
    GuiWindow *const window = args->window;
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
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (window->scroll_drag_top != ~0ULL)
    {
        const CliViewInput put = {.type = CLI_VIEW_SCROLL, .top = window->scroll_drag_top};
        (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = &put, .err_msg = &err_msg);
        window->scroll_drag_top = ~0ULL;
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 1);
        if (window->editor.frame == NULL)
        {
            return;
        }
    }
    const unsigned long long now_ms = cli_clock_milliseconds();
    const unsigned long long since_ms = now_ms - window->scroll_stepped_ms;
    window->scroll_stepped_ms = now_ms;
    const double span = (double)((since_ms < GUI_SCROLL_STEP_MAX_MS) ? since_ms : GUI_SCROLL_STEP_MAX_MS);
    // the scroll is where it goes at once while the eased scroll is off
    const double share = window->scroll_smooth ? (1.0 - arith_exp(-span / GUI_SCROLL_EASE_MS)) : 1.0;
    const double rows_before = arith_floor(window->scroll_down / (double)line);
    const int down_moves = EMBED_CALL(window_scroll_toward, GuiWindowCtx, .position = &window->scroll_down,
                                      .to = window->scroll_down_to, .share = share);
    const int across_moves = EMBED_CALL(window_scroll_toward, GuiWindowCtx, .position = &window->scroll_across,
                                        .to = window->scroll_across_to, .share = share);
    window->scroll_moving = down_moves || across_moves;
    // the rows crossed are few each frame, far inside what a long long represents
    const long long crossed = (long long)(arith_floor(window->scroll_down / (double)line) - rows_before);
    // the cell column is not negative, the scroll across kept at 0 and more
    const unsigned long long left = (unsigned long long)(window->scroll_across / (double)cell);
    if (crossed != 0LL)
    {
        const unsigned long long top_before = cli_view_top(&(CliViewAtCfg){.key = key});
        const CliViewInput rows = {.type = CLI_VIEW_WHEEL, .wheel_rows = crossed, .top = CLI_VIEW_WHEEL_UNBOUND};
        (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = &rows, .err_msg = &err_msg);
        if (left != window->scroll_left_sent)
        {
            const CliViewInput slid = {.type = CLI_VIEW_SLIDE, .column = left};
            (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = &slid,
                             .err_msg = &err_msg);
        }
        const unsigned long long top_after = cli_view_top(&(CliViewAtCfg){.key = key});
        window->scroll_top_sent = top_after;
        window->scroll_left_sent = left;
        if (top_after == top_before)
        {
            // the text ends this way: the scroll stops on the line it was at
            window->scroll_down = rows_before * (double)line;
            window->scroll_down_to = window->scroll_down;
            window->scroll_moving = across_moves;
        }
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 1);
    }
    else if (left != window->scroll_left_sent)
    {
        const CliViewInput slid = {.type = CLI_VIEW_SLIDE, .column = left};
        (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = &slid, .err_msg = &err_msg);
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
EMBED_INLINE void window_view_resize(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    EMBED_CALL(window_terminal_resize, GuiWindowCtx, .window = window);
    const unsigned int rows = EMBED_CALL(window_rows, GuiWindowCtx, .window_read = window);
    const unsigned int columns = window_columns(args);
    const unsigned int titles = cli_menu_titles();
    const unsigned int displayed = (window->menubar.folded_from < titles) ? window->menubar.folded_from : titles;
    const unsigned int folded = window->menubar.folded_from < titles;
    cli_menus_bar(&(CliMenusCfg){.displayed = displayed, .folded = (int)folded});
    if ((rows == window->rows) && (columns == window->columns))
    {
        return;
    }
    window->rows = rows;
    window->columns = columns;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const CliViewInput sized = {.type = CLI_VIEW_SIZE, .rows = rows, .columns = columns};
    if ((key != NULL) &&
        EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = &sized, .err_msg = &err_msg))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 1);
    }
}

// The lines of the map beside the view, taken of the view where they moved. The map's column is whole, away or on
// display, and the window takes the lines either way. A map that comes back draws at once
EMBED_INLINE void window_map_span(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
    const int placed = (key != NULL) && cli_view_map_place(&(CliViewMapCfg){.key = key, .first = first, .last = last});
    if (!placed)
    {
        cli_view_map_release(&(CliViewMapCfg){.key = NULL});
    }
    window->minimap.lines = placed;
    // the map's column alone draws again, as a change of the frame, and not a whole frame
    EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = window->frame.map);
}

static void window_autohide_layout_called(const GuiWindowAutohideCfg *args)
{
    args->window->pending = 1;
    // The claim's slides, the side pane's and the terminal panel's arrival run through the stages. Each stage's frame
    // takes its place with all of them at its moment
    if (EMBED_CALL(gui_autohide.moving, GuiAutohideCfg, .autohide_read = &args->window->claim,
                   .time_ms = args->time_ms) ||
        (EMBED_CALL(gui_sides.slide_end_ms, GuiSidesCfg, .sides_read = &args->window->sides,
                    .time_ms = args->time_ms) != 0ULL) ||
        (EMBED_CALL(gui_docks.arrive_end_ms, GuiDocksCfg, .docks_read = &args->window->docks,
                    .time_ms = args->time_ms) != 0ULL))
    {
        if ((args->window->stages.stage == NULL) || (args->window->stages.created_for != args->window->claim.sent) ||
            args->window->stages_stale)
        {
            if (args->window->stage != NULL)
            {
                EMBED_CALL(gui_stages_table.stage_autohide_alloc, GuiStagesCfg, .stage = args->window->stage,
                           .claim = &args->window->claim);
            }
            args->window->stage = NULL;
            args->window->stages_stale = 0;
            (void)EMBED_CALL(gui_stages_autohide.init, GuiStagesAutohideCfg, .stages = &args->window->stages,
                             .claim = &args->window->claim, .sides_read = &args->window->sides,
                             .side_menu_read = &args->window->side_menu, .docks_read = &args->window->docks,
                             .frame = &args->window->frame, .base = &args->window->base,
                             .palette = args->window->palette, .menubar = &args->window->menubar,
                             .glyphs = &args->window->glyphs, .time_ms = args->time_ms);
        }
        const GuiStage *const stage = EMBED_CALL(gui_stages_read.at, GuiStagesReadCfg,
                                                 .stages_read = &args->window->stages, .time_ms = args->time_ms);
        if (stage != NULL)
        {
            args->window->stage = stage;
            args->window->frame = stage->frame;
            EMBED_CALL(gui_menubar_frame.titles_alloc, GuiMenubarFrameCfg, .menubar = &args->window->menubar,
                       .glyphs = &args->window->glyphs, .title = stage->title, .count = stage->titles,
                       .folded_from = stage->folded_from, .frame = &args->window->frame);
            return;
        }
    }
    // At rest, or with no cell for the stages, the frame takes the place the numbers give now. The side's slide and the
    // panel's arrival do the same, and no stage stays
    args->window->stage = NULL;
    args->window->stages_stale = 0;
    args->window->stages.stage = NULL;
    args->window->stages.count = 0u;
    args->window->frame.side_displayed =
        EMBED_CALL(gui_sides.is, GuiSidesCfg, .sides_read = &args->window->sides,
                   .side_menu_read = &args->window->side_menu, .time_ms = args->time_ms);
    args->window->frame.side_away =
        EMBED_CALL(gui_sides.away, GuiSidesCfg, .sides_read = &args->window->sides, .time_ms = args->time_ms);
    args->window->frame.terminal_away =
        EMBED_CALL(gui_docks.away, GuiDocksCfg, .docks_read = &args->window->docks, .time_ms = args->time_ms);
    GuiAutohideNumbers numbers;
    EMBED_CALL(gui_autohide_state.numbers, GuiAutohideStateCfg, .claim = &args->window->claim, .time_ms = args->time_ms,
               .numbers = &numbers);
    EMBED_CALL(gui_frame.claim, GuiFrameCfg, .frame = &args->window->frame, .numbers = &numbers);
    EMBED_CALL(gui_menubar_bar.titles_layout, GuiMenubarBarCfg, .menubar = &args->window->menubar,
               .glyphs = &args->window->glyphs, .frame = &args->window->frame);
}

void gui_window_autohide_layout(const GuiWindowAutohideCfg *args)
{
    window_frames_taken();
    window_autohide_layout_called(args);
    window_frames_given();
}

EMBED_INLINE void window_autohide_layout(const GuiWindowCtx *args)
{
    GuiWindow *window = args->window;
    EMBED_CALL(gui_window_autohide.autohide_layout, GuiWindowAutohideCfg, .window = window,
               .time_ms = cli_clock_milliseconds());
}

// the claim made, as the editor takes the keys, or let go, as they leave it; never made while the switch is off
EMBED_INLINE void window_autohide(const GuiWindowCtx *args)
{
    int on = args->on && args->window->autohide_wanted;
    if (on == args->window->claim.autohidden)
    {
        return;
    }
    EMBED_CALL(gui_autohide_on.set, GuiAutohideOnCfg, .claim = &args->window->claim, .on = on,
               .now_ms = cli_clock_milliseconds());
    args->window->autohide_moving = 1;
    window_autohide_layout(args);
}

// whether the pointer at x, y is over the part the claim shows
EMBED_INLINE int window_over_parts(const GuiWindowCtx *args)
{
    int x = args->x;
    int y = args->y;
    const GuiFrame *const frame = &args->window_read->frame;
    const unsigned int displayed = args->window_read->claim.displayed;
    // the wordmark's eye shows with the bar and with the side_menu: the pointer on it works on either
    const int on_wordmark = EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                                       .rect = EMBED_CALL(gui_wordmark_frame.logo_square, GuiWordmarkFrameCfg,
                                                          .frame = frame, .now_ms = cli_clock_milliseconds()),
                                       .x = x, .y = y);
    if (displayed == GUI_AUTOHIDE_TOP)
    {
        return on_wordmark ||
               EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                          .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                             .one = frame->top_menu_band, .other = frame->top_menu),
                          .x = x, .y = y) ||
               EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = frame->controls_pane, .x = x, .y = y);
    }
    if (displayed == GUI_AUTOHIDE_TABS)
    {
        // the tabs row is a claim of its own: the pointer on the row retains it
        return EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = frame->tabs, .x = x, .y = y);
    }
    if (displayed == GUI_AUTOHIDE_BOTTOM)
    {
        return EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                          .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = frame->status_band,
                                             .other = frame->status),
                          .x = x, .y = y);
    }
    if (displayed == GUI_AUTOHIDE_LEFT)
    {
        // the side_menu, and the side pane while it is: the pointer works in the pane as it works on the side_menu
        return on_wordmark ||
               EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                          .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                             .one = frame->side_menu_band, .other = frame->side_menu),
                          .x = x, .y = y) ||
               (frame->side_displayed &&
                EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = frame->side, .x = x, .y = y));
    }
    if (displayed == GUI_AUTOHIDE_RIGHT)
    {
        return EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = frame->map, .x = x, .y = y);
    }
    if (displayed == GUI_AUTOHIDE_CONTROLS)
    {
        return EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = frame->controls_pane, .x = x, .y = y);
    }
    return 0;
}

// Whether the side is in the work now. It is where the side_menu's tool on display has the side pane as its window, and
// the pane is open. It is also where its width is the width it slides away at
EMBED_INLINE int window_side_show(const GuiWindowCtx *args)
{
    return EMBED_CALL(gui_sides.is, GuiSidesCfg, .sides_read = &args->window_read->sides,
                      .side_menu_read = &args->window_read->side_menu, .time_ms = cli_clock_milliseconds());
}

// The terminal read again of its tabs, and the work's inside laid out again with its panel at its foot. The panel is
// open for the terminal, or for a footer tool's pane at the terminal panel's height. A panel that opens comes in from
// the foot unless the window is `starting`. The editor's and the screens' sizes go on where they moved
EMBED_INLINE void window_terminal(const GuiWindowCtx *args)
{
    EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = args->window);
    const CliTerminalPanel *const panel = &args->window->terminal.panel;
    const int foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window) != NULL;
    // a panel's height in the page's pixels is far inside what an int represents
    const int height = (panel->open || foot) ? (int)panel->height : 0;
    args->window->side_menu.terminal_open = panel->open;
    for (unsigned int at = 0u; at < g_gui_tools_count; at += 1u)
    {
        args->window->side_menu.terminal_at =
            cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = "terminal", .cap = 16ULL})
                ? at
                : args->window->side_menu.terminal_at;
    }
    if (height != args->window->frame.terminal_height)
    {
        const unsigned long long now_ms = cli_clock_milliseconds();
        if ((args->window->frame.terminal_height == 0) && !args->starting)
        {
            EMBED_CALL(gui_docks.show, GuiDocksCfg, .docks = &args->window->docks, .still = args->window->motion_still,
                       .time_ms = now_ms);
        }
        EMBED_CALL(gui_frame_displayed.terminal, GuiFrameDisplayedCfg, .frame = &args->window->frame, .height = height,
                   .away =
                       EMBED_CALL(gui_docks.away, GuiDocksCfg, .docks_read = &args->window->docks, .time_ms = now_ms));
        // a movement under way, or the arrival begun, runs on with the panel as it now is
        if ((args->window->stage != NULL) ||
            (EMBED_CALL(gui_docks.arrive_end_ms, GuiDocksCfg, .docks_read = &args->window->docks, .time_ms = now_ms) !=
             0ULL))
        {
            args->window->stages_stale = 1;
            window_autohide_layout(args);
        }
    }
    args->window->pending = 1;
    window_view_resize(args);
}

// the work's inside positioned again as the side_menu's tool displayed has a side or not, the editor's size passed on
// where it moved
EMBED_INLINE void window_side(const GuiWindowCtx *args)
{
    const int side = EMBED_CALL(window_side_show, GuiWindowCtx, .window_read = args->window);
    EMBED_CALL(gui_frame_displayed.side, GuiFrameDisplayedCfg, .frame = &args->window->frame, .displayed = side,
               .away = EMBED_CALL(gui_sides.away, GuiSidesCfg, .sides_read = &args->window->sides,
                                  .time_ms = cli_clock_milliseconds()));
    args->window->pending = 1;
    // a movement under way runs on with the side as it now is
    if (args->window->stage != NULL)
    {
        args->window->stages_stale = 1;
        window_autohide_layout(args);
    }
    window_view_resize(args);
}

// The side laid out again as the pane's waits show it or close it, or as a preview changes its tool. The displayed
// pane's data reads as it shows
EMBED_INLINE void window_sides_positioned(const GuiWindowCtx *args)
{
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = args->window, .event = GUI_PANE_DISPLAYED);
    EMBED_CALL(window_side, GuiWindowCtx, .window = args->window);
}

// The open menus closed, as menu.js closes them on a press or the wheel away from them. They also close as the window
// resizes or its keys go to another window
EMBED_INLINE void window_menus_close(const GuiWindowCtx *args)
{
    if (cli_menus_levels() != 0u)
    {
        cli_menus_close(&(CliMenusCfg){.level = 0u});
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
                                        .step = args->window->preference_values.zoom_step)) /
        GUI_SCALE_ONE;
    // Every take the size needs comes first, with nothing of the window changed. The rasters come at the first size
    // with capacity for the largest monitor. The base's tile tables come where it has none yet. No take comes from the
    // shared cells at any size after the first. A window past the rasters' capacity, or a take refused, keeps the size
    // it has, whole
    if ((args->window->framebuffer.pages == NULL) &&
        !EMBED_CALL(gui_block_framebuffer.init, GuiBlockFramebufferCfg, .framebuffer = &args->window->framebuffer,
                    .width = width, .height = height))
    {
        return 0;
    }
    if (!EMBED_CALL(gui_framebuffer.fits, GuiFramebufferCfg, .framebuffer_read = &args->window->framebuffer,
                    .width = width, .height = height))
    {
        return 0;
    }
    if ((args->window->base.tile_red_blue == NULL) &&
        !EMBED_CALL(gui_base_width.init, GuiBaseWidthCfg, .base = &args->window->base,
                    .width = EMBED_CALL(gui_raster_width.pitch, GuiRasterWidthCfg, .width = width), .height = height))
    {
        return 0;
    }
    // then the size taken in one step: the rasters, the base's map and the ground at the size, and the frame positioned
    // for it
    (void)EMBED_CALL(gui_block_framebuffer.fit, GuiBlockFramebufferCfg, .framebuffer = &args->window->framebuffer,
                     .width = width, .height = height);
    args->window->displayed = NULL;
    EMBED_CALL(gui_base_width.resize, GuiBaseWidthCfg, .base = &args->window->base,
               .width = EMBED_CALL(gui_raster_width.pitch, GuiRasterWidthCfg, .width = width), .height = height);
    const int positioned =
        EMBED_CALL(gui_background_raster.layout, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                   .background_fill = &args->window->background_fill,
                   .raster = &args->window->framebuffer.raster[GUI_FRAMEBUFFER_BACKGROUND], .width = width,
                   .height = height, .scale = scale, .palette = args->window->palette);
    EMBED_CALL(gui_frame_scale.layout, GuiFrameScaleCfg, .frame = &args->window->frame, .width = width,
               .height = height, .scale = scale);
    EMBED_CALL(gui_frame_displayed.side, GuiFrameDisplayedCfg, .frame = &args->window->frame,
               .displayed = EMBED_CALL(window_side_show, GuiWindowCtx, .window_read = args->window),
               .away = EMBED_CALL(gui_sides.away, GuiSidesCfg, .sides_read = &args->window->sides,
                                  .time_ms = cli_clock_milliseconds()));
    args->window->stages_stale = 1;
    EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = args->window);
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
    const float stroke = GUI_LOGO_STROKE * (float)size / GUI_LOGO_SIDE;
    const GuiMask *const logo = EMBED_CALL(gui_icons.icon, GuiIconsCfg, .icons = &args->window->icons, .name = "eye",
                                           .size = size, .stroke = (stroke < 1.0f) ? 1.0f : stroke);
    if ((logo == NULL) || (logo->cover == NULL) ||
        !EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = args->icon, .width = size, .height = size,
                    .part = GUI_BLOCK_ICONS, .segment = args->segment))
    {
        return 0;
    }
    EMBED_CALL(gui_raster_xy_color.stencil, GuiRasterXYColorCfg, .raster = args->icon, .mask_bits = logo,
               .color = args->window->palette->text);
    return 1;
}

// Less motion as the system's wish and the saved setting now ask. The claim's slides go to where they end, and the
// name goes home with no flight. The lattice stays still, and the window owes a frame
EMBED_INLINE void window_motion_layout(const GuiWindowCtx *args)
{
    args->window->motion_still = args->window->motion_system || args->window->motion_saved;
    EMBED_CALL(gui_autohide_still_table.still, GuiAutohideStillCfg, .claim = &args->window->claim,
               .still = args->window->motion_still, .now_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_wordmark_still_table.still, GuiWordmarkStillCfg, .wordmark = &args->window->wordmark,
               .still = args->window->motion_still);
    EMBED_CALL(gui_busy_still_table.still, GuiBusyStillCfg, .busy = &args->window->busy,
               .still = args->window->motion_still);
    EMBED_CALL(gui_background.pause, GuiBackgroundCfg, .background_fill = &args->window->background_fill,
               .paused = args->window->motion_still || args->window->off_screen || args->window->lattice_frozen,
               .now_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_background.pause, GuiBackgroundCfg, .background_fill = &args->window->preferences_ground,
               .paused = !args->window->preferences.displayed || args->window->lattice_frozen,
               .now_ms = cli_clock_milliseconds());
    args->window->pending = 1;
    if (args->window->stage != NULL)
    {
        window_autohide_layout(args);
    }
}

void gui_window_motion_wish(const GuiWindowReducedCfg *args)
{
    args->window->motion_system = args->reduced;
    EMBED_CALL(window_motion_layout, GuiWindowCtx, .window = args->window);
}

static void window_show_called(const GuiWindowDisplayedCfg *args)
{
    args->window->off_screen = !args->displayed;
    EMBED_CALL(gui_background.pause, GuiBackgroundCfg, .background_fill = &args->window->background_fill,
               .paused = !args->displayed || args->window->motion_still || args->window->lattice_frozen,
               .now_ms = cli_clock_milliseconds());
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
EMBED_INLINE unsigned int window_caret_color(const GuiWindowCtx *args)
{
    const unsigned long long now_ms = cli_clock_milliseconds();
    const unsigned long long begun_ms = args->window_read->caret_blink_start_ms;
    if (!args->window_read->editing)
    {
        return 0u;
    }
    if ((args->window_read->editor.frame == NULL) || args->window_read->motion_still || args->window_read->blurred ||
        (now_ms < begun_ms))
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
    const unsigned long long now_ms = cli_clock_milliseconds();
    const unsigned long long begun_ms = args->window_read->caret_blink_start_ms;
    const unsigned long long half_ms = GUI_CARET_BLINK_PERIOD_MS / 2ULL;
    if (!args->window_read->editing || (args->window_read->editor.frame == NULL) || args->window_read->motion_still ||
        args->window_read->blurred)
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
    const unsigned long long now_ms = cli_clock_milliseconds();
    EMBED_CALL(window_autosave_step, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_trust_answered, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_rights_answered, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_rights_ask, GuiWindowCtx, .window = args->window);
    (void)EMBED_CALL(gui_autohide_state.step, GuiAutohideStateCfg, .claim = &args->window->claim,
                     .menu_open = cli_menus_levels() > 0u, .time_ms = cli_clock_milliseconds());
    const int moving =
        EMBED_CALL(gui_autohide.moving, GuiAutohideCfg, .autohide_read = &args->window->claim, .time_ms = now_ms) ||
        (EMBED_CALL(gui_sides.slide_end_ms, GuiSidesCfg, .sides_read = &args->window->sides, .time_ms = now_ms) !=
         0ULL) ||
        (EMBED_CALL(gui_docks.arrive_end_ms, GuiDocksCfg, .docks_read = &args->window->docks, .time_ms = now_ms) !=
         0ULL);
    // The frame takes its place for the claim's numbers, the side's slide and the panel's arrival. It does so while any
    // of them moves, and as they come to rest. A tick with all at rest owes nothing for them
    if (moving || args->window->autohide_moving)
    {
        EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = args->window);
    }
    if (args->window->autohide_moving && !moving)
    {
        // the slides at rest, the editor's size and the map's span passed on where they moved
        EMBED_CALL(window_view_resize, GuiWindowCtx, .window = args->window);
        EMBED_CALL(window_map_span, GuiWindowCtx, .window = args->window);
    }
    args->window->autohide_moving = moving;
    // the side pane's waits reached: the pane collapsed or displayed again, or a tool's pane displayed as a preview
    if (EMBED_CALL(gui_sides.tick, GuiSidesCfg, .sides = &args->window->sides, .side_menu = &args->window->side_menu,
                   .still = args->window->motion_still, .menu_open = cli_menus_levels() > 0u, .time_ms = now_ms))
    {
        EMBED_CALL(window_sides_positioned, GuiWindowCtx, .window = args->window);
    }
    args->window->pending =
        EMBED_CALL(gui_wordmark_frame.tick, GuiWordmarkFrameCfg, .wordmark = &args->window->wordmark,
                   .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = args->window->palette,
                   .frame = &args->window->frame, .now_ms = cli_clock_milliseconds()) ||
        args->window->pending;
    // the ground where its loop shows a change, and Preferences' own while its window shows
    args->window->pending =
        EMBED_CALL(gui_background_raster.tick, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                   .background_fill = &args->window->background_fill, .palette = args->window->palette) ||
        args->window->pending;
    // the beads draw every frame while a press or a release runs, and once more as they come to rest
    const int beads_moving =
        (EMBED_CALL(gui_buttons.end_ms, GuiButtonsCfg, .buttons_read = &args->window->side_menu.buttons,
                    .time_ms = now_ms) != 0ULL) ||
        (EMBED_CALL(gui_buttons.end_ms, GuiButtonsCfg, .buttons_read = &args->window->top_menu_buttons,
                    .time_ms = now_ms) != 0ULL) ||
        (EMBED_CALL(gui_buttons.end_ms, GuiButtonsCfg, .buttons_read = &args->window->controls_buttons,
                    .time_ms = now_ms) != 0ULL) ||
        (EMBED_CALL(gui_buttons.end_ms, GuiButtonsCfg, .buttons_read = &args->window->tab_buttons, .time_ms = now_ms) !=
         0ULL);
    args->window->pending = beads_moving || args->window->buttons_moving || args->window->pending;
    args->window->buttons_moving = beads_moving;
    if (args->window->preferences.displayed)
    {
        // the tabs' beads draw every frame while a press or a release runs, and once more as they come to rest
        const int tab_beads_moving =
            EMBED_CALL(gui_buttons.end_ms, GuiButtonsCfg, .buttons_read = &args->window->preferences.buttons,
                       .time_ms = now_ms) != 0ULL;
        args->window->preferences_pending =
            EMBED_CALL(gui_background_raster.tick, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                       .background_fill = &args->window->preferences_ground, .palette = args->window->palette) ||
            tab_beads_moving || args->window->preferences.buttons_moving || args->window->preferences_pending;
        args->window->preferences.buttons_moving = tab_beads_moving;
    }
    if (args->window->dialog.displayed)
    {
        args->window->dialog_pending =
            EMBED_CALL(gui_background_raster.tick, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                       .background_fill = &args->window->dialog_ground, .palette = args->window->palette) ||
            args->window->dialog_pending;
    }
    // the busy circle as it comes or goes owes a frame whole, and so does the tip as its rest ends
    args->window->pending = EMBED_CALL(gui_busy_running.tick, GuiBusyRunningCfg, .busy = &args->window->busy,
                                       .now_ms = cli_clock_milliseconds()) ||
                            args->window->pending;
    args->window->pending =
        EMBED_CALL(gui_tip_time.tick, GuiTipTimeCfg, .tip = &args->window->tip, .time_ms = now_ms) ||
        args->window->pending;
    // The caret where its ink changed, and the circle where its stage changed. Where nothing else owes a frame, each
    // pays it alone as it draws again, and a frame owed after this tick still pays whole. No caret shows while the
    // view does not draw. A caret under the circle owes the frame whole, as neither knows where the other lies
    const int caret_changed =
        !args->window->wordmark.exists &&
        (EMBED_CALL(window_caret_color, GuiWindowCtx, .window_read = args->window) != args->window->caret_color);
    const int busy_stepped = args->window->busy.under_saved && !args->window->off_screen &&
                             (EMBED_CALL(gui_busy.stage_at, GuiBusyCfg, .busy_read = &args->window->busy,
                                         .now_ms = cli_clock_milliseconds()) != args->window->busy.stage_drawn);
    const int crossed =
        args->window->busy.under_saved && args->window->editor.caret_saved &&
        !EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg,
                    .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                       .one = args->window->busy.under_rect, .other = args->window->editor.caret_rect));
    const int alone = !args->window->pending && !moving && !crossed;
    args->window->caret_alone = caret_changed && alone;
    args->window->busy_alone = busy_stepped && alone;
    args->window->pending = args->window->pending || ((caret_changed || busy_stepped) && !alone);
}

void gui_window_tick(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_tick_called(args);
    window_frames_given();
}

// whether a panel or a menu lies over `caret`, which stops the caret from a draw over them
EMBED_INLINE int window_caret_cover(const GuiWindowCtx *args)
{
    if ((args->window_read->hover.panel != NULL) &&
        !EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg,
                    .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                       .one = args->window_read->hover.rect, .other = args->caret)))
    {
        return 1;
    }
    if ((args->window_read->suggest.panel != NULL) &&
        !EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg,
                    .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                       .one = args->window_read->suggest.rect, .other = args->caret)))
    {
        return 1;
    }
    if ((args->window_read->signature.panel != NULL) &&
        !EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg,
                    .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                       .one = args->window_read->signature.rect, .other = args->caret)))
    {
        return 1;
    }
    const unsigned int levels = cli_menus_levels();
    for (unsigned int level = 0u; (level < levels) && (level < GUI_MENU_LEVELS); level += 1u)
    {
        if (!EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg,
                        .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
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
        EMBED_CALL(gui_framebuffer_rings.flip, GuiFramebufferRingsCfg, .framebuffer = &args->window->framebuffer);
}

void gui_window_flip(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_flip_called(args);
    window_frames_given();
}

static GuiRect window_caret_draw_called(const GuiWindowCfg *args)
{
    GuiWindow *const window = args->window;
    window->caret_alone = 0;
    window->caret_color = EMBED_CALL(window_caret_color, GuiWindowCtx, .window_read = window);
    window->editor.caret_color = window->caret_color;
    return EMBED_CALL(gui_editor_raster.caret_redrawn, GuiEditorRasterCfg, .editor = &window->editor,
                      .raster = (window->displayed != NULL) ? window->displayed : window->raster,
                      .palette = window->palette);
}

GuiRect gui_window_caret_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    const GuiRect answer = window_caret_draw_called(args);
    window_frames_given();
    return answer;
}

static GuiRect window_busy_draw_called(const GuiWindowCfg *args)
{
    GuiWindow *const window = args->window;
    window->busy_alone = 0;
    return EMBED_CALL(gui_busy_frame.redrawn, GuiBusyFrameCfg, .now_ms = cli_clock_milliseconds(),
                      .busy = &window->busy,
                      .raster = (window->displayed != NULL) ? window->displayed : window->raster);
}

GuiRect gui_window_busy_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    const GuiRect answer = window_busy_draw_called(args);
    window_frames_given();
    return answer;
}

// the deadline that set the last wait, its place among gui_window_timeout_ms's deadlines, GUI_WINDOW_WAKES for none
static unsigned int s_timeout_source = GUI_WINDOW_WAKES;

const char *const g_gui_window_wake_names[GUI_WINDOW_WAKES] = {
    "autohide", "scroll", "slide",    "ground",  "preferences", "dialog", "wordmark", "caret", "sides",
    "busy",     "panels", "terminal", "notices", "menus",       "runs",   "search",   "git",   "preview",
    "comms",    "debug",  "tip",      "bead",    "overseer",    "glide",  "quick",    "grid",
};

unsigned int gui_window_timeout_source(void)
{
    return s_timeout_source;
}

// a stage from now while the window's own pointer or a hand glides, and 0 while none glides
EMBED_INLINE unsigned long long window_glide_due_ms(const GuiWindowCtx *args)
{
    for (unsigned int hand = 0u; hand <= GUI_WINDOW_HANDS; hand += 1u)
    {
        if (args->window_read->glide[hand].active)
        {
            return cli_clock_milliseconds() + GUI_STAGE_MS;
        }
    }
    return 0ULL;
}

static unsigned long long window_timeout_ms_called(const GuiWindowInputCfg *args)
{
    const GuiWindow *const window = args->window_read;
    const unsigned long long now_ms = cli_clock_milliseconds();
    const unsigned long long deadlines[] = {
        EMBED_CALL(gui_autohide.next_deadline_ms, GuiAutohideCfg, .autohide_read = &window->claim,
                   .time_ms = cli_clock_milliseconds()),
        // the editor's scroll steps at the next frame while it moves or the autoscroll runs
        (window->scroll_moving || window->autoscroll) ? now_ms + 1ULL : 0ULL,
        // the side pane's slide and the terminal panel's arrival read their next stage a stage on
        ((EMBED_CALL(gui_sides.slide_end_ms, GuiSidesCfg, .sides_read = &window->sides, .time_ms = now_ms) != 0ULL) ||
         (EMBED_CALL(gui_docks.arrive_end_ms, GuiDocksCfg, .docks_read = &window->docks, .time_ms = now_ms) != 0ULL))
            ? now_ms + GUI_STAGE_MS
            : 0ULL,
        EMBED_CALL(gui_background_clock.next_deadline_ms, GuiBackgroundClockCfg,
                   .background_fill = &window->background_fill, .now_ms = cli_clock_milliseconds()),
        window->preferences.displayed
            ? EMBED_CALL(gui_background_clock.next_deadline_ms, GuiBackgroundClockCfg,
                         .background_fill = &window->preferences_ground, .now_ms = cli_clock_milliseconds())
            : 0ULL,
        window->dialog.displayed
            ? EMBED_CALL(gui_background_clock.next_deadline_ms, GuiBackgroundClockCfg,
                         .background_fill = &window->dialog_ground, .now_ms = cli_clock_milliseconds())
            : 0ULL,
        EMBED_CALL(gui_wordmark_read.next_deadline_ms, GuiWordmarkReadCfg, .wordmark_read = &window->wordmark,
                   .now_ms = cli_clock_milliseconds()),
        EMBED_CALL(window_caret_deadline_ms, GuiWindowCtx, .window_read = window),
        EMBED_CALL(gui_sides.next_deadline_ms, GuiSidesCfg, .sides_read = &window->sides),
        // the circle's clock stops while the window is off screen, and a wake from a module's thread starts it as any
        // wake does
        window->off_screen ? 0ULL
                           : EMBED_CALL(gui_busy.next_deadline_ms, GuiBusyCfg, .busy_read = &window->busy,
                                        .now_ms = cli_clock_milliseconds()),
        cli_servers_panels_due_ms(),
        cli_terminal_tabs_next_ms(),
        cli_notices_due_ms(),
        cli_menus_rest_due(),
        EMBED_CALL(cli_runs_pane.deadline_ms, CliRunsPaneCfg, .root = cli_command_line_root(),
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = &gui_runs_table)),
        EMBED_CALL(cli_search_pane.deadline_ms, CliSearchPaneCfg, .at = 0u),
        EMBED_CALL(cli_git_log.deadline_ms, CliGitLogCfg, .at = 0u),
        EMBED_CALL(cli_preview.deadline_ms, CliPreviewCfg, .now_ms = now_ms),
        EMBED_CALL(cli_comms_pane.deadline_ms, CliCommsPaneCfg,
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = &gui_comms_table)),
        EMBED_CALL(cli_debug_pane_view.deadline_ms, CliDebugPaneViewCfg, .now_ms = now_ms),
        EMBED_CALL(gui_tip_read.deadline_ms, GuiTipReadCfg, .tip_read = &window->tip),
        // the beads read their next stage a stage on while a press or a release runs
        ((EMBED_CALL(gui_buttons.end_ms, GuiButtonsCfg, .buttons_read = &window->side_menu.buttons,
                     .time_ms = now_ms) != 0ULL) ||
         (EMBED_CALL(gui_buttons.end_ms, GuiButtonsCfg, .buttons_read = &window->top_menu_buttons, .time_ms = now_ms) !=
          0ULL) ||
         (EMBED_CALL(gui_buttons.end_ms, GuiButtonsCfg, .buttons_read = &window->controls_buttons, .time_ms = now_ms) !=
          0ULL) ||
         (EMBED_CALL(gui_buttons.end_ms, GuiButtonsCfg, .buttons_read = &window->tab_buttons, .time_ms = now_ms) !=
          0ULL))
            ? now_ms + GUI_STAGE_MS
            : 0ULL,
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

// whether `name` is `key`
EMBED_INLINE int window_is(const GuiWindowCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->key, .cap = CLI_LABEL_MAX_LEN});
}

// The text `name` copied into `value_out`, sized for CLI_PATH_MAX_LEN, and split there into words at each `byte`. The
// words go into `words_out`, GUI_WINDOW_WORDS of them at max, each ended in place. A run of the byte parts no empty
// words. How many words there are, 0 where the text does not fit the copy
#define GUI_WINDOW_WORDS 8u
EMBED_INLINE unsigned int window_words_split(const GuiWindowCtx *args)
{
    VerbaLinea line = {args->value_out, CLI_PATH_MAX_LEN, 0ULL};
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

// The box that asks for the words of the command `name`, opened where the command runs without the words it needs.
// Its label names the words, and its empty field shows an example of them. Each comes from the command's row in the
// catalog: its input and its hint, else its label and its pattern of words. Enter runs the command with the words
// typed, a space between two of them. 1, as the command's run counts as done.
//
// A run that no person chose, as a command through the door, opens no box. The command refuses with a notice of the
// words it needs, and the call gives 0
EMBED_INLINE int window_words_ask(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    CliItem item;
    const int named = cli_menus_named(&(CliMenusCfg){.name = args->name, .item = &item});
    if (!window->words_asking)
    {
        char said[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea line = {said, sizeof(said), 0ULL};
        mmgr_line_put(&line, args->name);
        mmgr_line_put(&line, " needs its words: ");
        mmgr_line_put(&line, (named && (item.input != NULL) && (item.input[0] != '\0')) ? item.input
                                                                                        : (named ? item.args : ""));
        cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&line) != 0ULL) ? said : args->name, .failed = 1});
        return 0;
    }
    VerbaLinea command = {window->words_command, sizeof(window->words_command), 0ULL};
    mmgr_line_put(&command, args->name);
    (void)mmgr_line_finish(&command);
    VerbaLinea keys = {window->words_keys, sizeof(window->words_keys), 0ULL};
    mmgr_line_put(&keys, named ? item.keys : "");
    (void)mmgr_line_finish(&keys);
    const int has_input = named && (item.input != NULL) && (item.input[0] != '\0');
    const int has_hint = named && (item.hint != NULL) && (item.hint[0] != '\0');
    EMBED_CALL(gui_rename.open_empty, GuiRenameCfg, .rename = &window->words, .text = NULL,
               .label = has_input ? item.input : (named ? item.label : NULL),
               .hint = has_hint ? item.hint : (named ? item.args : NULL));
    window->pending = 1;
    return 1;
}

// the setting `key` saved as `value` in orior's folder, or taken out where `value` is NULL
EMBED_INLINE void window_setting_save(const GuiWindowCtx *args)
{
    char folder[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        if (!cli_state_value_save(
                &(CliStateValueCfg){.folder = folder, .key = args->key, .value = args->value, .err_msg = &err_msg}))
        {
            cli_notice_post(&(CliNoticesCfg){
                .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot save the setting.",
                .failed = 1});
        }
    }
}

// a percent saved in orior's folder as the setting `key`
EMBED_INLINE void window_percent_save(const GuiWindowCtx *args)
{
    char text[8];
    VerbaLinea value = {text, sizeof(text), 0ULL};
    mmgr_line_decimal(&value, args->percent, 1u);
    (void)mmgr_line_finish(&value);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = args->key, .value = text);
}

// The frame laid out again at the zoom and the palette, with the system's scale and the window's size kept. A color or
// a zoom reaches the ground, the frame and the view through it
EMBED_INLINE void window_preferences_layout(const GuiWindowCtx *args)
{
    GuiWindow *window = args->window;
    (void)EMBED_CALL(gui_window_width.resize, GuiWindowWidthCfg, .window = window, .width = window->frame.width,
                     .height = window->frame.height, .system_scale = window->system_scale);
    window->pending = 1;
    if (window->preferences_raster.pixels != NULL)
    {
        EMBED_CALL(gui_window_width.preferences_resize, GuiWindowWidthCfg, .window = window,
                   .width = window->preferences.width, .height = window->preferences.height,
                   .system_scale = window->preferences_system_scale);
    }
}

// The settings the window now draws with: the opacities and less motion, and Preferences owes a frame. Where `on` is
// 1, a zoom or a color changed, and the frame lays out again. That layout moves what a menu is on
EMBED_INLINE void window_settings_layout(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiPreferenceValues *const values = &window->preference_values;
    EMBED_CALL(gui_palette_own_bar_percent.opacity_layout, GuiPaletteOwnBarPercentCfg, .own = &window->palette_own,
               .bar_percent = values->bar_percent, .editor_percent = values->editor_percent);
    EMBED_CALL(window_motion_layout, GuiWindowCtx, .window = window);
    window->preferences_pending = 1;
    if ((window->frame.width != 0u) && args->on)
    {
        window_preferences_layout(args);
    }
    window->pending = 1;
}

// each plugin with a palette listed in Preferences by its id, without one the list holds already
static void window_palette_id_each(const CliPluginIdCfg *args)
{
    GuiPreferences *const preferences = (GuiPreferences *)args->context;
    for (unsigned int at = 0u; at < preferences->palettes; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = preferences->palette_name[at], .other = args->id, .cap = GUI_PREFERENCES_TEXT}))
        {
            return;
        }
    }
    EMBED_CALL(gui_preferences_size.palette_add, GuiPreferencesSizeCfg, .preferences = preferences, .text = args->id);
}

// the palette Preferences shows: the window's, or the window's colors with the chosen plugin's tokens
EMBED_INLINE const GuiPalette *window_preferences_palette(const GuiWindowCtx *args)
{
    return (args->window->preferences.palette_chosen == 0u) ? args->window->palette
                                                            : &args->window->palette_choice_own.colors;
}

// Preferences' window opens where it is not open, and closes where it is open
EMBED_INLINE void window_preferences_toggle(const GuiWindowCtx *args)
{
    args->window->preferences.displayed = !args->window->preferences.displayed;
    args->window->preferences.entering = 0;
    args->window->preferences_pending = 1;
    // Preferences opened lists the palettes anew: the window's, then each language plugin's that carries one
    if (args->window->preferences.displayed)
    {
        EMBED_CALL(gui_preferences_size.palettes_clear, GuiPreferencesSizeCfg,
                   .preferences = &args->window->preferences);
        EMBED_CALL(gui_preferences_size.palette_add, GuiPreferencesSizeCfg, .preferences = &args->window->preferences,
                   .text = "Window");
        EMBED_CALL(cli_plugins_each_id.palettes_each, CliPluginsEachIdCfg, .each = window_palette_id_each,
                   .context = &args->window->preferences);
    }
    // Preferences' window closed sends no leave: its pointer goes off with the window, and the main window's pointer
    // follows the next move
    if (!args->window->preferences.displayed)
    {
        GuiPointer *const pointer = &args->window->preferences_pointer;
        (void)EMBED_CALL(gui_pointer_place_table.place, GuiPointerPlaceCfg, .pointer = pointer, .x = pointer->x,
                         .y = pointer->y, .shape = pointer->shape, .shown = 0);
    }
    // Preferences' own lattice runs while its window shows, and its clock stays still while the window does not show
    EMBED_CALL(gui_background.pause, GuiBackgroundCfg, .background_fill = &args->window->preferences_ground,
               .paused = !args->window->preferences.displayed || args->window->lattice_frozen,
               .now_ms = cli_clock_milliseconds());
}

// the percent the text `value` writes into `percent_out`, digits alone, at most three, where it does
EMBED_INLINE void window_percent_read(const GuiWindowCtx *args)
{
    if (args->value == NULL)
    {
        return;
    }
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = 8ULL});
    unsigned long long end = 0ULL;
    const unsigned long long number = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = args->value,
                                                 .at = 0ULL, .size = size, .end = &end);
    if ((size != 0ULL) && (size <= 3ULL) && (end == size))
    {
        // no more than three digits, far inside what an unsigned int represents
        *args->percent_out = (unsigned int)number;
    }
}

// a percent written into the text `value_out`, a row's value, as a row of Settings says it
EMBED_INLINE void window_percent_text(const GuiWindowCtx *args)
{
    VerbaLinea line = {args->value_out, sizeof(((GuiPreferenceRow *)0)->value), 0ULL};
    mmgr_line_decimal(&line, args->percent, 1u);
    mmgr_line_ch(&line, '%');
    (void)mmgr_line_finish(&line);
}

// The section of Preferences that shows the rows under the catalog's chain `name`. The fonts node's rows go in Fonts,
// and the patterns and search nodes' in Files. The sync node's go in Settings Sync, and every other row in Settings
EMBED_INLINE unsigned int window_preference_section(const GuiWindowCtx *args)
{
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "fonts"))
    {
        return GUI_PREFERENCES_FONTS;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "patterns") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "search"))
    {
        return GUI_PREFERENCES_FILES;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "sync"))
    {
        return GUI_PREFERENCES_SYNC;
    }
    return GUI_PREFERENCES_SETTINGS;
}

// The section of Preferences for the button of the catalog's command `name`, at the top of the Preferences menu. A
// theme's commands go in Theme, and the settings files' in Modified. GUI_PREFERENCES_SECTIONS where it has no button
EMBED_INLINE unsigned int window_preference_button_section(const GuiWindowCtx *args)
{
    if (cellul.starts(&(CatenaFinitaCfg){.src = args->name, .other = "theme-", .cap = CLI_LABEL_MAX_LEN}))
    {
        return GUI_PREFERENCES_THEME;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "settings-own") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "settings-tree"))
    {
        return GUI_PREFERENCES_MODIFIED;
    }
    return GUI_PREFERENCES_SECTIONS;
}

// A row added at the end of the rows: its section, type, label, key and value, and its note. The note holds the word a
// button's command runs with, or where a line's value comes from. 1, or 0 where the rows are full
EMBED_INLINE int window_preference_line_add(const GuiWindowCtx *args)
{
    GuiPreferenceValues *const values = &args->window->preference_values;
    if (values->rows >= GUI_PREFERENCE_ROWS_MAX)
    {
        return 0;
    }
    GuiPreferenceRow *const row = &values->row[values->rows];
    memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = sizeof(*row)});
    row->section = args->section;
    row->type = args->at;
    VerbaLinea label = {row->label, sizeof(row->label), 0ULL};
    mmgr_line_put(&label, args->name);
    (void)mmgr_line_finish(&label);
    VerbaLinea key = {row->key, sizeof(row->key), 0ULL};
    mmgr_line_put(&key, args->key);
    (void)mmgr_line_finish(&key);
    VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
    mmgr_line_put(&value, (args->value != NULL) ? args->value : "");
    (void)mmgr_line_finish(&value);
    VerbaLinea note = {row->note, sizeof(row->note), 0ULL};
    mmgr_line_put(&note, (args->value_out != NULL) ? args->value_out : "");
    (void)mmgr_line_finish(&note);
    values->rows += 1u;
    return 1;
}

// The rows of Keys under the catalog's list `at`, the menu's title `name` before each label. Each command that keys
// run has a row. Its key is `keys.` and the command, and its value is the keys that run it now. A node's rows follow it
EMBED_INLINE void window_preference_keys_under(const GuiWindowCtx *args)
{
    CliItem items[GUI_WINDOW_PREFERENCE_ITEMS];
    const unsigned int count =
        cli_menu_rows(&(CliMenusCfg){.list = args->at, .items = items, .capacity = GUI_WINDOW_PREFERENCE_ITEMS});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CliItem *const item = &items[at];
        if ((item->command == NULL) || item->hidden || item->line || item->setting)
        {
            continue;
        }
        if (item->list != 0u)
        {
            // a node's commands take their names through the node, as File: New File…
            EMBED_CALL(window_preference_keys_under, GuiWindowCtx, .window = args->window, .at = item->list,
                       .name = args->name, .key = (item->label != NULL) ? item->label : item->command);
            continue;
        }
        char label[GUI_PREFERENCES_TEXT];
        VerbaLinea label_line = {label, sizeof(label), 0ULL};
        mmgr_line_put(&label_line, args->name);
        mmgr_line_put(&label_line, ": ");
        if (args->key != NULL)
        {
            mmgr_line_put(&label_line, args->key);
            mmgr_line_put(&label_line, " ");
        }
        mmgr_line_put(&label_line, (item->label != NULL) ? item->label : item->command);
        (void)mmgr_line_finish(&label_line);
        char key[GUI_PREFERENCES_TEXT];
        VerbaLinea key_line = {key, sizeof(key), 0ULL};
        mmgr_line_put(&key_line, GUI_WINDOW_KEYS_KEY);
        mmgr_line_put(&key_line, item->command);
        (void)mmgr_line_finish(&key_line);
        (void)EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window,
                         .section = GUI_PREFERENCES_SHORTCUTS, .at = GUI_PREFERENCE_TYPE_KEY, .name = label, .key = key,
                         .value = (item->keys != NULL) ? item->keys : "");
    }
}

// The rows of Keys: every menu's commands, each menu's in turn
EMBED_INLINE void window_preference_keys_add(const GuiWindowCtx *args)
{
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        EMBED_CALL(window_preference_keys_under, GuiWindowCtx, .window = args->window,
                   .at = cli_menu_list(&(CliMenusCfg){.menu = menu}),
                   .name = cli_menu_title_text(&(CliMenusCfg){.menu = menu}));
    }
}

// The rows of Notices: a button for each type of notice the reader put away, which shows the type again. A line says
// so where no type is away
EMBED_INLINE void window_preference_notices_add(const GuiWindowCtx *args)
{
    char *const away = cli_notices_away_alloc();
    const unsigned long long size =
        (away != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = away, .cap = CLI_POOL_BYTES}) : 0ULL;
    int added = 0;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                  .text = away, .at = at, .size = size, .set = "\n");
        if (end > at)
        {
            char type[GUI_PREFERENCES_TEXT];
            VerbaLinea type_line = {type, sizeof(type), 0ULL};
            mmgr_line_put_n(&type_line, away + at, end - at);
            (void)mmgr_line_finish(&type_line);
            added = EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window,
                               .section = GUI_PREFERENCES_NOTIFICATIONS, .at = GUI_PREFERENCE_TYPE_ACTION, .name = type,
                               .key = "notice-show-again", .value = "Show Again", .value_out = type) ||
                    added;
        }
        at = end + 1ULL;
    }
    cli_notices_away_end(&(CliNoticesCfg){.away = away});
    if (!added)
    {
        (void)EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window,
                         .section = GUI_PREFERENCES_NOTIFICATIONS, .at = GUI_PREFERENCE_TYPE_LINE,
                         .name = "No notice is put away", .key = "", .value = "");
    }
}

// The lines of Modified: each setting a settings file sets, and its value in force. Then the file and the part of it
// the value comes from. The window reads the reader's own settings files and the tree's. A line says so where none
// sets one
EMBED_INLINE void window_preference_force_add(const GuiWindowCtx *args)
{
    typedef struct
    {
        CliChain reader;
        CliChain tree;
        CliLayers layers;
    } WindowForceRead;
    WindowForceRead *const read = g_platform_guard->temporary_buf_alloc(sizeof(*read), g_cli_settings_owner);
    if (read == NULL)
    {
        return;
    }
    const char *const root = (cli_command_line_root() != NULL) ? cli_command_line_root() : "";
    EMBED_CALL(cli_settings_path_table.reader, CliSettingsPathCfg, .chain = &read->reader);
    EMBED_CALL(cli_settings_path_table.tree, CliSettingsPathCfg, .root = root, .chain = &read->tree);
    EMBED_CALL(cli_settings_root.layers, CliSettingsRootCfg, .reader = &read->reader, .tree = &read->tree, .root = root,
               .layers = &read->layers);
    const CliLayers *const layers = &read->layers;
    int added = 0;
    for (unsigned int at = 0u; (layers->text != NULL) && (at < layers->froms); at += 1u)
    {
        const CliLayerSource *const source = &layers->from[at];
        // the first part of a key's parts is the part in force; the parts under it repeat its key
        if ((at != 0u) && cellul.eq(&(CatenaFinitaCfg){.src = layers->text + layers->from[at - 1u].key,
                                                       .other = layers->text + source->key,
                                                       .cap = CLI_POOL_BYTES}))
        {
            continue;
        }
        char from[GUI_PREFERENCES_TEXT * 2u];
        VerbaLinea from_line = {from, sizeof(from), 0ULL};
        mmgr_line_put(&from_line, layers->text + source->file);
        if (source->has_part)
        {
            mmgr_line_put(&from_line, " for ");
            mmgr_line_put(&from_line, layers->text + source->part);
        }
        (void)mmgr_line_finish(&from_line);
        added = EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window,
                           .section = GUI_PREFERENCES_MODIFIED, .at = GUI_PREFERENCE_TYPE_LINE,
                           .name = layers->text + source->key, .key = layers->text + source->key,
                           .value = layers->text + source->text, .value_out = from) ||
                added;
    }
    if (!added)
    {
        (void)EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window,
                         .section = GUI_PREFERENCES_MODIFIED, .at = GUI_PREFERENCE_TYPE_LINE,
                         .name = "No settings file sets a setting", .key = "", .value = "");
    }
    if (read->layers.text != NULL)
    {
        platform_text_ended(&read->layers.grown);
    }
    const CliChain *const chains[2] = {&read->reader, &read->tree};
    for (unsigned int chain = 0u; chain < 2u; chain += 1u)
    {
        if (chains[chain]->json.node != NULL)
        {
            g_platform_guard->persistent_buf_release(
                chains[chain]->json.node, mmgr_owner_of_buf(platform_pool_series(), chains[chain]->json.node));
        }
    }
    g_platform_guard->persistent_buf_release(read, g_cli_settings_owner);
}

// One row of the section `section` for the catalog's setting `item`, where the chain `name` puts the item in that
// section. Its key is the chain and the item's command, and its value comes from `entries`. The item's arguments give
// its type: the zoom's own key the zoom, `<percent>` a percent, `[on|off]` a switch, `<count>` a count, and any other
// text. The zoom and the two opacities the window draws with read their values from what the window is at. An
// opacity with no value is 100%, and a switch with no value is off
EMBED_INLINE void window_preference_row_add(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    if ((values->rows >= GUI_PREFERENCE_ROWS_MAX) ||
        (EMBED_CALL(window_preference_section, GuiWindowCtx, .name = args->name) != args->section))
    {
        return;
    }
    GuiPreferenceRow *const row = &values->row[values->rows];
    memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = sizeof(*row)});
    row->section = args->section;
    VerbaLinea key = {row->key, sizeof(row->key), 0ULL};
    if (args->name[0] != '\0')
    {
        mmgr_line_put(&key, args->name);
        mmgr_line_ch(&key, '.');
    }
    mmgr_line_put(&key, args->item->command);
    VerbaLinea label = {row->label, sizeof(row->label), 0ULL};
    mmgr_line_put(&label, (args->item->label != NULL) ? args->item->label : args->item->command);
    if ((mmgr_line_finish(&key) == 0ULL) || (mmgr_line_finish(&label) == 0ULL))
    {
        return;
    }
    const char *const takes = (args->item->args != NULL) ? args->item->args : "";
    char saved_text[GUI_PREFERENCES_TEXT];
    const char *const saved = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = args->entries, .key = row->key, .out = saved_text, .capacity = sizeof(saved_text)});
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_ZOOM_KEY))
    {
        row->type = GUI_PREFERENCE_TYPE_ZOOM;
        EMBED_CALL(window_percent_text, GuiWindowCtx, .value_out = row->value,
                   .percent = EMBED_CALL(gui_preferences_step.preference_zoom_percent, GuiPreferencesStepCfg,
                                         .step = values->zoom_step));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = takes, .key = "<percent>"))
    {
        row->type = GUI_PREFERENCE_TYPE_PERCENT;
        const int bar = EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_BAR_KEY);
        const int editor = EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_EDITOR_KEY);
        // an opacity that nothing sets is whole
        unsigned int percent = GUI_PREFERENCE_OPACITY_MAX;
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = saved, .percent_out = &percent);
        if (bar || editor)
        {
            percent = bar ? values->bar_percent : values->editor_percent;
        }
        EMBED_CALL(window_percent_text, GuiWindowCtx, .value_out = row->value, .percent = percent);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = takes, .key = "[on|off]"))
    {
        // a switch the CLI saves as true or false; one that nothing sets is off
        row->type = GUI_PREFERENCE_TYPE_SWITCH;
        const int on = (saved != NULL) && EMBED_CALL(window_is, GuiWindowCtx, .name = saved, .key = "true");
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, on ? "on" : "off");
        (void)mmgr_line_finish(&value);
    }
    else
    {
        row->type = EMBED_CALL(window_is, GuiWindowCtx, .name = takes, .key = "<count>") ? GUI_PREFERENCE_TYPE_COUNT
                                                                                         : GUI_PREFERENCE_TYPE_TEXT;
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, (saved != NULL) ? saved : "");
        (void)mmgr_line_finish(&value);
    }
    values->rows += 1u;
}

// The rows of the section `section` under the catalog's list `at`, the chain `name` before their keys. Each setting
// is a row, each command a button, and each node's rows come after it under its own chain. A setting of `each` key,
// as the keys of each command, has a section of its own and no row here. A command at the top of the menu is a button
// where its section is one. A command in a node is a button of the node's section
EMBED_INLINE void window_preference_rows_under(const GuiWindowCtx *args)
{
    CliItem items[GUI_WINDOW_PREFERENCE_ITEMS];
    const unsigned int count =
        cli_menu_rows(&(CliMenusCfg){.list = args->at, .items = items, .capacity = GUI_WINDOW_PREFERENCE_ITEMS});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CliItem *const item = &items[at];
        if ((item->command == NULL) || item->hidden || item->each)
        {
            continue;
        }
        const unsigned int button_section =
            (args->name[0] == '\0') ? EMBED_CALL(window_preference_button_section, GuiWindowCtx, .name = item->command)
                                    : EMBED_CALL(window_preference_section, GuiWindowCtx, .name = args->name);
        const char *const label = (item->label != NULL) ? item->label : item->command;
        if (item->setting)
        {
            EMBED_CALL(window_preference_row_add, GuiWindowCtx, .window = args->window, .item = item,
                       .name = args->name, .entries = args->entries, .section = args->section);
        }
        else if ((item->list == 0u) && !item->line && (button_section == args->section))
        {
            (void)EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window, .section = args->section,
                             .at = GUI_PREFERENCE_TYPE_ACTION, .name = label, .key = item->command, .value = label);
        }
        else if ((item->list != 0u) && (args->name[0] == '\0'))
        {
            // a node of the menu, one level down: its chain is its own command
            EMBED_CALL(window_preference_rows_under, GuiWindowCtx, .window = args->window, .at = item->list,
                       .name = item->command, .entries = args->entries, .section = args->section);
        }
    }
}

// Less motion, the window's own switch, added as a row of Settings
EMBED_INLINE void window_preference_reduce_add(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    if (values->rows < GUI_PREFERENCE_ROWS_MAX)
    {
        GuiPreferenceRow *const row = &values->row[values->rows];
        memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = sizeof(*row)});
        VerbaLinea label = {row->label, sizeof(row->label), 0ULL};
        mmgr_line_put(&label, "Reduce Motion");
        (void)mmgr_line_finish(&label);
        VerbaLinea key = {row->key, sizeof(row->key), 0ULL};
        mmgr_line_put(&key, GUI_WINDOW_REDUCE_KEY);
        (void)mmgr_line_finish(&key);
        row->type = GUI_PREFERENCE_TYPE_SWITCH;
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, window->motion_saved ? "on" : "off");
        (void)mmgr_line_finish(&value);
        values->rows += 1u;
    }
}

// Every section's rows read again from the catalog's Preferences menu and the settings in `entries`, one section after
// another so that each section's rows are together. Less motion, the window's own switch, ends Settings. Colors has
// no rows
EMBED_INLINE void window_preference_rows_read(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    GuiPreferences *const preferences = &window->preferences;
    values->rows = 0u;
    for (unsigned int section = 0u; section < GUI_PREFERENCES_SECTIONS; section += 1u)
    {
        preferences->section_first[section] = values->rows;
        for (unsigned int menu = 0u; (section != GUI_PREFERENCES_COLORS) && (menu < cli_menus()); menu += 1u)
        {
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = cli_menu_title_text(&(CliMenusCfg){.menu = menu}),
                           .key = "Preferences"))
            {
                EMBED_CALL(window_preference_rows_under, GuiWindowCtx, .window = window,
                           .at = cli_menu_list(&(CliMenusCfg){.menu = menu}), .name = "", .entries = args->entries,
                           .section = section);
            }
        }
        if (section == GUI_PREFERENCES_SETTINGS)
        {
            EMBED_CALL(window_preference_reduce_add, GuiWindowCtx, .window = window);
        }
        else if (section == GUI_PREFERENCES_SHORTCUTS)
        {
            EMBED_CALL(window_preference_keys_add, GuiWindowCtx, .window = window);
        }
        else if (section == GUI_PREFERENCES_MODIFIED)
        {
            EMBED_CALL(window_preference_force_add, GuiWindowCtx, .window = window);
        }
        else if (section == GUI_PREFERENCES_NOTIFICATIONS)
        {
            EMBED_CALL(window_preference_notices_add, GuiWindowCtx, .window = window);
        }
        preferences->section_rows[section] = values->rows - preferences->section_first[section];
    }
    // the part reads each row's type to know how a key or a press changes the row
    for (unsigned int row = 0u; row < values->rows; row += 1u)
    {
        preferences->type[row] = values->row[row].type;
    }
    preferences->first = preferences->section_first[preferences->section];
    preferences->rows = preferences->section_rows[preferences->section];
    preferences->marked = (preferences->marked < preferences->rows) ? preferences->marked : 0u;
}

// the zoom row `at` set to the step `step`: the step saved, the row's value said, and the window arranged again where
// the zoom moved
EMBED_INLINE void window_preference_zoom_set(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    GuiPreferenceRow *const row = &values->row[args->at];
    const int zoomed = args->step != values->zoom_step;
    values->zoom_step = args->step;
    const unsigned int percent =
        EMBED_CALL(gui_preferences_step.preference_zoom_percent, GuiPreferencesStepCfg, .step = args->step);
    EMBED_CALL(window_percent_save, GuiWindowCtx, .key = GUI_WINDOW_ZOOM_KEY, .percent = percent);
    EMBED_CALL(window_percent_text, GuiWindowCtx, .value_out = row->value, .percent = percent);
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = zoomed);
}

EMBED_INLINE int window_displayed_place(const GuiWindowCtx *args);
EMBED_INLINE void window_file_open(const GuiWindowCtx *args);

EMBED_INLINE void window_failed_notice(const GuiWindowCtx *args);
EMBED_INLINE void window_joined_notice(const GuiWindowCtx *args);
EMBED_INLINE void window_displayed(const GuiWindowCtx *args);
EMBED_INLINE void window_menus_positioned(const GuiWindowCtx *args);

// One run of SQL from the editor. It holds the place of the cursor and the anchor, and whether the whole text runs.
// Last, it holds whether the Database pane took the run
typedef struct
{
    CliPosition cursor;
    CliPosition anchor;
    int whole;
    int started;
} WindowSqlRun;

// A place in a text read whole: the text, `length` bytes, and the place
typedef struct
{
    const char *text;
    unsigned long long length;
    CliPosition place;
} WindowSqlByte;

// the byte of `text` where the place `place` falls: its line's start, and the column's byte on it
EMBED_INLINE unsigned long long window_sql_byte(const WindowSqlByte *args)
{
    const char *const text = args->text;
    const unsigned long long length = args->length;
    const CliPosition place = args->place;
    unsigned long long at = 0ULL;
    for (unsigned long long line = 0ULL; (line < place.line) && (at < length); line += 1ULL)
    {
        const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .byte = '\n'});
        at = (end != NULL) ? (unsigned long long)(end - text) + 1ULL : length;
    }
    const char *const line_end = cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .byte = '\n'});
    const unsigned long long size = (line_end != NULL) ? (unsigned long long)(line_end - text) - at : length - at;
    // a column is far inside what an unsigned int counts
    return at + EMBED_CALL(cli_edits_line.text_byte_get, CliEditsLineCfg, .line = text + at, .size = size,
                           .col = (unsigned int)place.col);
}

// The view's text read whole, and the SQL that the run takes sent to the Database pane's chosen connection. This SQL
// is the whole text, or the choice where the view has one. Else it is the statement around the cursor, from the `;` before
// it to the `;` after it
static void window_sql_text(const CliEachTextLengthCfg *args)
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
    from += cellul.span(&(CatenaFinitaCfg){.src = args->text + from, .cap = to - from, .other = CLI_TEXT_WHITE});
    to -=
        (to > from)
            ? cellul.span_last(&(CatenaFinitaCfg){.src = args->text + from, .cap = to - from, .other = CLI_TEXT_WHITE})
            : 0ULL;
    run->started = (to > from) && EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .statement = args->text + from,
                                             .size = to - from, .answered = 0, .root = cli_command_line_root());
}

// The SQL of the view displayed run on the Database pane's chosen connection. It is the whole file where `on` is 1.
// Else it is the statement at the cursor or the choice. 1, or 0 with a notice
EMBED_INLINE int window_sql_run(const GuiWindowCtx *args)
{
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    WindowSqlRun run;
    memor.set(&(MemoriaCfg){.dst = &run, .val = 0, .bytes = sizeof(run)});
    run.whole = args->on;
    if ((key == NULL) ||
        !cli_view_cursor(&(CliViewCursorCfg){.key = key, .cursor = &run.cursor, .anchor = &run.anchor}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "No SQL file is open in the editor.", .failed = 1});
        return 0;
    }
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = key, .each = window_sql_text,
                     .context = &run);
    if (!run.started)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = "The Database pane runs no SQL now: choose a connection, or wait for the run before.",
            .failed = 1});
    }
    return run.started;
}

// The max bytes of the titles of a code action ask, a line each, and of the edits of one action
#define GUI_WINDOW_ACTIONS_BYTES 8192u
#define GUI_WINDOW_ACT_BYTES (1u << 20u)

// The action titled `name` of the last ask carried out. Its edits go into the views of the tree, and a command's edits
// come later from its server. A notice tells what changed or why it failed. 1, or 0 with a notice
EMBED_INLINE int window_act(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    PlatformText edits;
    platform_text_begun(&edits, GUI_WINDOW_ACT_BYTES, platform_place_g_cli_view_owner, PLATFORM_TIER_TEMPORARY);
    int done = cli_servers_act(&(CliServersActionsCfg){
        .title = args->name, .root = cli_command_line_root(), .out = &edits.line, .err_msg = &err_msg});
    unsigned int files = 0u;
    if (done && (platform_text_size(&edits) > 0ULL))
    {
        done = cli_servers_edits_write(&(CliServersEditsCfg){.root = cli_command_line_root(),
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
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The quick fix did not apply: ", .name = why);
        return 0;
    }
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "Applied: ", .name = args->name, .on = 0);
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
    return 1;
}

// The kind of code action that the command `name` asks for, as its catalog item's `action` names it: NULL where it
// asks for none
EMBED_INLINE const char *window_refactor_kind(const GuiWindowCtx *args)
{
    CliItem item;
    return (cli_menus_named(&(CliMenusCfg){.name = args->name, .item = &item}) && (item.action != NULL) &&
            (item.action[0] != '\0'))
               ? item.action
               : NULL;
}

// The code actions at the cursor of the view displayed, over its choice where it has one. `value` narrows them to a
// kind, NULL for every kind. A lone action of a kind runs at once. More open a menu at the caret, a row for each, which
// runs quick-fix-apply with its title. 1, or 0 with a notice where there is none
EMBED_INLINE int window_actions_open(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char path[CLI_PATH_MAX_LEN];
    CliPosition cursor;
    CliPosition anchor;
    // the language servers know a file by the whole path that its view serves
    if ((key == NULL) || !EMBED_CALL(cli_view_full_type.serve, CliViewFullTypeCfg, .key = key, .full_out = path) ||
        !cli_view_cursor(&(CliViewCursorCfg){.key = key, .cursor = &cursor, .anchor = &anchor}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "No file is open in the editor.", .failed = 1});
        return 0;
    }
    const int before = (anchor.line < cursor.line) || ((anchor.line == cursor.line) && (anchor.col < cursor.col));
    const CliPosition from = before ? anchor : cursor;
    const CliPosition to = before ? cursor : anchor;
    char titles[GUI_WINDOW_ACTIONS_BYTES];
    VerbaLinea out = {titles, sizeof(titles), 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // a place in a file is far inside what an unsigned int counts
    const int count =
        cli_servers_actions(&(CliServersActionsCfg){.path = path,
                                                    .from = {(unsigned int)from.line, (unsigned int)from.col},
                                                    .to = {(unsigned int)to.line, (unsigned int)to.col},
                                                    .only = args->value,
                                                    .out = &out,
                                                    .err_msg = &err_msg});
    if ((count <= 0) || (mmgr_line_finish(&out) == 0ULL))
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        cli_notice_post(
            &(CliNoticesCfg){.text = (count < 0) ? why : "No quick fix or refactoring is here.", .failed = 1});
        return 0;
    }
    // each title ended in place at its line end, a row of the menu
    char *line = titles;
    cli_menus_own_begin();
    for (int at = 0; at < count; at += 1)
    {
        char *const end = (char *)cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = sizeof(titles), .byte = '\n'});
        if (end == NULL)
        {
            break;
        }
        *end = '\0';
        cli_menus_own_row(
            &(CliMenusCfg){.item = &(CliItem){line, "quick-fix-apply", "", line, "", "", 0, 0, 0, 0, 0u}});
        line = end + 1;
    }
    if ((count == 1) && (args->value != NULL))
    {
        return EMBED_CALL(window_act, GuiWindowCtx, .window = window, .name = titles);
    }
    const GuiRect caret =
        EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg, .editor_read = &window->editor,
                   .glyphs = &window->glyphs, .place = window->frame.editor, .scale = window->frame.scale);
    cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                      .count = cli_menus_own_count(),
                                      .place = CLI_MENU_PLACE_POINT,
                                      .x = caret.x,
                                      .y = caret.y + caret.height});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    return 1;
}

// A diagnostic's place among the problems: the number of its file among the file rows from 1, its line and its column,
// and its row. `found` is 0 where no diagnostic took the place yet
typedef struct
{
    unsigned int file;
    unsigned long long line;
    unsigned long long col;
    unsigned int at;
    int found;
} WindowProblemPlace;

// whether the place `one` comes before the place `other`: by file, then by line, then by column
EMBED_INLINE int window_problem_before(const WindowProblemPlace *one, const WindowProblemPlace *other)
{
    return (one->file != other->file)
               ? (one->file < other->file)
               : ((one->line != other->line) ? (one->line < other->line) : (one->col < other->col));
}

// The next diagnostic after the cursor among the problems opened at its place, or where `on` is 0 the one before it.
// The displayed file's diagnostics go by their places. After its last comes the first of the next file in the
// problems' order, and after the last file the first again. The walk goes past the rows of a closed file. 1, or 0
// where the problems hold none
EMBED_INLINE int window_problem_go(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int forward = args->on;
    char path[CLI_PATH_MAX_LEN];
    unsigned long long line = 0ULL;
    const int shown =
        EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window, .value_out = path, .row_out = &line);
    // the cursor's place, in the displayed file's number once the walk finds its row, else in none
    WindowProblemPlace cursor = {0u, line, shown ? window->editor.frame->cursor.col : 0ULL, 0u, 1};
    WindowProblemPlace near = {0u, 0ULL, 0ULL, 0u, 0};
    WindowProblemPlace wrapped = {0u, 0ULL, 0ULL, 0u, 0};
    unsigned int file = 0u;
    CliProblemRow row;
    for (unsigned int at = 0u; cli_servers_problems_row(&(CliServersProblemsCfg){.at = at, .row = &row}); at += 1u)
    {
        if (row.is_file)
        {
            file += 1u;
            cursor.file = (shown && (cursor.file == 0u) &&
                           cellul.eq(&(CatenaFinitaCfg){.src = row.path, .other = path, .cap = CLI_PATH_MAX_LEN}))
                              ? file
                              : cursor.file;
            continue;
        }
        const WindowProblemPlace place = {file, row.line, row.col, at, 1};
        // a place in a file before the displayed one's row stands before the cursor, and the cursor's file number is
        // 0 until its row comes
        const WindowProblemPlace from = {(cursor.file != 0u) ? cursor.file : (shown ? 0xffffffffu : 0u), cursor.line,
                                         cursor.col, 0u, 1};
        const int past = forward ? window_problem_before(&from, &place) : window_problem_before(&place, &from);
        if (past &&
            (!near.found || (forward ? window_problem_before(&place, &near) : window_problem_before(&near, &place))))
        {
            near = place;
        }
        if (!wrapped.found ||
            (forward ? window_problem_before(&place, &wrapped) : window_problem_before(&wrapped, &place)))
        {
            wrapped = place;
        }
    }
    const WindowProblemPlace *const chosen = near.found ? &near : (wrapped.found ? &wrapped : NULL);
    if ((chosen == NULL) || !cli_servers_problems_row(&(CliServersProblemsCfg){.at = chosen->at, .row = &row}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "The project has no problems.", .failed = 0});
        return 0;
    }
    const CliPosition place = {row.line, row.col};
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = row.path, .place = &place);
    return 1;
}

// The zoom moved a step in, a step out, or back to its default, as the command `name` asks: zoom-in, zoom-out or
// zoom-reset. The steps stop at their ends. Preferences' zoom row shows the new zoom where Preferences has the row
EMBED_INLINE void window_zoom_stepped(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    unsigned int step = GUI_PREFERENCE_ZOOM_DEFAULT_STEP;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "zoom-in"))
    {
        step = (values->zoom_step + 1u < GUI_PREFERENCE_ZOOM_STEPS) ? (values->zoom_step + 1u) : values->zoom_step;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "zoom-out"))
    {
        step = (values->zoom_step > 0u) ? (values->zoom_step - 1u) : 0u;
    }
    for (unsigned int at = 0u; at < values->rows; at += 1u)
    {
        if (values->row[at].type == GUI_PREFERENCE_TYPE_ZOOM)
        {
            EMBED_CALL(window_preference_zoom_set, GuiWindowCtx, .window = window, .at = at, .step = step);
            return;
        }
    }
    const int zoomed = step != values->zoom_step;
    values->zoom_step = step;
    EMBED_CALL(window_percent_save, GuiWindowCtx, .key = GUI_WINDOW_ZOOM_KEY,
               .percent =
                   EMBED_CALL(gui_preferences_step.preference_zoom_percent, GuiPreferencesStepCfg, .step = step));
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = zoomed);
}

// The percent row `at` set to `percent`: the percent saved and the row's value said. The bar's and the editor's
// opacity also move what the window draws
EMBED_INLINE void window_preference_percent_set(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    GuiPreferenceRow *const row = &values->row[args->at];
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_BAR_KEY))
    {
        values->bar_percent = args->percent;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_EDITOR_KEY))
    {
        values->editor_percent = args->percent;
    }
    EMBED_CALL(window_percent_save, GuiWindowCtx, .key = row->key, .percent = args->percent);
    EMBED_CALL(window_percent_text, GuiWindowCtx, .value_out = row->value, .percent = args->percent);
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 0);
}

// A slider dragged: the zoom's or the percent's value at the share of its track the pointer is at, in thousandths.
// The value goes to the nearest step of the zoom, and to the nearest whole percent
EMBED_INLINE void window_preference_slid(const GuiWindowCtx *args)
{
    const GuiPreferenceValues *const values = &args->window->preference_values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    const GuiPreferenceRow *const row = &values->row[args->change->at];
    const unsigned int share = (args->change->share > 1000u) ? 1000u : args->change->share;
    if (row->type == GUI_PREFERENCE_TYPE_ZOOM)
    {
        const unsigned int step = ((share * (GUI_PREFERENCE_ZOOM_STEPS - 1u)) + 500u) / 1000u;
        if (step != values->zoom_step)
        {
            EMBED_CALL(window_preference_zoom_set, GuiWindowCtx, .window = args->window, .at = args->change->at,
                       .step = step);
        }
    }
    else if (row->type == GUI_PREFERENCE_TYPE_PERCENT)
    {
        const unsigned int percent = ((share * GUI_PREFERENCE_OPACITY_MAX) + 500u) / 1000u;
        unsigned int located = 0u;
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = row->value, .percent_out = &located);
        if (percent != located)
        {
            EMBED_CALL(window_preference_percent_set, GuiWindowCtx, .window = args->window, .at = args->change->at,
                       .percent = percent);
        }
    }
}

// a row of Settings moved: what it now is at taken and saved in orior's folder, by the row's type
EMBED_INLINE void window_preference_step(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    GuiPreferenceRow *const row = &values->row[args->change->at];
    if (row->type == GUI_PREFERENCE_TYPE_ZOOM)
    {
        EMBED_CALL(window_preference_zoom_set, GuiWindowCtx, .window = window, .at = args->change->at,
                   .step = EMBED_CALL(gui_preferences_step.preference_zoom_move, GuiPreferencesStepCfg,
                                      .step = values->zoom_step, .by = args->change->by, .round = args->change->round));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_REDUCE_KEY))
    {
        // chosen, it asks for the opposite of what the window now does
        window->motion_saved = !window->motion_still;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_REDUCE_KEY,
                   .value = window->motion_saved ? "true" : "false");
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, window->motion_saved ? "on" : "off");
        (void)mmgr_line_finish(&value);
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 0);
    }
    else if (row->type == GUI_PREFERENCE_TYPE_SWITCH)
    {
        // A switch turned over, and saved as the CLI saves it. Where the window reads its key, it goes into what the
        // window draws with
        const int on = !EMBED_CALL(window_is, GuiWindowCtx, .name = row->value, .key = "on");
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = row->key, .value = on ? "true" : "false");
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, on ? "on" : "off");
        (void)mmgr_line_finish(&value);
        EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = row->key,
                   .value = on ? "true" : "false");
    }
    else if (row->type == GUI_PREFERENCE_TYPE_PERCENT)
    {
        unsigned int located = 0u;
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = row->value, .percent_out = &located);
        EMBED_CALL(window_preference_percent_set, GuiWindowCtx, .window = window, .at = args->change->at,
                   .percent = EMBED_CALL(gui_preferences_percent.preference_opacity_move, GuiPreferencesPercentCfg,
                                         .percent = located, .by = args->change->by, .round = args->change->round));
    }
    else if (row->type == GUI_PREFERENCE_TYPE_COUNT)
    {
        // a count moved one at a time, never below 0
        unsigned long long end = 0ULL;
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = row->value, .cap = sizeof(row->value)});
        unsigned long long count = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = row->value, .at = 0ULL,
                                              .size = size, .end = &end);
        count = (args->change->by < 0) ? ((count == 0ULL) ? 0ULL : count - 1ULL) : count + 1ULL;
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_decimal(&value, count, 1u);
        (void)mmgr_line_finish(&value);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = row->key, .value = row->value);
    }
    else if (row->type == GUI_PREFERENCE_TYPE_TEXT)
    {
        // a row of text takes typed keys in place, from the value it holds
        GuiPreferences *const preferences = &window->preferences;
        const unsigned long long size =
            cellul.len(&(CatenaFinitaCfg){.src = row->value, .cap = sizeof(preferences->entered) - 1u});
        memor.cpy(&(MemoriaCfg){.dst = preferences->entered, .src = row->value, .bytes = size});
        // a value's bytes are fewer than its field holds, far inside what an unsigned int counts
        preferences->entered_length = (unsigned int)size;
        preferences->entering = 1;
    }
}

// the text typed for the row `at` taken as its value and saved in orior's folder
EMBED_INLINE void window_preference_typed(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    GuiPreferenceRow *const row = &values->row[args->change->at];
    VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
    mmgr_line_put_n(&value, window->preferences.entered, window->preferences.entered_length);
    (void)mmgr_line_finish(&value);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = row->key, .value = row->value);
}

static int window_command_run(const GuiWindowCtx *args);
EMBED_INLINE void window_theme_colored(const GuiWindowCtx *args);
EMBED_INLINE void window_clipboard_put(const GuiWindowCtx *args);
EMBED_INLINE int window_name_among(const GuiWindowCtx *args);
EMBED_INLINE void window_tool_toggle(const GuiWindowCtx *args);
EMBED_INLINE int window_tool_shown(const GuiWindowCtx *args);
EMBED_INLINE int window_setting_on(const GuiWindowCtx *args);
EMBED_INLINE void window_tabs_save(const GuiWindowCtx *args);
static void window_key_take(const GuiWindowCtx *args);
EMBED_INLINE int window_editor_menu(const GuiWindowCtx *args);
EMBED_INLINE void window_editing(const GuiWindowCtx *args);
EMBED_INLINE void window_view_input(const GuiWindowCtx *args);
EMBED_INLINE void window_file_open(const GuiWindowCtx *args);
EMBED_INLINE void window_menus_positioned(const GuiWindowCtx *args);
EMBED_INLINE void window_editor_bar_numbers(const GuiWindowCtx *args);
EMBED_INLINE void window_editor_bar_layout(const GuiWindowCtx *args);
EMBED_INLINE void window_tabs_bar_numbers(const GuiWindowCtx *args);
EMBED_INLINE void window_tabs_bar_layout(const GuiWindowCtx *args);
EMBED_INLINE void window_tabs_follow(const GuiWindowCtx *args);
EMBED_INLINE void window_tabs_slide(const GuiWindowCtx *args);

// The row `at` taken out of the rows, and the rows after it moved up a place. The section that had it holds one row
// fewer, and each section after it starts a row sooner
EMBED_INLINE void window_preference_row_remove(const GuiWindowCtx *args)
{
    GuiPreferenceValues *const values = &args->window->preference_values;
    GuiPreferences *const preferences = &args->window->preferences;
    if (args->at >= values->rows)
    {
        return;
    }
    const unsigned int section = values->row[args->at].section;
    for (unsigned int row = args->at; row + 1u < values->rows; row += 1u)
    {
        values->row[row] = values->row[row + 1u];
        preferences->type[row] = preferences->type[row + 1u];
    }
    values->rows -= 1u;
    preferences->section_rows[section] -= (preferences->section_rows[section] != 0u) ? 1u : 0u;
    for (unsigned int after = section + 1u; after < GUI_PREFERENCES_SECTIONS; after += 1u)
    {
        preferences->section_first[after] -= (preferences->section_first[after] != 0u) ? 1u : 0u;
    }
    preferences->first = preferences->section_first[preferences->section];
    preferences->rows = preferences->section_rows[preferences->section];
    const unsigned int last_row = (preferences->rows != 0u) ? preferences->rows - 1u : 0u;
    preferences->marked = (preferences->marked < preferences->rows) ? preferences->marked : last_row;
}

// A button pressed: its row's command run, with the row's note as its word where the note holds one. A type of notice
// displayed again leaves Notices
EMBED_INLINE void window_preference_acted(const GuiWindowCtx *args)
{
    const GuiPreferenceValues *const values = &args->window->preference_values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    const GuiPreferenceRow *const row = &values->row[args->change->at];
    const char *const words[1] = {row->note};
    const unsigned int count = (row->note[0] != '\0') ? 1u : 0u;
    if (!EMBED_CALL(window_command_run, GuiWindowCtx, .window = args->window, .name = row->key, .words = words,
                    .count = count))
    {
        char said[GUI_PREFERENCES_TEXT * 2u];
        VerbaLinea line = {said, sizeof(said), 0ULL};
        mmgr_line_put(&line, "The window has no part for ");
        mmgr_line_put(&line, row->label);
        mmgr_line_put(&line, " yet.");
        (void)mmgr_line_finish(&line);
        cli_notice_post(&(CliNoticesCfg){.text = said, .failed = 1});
        return;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = "notice-show-again"))
    {
        EMBED_CALL(window_preference_row_remove, GuiWindowCtx, .window = args->window, .at = args->change->at);
    }
}

// A row's keys set, as `keyed` is 1, to the keys pressed, or taken off as it is 0. The row's key is `keys.` and the
// command. The settings keep the keys under it, and they go over the command's keys at once
EMBED_INLINE void window_preference_keyed(const GuiWindowCtx *args)
{
    GuiPreferenceValues *const values = &args->window->preference_values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    GuiPreferenceRow *const row = &values->row[args->change->at];
    VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
    if (args->on)
    {
        mmgr_line_put_n(&value, args->window->preferences.entered, args->window->preferences.entered_length);
    }
    (void)mmgr_line_finish(&value);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = row->key, .value = row->value);
    cli_commands_keys_own(&(CliMenusCfg){.command = row->key + sizeof(GUI_WINDOW_KEYS_KEY) - 1u, .keys = row->value});
}

// The palette `at` of Preferences' list chosen. The window's palette shows its own colors from the first. A plugin's
// palette shows the window's colors with that plugin's tokens, from the first token
EMBED_INLINE void window_palette_choose(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferences *const preferences = &window->preferences;
    if (args->change->at == 0u)
    {
        preferences->color_first = 0u;
        return;
    }
    GuiPaletteOwn *const choice = &window->palette_choice_own;
    choice->colors = window->palette_own.colors;
    choice->colors.token = choice->token;
    EMBED_CALL(gui_palette_own.tokens_clear, GuiPaletteOwnCfg, .own = choice);
    (void)EMBED_CALL(cli_plugins_id_each.palette_each, CliPluginsIdEachCfg,
                     .id = preferences->palette_name[args->change->at], .each = window_token_each, .context = choice);
    preferences->color_first =
        EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = &choice->colors) -
        choice->colors.token_count;
}

// A token of the chosen plugin's palette made the color typed. It changes in the palette Preferences shows, and in the
// plugin's plugin.json under the reader's plugins folder. It also changes in the window's own tokens where the
// displayed file is of that plugin
EMBED_INLINE void window_plugin_color_set(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPaletteOwn *const choice = &window->palette_choice_own;
    const GuiPreferences *const preferences = &window->preferences;
    if (args->change->at < preferences->color_first)
    {
        return;
    }
    const unsigned int token = args->change->at - preferences->color_first;
    if (token >= choice->colors.token_count)
    {
        return;
    }
    const char *const id = preferences->palette_name[preferences->palette_chosen];
    const char *const name = choice->token[token].name;
    char value[GUI_PREFERENCES_TEXT];
    EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = choice, .at = args->change->at,
               .color = args->change->color);
    EMBED_CALL(gui_palette_size_color.value_text, GuiPaletteSizeColorCfg, .color = args->change->color, .text = value,
               .size = sizeof(value), .alpha_always = 1);
    (void)EMBED_CALL(cli_plugins_id_name_value.palette_set, CliPluginsIdNameValueCfg, .id = id, .name = name,
                     .value = value);
    if (cellul.eq(&(CatenaFinitaCfg){.src = window->tokens_id, .other = id, .cap = sizeof(window->tokens_id)}))
    {
        for (unsigned int at = 0u; at < window->palette_own.colors.token_count; at += 1u)
        {
            if (cellul.eq(&(CatenaFinitaCfg){
                    .src = window->palette_own.token[at].name, .other = name, .cap = GUI_PALETTE_TOKEN_NAME}))
            {
                window->palette_own.token[at].color = args->change->color;
            }
        }
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
    }
    window->preferences_pending = 1;
}

// what a key or a press changed in Preferences taken and saved in orior's folder
EMBED_INLINE void window_preference_change(const GuiWindowCtx *args)
{
    args->window->preferences_pending = 1;
    if (args->change->type == GUI_PREFERENCE_SLID)
    {
        EMBED_CALL(window_preference_slid, GuiWindowCtx, .window = args->window, .change = args->change);
    }
    else if (args->change->type == GUI_PREFERENCE_ACTED)
    {
        EMBED_CALL(window_preference_acted, GuiWindowCtx, .window = args->window, .change = args->change);
    }
    else if ((args->change->type == GUI_PREFERENCE_KEYED) || (args->change->type == GUI_PREFERENCE_UNKEYED))
    {
        EMBED_CALL(window_preference_keyed, GuiWindowCtx, .window = args->window, .change = args->change,
                   .on = args->change->type == GUI_PREFERENCE_KEYED);
    }
    else if (args->change->type == GUI_PREFERENCE_CLOSED)
    {
        // Preferences closed itself: it stays closed, and a toggle would open it again
        args->window->preferences.displayed = 0;
        args->window->preferences.entering = 0;
    }
    else if (args->change->type == GUI_PREFERENCE_STEPPED)
    {
        window_preference_step(args);
    }
    else if (args->change->type == GUI_PREFERENCE_TYPED)
    {
        window_preference_typed(args);
    }
    else if (args->change->type == GUI_PREFERENCE_PALETTE)
    {
        window_palette_choose(args);
    }
    else if ((args->change->type == GUI_PREFERENCE_COLORED) && (args->window->preferences.palette_chosen != 0u))
    {
        window_plugin_color_set(args);
    }
    else if ((args->change->type == GUI_PREFERENCE_COLORED) && (args->window->themes.cell != NULL) &&
             (args->window->theme_chosen < args->window->themes.count))
    {
        window_theme_colored(args);
    }
    else if (args->change->type == GUI_PREFERENCE_COLORED)
    {
        char name[GUI_PREFERENCES_TEXT];
        char key[GUI_PREFERENCES_TEXT + 16u];
        char value[GUI_PREFERENCES_TEXT];
        EMBED_CALL(gui_palette_at.name_name, GuiPaletteAtCfg, .palette = args->window->palette, .at = args->change->at,
                   .name = name, .size = sizeof(name));
        VerbaLinea line = {key, sizeof(key), 0ULL};
        mmgr_line_put(&line, GUI_WINDOW_COLOR_KEY);
        mmgr_line_put(&line, name);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(gui_palette_size_color.value_text, GuiPaletteSizeColorCfg, .color = args->change->color,
                   .text = value, .size = sizeof(value));
        EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = &args->window->palette_own,
                   .at = args->change->at, .color = args->change->color);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = value);
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = args->window, .on = 1);
    }
}

// the color of the palette's whose name follows `color.` in `key` set to the text `value`, where the text reads as a
// color other than the one located
EMBED_INLINE void window_color_apply(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const unsigned int colors =
        EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = window->palette);
    for (unsigned int at = 0u; at < colors; at += 1u)
    {
        char name[GUI_PREFERENCES_TEXT];
        EMBED_CALL(gui_palette_at.name_name, GuiPaletteAtCfg, .palette = window->palette, .at = at, .name = name,
                   .size = sizeof(name));
        if (!cellul.eq(&(CatenaFinitaCfg){
                .src = name, .other = args->key + sizeof(GUI_WINDOW_COLOR_KEY) - 1u, .cap = sizeof(name)}))
        {
            continue;
        }
        const GuiColor current =
            EMBED_CALL(gui_palette_at.name_color, GuiPaletteAtCfg, .palette = window->palette, .at = at);
        GuiColor color = 0u;
        if (EMBED_CALL(gui_palette_text.value_read, GuiPaletteTextCfg, .text_read = args->value,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = GUI_PREFERENCES_TEXT}),
                       .current = current, .color_pointer = &color) &&
            (color != current))
        {
            EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = &window->palette_own, .at = at,
                       .color = color);
        }
        return;
    }
}

// The setting `key` at the text `value` taken into what the window draws with. These are the zoom, the bar's and the
// editor's opacity, and less motion. Then a color of `color.`, and a command's own keys of `keys.`. The key of any
// other setting is the CLI's alone and changes nothing here
EMBED_INLINE void window_setting_apply(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_ZOOM_KEY))
    {
        unsigned int zoom_percent = 0u;
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = args->value, .percent_out = &zoom_percent);
        (void)EMBED_CALL(gui_preferences.preference_zoom_step, GuiPreferencesCfg, .percent = zoom_percent,
                         .step_pointer = &values->zoom_step);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_BAR_KEY))
    {
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = args->value, .percent_out = &values->bar_percent);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_EDITOR_KEY))
    {
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = args->value, .percent_out = &values->editor_percent);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_REDUCE_KEY))
    {
        window->motion_saved = cellul.eq(&(CatenaFinitaCfg){.src = args->value, .other = "true", .cap = 8ULL});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_LATTICE_KEY))
    {
        // the lattice's clock stays still while the setting is on, and the dots stay where the setting found them
        window->lattice_frozen = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
        EMBED_CALL(window_motion_layout, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_STICKY_KEY))
    {
        cli_view_sticky_set(&(CliViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FUZZY_KEY))
    {
        cli_quick_fuzzy_set(&(CliQuickCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_COLUMN_KEY))
    {
        s_column_mode = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
        window->editor.column = s_column_mode;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SMOOTH_KEY))
    {
        window->scroll_smooth = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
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
        window->autohide_wanted = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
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
        const unsigned long long columns = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = args->value,
                                                      .at = 0ULL, .size = size, .end = &end);
        cli_view_fill_set(&(CliViewAtCfg){.columns = ((size != 0ULL) && (end == size)) ? columns : 0ULL});
    }
    else if (cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = GUI_WINDOW_COLOR_KEY, .cap = 64ULL}))
    {
        EMBED_CALL(window_color_apply, GuiWindowCtx, .window = window, .key = args->key, .value = args->value);
    }
    else if (cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = GUI_WINDOW_KEYS_KEY, .cap = 64ULL}))
    {
        cli_commands_keys_own(
            &(CliMenusCfg){.command = args->key + sizeof(GUI_WINDOW_KEYS_KEY) - 1u, .keys = args->value});
    }
}

// The themes: the entry's list in the window's cell, and the theme chosen drawn over the scheme's colors and the color
// settings. Then the theme commands, a Colors edit written into the chosen theme, and the chosen theme's icons for the
// explorer. Then the entry's key, the setting that names the chosen theme, and the max bytes the list writes to. Last,
// the max bytes of one theme, shared or read from the clipboard
#define GUI_WINDOW_THEMES_KEY "themes"
#define GUI_WINDOW_THEME_KEY "theme.dark"
#define GUI_WINDOW_THEMES_TEXT (1ULL << 19u)
#define GUI_WINDOW_THEME_TEXT (1ULL << 16u)

// the chosen theme's record read out of the themes' cell into the window's, where the reader chose one
EMBED_INLINE void window_theme_displayed_read(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (window->theme_chosen < window->themes.count)
    {
        (void)EMBED_CALL(gui_themes_at.get, GuiThemesAtCfg, .themes = &window->themes, .at = window->theme_chosen,
                         .theme_out = &window->theme_displayed);
    }
}

// the chosen theme, NULL for the scheme's own colors
EMBED_INLINE const GuiTheme *window_theme_displayed(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    return ((window->themes.cell != NULL) && (window->theme_chosen < window->themes.count)) ? &window->theme_displayed
                                                                                            : NULL;
}

// the place of the palette's color named `name`, the count where none is
EMBED_INLINE unsigned int window_palette_place(const GuiWindowCtx *args)
{
    const unsigned int colors =
        EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = args->window->palette);
    for (unsigned int at = 0u; at < colors; at += 1u)
    {
        char named[GUI_PREFERENCES_TEXT];
        EMBED_CALL(gui_palette_at.name_name, GuiPaletteAtCfg, .palette = args->window->palette, .at = at, .name = named,
                   .size = sizeof(named));
        if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->name, .cap = sizeof(named)}))
        {
            return at;
        }
    }
    return colors;
}

// the row of Preferences whose key is `key` given the value `value`, where one is
EMBED_INLINE void window_preference_row_value(const GuiWindowCtx *args)
{
    GuiPreferenceValues *const values = &args->window->preference_values;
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
    args->window->preferences_pending = 1;
}

// The palette made anew: the scheme's colors and the displayed file's tokens. The color settings go over them, and the
// chosen theme's colors over those. Then the frame lays out again, and Preferences' chosen palette comes again from it.
// Last, the chosen theme's icons go to the explorer
EMBED_INLINE void window_palette_rebuild(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    EMBED_CALL(window_theme_displayed_read, GuiWindowCtx, .window = window);
    char tokens_key[CLI_PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = tokens_key, .src = window->tokens_key, .bytes = sizeof(tokens_key)});
    EMBED_CALL(gui_palette_scheme.own_init, GuiPaletteCfg, .own = &window->palette_own, .scheme = GUI_SCHEME_DARK);
    window->tokens_key[0] = '\0';
    EMBED_CALL(window_tokens_load, GuiWindowCtx, .window = window, .key = tokens_key);
    // the color settings read out of orior's folder for this call, and given back before it returns
    CliStateEntries entries = {NULL, g_cli_view_owner, 0u};
    char folder[CLI_PATH_MAX_LEN];
    if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        entries = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_cli_view_owner});
    }
    for (unsigned int each = 0u; each < entries.count; each += 1u)
    {
        char key[CLI_NAME_MAX_LEN];
        char value[GUI_PREFERENCES_TEXT];
        if ((cli_state_entry_key(
                 &(CliStateEntryCfg){.entries = &entries, .at = each, .out = key, .capacity = sizeof(key)}) != NULL) &&
            cellul.starts(&(CatenaFinitaCfg){.src = key, .other = GUI_WINDOW_COLOR_KEY, .cap = 64ULL}) &&
            (cli_state_entry_text(&(CliStateEntryCfg){
                 .entries = &entries, .at = each, .out = value, .capacity = sizeof(value)}) != NULL))
        {
            EMBED_CALL(window_color_apply, GuiWindowCtx, .window = window, .key = key, .value = value);
        }
    }
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    for (unsigned int at = 0u; (theme != NULL) && (at < theme->colors); at += 1u)
    {
        const unsigned int place =
            EMBED_CALL(window_palette_place, GuiWindowCtx, .window = window, .name = theme->color[at].name);
        if (place < EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = window->palette))
        {
            EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = &window->palette_own, .at = place,
                       .color = theme->color[at].color);
        }
    }
    if (window->preferences.palette_chosen != 0u)
    {
        const GuiPreferenceChange chosen = {.at = window->preferences.palette_chosen};
        EMBED_CALL(window_palette_choose, GuiWindowCtx, .window = window, .change = &chosen);
    }
    EMBED_CALL(gui_explorer_theme.set, GuiExplorerThemeCfg, .theme_read = theme);
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
}

// the themes written to the entry in orior's folder
EMBED_INLINE void window_themes_save(const GuiWindowCtx *args)
{
    PlatformText out;
    platform_text_begun(&out, GUI_WINDOW_THEMES_TEXT, platform_place_g_cli_view_owner, PLATFORM_TIER_TEMPORARY);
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
    GuiWindow *const window = args->window;
    window->theme_chosen = (args->at < window->themes.count) ? args->at : window->themes.count;
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    const char *const name = (theme != NULL) ? theme->name : GUI_THEME_BASE_NAME;
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_THEME_KEY, .value = name);
    EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window = window, .key = GUI_WINDOW_THEME_KEY, .value = name);
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
}

// the themes read from the entries, and the one the setting names chosen, as the window starts
EMBED_INLINE void window_themes_read(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    // the themes' text read out of the entries' cell into a cell of this call
    const unsigned long long size =
        cli_state_entry_size(&(CliStateEntryCfg){.entries = args->entries, .key = GUI_WINDOW_THEMES_KEY});
    char *const text_cell = ((size != CLI_STATE_NONE) && (size < GUI_WINDOW_THEMES_TEXT))
                                ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_view_owner)
                                : NULL;
    const char *const text =
        (text_cell != NULL)
            ? cli_state_entry_value(&(CliStateEntryCfg){
                  .entries = args->entries, .key = GUI_WINDOW_THEMES_KEY, .out = text_cell, .capacity = size + 1ULL})
            : NULL;
    EMBED_CALL(gui_themes_text_table.read, GuiThemesTextCfg, .themes = &window->themes, .text = text,
               .size = (text != NULL) ? size : 0ULL, .owner = g_cli_view_owner);
    g_platform_guard->persistent_buf_release(text_cell, g_cli_view_owner);
    char chosen_text[CLI_NAME_MAX_LEN];
    const char *const chosen = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = args->entries, .key = GUI_WINDOW_THEME_KEY, .out = chosen_text, .capacity = sizeof(chosen_text)});
    window->theme_chosen = (chosen != NULL) ? EMBED_CALL(gui_themes_name.find, GuiThemesNameCfg,
                                                         .themes_read = &window->themes, .name = chosen)
                                            : window->themes.count;
    const GuiTheme *const theme = EMBED_CALL(window_theme_displayed, GuiWindowCtx, .window_read = window);
    EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window = window, .key = GUI_WINDOW_THEME_KEY,
               .value = (theme != NULL) ? theme->name : GUI_THEME_BASE_NAME);
    if (theme != NULL)
    {
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    }
}

// a theme of the reader's to change: the chosen one, else a new one from the scheme's colors, chosen: its place
EMBED_INLINE unsigned int window_theme_own(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
EMBED_INLINE void window_theme_colored(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char name[GUI_PREFERENCES_TEXT];
    EMBED_CALL(gui_palette_at.name_name, GuiPaletteAtCfg, .palette = window->palette, .at = args->change->at,
               .name = name, .size = sizeof(name));
    EMBED_CALL(gui_themes_at_color.color_set, GuiThemesAtColorCfg, .themes = &window->themes,
               .at = window->theme_chosen, .name = name, .color = args->change->color, .on = 1);
    EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = &window->palette_own, .at = args->change->at,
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
    mmgr_line_put(&line, args->key);
    mmgr_line_put(&line, args->name);
    mmgr_line_ch(&line, '.');
    (void)mmgr_line_finish(&line);
    cli_notice_post(&(CliNoticesCfg){.text = said, .failed = 1});
}

// theme-choose: the scheme's own colors by its name, or a theme by its name: 1, or 0 where none has the name
EMBED_INLINE int window_theme_chosen_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
        EMBED_CALL(window_theme_unnamed, GuiWindowCtx, .key = "No theme is named ", .name = name);
        return 0;
    }
    EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = at);
    return 1;
}

// theme-new: a theme from the one displayed, or from the scheme's colors, under a free name, chosen: 1, or 0 where the
// themes are full
EMBED_INLINE int window_theme_new_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
        cli_notice_post(&(CliNoticesCfg){.text = "The theme list is full.", .failed = 1});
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
    GuiWindow *const window = args->window;
    char *const cell =
        g_platform_guard->temporary_buf_alloc(GUI_WINDOW_THEME_TEXT + sizeof(GuiTheme), g_cli_view_owner);
    if (cell == NULL)
    {
        return 0;
    }
    GuiTheme *const read = (GuiTheme *)(void *)(cell + GUI_WINDOW_THEME_TEXT);
    VerbaLinea text = mmgr_line_over(cell, GUI_WINDOW_THEME_TEXT);
    (void)cli_clipboard_text_read(&(CliCtx){.text_verba_linea_pointer = &text});
    const unsigned long long length = mmgr_line_finish(&text);
    int taken = EMBED_CALL(gui_theme_text_table.read, GuiThemeTextCfg, .text = cell, .size = length, .theme_out = read,
                           .owner = g_cli_view_owner);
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
            if (place < EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = window->palette))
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
        if (taken)
        {
            EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
            EMBED_CALL(window_theme_choose, GuiWindowCtx, .window = window, .at = at);
        }
    }
    else
    {
        cli_notice_post(&(CliNoticesCfg){.text = "The clipboard does not contain a theme.", .failed = 1});
    }
    g_platform_guard->persistent_buf_release(cell, g_cli_view_owner);
    return taken;
}

// theme-export: the theme displayed, or the scheme's own, as text on the clipboard
EMBED_INLINE void window_theme_export_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char *const cell =
        g_platform_guard->temporary_buf_alloc(GUI_WINDOW_THEME_TEXT + sizeof(GuiTheme), g_cli_view_owner);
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
    g_platform_guard->persistent_buf_release(cell, g_cli_view_owner);
}

// theme-color <name> [color]: the palette's color `name` set to the color, or put back to the scheme's where the words
// give no color. It goes into the chosen theme where one is, else into the color's setting. Returns 1, or 0 where no
// color has the name or the value is no color
EMBED_INLINE int window_theme_color_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = (args->count != 0u) ? args->words[0] : "";
    const unsigned int place = EMBED_CALL(window_palette_place, GuiWindowCtx, .window = window, .name = name);
    if (place == EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = window->palette))
    {
        EMBED_CALL(window_theme_unnamed, GuiWindowCtx, .key = "No color is named ", .name = name);
        return 0;
    }
    const char *const value = (args->count > 1u) ? args->words[1] : "";
    GuiColor color = EMBED_CALL(gui_palette_at.name_color, GuiPaletteAtCfg, .palette = window->palette, .at = place);
    if ((value[0] != '\0') &&
        !EMBED_CALL(gui_palette_text.value_read, GuiPaletteTextCfg, .text_read = value,
                    .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = GUI_PREFERENCES_TEXT}),
                    .current = color, .color_pointer = &color))
    {
        EMBED_CALL(window_theme_unnamed, GuiWindowCtx, .key = "No color reads as ", .name = value);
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
        mmgr_line_put(&line, GUI_WINDOW_COLOR_KEY);
        mmgr_line_put(&line, name);
        (void)mmgr_line_finish(&line);
        char text[GUI_PREFERENCES_TEXT];
        EMBED_CALL(gui_palette_size_color.value_text, GuiPaletteSizeColorCfg, .color = color, .text = text,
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
        const GuiPalette *const scheme =
            EMBED_CALL(gui_palette_scheme.palette, GuiPaletteCfg, .scheme = GUI_SCHEME_DARK);
        if (place < EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = scheme))
        {
            EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = &window->palette_own, .at = place,
                       .color = EMBED_CALL(gui_palette_at.name_color, GuiPaletteAtCfg, .palette = scheme, .at = place));
            EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
        }
    }
    return 1;
}

// whether `name` is one of the theme commands the window runs
EMBED_INLINE int window_theme_is(const GuiWindowCtx *args)
{
    static const char *const s_theme_commands[] = {"theme-choose", "theme-new",    "theme-delete",
                                                   "theme-rename", "theme-export", "theme-import",
                                                   "theme-color",  "theme-icon",   "theme-icon-remove"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_theme_commands,
                      .count = sizeof(s_theme_commands) / sizeof(s_theme_commands[0]));
}

// the theme commands with their `words`, `count` of them: 1 where the command ran, 0 where the window refused it with
// a notice of why
EMBED_INLINE int window_theme_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
            cli_notice_post(&(CliNoticesCfg){.text = "Type a file name pattern for the icon.", .failed = 1});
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
    // the rest change the theme displayed, and the scheme's own colors are no theme of the reader's
    if (window->theme_chosen >= window->themes.count)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = GUI_THEME_BASE_NAME " is the scheme's own colors; choose or make a theme first.", .failed = 1});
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
    // theme-icon-remove
    EMBED_CALL(gui_themes_at_icon.icon_remove, GuiThemesAtIconCfg, .themes = &window->themes,
               .at = window->theme_chosen, .pattern = (args->count != 0u) ? args->words[0] : "");
    EMBED_CALL(window_themes_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_theme_displayed_read, GuiWindowCtx, .window = window);
    window->pending = 1;
    return 1;
}

// whether a setting's text, `true` or `on`, switches on
EMBED_INLINE int window_setting_on(const GuiWindowCtx *args)
{
    return (args->value != NULL) && (EMBED_CALL(window_is, GuiWindowCtx, .name = args->value, .key = "true") ||
                                     EMBED_CALL(window_is, GuiWindowCtx, .name = args->value, .key = "on"));
}

// The View menu's switches and tool views. A switch takes `on` or `off` as its word, and turns from where it is
// without one. It goes into its setting and takes effect at once. A tool view opens the side_menu tool it names. It
// closes the tool where the tool shows.
//
// The place of the side_menu tool named `name`, the count where none is
EMBED_INLINE unsigned int window_tool_named(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < g_gui_tools_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = args->name, .cap = 32ULL}))
        {
            return at;
        }
    }
    return g_gui_tools_count;
}

// the switch's next state from its word and where it is `on`
EMBED_INLINE int window_switch_next(const GuiWindowCtx *args)
{
    const char *const first_word = (args->count != 0u) ? args->words[0] : "";
    const int turn_on = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "on");
    const int turn_off = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "off");
    return turn_on || (!turn_off && !args->on);
}

// whether `name` is one of the View menu's commands the window runs here
EMBED_INLINE int window_view_is(const GuiWindowCtx *args)
{
    static const char *const s_view_switches[] = {"sticky-scroll", "smooth-scroll", "whitespace",      "auto-collapse",
                                                  "margin-line",   "profile-view",  "containers-view", "database-view",
                                                  "comms-view",    "pane-open",     "pane-show"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_view_switches,
                      .count = sizeof(s_view_switches) / sizeof(s_view_switches[0]));
}

// the View menu's commands with their `words`, `count` of them: 1 where one ran, 0 where `name` is none of them
EMBED_INLINE int window_view_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "sticky-scroll"))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = cli_view_sticky());
        cli_view_sticky_set(&(CliViewAtCfg){.on = on});
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_STICKY_KEY, .value = on ? "true" : "false");
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "smooth-scroll"))
    {
        window->scroll_smooth = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                           .on = window->scroll_smooth);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_SMOOTH_KEY,
                   .value = window->scroll_smooth ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "whitespace"))
    {
        window->editor.whitespace = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                               .count = args->count, .on = window->editor.whitespace);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_WHITESPACE_KEY,
                   .value = window->editor.whitespace ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "margin-line"))
    {
        window->editor.margin_line = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                                .count = args->count, .on = window->editor.margin_line);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_MARGIN_KEY,
                   .value = window->editor.margin_line ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "auto-collapse"))
    {
        window->autohide_wanted = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                             .count = args->count, .on = window->autohide_wanted);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_PANES_AUTO_KEY,
                   .value = window->autohide_wanted ? "true" : "false");
        // the claim follows the switch at once: let go where it is off, made where the editor has the keys
        EMBED_CALL(window_autohide, GuiWindowCtx, .window = window, .on = window->editing);
        return 1;
    }
    // A tool by its name, the first word. Open a Pane shows it, and Show or Hide a Pane turns it as the second word
    // asks. A tool that already is as asked stays
    const int open = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "pane-open");
    if (open || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "pane-show"))
    {
        const unsigned int named = (args->count != 0u)
                                       ? EMBED_CALL(window_tool_named, GuiWindowCtx, .name = args->words[0])
                                       : g_gui_tools_count;
        if (args->count == 0u)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        if ((named == g_gui_tools_count) || g_gui_tools[named].menu)
        {
            cli_notice_post(&(CliNoticesCfg){.text = "Type the name of a tool window.", .failed = 1});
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
    // a tool view: the tool's name is before `-view`
    char tool[32];
    VerbaLinea line = {tool, sizeof(tool), 0ULL};
    mmgr_line_put_n(&line, name, cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 32ULL}) - sizeof("-view") + 1ULL);
    (void)mmgr_line_finish(&line);
    const unsigned int at = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = tool);
    if (at == g_gui_tools_count)
    {
        return 0;
    }
    EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
    return 1;
}

// The displayed view's file under the tree into `value_out`, sized for CLI_PATH_MAX_LEN, and its cursor's line from 0
// into `row`. 1, or 0 where the window shows no file's view
EMBED_INLINE int window_displayed_place(const GuiWindowCtx *args)
{
    const int displayed = cli_view_displayed();
    const CliViewFrame *const frame = args->window_read->editor.frame;
    // the view displayed is among the views where it is not negative
    if ((displayed < 0) || (frame == NULL) ||
        !cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = args->value_out}))
    {
        return 0;
    }
    *args->row_out = frame->cursor.line;
    return 1;
}

// The breakpoints' JSON written to the tree's file `name` where `on`, else read from it in place of the table's. 1, or
// 0 with why into `value_out`, sized for CLI_ERR_MSG_MAX_LEN. The text is in a cell of the temporary tier for this
// call alone
EMBED_INLINE int window_breakpoints_filed(const GuiWindowCtx *args)
{
    VerbaLinea err_msg = {args->value_out, CLI_ERR_MSG_MAX_LEN, 0ULL};
    const char *const root = cli_command_line_root();
    char full[CLI_PATH_MAX_LEN];
    if ((root == NULL) || !EMBED_CALL(cli_root_internal.inside, CliRootCtx, .root = root, .relative = args->name,
                                      .joined = full, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        return 0;
    }
    if (args->on)
    {
        // a quote can double each text, and each breakpoint and file has its own marks
        const unsigned long long one =
            (2ULL * (CLI_PATH_MAX_LEN + CLI_BREAKPOINT_CONDITION + CLI_BREAKPOINT_HITS + CLI_BREAKPOINT_LOG)) + 96ULL;
        const unsigned long long bytes = ((unsigned long long)cli_breakpoints_count() * one) + 16ULL;
        char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_view_owner);
        VerbaLinea json = {text, bytes, 0ULL};
        if (text != NULL)
        {
            EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &json);
        }
        const unsigned long long length = (text != NULL) ? mmgr_line_finish(&json) : 0ULL;
        const int written =
            (length != 0ULL) && EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                           .path = full, .bytes = text, .size = length);
        g_platform_guard->persistent_buf_release(text, g_cli_view_owner);
        if (!written)
        {
            mmgr_line_put(&err_msg, args->name);
            mmgr_line_put(&err_msg, ": cannot write it");
            (void)mmgr_line_finish(&err_msg);
        }
        return written;
    }
    unsigned long long size = 0ULL;
    // the file's bytes read as its text
    char *const text = (char *)EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = full, .size_pointer = &size,
                                          .owner = g_cli_view_owner);
    const int read = (text != NULL) && EMBED_CALL(cli_breakpoints.read, CliBreakpointsCfg, .text = text, .size = size,
                                                  .err_msg = &err_msg);
    if ((text == NULL) && (err_msg.at == 0ULL))
    {
        mmgr_line_put(&err_msg, args->name);
        mmgr_line_put(&err_msg, ": cannot read it");
    }
    (void)mmgr_line_finish(&err_msg);
    g_platform_guard->persistent_buf_release(text, g_cli_view_owner);
    return read;
}

// The breakpoint commands with their `words`, `count` of them. Toggle Breakpoint turns one at the cursor's line. Edit
// Breakpoint and Add Message Breakpoint set one at a file's line, counted from 1, with its condition, hit count and
// message. Remove Breakpoint takes one out. Export and Import Breakpoints write and read their JSON at a file of the
// tree, breakpoints.json at its top where the words name none. 1 where `name` is one of them
EMBED_INLINE int window_breakpoint_run(const GuiWindowCtx *args)
{
    const char *const name = args->name;
    const char *const *const words = args->words;
    const unsigned int count = args->count;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int done = 1;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint"))
    {
        char path[CLI_PATH_MAX_LEN];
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
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-message") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-remove"))
    {
        const char *stop = NULL;
        const unsigned long long line =
            (count >= 2u) ? cellul.to_ulong(&(TransfiguroCfg){.src = words[1], .end = &stop}) : 0ULL;
        const int placed = (stop != NULL) && (stop != words[1]) && (line > 0ULL);
        if (!placed)
        {
            cli_notice_post(
                &(CliNoticesCfg){.text = "Type the file path and the line number. The first line is 1.", .failed = 1});
            return 1;
        }
        // the words' line counts from 1, and a line of a file is far inside what an unsigned int counts
        const unsigned int at = (unsigned int)(line - 1ULL);
        const int message = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-message");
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
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot set the breakpoint.", .failed = 1});
    }
    args->window->pending = 1;
    return 1;
}

// The file `name` of the tree, or the displayed view's where it is NULL, debugged in a session of its language. The
// session stops at the tree's breakpoints, and its events go to the Debug pane, which shows. A notice tells why a
// session did not start. The request's JSON is in a cell of the temporary tier for this call alone
EMBED_INLINE void window_debug_started(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char path[CLI_PATH_MAX_LEN];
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
        cli_notice_post(&(CliNoticesCfg){.text = "Open a file to debug.", .failed = 1});
        return;
    }
    char language[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = path,
                    .id_out = language))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "No plugin supports the language of this file.", .failed = 1});
        return;
    }
    // the breakpoints' JSON and the request around it: a quote can double each text
    const unsigned long long one =
        (2ULL * (CLI_PATH_MAX_LEN + CLI_BREAKPOINT_CONDITION + CLI_BREAKPOINT_HITS + CLI_BREAKPOINT_LOG)) + 96ULL;
    const unsigned long long bytes =
        ((unsigned long long)cli_breakpoints_count() * one) + (2ULL * CLI_PATH_MAX_LEN) + 256ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_view_owner);
    if (text == NULL)
    {
        return;
    }
    VerbaLinea request = {text, bytes, 0ULL};
    mmgr_line_put(&request, "{\"start\":{\"type\":\"file\",\"path\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &request, .text = path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)}));
    mmgr_line_put(&request, ",\"language\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &request, .text = language,
               .length = cellul.len(&(CatenaFinitaCfg){.src = language, .cap = sizeof(language)}));
    mmgr_line_put(&request, "},\"options\":{\"breakpoints\":");
    EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &request);
    mmgr_line_put(&request, "}}");
    const unsigned long long length = mmgr_line_finish(&request);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char started[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea out = {started, sizeof(started), 0ULL};
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = (length != 0ULL)
                                  ? EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = text, .size = length, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_view_owner)
                                  : CLI_JSON_NONE;
    const int begun =
        (root != CLI_JSON_NONE) &&
        EMBED_CALL(cli_debug_root.start, CliDebugRootCfg, .root = cli_command_line_root(), .json = &json,
                   .start = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                       .object = root, .name = "start"),
                   .options = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                         .object = root, .name = "options"),
                   .sink = EMBED_CALL(cli_debug_pane_view.sink, CliDebugPaneViewCfg, .root = cli_command_line_root()),
                   .out = &out, .err_msg = &err_msg);
    g_platform_guard->persistent_buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    g_platform_guard->persistent_buf_release(text, g_cli_view_owner);
    if (!begun)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The debug session did not start.", .failed = 1});
        return;
    }
    // the Debug pane shown at the work's foot where it is not
    const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "debug");
    // the tools are fewer than an int counts
    if ((tool < g_gui_tools_count) && (window->side_menu.foot != (int)tool))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
    }
    window->pending = 1;
}

// The marked files' commands with their `words`, `count` of them. Mark File turns the displayed file's mark, and the
// tab's Mark File its file's. Move Up and Let Go move or let go a file's mark. Marked File 1 to 9 open the file at that
// place. Marked Files lists the marks in a menu at the editor's top, a row each, which opens its file. 1 where `name`
// is one of them
EMBED_INLINE int window_marks_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : NULL;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-file") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-mark"))
    {
        const int named = (first != NULL) || EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window,
                                                        .value_out = path, .row_out = &row);
        if (named && (EMBED_CALL(cli_marks.toggle, CliMarksCfg, .path = (first != NULL) ? first : path,
                                 .err_msg = &err_msg) < 0))
        {
            cli_notice_post(&(CliNoticesCfg){
                .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot mark the file.", .failed = 1});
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
    if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "mark-", .cap = CLI_LABEL_MAX_LEN}) &&
        (name[5] >= '1') && (name[5] <= '9') && (name[6] == '\0'))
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
        cli_notice_post(&(CliNoticesCfg){.text = "The list of marked files is empty.", .failed = 0});
        return 1;
    }
    cli_menus_own_begin();
    for (unsigned int at = 0u; EMBED_CALL(cli_marks.at, CliMarksCfg, .at = at, .path_out = path); at += 1u)
    {
        // the row's label is its place, counted from 1, then its path
        char label[CLI_PATH_MAX_LEN + 8u];
        VerbaLinea line = {label, sizeof(label), 0ULL};
        mmgr_line_decimal(&line, at + 1u, 1u);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, path);
        (void)mmgr_line_finish(&line);
        cli_menus_own_row(&(CliMenusCfg){.item = &(CliItem){label, "file-open", "", path, "", "", 0, 0, 0, 0, 0u}});
    }
    cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                      .count = cli_menus_own_count(),
                                      .place = CLI_MENU_PLACE_POINT,
                                      .x = window->frame.editor.x,
                                      .y = window->frame.editor.y});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    return 1;
}

// Print and Print Here for the displayed file. Print opens the print's form over the editor, its path the file's own
// with .pdf after it where the form has none. Print Here prints with the form's settings, and a notice tells where the
// PDF went or why it failed. 1 where `name` is one of them
EMBED_INLINE int window_print_run(const GuiWindowCtx *args)
{
    const int here = EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "print-here");
    if (!here && !EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "print"))
    {
        return 0;
    }
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if ((key == NULL) || !EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = args->window,
                                     .value_out = path, .row_out = &row))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "Open a file to print.", .failed = 1});
        return 1;
    }
    char whole[CLI_PATH_MAX_LEN];
    VerbaLinea pdf = {whole, sizeof(whole), 0ULL};
    mmgr_line_put(&pdf, (cli_command_line_root() != NULL) ? cli_command_line_root() : "");
    mmgr_line_ch(&pdf, '/');
    mmgr_line_put(&pdf, path);
    mmgr_line_put(&pdf, ".pdf");
    EMBED_CALL(gui_printform_set, GuiPrintformCfg, .key = key, .title = path,
               .path = (mmgr_line_finish(&pdf) != 0ULL) ? whole : NULL);
    if (!here)
    {
        EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &s_work, .table = &gui_printform_table,
                   .frame = &args->window->frame);
        return 1;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int printed = EMBED_CALL(gui_printform_print, GuiPrintformCfg, .err_msg = &err_msg);
    cli_notice_post(
        &(CliNoticesCfg){.text = printed ? whole : ((mmgr_line_finish(&err_msg) != 0ULL) ? why : "The print failed."),
                         .failed = !printed});
    return 1;
}

// whether `name` is a command that the quick open reads, each with the box it opens
EMBED_INLINE int window_quick_is(const GuiWindowCtx *args)
{
    static const char *const s_quick_commands[] = {"palette",           "file",        "symbol", "line", "symbol-tree",
                                                   "search-everywhere", "recent-files"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_quick_commands,
                      .count = sizeof(s_quick_commands) / sizeof(s_quick_commands[0]));
}

// Line History's history of the displayed view's file, NULL while the switch is off. It is a cell of the persistent
// tier, unzeroed, because it lives across frames while the switch is on, and no caller holds it. Then the key of the
// view the history is for, empty where the next step reads it again
static CliLineHistory *s_line_history;
static char s_line_history_key[CLI_NAME_MAX_LEN];

// Line History turned `on` or off. Off gives the history's cells back. On takes the history's cell, and the next step
// fills it. 1, or 0 where the cellblock cannot meet the cell
EMBED_INLINE int window_line_history_set(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    window->editor.history = NULL;
    s_line_history_key[0] = '\0';
    if (!args->on)
    {
        if (s_line_history != NULL)
        {
            EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &s_line_history->text);
            g_platform_guard->persistent_buf_release(s_line_history, g_cli_view_owner);
        }
        s_line_history = NULL;
        return 1;
    }
    if (s_line_history == NULL)
    {
        s_line_history = g_platform_guard->persistent_buf_alloc(sizeof(*s_line_history), g_cli_view_owner);
        if (s_line_history == NULL)
        {
            return 0;
        }
        s_line_history->text = (CliGitText){0};
    }
    return 1;
}

// The file's path under the tree, and whether git read its history
typedef struct
{
    const char *path;
    int read;
} WindowLineHistoryRead;

// The view's whole text, as the editor holds it, read by git into Line History's history. A file that git cannot read
// has none, and a notice tells why
static void window_line_history_text(const CliEachTextLengthCfg *args)
{
    WindowLineHistoryRead *const read = args->context;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    read->read = EMBED_CALL(cli_git_length.line_history, CliGitLengthCfg, .root = cli_command_line_root(),
                            .file = read->path, .text_text = args->text, .length = args->length,
                            .found_line_history_pointer = s_line_history, .err_msg = &err_msg);
    if (!read->read && (mmgr_line_finish(&err_msg) != 0ULL))
    {
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
    }
}

// The formatter's line width of the editor's file read again where the file is not the one it is for. The file's
// language comes from its extension, and the width from the project's settings for that language's formatter. A file
// with no formatter, or no file, has no width
EMBED_INLINE void window_margin_step(const GuiWindowCtx *args)
{
    static char s_margin_path[CLI_PATH_MAX_LEN];
    GuiEditor *const editor = &args->window->editor;
    const char *const path = (editor->path != NULL) ? editor->path : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = s_margin_path, .other = path, .cap = CLI_PATH_MAX_LEN}))
    {
        return;
    }
    VerbaLinea kept = {s_margin_path, sizeof(s_margin_path), 0ULL};
    mmgr_line_put(&kept, path);
    (void)mmgr_line_finish(&kept);
    editor->margin = 0u;
    const char *const root = cli_command_line_root();
    if ((path[0] == '\0') || (root == NULL))
    {
        return;
    }
    char full[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = path, .joined = full);
    char language[CLI_NAME_MAX_LEN];
    unsigned int width = 0u;
    if (EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = full, .id = language) &&
        EMBED_CALL(cli_format_path_language.width, CliFormatPathLanguageCfg, .path = full, .language = language,
                   .width = &width))
    {
        editor->margin = width;
    }
    args->window->pending = 1;
}

// Line History's history read again where the displayed view is not the one it is for
EMBED_INLINE void window_line_history_step(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if ((s_line_history == NULL) || (key == NULL) ||
        cellul.eq(&(CatenaFinitaCfg){.src = key, .other = s_line_history_key, .cap = CLI_NAME_MAX_LEN}))
    {
        window->editor.history = (key == NULL) ? NULL : window->editor.history;
        return;
    }
    VerbaLinea kept = {s_line_history_key, sizeof(s_line_history_key), 0ULL};
    mmgr_line_put(&kept, key);
    (void)mmgr_line_finish(&kept);
    window->editor.history = NULL;
    window->pending = 1;
    char path[CLI_PATH_MAX_LEN];
    // the view displayed is among the views
    if (!cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)cli_view_displayed(), .path_out = path}))
    {
        return;
    }
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &s_line_history->text);
    WindowLineHistoryRead read = {path, 0};
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = key, .each = window_line_history_text,
                     .context = &read);
    window->editor.history = read.read ? s_line_history : NULL;
}

// Whether `name` is one of the File menu's commands. They make a folder or a repository in the tree, and open a folder
// or a cloned repository in a window of its own. They begin a project from a template, and keep the tree as one. Then
// come the trust question, and auto save as a switch and setting. Then the plugins read again and the tree's
// environment set. Last, a file or a folder from another place added beside the tree, or taken away
EMBED_INLINE int window_file_is(const GuiWindowCtx *args)
{
    static const char *const s_file_commands[] = {
        "create-file", "create-folder",      "create-repository", "open-file",
        "open-folder", "open-folder-window", "create-project",    "retain-template",
        "trust-tree",  "auto-save",          "auto-save-after",   "format-on-save",
        "trim",        "final-newline",      "reload-plugins",    "environment",
        "open-remote", "open-repository",    "add-file",          "add-folder",
        "file-remove", "open-workspace"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_file_commands,
                      .count = sizeof(s_file_commands) / sizeof(s_file_commands[0]));
}

// the path `name` as a whole path into `value_out`, sized CLI_PATH_MAX_LEN: as it is where it starts at a root, else
// under the tree's top
EMBED_INLINE void window_path_whole(const GuiWindowCtx *args)
{
    const char *const name = args->name;
    const int whole = EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = name) != 0ULL;
    VerbaLinea line = {args->value_out, CLI_PATH_MAX_LEN, 0ULL};
    if (!whole)
    {
        mmgr_line_put(&line, cli_command_line_root());
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
}

// a notice of `key` with `name` after it, a failure where `on` is 1
EMBED_INLINE void window_joined_notice(const GuiWindowCtx *args)
{
    char said[CLI_ERR_MSG_MAX_LEN + 64u];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    mmgr_line_put(&line, args->key);
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    cli_notice_post(&(CliNoticesCfg){.text = said, .failed = args->on});
}

// a notice of the failure `key` with why, `name`, after it
EMBED_INLINE void window_failed_notice(const GuiWindowCtx *args)
{
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = args->key, .name = args->name, .on = 1);
}

// The folder `at` of the workspace file at `name`, a file in the .code-workspace form. That is the `path` of the item
// `at` of its `folders` array, a whole path or one from the file's own folder. It goes into `value_out`, sized for
// CLI_PATH_MAX_LEN. 1, or 0 where the file has no such folder
EMBED_INLINE int window_workspace_folder(const GuiWindowCtx *args)
{
    CliJson json;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int top =
        EMBED_CALL(cli_json_tree_err_msg.json_file_alloc, CliJsonTreeErrMsgCfg, .json = &json, .path = args->name,
                   .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_view_owner);
    const unsigned int folders = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                            .object = top, .name = "folders");
    const unsigned int item = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                         .json_read = &json, .array = folders, .index = args->at);
    unsigned long long length = 0ULL;
    const char *const path =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                      .object = item, .name = "path"),
                   .length_pointer = &length);
    char given[CLI_PATH_MAX_LEN];
    VerbaLinea given_line = {given, sizeof(given), 0ULL};
    if (path != NULL)
    {
        mmgr_line_put_n(&given_line, path, length);
    }
    int found = (path != NULL) && (length != 0ULL) && (mmgr_line_finish(&given_line) != 0ULL);
    g_platform_guard->persistent_buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    if (found)
    {
        VerbaLinea line = {args->value_out, CLI_PATH_MAX_LEN, 0ULL};
        // a path that is not whole starts at the workspace file's own folder, the file's path to its last separator
        if (EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = given) == 0ULL)
        {
            const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_PATH_MAX_LEN});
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
EMBED_INLINE void window_workspace_mounted(void)
{
    char workspace[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_WORKSPACE",
                    .value_out = workspace, .capacity = sizeof(workspace)) ||
        (workspace[0] == '\0'))
    {
        return;
    }
    char folder[CLI_PATH_MAX_LEN];
    for (unsigned int at = 1u;
         EMBED_CALL(window_workspace_folder, GuiWindowCtx, .name = workspace, .at = at, .value_out = folder); at += 1u)
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        char mounted[CLI_NAME_MAX_LEN];
        if (!EMBED_CALL(cli_path_err_msg_name_internal.mount, CliPathErrMsgNameCtx, .path = folder, .err_msg = &err_msg,
                        .name_out = mounted))
        {
            why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
            EMBED_CALL(window_failed_notice, GuiWindowCtx,
                       .key = "The window cannot add the workspace's folder: ", .name = why);
        }
    }
}

// This program started again on the tree at `name`, a window of its own. Where `value` is not NULL, it is the workspace
// file that the window reads its other folders from. 1, or 0 with a notice
EMBED_INLINE int window_folder_window_open(const GuiWindowCtx *args)
{
    char program[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_path_capacity_internal.program_own, CliPathCapacityCtx, .path_out = program,
                    .capacity_bytes = sizeof(program)))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "The window cannot find its executable file.", .failed = 1});
        return 0;
    }
    const char *const words[2] = {program, NULL};
    const PlatformSetting settings[2] = {{"ORIOR_ROOT", args->name}, {"ORIOR_WORKSPACE", args->value}};
    PlatformProgram spawned;
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .words = words, .folder = args->name,
                    .settings = settings, .count = (args->value != NULL) ? 2u : 1u, .detached = 1, .spawned = &spawned,
                    .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The window could not open: ", .name = why);
        return 0;
    }
    return 1;
}

// This program started again on the far tree that the first word names as `user@host:folder`, a window of its own in
// the remote mode. 1, or 0 with a notice
EMBED_INLINE int window_remote_window_open(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliLinkAddress address;
    if (args->count == 0u)
    {
        cli_notice_post(&(CliNoticesCfg){.text = "Type the remote folder as user@host:folder.", .failed = 1});
        return 0;
    }
    if (!EMBED_CALL(cli_link_text.address_parse, CliLinkTextCfg, .text = args->words[0], .address_out = &address,
                    .err_msg = &err_msg) ||
        (address.way != CLI_LINK_SSH))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "Type the remote folder as user@host:folder.", .failed = 1});
        return 0;
    }
    char program[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_path_capacity_internal.program_own, CliPathCapacityCtx, .path_out = program,
                    .capacity_bytes = sizeof(program)))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "The window cannot find its executable file.", .failed = 1});
        return 0;
    }
    const char *const words[2] = {program, NULL};
    const PlatformSetting settings[1] = {{"ORIOR_REMOTE", args->words[0]}};
    PlatformProgram spawned;
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .words = words, .settings = settings,
                    .count = 1u, .detached = 1, .spawned = &spawned, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The window could not open: ", .name = why);
        return 0;
    }
    return 1;
}

// the folder `name` picked by the reader where no word named one, into `value_out`: 1, or 0 where the reader chose none
EMBED_INLINE int window_folder_wanted(const GuiWindowCtx *args)
{
    if (args->count != 0u)
    {
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = args->words[0], .value_out = args->value_out);
        return 1;
    }
    return EMBED_CALL(cli_path_capacity_internal.file_pick, CliPathCapacityCtx, .path_out = args->value_out,
                      .capacity_bytes = CLI_PATH_MAX_LEN, .type = CLI_PICK_FOLDER);
}

// A file of orior's own outside the tree, at the whole path `name`, opened in a tab. The file goes beside the tree as a
// mount, and the tab opens it as `@` and the mount's name. A file mounted before keeps its name. The call posts a
// notice where it cannot mount the file
EMBED_INLINE void window_own_file_open(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char mounted[CLI_NAME_MAX_LEN + 1u];
    mounted[0] = '@';
    if (!EMBED_CALL(cli_path_err_msg_name_internal.mount, CliPathErrMsgNameCtx, .path = args->name, .err_msg = &err_msg,
                    .name_out = mounted + 1))
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The window cannot open the file: ", .name = why);
        return;
    }
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = mounted, .place = NULL);
}

// the states of the clone of File, Open, Repository: none, one that runs, one that ended with its repository, and one
// that ended with none
#define GUI_WINDOW_CLONE_IDLE 0u
#define GUI_WINDOW_CLONE_RUNNING 1u
#define GUI_WINDOW_CLONE_DONE 2u
#define GUI_WINDOW_CLONE_FAILED 3u

// The clone of File, Open, Repository, on a thread of its own: the address, and the folder that it clones into. Also
// why it failed, and its thread. The window's thread writes the rest only while the state is GUI_WINDOW_CLONE_IDLE. The
// clone's thread writes `why` and the state, and then wakes the window
typedef struct
{
    char url[CLI_PATH_MAX_LEN];
    char target[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    CliThread thread;
    EMBED_ALIGN(64) embed_atomic_u32 state;
} GuiWindowClone;

static GuiWindowClone s_clone;

// a line of the progress of git, which the window does not show
static void window_clone_line(const CliEachLineEndedCfg *args)
{
    (void)args;
}

// the clone run on its own thread, with its end stored and the window woken
static void window_clone_run(void *context)
{
    GuiWindowClone *const clone = (GuiWindowClone *)context;
    VerbaLinea err_msg = {clone->why, sizeof(clone->why), 0ULL};
    const int cloned = EMBED_CALL(cli_git_err_msg.clone, CliGitErrMsgCfg, .url = clone->url, .target = clone->target,
                                  .progress_line = window_clone_line, .context = NULL, .err_msg = &err_msg);
    clone->why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
    EMBED_ATOMIC_STORE(&clone->state, cloned ? GUI_WINDOW_CLONE_DONE : GUI_WINDOW_CLONE_FAILED);
    if (s_woken != NULL)
    {
        s_woken();
    }
}

// The repository at the address `name` cloned into its own folder under the repositories' folder of orior, and then
// opened in a window of its own. A clone made before opens as it is. The clone runs on a thread of its own, and
// window_clone_step opens it. 1, or 0 with a notice
EMBED_INLINE int window_clone_open(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_ATOMIC_LOAD(&s_clone.state) != GUI_WINDOW_CLONE_IDLE)
    {
        cli_notice_post(&(CliNoticesCfg){.text = "A clone runs. Wait for its end.", .failed = 1});
        return 0;
    }
    char parent[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_git_err_msg_folder.opened_parent, CliGitErrMsgFolderCfg, .folder = parent,
                    .err_msg = &err_msg) ||
        !EMBED_CALL(cli_git_err_msg_folder.clone_folder, CliGitErrMsgFolderCfg, .url = args->name, .parent = parent,
                    .folder = s_clone.target, .err_msg = &err_msg))
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The window cannot clone the repository: ", .name = why);
        return 0;
    }
    char git[CLI_PATH_MAX_LEN];
    VerbaLinea git_line = {git, sizeof(git), 0ULL};
    mmgr_line_put(&git_line, s_clone.target);
    mmgr_line_put(&git_line, "/.git");
    if ((mmgr_line_finish(&git_line) != 0ULL) &&
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git))
    {
        return EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = s_clone.target);
    }
    if (cellul.copy(&(CatenaFinitaCfg){.dst = s_clone.url, .src = args->name, .cap = sizeof(s_clone.url)}) == 0u)
    {
        cli_notice_post(&(CliNoticesCfg){.text = "The address of the repository is too long.", .failed = 1});
        return 0;
    }
    s_clone.thread = (CliThread){window_clone_run, &s_clone};
    // the state goes to running before the thread starts, and the thread's end stores the next state after this store
    EMBED_ATOMIC_STORE(&s_clone.state, GUI_WINDOW_CLONE_RUNNING);
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_clone.thread))
    {
        EMBED_ATOMIC_STORE(&s_clone.state, GUI_WINDOW_CLONE_IDLE);
        cli_notice_post(&(CliNoticesCfg){.text = "The clone could not start.", .failed = 1});
        return 0;
    }
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "The window clones the repository into ",
               .name = s_clone.target, .on = 0);
    return 1;
}

// the end of the clone taken on the window's thread: the repository opened in its own window, or why it failed
EMBED_INLINE void window_clone_step(void)
{
    const embed_u32 state = EMBED_ATOMIC_LOAD(&s_clone.state);
    if (state == GUI_WINDOW_CLONE_DONE)
    {
        (void)EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = s_clone.target);
        EMBED_ATOMIC_STORE(&s_clone.state, GUI_WINDOW_CLONE_IDLE);
    }
    else if (state == GUI_WINDOW_CLONE_FAILED)
    {
        EMBED_CALL(window_failed_notice, GuiWindowCtx,
                   .key = "The window cannot clone the repository: ", .name = s_clone.why);
        EMBED_ATOMIC_STORE(&s_clone.state, GUI_WINDOW_CLONE_IDLE);
    }
}

// the trust question asked in the dialog: Trust or Do not trust, the answer taken at the next tick
EMBED_INLINE int window_trust_ask(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    static const char *const s_labels[2] = {"Trust", "Do not trust"};
    int trusted = 0;
    const int answered = cli_trust_answer(&(CliTrustTreeCfg){.tree = cli_command_line_root(), .trusted = &trusted});
    const char *const body =
        !answered
            ? "Its tools run the project's own code as they read it: build scripts, procedural macros, JavaScript "
              "configurations and git hooks. Until you trust it, that code stays off."
        : trusted ? "You trust this project. Its code can run when its tools read it."
                  : "You do not trust this project. Its code does not run when its tools read it.";
    if (!EMBED_CALL(gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .window = window,
                    .owner = (window->preferences.displayed && window->preferences.focused) ? CLI_VIEW_PREFERENCES
                                                                                            : CLI_VIEW_MAIN,
                    .title = "Trust this project?", .body = body, .labels = s_labels, .count = 2u,
                    .preferred = (answered && !trusted) ? 1u : 0u, .held = 0, .error = 0))
    {
        return 0;
    }
    window->trust_asked = 1;
    return 1;
}

// The trust question's answer, taken once the dialog ends. Trust or Do not trust goes into the store for the tree, and
// a close stores nothing
EMBED_INLINE void window_trust_answered(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!window->trust_asked || (window->dialog_answer.type == GUI_DIALOG_NOTHING))
    {
        return;
    }
    const GuiDialogChange answer = window->dialog_answer;
    window->trust_asked = 0;
    window->dialog_answer = (GuiDialogChange){GUI_DIALOG_NOTHING, GUI_DIALOG_BUTTONS_MAX};
    if (answer.type != GUI_DIALOG_ANSWERED)
    {
        return;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_trust_folder.answer_set, CliTrustFolderCfg, .folder = cli_command_line_root(),
                    .trusted_value = answer.button == 0u, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The answer could not be retained: ", .name = why);
        return;
    }
    cli_notice_post(&(CliNoticesCfg){
        .text = (answer.button == 0u) ? "You trust this project." : "You do not trust this project.", .failed = 0});
    window->pending = 1;
}

// A script plugin's question of a right asked in the dialog: Allow or Do not allow. The window asks only while no
// dialog shows and no trust question waits. A dialog that does not open refuses the calls of that right
EMBED_INLINE void window_rights_ask(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (window->rights_asked || window->trust_asked || window->dialog.displayed)
    {
        return;
    }
    char title[CLI_NAME_MAX_LEN + 64u];
    char body[512];
    VerbaLinea titled = {title, sizeof(title), 0ULL};
    VerbaLinea bodied = {body, sizeof(body), 0ULL};
    if (!EMBED_CALL(cli_scripts_question_table.question, CliScriptsQuestionCfg, .title = &titled, .body = &bodied))
    {
        return;
    }
    (void)mmgr_line_finish(&titled);
    (void)mmgr_line_finish(&bodied);
    static const char *const s_labels[2] = {"Allow", "Do not allow"};
    window->rights_asked = EMBED_CALL(
        gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .window = window,
        .owner = (window->preferences.displayed && window->preferences.focused) ? CLI_VIEW_PREFERENCES : CLI_VIEW_MAIN,
        .title = title, .body = body, .labels = s_labels, .count = 2u, .preferred = 1u, .held = 0, .error = 0);
    if (!window->rights_asked)
    {
        EMBED_CALL(cli_scripts_question_table.answered, CliScriptsQuestionCfg, .answer = CLI_SCRIPTS_UNASKED);
    }
}

// The question's answer, taken once the dialog ends. Allow or Do not allow goes into the plugin's store, and a close
// stores nothing. Each call that waits on the right gets its answer
EMBED_INLINE void window_rights_answered(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!window->rights_asked || (window->dialog_answer.type == GUI_DIALOG_NOTHING))
    {
        return;
    }
    const GuiDialogChange answer = window->dialog_answer;
    window->rights_asked = 0;
    window->dialog_answer = (GuiDialogChange){GUI_DIALOG_NOTHING, GUI_DIALOG_BUTTONS_MAX};
    const unsigned int given = (answer.type != GUI_DIALOG_ANSWERED) ? CLI_SCRIPTS_UNASKED
                               : (answer.button == 0u)              ? CLI_SCRIPTS_ALLOWED
                                                                    : CLI_SCRIPTS_REFUSED;
    EMBED_CALL(cli_scripts_question_table.answered, CliScriptsQuestionCfg, .answer = given);
    window->pending = 1;
}

// the Run pane's row commands run here: whether `name` is one
EMBED_INLINE int window_jobs_is(const GuiWindowCtx *args)
{
    static const char *const s_jobs_commands[] = {"job-start",     "job-stop",    "job-edit",
                                                  "job-copy-path", "output-copy", "output-copy-all"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_jobs_commands,
                      .count = sizeof(s_jobs_commands) / sizeof(s_jobs_commands[0]));
}

// A job's commands with its id as the first of `words`, `count` of them. Start chooses the job, saves the tabs and
// starts it. Stop chooses it and stops its run. Edit opens the job's file, and Copy path copies the file's path.
//
// A line's Copy copies the line of the row that the word numbers. Copy all copies each line of the displayed run, each
// ended. 1 where one ran, 0 where the window refused it with a notice
EMBED_INLINE int window_jobs_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-copy-all"))
    {
        // the lines go in a cell of the temporary tier for this call alone
        PlatformText text;
        platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_cli_view_owner,
                            PLATFORM_TIER_TEMPORARY);
        const unsigned int rows = EMBED_CALL(cli_job_runs_row.rows, CliJobRunsRowCfg, .row_at = 0u);
        for (unsigned int row = 0u; (text.cell != NULL) && (row < rows); row += 1u)
        {
            CliJobRunLine line;
            if (EMBED_CALL(cli_job_runs_row.line, CliJobRunsRowCfg, .row_at = row, .line_out = &line))
            {
                mmgr_line_put_n(&text.line, line.text, line.length);
                mmgr_line_ch(&text.line, '\n');
            }
        }
        const unsigned long long length = (text.cell != NULL) ? mmgr_line_finish(&text.line) : 0ULL;
        if (length != 0ULL)
        {
            (void)cli_clipboard_text_write(&(CliSizeTextCtx){.size = length, .text = platform_text_bytes(&text)});
        }
        platform_text_ended(&text);
        if (length == 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){
                .text = "There is no output to copy, or the output is too large for the clipboard.", .failed = 1});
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
        CliJobRunLine line;
        // the row's number is far inside what an unsigned int counts where the store has such a row
        if ((stop == first) || (row > 0xffffffffULL) ||
            !EMBED_CALL(cli_job_runs_row.line, CliJobRunsRowCfg, .row_at = (unsigned int)row, .line_out = &line))
        {
            cli_notice_post(&(CliNoticesCfg){.text = "The row is not an output line.", .failed = 1});
            return 0;
        }
        (void)cli_clipboard_text_write(&(CliSizeTextCtx){.size = line.length, .text = line.text});
        return 1;
    }
    const int copy_path = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "job-copy-path");
    char path[CLI_PATH_MAX_LEN];
    path[0] = '\0';
    if (!EMBED_CALL(cli_job_runs_row.choose, CliJobRunsRowCfg, .id = first, .path_out = path, .keep_chosen = copy_path))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "No job has this ID.", .failed = 1});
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
        return EMBED_CALL(cli_job_runs_run.stop, CliJobRunsRunCfg, .root = cli_command_line_root());
    }
    window_save_all(window);
    return EMBED_CALL(cli_job_runs_run.start, CliJobRunsRunCfg, .root = cli_command_line_root());
}

// The keys bound to retained macros, each saved as `keys.macro.` and the macro's name. The window reads them at its
// start and keeps them as the reader binds them. A key press reads them here and not from the disk. Each binding is the
// macro's name and its keys, at most GUI_WINDOW_MACRO_BOUND of them
#define GUI_WINDOW_MACRO_KEYS_KEY "keys.macro."
#define GUI_WINDOW_MACRO_BOUND 32u
typedef struct
{
    char name[CLI_NAME_MAX_LEN];
    char keys[CLI_NAME_MAX_LEN];
} GuiMacroBinding;
static GuiMacroBinding s_macro_bound[GUI_WINDOW_MACRO_BOUND];
static unsigned int s_macro_bound_count;

// The macro `name` bound to the keys `value`, or its binding taken out where `value` is NULL or empty. 1, or 0 where
// the bindings are full or a text passes its bound
EMBED_INLINE int window_macro_bind(const GuiWindowCtx *args)
{
    unsigned int at = 0u;
    while ((at < s_macro_bound_count) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = s_macro_bound[at].name, .other = args->name, .cap = CLI_NAME_MAX_LEN}))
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
    const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_NAME_MAX_LEN});
    const unsigned long long keys_length = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = CLI_NAME_MAX_LEN});
    if ((at == GUI_WINDOW_MACRO_BOUND) || (name_length >= CLI_NAME_MAX_LEN) || (keys_length >= CLI_NAME_MAX_LEN))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_macro_bound[at].name, .src = args->name, .bytes = name_length + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = s_macro_bound[at].keys, .src = args->value, .bytes = keys_length + 1ULL});
    s_macro_bound_count += (at == s_macro_bound_count) ? 1u : 0u;
    return 1;
}

// the bindings read from the saved `entries`, the ones before forgotten
EMBED_INLINE void window_macro_bindings_read(const GuiWindowCtx *args)
{
    s_macro_bound_count = 0u;
    for (unsigned int at = 0u; at < args->entries->count; at += 1u)
    {
        char key[CLI_PATH_MAX_LEN];
        char value[CLI_NAME_MAX_LEN];
        const char *const read = cli_state_entry_key(
            &(CliStateEntryCfg){.entries = args->entries, .at = at, .out = key, .capacity = sizeof(key)});
        if ((read == NULL) || !cellul.starts(&(CatenaFinitaCfg){
                                  .src = read, .other = GUI_WINDOW_MACRO_KEYS_KEY, .cap = CLI_PATH_MAX_LEN}))
        {
            continue;
        }
        const char *const keys = cli_state_entry_value(
            &(CliStateEntryCfg){.entries = args->entries, .key = read, .out = value, .capacity = sizeof(value)});
        (void)EMBED_CALL(window_macro_bind, GuiWindowCtx, .name = read + sizeof(GUI_WINDOW_MACRO_KEYS_KEY) - 1u,
                         .value = keys);
    }
}

// The status bar's items: their order from the right as names with a space between, and the names of those it hides
#define GUI_WINDOW_STATUS_ORDER_KEY "status.order"
#define GUI_WINDOW_STATUS_HIDDEN_KEY "status.hidden"

// where the status bar's items go, as the reader sets them and the settings keep them
static GuiStatusLayout s_status_layout = {{0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u}, 0u};

// the status bar's item named `name`: its number, or GUI_STATUS_ITEMS where it is none of them
EMBED_INLINE unsigned int window_status_item(const GuiWindowCtx *args)
{
    unsigned int item = 0u;
    while ((item < GUI_STATUS_ITEMS) &&
           !EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = g_gui_status_items[item]))
    {
        item += 1u;
    }
    return item;
}

// the status bar's layout saved as its two settings, each taken out where it is as the bar starts
EMBED_INLINE void window_status_saved(void)
{
    char order[GUI_STATUS_ITEMS * 16u];
    char hidden[GUI_STATUS_ITEMS * 16u];
    VerbaLinea order_line = {order, sizeof(order), 0ULL};
    VerbaLinea hidden_line = {hidden, sizeof(hidden), 0ULL};
    int first = 1;
    for (unsigned int at = 0u; at < GUI_STATUS_ITEMS; at += 1u)
    {
        mmgr_line_put(&order_line, (at != 0u) ? " " : "");
        mmgr_line_put(&order_line, g_gui_status_items[s_status_layout.order[at]]);
        first = first && (s_status_layout.order[at] == at);
        if ((s_status_layout.hidden & (1u << at)) != 0u)
        {
            mmgr_line_put(&hidden_line, (hidden_line.at != 0ULL) ? " " : "");
            mmgr_line_put(&hidden_line, g_gui_status_items[at]);
        }
    }
    (void)mmgr_line_finish(&order_line);
    (void)mmgr_line_finish(&hidden_line);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_STATUS_ORDER_KEY, .value = first ? NULL : order);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_STATUS_HIDDEN_KEY,
               .value = (hidden[0] != '\0') ? hidden : NULL);
}

// The status bar's layout read back from `entries`. An order that names every item once takes the place of the order
// as the bar starts. Each item that the hidden list names hides
EMBED_INLINE void window_status_layout_read(const GuiWindowCtx *args)
{
    char text[GUI_STATUS_ITEMS * 16u];
    char copied[GUI_STATUS_ITEMS * 16u];
    const char *words[GUI_WINDOW_WORDS];
    const char *const order = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = args->entries, .key = GUI_WINDOW_STATUS_ORDER_KEY, .out = text, .capacity = sizeof(text)});
    const unsigned int count = (order != NULL) ? EMBED_CALL(window_words_split, GuiWindowCtx, .name = order,
                                                            .value_out = copied, .words_out = words, .byte = ' ')
                                               : 0u;
    GuiStatusLayout read = {{0u}, 0u};
    unsigned int seen = 0u;
    for (unsigned int at = 0u; (count == GUI_STATUS_ITEMS) && (at < count); at += 1u)
    {
        const unsigned int item = EMBED_CALL(window_status_item, GuiWindowCtx, .name = words[at]);
        // an item's number is below GUI_STATUS_ITEMS, which an unsigned char holds
        read.order[at] = (unsigned char)item;
        seen |= (item < GUI_STATUS_ITEMS) ? (1u << item) : 0u;
    }
    if (seen == ((1u << GUI_STATUS_ITEMS) - 1u))
    {
        memor.cpy(&(MemoriaCfg){.dst = s_status_layout.order, .src = read.order, .bytes = sizeof(read.order)});
    }
    const char *const hidden = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = args->entries, .key = GUI_WINDOW_STATUS_HIDDEN_KEY, .out = text, .capacity = sizeof(text)});
    const unsigned int hides = (hidden != NULL) ? EMBED_CALL(window_words_split, GuiWindowCtx, .name = hidden,
                                                             .value_out = copied, .words_out = words, .byte = ' ')
                                                : 0u;
    s_status_layout.hidden = 0u;
    for (unsigned int at = 0u; at < hides; at += 1u)
    {
        const unsigned int item = EMBED_CALL(window_status_item, GuiWindowCtx, .name = words[at]);
        s_status_layout.hidden |= (item < GUI_STATUS_ITEMS) ? (1u << item) : 0u;
    }
}

// Status bar's commands. One shows or hides an item, by its word or the other of what it is. One moves an item a place
// to the left or the right. One sets the bar back as it starts. Each saves the layout. 1, or 0 with a notice where the words
// name no item or no way
EMBED_INLINE int window_status_run(const GuiWindowCtx *args)
{
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "status-reset"))
    {
        const GuiStatusLayout first = {{0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u}, 0u};
        s_status_layout = first;
        window_status_saved();
        return 1;
    }
    const unsigned int item =
        (args->count != 0u) ? EMBED_CALL(window_status_item, GuiWindowCtx, .name = args->words[0]) : GUI_STATUS_ITEMS;
    if (item == GUI_STATUS_ITEMS)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = "Name an item: lock, indentation, encoding, line-ends, selection, cursor, focus or memory.",
            .failed = 1});
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "status-show"))
    {
        const int shown = (s_status_layout.hidden & (1u << item)) == 0u;
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words + 1, .count = args->count - 1u,
                                  .on = shown);
        s_status_layout.hidden =
            on ? (s_status_layout.hidden & ~(1u << item)) : (s_status_layout.hidden | (1u << item));
        window_status_saved();
        return 1;
    }
    // a move to the left is a place further from the right end
    const int left = (args->count > 1u) && EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "left");
    const int right = (args->count > 1u) && EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "right");
    unsigned int at = 0u;
    while ((at < GUI_STATUS_ITEMS) && (s_status_layout.order[at] != item))
    {
        at += 1u;
    }
    const unsigned int to = left ? at + 1u : ((right && (at > 0u)) ? at - 1u : at);
    if (!left && !right)
    {
        cli_notice_post(&(CliNoticesCfg){.text = "Move the item to the left or the right.", .failed = 1});
        return 0;
    }
    if ((to < GUI_STATUS_ITEMS) && (to != at))
    {
        const unsigned char moved = s_status_layout.order[to];
        s_status_layout.order[to] = s_status_layout.order[at];
        s_status_layout.order[at] = moved;
        window_status_saved();
    }
    return 1;
}

// the retained macro whose keys are the key `name`, NULL for none
EMBED_INLINE const char *window_macro_keyed(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < s_macro_bound_count; at += 1u)
    {
        if (cli_menus_keys_name(&(CliMenusCfg){.keys = s_macro_bound[at].keys, .name = args->name}))
        {
            return s_macro_bound[at].name;
        }
    }
    return NULL;
}

// the Edit menu's commands run here: whether `name` is one
EMBED_INLINE int window_edit_is(const GuiWindowCtx *args)
{
    static const char *const s_edit_commands[] = {
        "undo-history",       "compare-clipboard",  "macro-record", "macro-play",     "macro-retain",
        "continuation",       "operator-next-line", "doc-margin",   "commit-compare", "commit-file-changes",
        "history-difference", "history-revert",     "macro-forget", "macro-keys"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_edit_commands,
                      .count = sizeof(s_edit_commands) / sizeof(s_edit_commands[0]));
}

// A key or a text the view takes, put as a line of the macro while a macro records and no record plays. `key` is the
// line's type, `key` or `text`, and `name` its `row` bytes, with a backslash and a line break escaped. A record the
// macro's bytes cannot hold ends the macro
EMBED_INLINE void window_macro_recorded(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
        cli_notice_post(&(CliNoticesCfg){.text = "The macro is full. The macro recording stopped.", .failed = 1});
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
    GuiWindow *const window = args->window;
    const char *const text = args->name;
    const unsigned long long size = args->row;
    window->macro_playing = 1;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long end = at + EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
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
                EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text + read, .at = 0ULL,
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
            const CliViewInput input = {.type = CLI_VIEW_TEXT, .text = line, .length = length};
            EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
            EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &input, .edited = 1);
        }
        at = end + 1ULL;
    }
    window->macro_playing = 0;
}

// The diff view opened over the editor from `source` for the displayed file, or the file at `name` where it is not
// NULL. It compares with the clipboard's `value` of `row` bytes, or the snapshot at `at_ms`. Returns 1, or 0 with the
// reason posted
EMBED_INLINE int window_diff_opened(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = cli_command_line_root(),
                   .source = args->event, .path = args->name, .text = args->value,
                   .size = (args->value != NULL) ? args->row : 0ULL, .at_ms = args->row, .err_msg = &err_msg))
    {
        EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &s_work, .table = &gui_diffview_table, .frame = &window->frame);
        return 1;
    }
    if (mmgr_line_finish(&err_msg) != 0ULL)
    {
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
    }
    return 0;
}

// The call writes the save of Local History stamped `row` over the view of the file `name`. The write runs from the
// first line to the end of the last, as one step. One undo takes it back. The file opens where no view holds it. The
// save's text is in a cell of the temporary tier for this call alone. 1, or 0 with the reason posted
EMBED_INLINE int window_history_reverted(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = args->name, .place = NULL);
    EMBED_CALL(window_editor_frame_read, GuiWindowCtx, .window = window);
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const CliViewFrame *const frame = window->editor.frame;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    PlatformText text;
    platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_cli_view_owner, PLATFORM_TIER_TEMPORARY);
    const int read = (key != NULL) && (frame != NULL) && (text.cell != NULL) &&
                     EMBED_CALL(cli_history.read, CliHistoryCfg, .root = cli_command_line_root(), .path = args->name,
                                .at = args->row, .out = &text.line, .err_msg = &err_msg);
    const unsigned long long length = read ? mmgr_line_finish(&text.line) : 0ULL;
    if (read)
    {
        // the last line of the view and its units, which the replacement runs to
        const unsigned long long last = (frame->lines > 0ULL) ? frame->lines - 1ULL : 0ULL;
        unsigned long long units = 0ULL;
        (void)EMBED_CALL(cli_document_line.line_units, CliDocumentLineUnitsCfg, .key = key, .line = last,
                         .count = &units, .dst = NULL, .capacity = 0ULL, .from = 0ULL);
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window,
                   .view_input = &(CliViewInput){.type = CLI_VIEW_REPLACE,
                                                 .text = (length != 0ULL) ? platform_text_bytes(&text) : "",
                                                 .length = length,
                                                 .from = (CliPosition){0ULL, 0ULL},
                                                 .to = (CliPosition){last, units}},
                   .edited = 1);
    }
    platform_text_ended(&text);
    if (!read)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot read the snapshot.", .failed = 1});
    }
    return read;
}

// The saves of Local History of the file `name` in a menu at the editor's corner, the newest first. The stamps are
// `stamps`, `count` of them, the oldest first. A row shows the catalog's label of its command, then the save's day and
// second. The rows of Show Difference come first, then a line, then the rows of Revert to This. Each group holds
// GUI_WINDOW_HISTORY_ROWS rows at most
#define GUI_WINDOW_HISTORY_ROWS 10u
EMBED_INLINE void window_history_menu(const GuiWindowCtx *args)
{
    const char *const commands[2] = {"history-difference", "history-revert"};
    const unsigned int shown = (args->count < GUI_WINDOW_HISTORY_ROWS) ? args->count : GUI_WINDOW_HISTORY_ROWS;
    cli_menus_own_begin();
    for (unsigned int group = 0u; group < 2u; group += 1u)
    {
        CliItem item;
        if (!cli_menus_named(&(CliMenusCfg){.name = commands[group], .item = &item}))
        {
            continue;
        }
        if (group != 0u)
        {
            cli_menus_own_line();
        }
        for (unsigned int at = 0u; at < shown; at += 1u)
        {
            const unsigned long long stamp = args->stamps[args->count - 1u - at];
            CliCivil civil = {1970u, 1u, 1u, 0u, 0u};
            EMBED_CALL(cli_clock_civil, CliClockCivilCtx, .seconds = stamp / 1000ULL, .civil_out = &civil);
            char label[CLI_LABEL_MAX_LEN];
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
            char words[CLI_PATH_MAX_LEN];
            VerbaLinea words_line = {words, sizeof(words), 0ULL};
            mmgr_line_put(&words_line, args->name);
            mmgr_line_ch(&words_line, '\t');
            mmgr_line_decimal(&words_line, stamp, 1u);
            if ((mmgr_line_finish(&line) != 0ULL) && (mmgr_line_finish(&words_line) != 0ULL))
            {
                cli_menus_own_row(
                    &(CliMenusCfg){.item = &(CliItem){label, commands[group], "", words, "", "", 0, 0, 0, 0, 0u}});
            }
        }
    }
    cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                      .count = cli_menus_own_count(),
                                      .place = CLI_MENU_PLACE_POINT,
                                      .x = args->window->frame.editor.x,
                                      .y = args->window->frame.editor.y});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = args->window);
}

// the Edit menu's commands with their `words`, `count` of them: 1 where one ran, 0 where the window refused it with a
// notice
EMBED_INLINE int window_edit_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const unsigned int source =
            changes ? CLI_DIFF_VIEW_PARENT : ((args->count > 2u) ? CLI_DIFF_VIEW_COMMITS : CLI_DIFF_VIEW_COMMIT);
        if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = cli_command_line_root(),
                       .source = source, .path = changes ? args->words[1] : args->words[0],
                       .id = changes ? args->words[0] : args->words[1],
                       .other_id = (args->count > 2u) ? args->words[2] : NULL, .err_msg = &err_msg))
        {
            EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &s_work, .table = &gui_diffview_table,
                       .frame = &window->frame);
            return 1;
        }
        cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The comparison failed.",
                                         .failed = 1});
        return 0;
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
            cli_notice_post(&(CliNoticesCfg){.text = "Type the file path and the snapshot ID.", .failed = 1});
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
        const int displayed = cli_view_displayed();
        // a displayed view is at a place the count holds
        char path[CLI_PATH_MAX_LEN];
        if ((displayed < 0) || !cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = path}))
        {
            cli_notice_post(&(CliNoticesCfg){.text = "No file is open in the editor.", .failed = 1});
            return 0;
        }
        unsigned long long stamps[GUI_WINDOW_SNAPSHOTS];
        const unsigned int count =
            EMBED_CALL(cli_history_stamps_table.stamps, CliHistoryStampsCfg, .root = cli_command_line_root(),
                       .path = path, .stamps_out = stamps, .capacity = GUI_WINDOW_SNAPSHOTS);
        if (count == 0u)
        {
            cli_notice_post(&(CliNoticesCfg){.text = "Local History has no snapshots of this file.", .failed = 1});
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
            const unsigned long long stamp = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = first,
                                                        .at = 0ULL, .size = size, .end = &end);
            at_ms = ((size != 0ULL) && (end == size)) ? stamp : at_ms;
        }
        return EMBED_CALL(window_diff_opened, GuiWindowCtx, .window = window, .event = CLI_DIFF_VIEW_SNAPSHOT,
                          .name = path, .row = at_ms);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "compare-clipboard"))
    {
        // the clipboard's text against the displayed file; the view copies the text, and the cell goes back at once
        PlatformText text;
        platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_cli_view_owner,
                            PLATFORM_TIER_TEMPORARY);
        if (text.cell == NULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = "The window cannot read the clipboard.", .failed = 1});
            return 0;
        }
        (void)cli_clipboard_text_read(&(CliCtx){.text_verba_linea_pointer = &text.line});
        const unsigned long long length = (mmgr_line_finish(&text.line) != 0ULL) ? platform_text_size(&text) : 0ULL;
        int opened = 0;
        if (length == 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = "The clipboard does not contain text.", .failed = 1});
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
            cli_notice_post(&(CliNoticesCfg){.text = "The window recorded the macro.", .failed = 0});
        }
        else
        {
            window->macro_length = 0ULL;
            window->macro[0] = '\0';
            window->macro_recording = 1;
            cli_notice_post(&(CliNoticesCfg){
                .text = "Macro recording started. The window records the keys and the text that you type.",
                .failed = 0});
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
            const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = given, .cap = CLI_PATH_MAX_LEN});
            unsigned long long end = 0ULL;
            const unsigned long long number = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = given,
                                                         .at = 0ULL, .size = size, .end = &end);
            if ((size != 0ULL) && (end == size))
            {
                times = number;
            }
            else
            {
                retained_name = given;
            }
        }
        CliStateEntries entries = {NULL, g_cli_view_owner, 0u};
        char retained_text[GUI_WINDOW_MACRO_BYTES];
        const char *text = window->macro;
        unsigned long long size = window->macro_length;
        if (retained_name != NULL)
        {
            char folder[CLI_PATH_MAX_LEN];
            char key[CLI_PATH_MAX_LEN];
            VerbaLinea keyed = {key, sizeof(key), 0ULL};
            mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEY);
            mmgr_line_put(&keyed, retained_name);
            (void)mmgr_line_finish(&keyed);
            if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
            {
                entries = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_cli_view_owner});
            }
            text = cli_state_entry_value(&(CliStateEntryCfg){
                .entries = &entries, .key = key, .out = retained_text, .capacity = sizeof(retained_text)});
            size = (text != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = text, .cap = GUI_WINDOW_MACRO_BYTES}) : 0ULL;
        }
        if ((text == NULL) || (size == 0ULL))
        {
            cli_notice_post(&(CliNoticesCfg){
                .text = (retained_name != NULL) ? "No macro has this name." : "Record a macro first.", .failed = 1});
            cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
            return 0;
        }
        for (unsigned long long played = 0ULL; played < times; played += 1ULL)
        {
            EMBED_CALL(window_macro_played, GuiWindowCtx, .window = window, .name = text, .row = size);
        }
        cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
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
            cli_notice_post(&(CliNoticesCfg){.text = "Record a macro first.", .failed = 1});
            return 0;
        }
        char key[CLI_PATH_MAX_LEN];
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
        char key[CLI_PATH_MAX_LEN];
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
        char key[CLI_PATH_MAX_LEN];
        VerbaLinea keyed = {key, sizeof(key), 0ULL};
        mmgr_line_put(&keyed, GUI_WINDOW_MACRO_KEYS_KEY);
        mmgr_line_put(&keyed, first);
        if ((mmgr_line_finish(&keyed) == 0ULL) ||
            !EMBED_CALL(window_macro_bind, GuiWindowCtx, .name = first, .value = keys))
        {
            cli_notice_post(&(CliNoticesCfg){.text = "The window cannot keep keys for more macros.", .failed = 1});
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
        char value[CLI_PATH_MAX_LEN];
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
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_OPERATOR_KEY))
    {
        const int on = (first != NULL) && EMBED_CALL(window_setting_on, GuiWindowCtx, .value = first);
        window->operator_next_line = on;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_OPERATOR_KEY, .value = on ? "true" : "false");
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
EMBED_INLINE void window_autosave_after_apply(const GuiWindowCtx *args)
{
    const unsigned long long size =
        (args->value != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = 32ULL}) : 0ULL;
    unsigned long long end = 0ULL;
    const unsigned long long seconds = (size != 0ULL)
                                           ? EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = args->value,
                                                        .at = 0ULL, .size = size, .end = &end)
                                           : 0ULL;
    const int given = (size != 0ULL) && (end == size) && (seconds != 0ULL) && (seconds < (1ULL << 32u));
    args->window->autosave_ms = given ? seconds * 1000ULL : GUI_WINDOW_AUTOSAVE_DEFAULT_MS;
}

// Every changed tab saved in the order the tabs opened, once the edits rest for the window's auto save rest. This runs
// while auto save is on
EMBED_INLINE void window_autosave_step(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!window->autosave || (window->edited_ms == 0ULL) ||
        ((cli_clock_milliseconds() - window->edited_ms) < window->autosave_ms))
    {
        return;
    }
    window->edited_ms = 0ULL;
    EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = window, .on = 1);
}

// the File menu's commands with their `words`, `count` of them: 1 where one ran, 0 where the window refused it with a
// notice
EMBED_INLINE int window_file_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : "";
    char path[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "create-file"))
    {
        // an empty file made at the path from the tree's top, with the folders above it, and opened in a tab
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        if (!EMBED_CALL(cli_files_root_err_msg_text.create_file, CliFilesRootErrMsgTextCfg,
                        .root = cli_command_line_root(), .file = first, .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The file could not be made: ", .name = why);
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
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The folder could not be made: ", .name = path);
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
        char said[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea out = {said, sizeof(said), 0ULL};
        if (!EMBED_CALL(cli_git_out.init, CliGitOutCfg, .folder_read = path, .out = &out, .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "No repository was made: ", .name = why);
            return 0;
        }
        cli_files_explorer_refresh();
        EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "A repository is at ", .name = path, .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "open-file"))
    {
        // the file named, or the one picked in the system's dialog where the words name none, opened in a tab
        if (first[0] != '\0')
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
        }
        else if (!EMBED_CALL(cli_path_capacity_internal.file_pick, CliPathCapacityCtx, .path_out = path,
                             .capacity_bytes = CLI_PATH_MAX_LEN, .type = CLI_PICK_FILE))
        {
            return 0;
        }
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
            CliItem item;
            const int named = cli_menus_named(&(CliMenusCfg){.name = "open-remote", .item = &item});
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
        if (first[0] != '\0')
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
        }
        else if (!EMBED_CALL(cli_path_capacity_internal.file_pick, CliPathCapacityCtx, .path_out = path,
                             .capacity_bytes = CLI_PATH_MAX_LEN, .type = file ? CLI_PICK_FILE : CLI_PICK_FOLDER))
        {
            return 0;
        }
        char mounted[CLI_NAME_MAX_LEN];
        if (!EMBED_CALL(cli_path_err_msg_name_internal.mount, CliPathErrMsgNameCtx, .path = path, .err_msg = &err_msg,
                        .name_out = mounted))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The window cannot add it: ", .name = why);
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
        if (first[0] != '\0')
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = first, .value_out = path);
        }
        else if (!EMBED_CALL(cli_path_capacity_internal.file_pick, CliPathCapacityCtx, .path_out = path,
                             .capacity_bytes = CLI_PATH_MAX_LEN, .type = CLI_PICK_FILE))
        {
            return 0;
        }
        char folder[CLI_PATH_MAX_LEN];
        if (!EMBED_CALL(window_workspace_folder, GuiWindowCtx, .name = path, .at = 0u, .value_out = folder))
        {
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "The workspace file names no folder: ", .name = path);
            return 0;
        }
        return EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = folder, .value = path);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-remove"))
    {
        // the mount of that name, with or without its `@`, taken away from beside the tree
        if (first[0] == '\0')
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        const char *const mount_name = first + ((first[0] == '@') ? 1 : 0);
        const unsigned int before = cli_capacity_names_internal.mounts().count;
        EMBED_CALL(cli_err_msg_name_internal.unmount, CliErrMsgNameCtx, .name = mount_name, .err_msg = &err_msg);
        if (cli_capacity_names_internal.mounts().count == before)
        {
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "No file or folder is added under ", .name = first);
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
        char parent[CLI_PATH_MAX_LEN];
        if (args->count > 2u)
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = args->words[2], .value_out = parent);
        }
        else
        {
            const char *const root = cli_command_line_root();
            const unsigned long long cut =
                EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = root,
                           .at = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_PATH_MAX_LEN}), .set = "/\\");
            VerbaLinea line = {parent, sizeof(parent), 0ULL};
            mmgr_line_put_n(&line, root, (cut > 1ULL) ? (cut - 1ULL) : 0ULL);
            (void)mmgr_line_finish(&line);
        }
        if (!EMBED_CALL(cli_templates_template_name.create, CliTemplatesTemplateNameCfg, .template_name = first,
                        .parent = parent, .name = args->words[1], .made = path, .err_msg = &err_msg))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "No project was made: ", .name = why);
            return 0;
        }
        return EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = path);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "retain-template"))
    {
        // the template's name, the tree's own where the words give none
        const char *const root = cli_command_line_root();
        const unsigned long long cut =
            EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = root,
                       .at = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_PATH_MAX_LEN}), .set = "/\\");
        if (!cli_templates_save(&(CliTemplatesNameCfg){
                .name = (first[0] != '\0') ? first : root + cut, .root = root, .made = path, .err_msg = &err_msg}))
        {
            (void)mmgr_line_finish(&err_msg);
            EMBED_CALL(window_failed_notice, GuiWindowCtx,
                       .key = "The window cannot save the project as a template: ", .name = why);
            return 0;
        }
        EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "The window saved the project as a template at ",
                   .name = path, .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "trust-tree"))
    {
        return EMBED_CALL(window_trust_ask, GuiWindowCtx, .window = window);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "auto-save"))
    {
        window->autosave = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                      .on = window->autosave);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_AUTOSAVE_KEY,
                   .value = window->autosave ? "true" : "false");
        return 1;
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
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_FORMAT_ON_SAVE_KEY))
    {
        window->format_on_save = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                            .count = args->count, .on = window->format_on_save);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_FORMAT_ON_SAVE_KEY,
                   .value = window->format_on_save ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_TRIM_KEY))
    {
        window->trim = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = window->trim);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_TRIM_KEY,
                   .value = window->trim ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_FINAL_NEWLINE_KEY))
    {
        window->final_newline = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                           .on = window->final_newline);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_FINAL_NEWLINE_KEY,
                   .value = window->final_newline ? "true" : "false");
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

// the settings orior's folder saved, the CLI's `entries`, taken over the window's defaults one at a time
EMBED_INLINE void window_settings_read(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    values->zoom_step = GUI_PREFERENCE_ZOOM_DEFAULT_STEP;
    values->bar_percent = GUI_WINDOW_BAR_PERCENT;
    values->editor_percent = GUI_WINDOW_EDITOR_PERCENT;
    window->motion_saved = 0;
    window->lattice_frozen = 0;
    window->scroll_smooth = 1;
    window->autohide_wanted = 1;
    window->editor.whitespace = 0;
    window->autosave = 0;
    window->autosave_ms = GUI_WINDOW_AUTOSAVE_DEFAULT_MS;
    cli_view_sticky_set(&(CliViewAtCfg){.on = 1});
    cli_view_fill_set(&(CliViewAtCfg){.columns = 0ULL});
    window->operator_next_line = 0;
    for (unsigned int each = 0u; (args->entries != NULL) && (each < args->entries->count); each += 1u)
    {
        char key[CLI_NAME_MAX_LEN];
        char value[GUI_PREFERENCES_TEXT];
        if ((cli_state_entry_key(&(CliStateEntryCfg){
                 .entries = args->entries, .at = each, .out = key, .capacity = sizeof(key)}) != NULL) &&
            (cli_state_entry_text(&(CliStateEntryCfg){
                 .entries = args->entries, .at = each, .out = value, .capacity = sizeof(value)}) != NULL))
        {
            EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = key, .value = value);
        }
    }
    EMBED_CALL(window_preference_rows_read, GuiWindowCtx, .window = window, .entries = args->entries);
    if (window->themes.cell != NULL)
    {
        EMBED_CALL(window_themes_read, GuiWindowCtx, .window = window, .entries = args->entries);
    }
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
}

static void window_preferences_resize_called(const GuiWindowWidthCfg *args)
{
    unsigned int width = args->width;
    unsigned int height = args->height;
    args->window->preferences_system_scale = args->system_scale;
    const int scale =
        (args->system_scale * (int)EMBED_CALL(gui_preferences_step.preference_zoom_percent, GuiPreferencesStepCfg,
                                              .step = args->window->preference_values.zoom_step)) /
        GUI_SCALE_ONE;
    EMBED_CALL(gui_preferences_width.resize, GuiPreferencesWidthCfg, .preferences = &args->window->preferences,
               .glyphs = &args->window->glyphs, .width = width, .height = height, .scale = scale);
    args->window->preferences_pending = 1;
    // The raster's pixels last as long as the view, as the system shows them again on each ask to paint. They come
    // once, with capacity for the largest monitor, and a size past that keeps the size it has
    if (args->window->preferences_raster.pixels == NULL)
    {
        const unsigned int max_width = (width > args->window->display_width) ? width : args->window->display_width;
        const unsigned int max_height = (height > args->window->display_height) ? height : args->window->display_height;
        // the raster Preferences draws into, and the one its lattice draws into, both at the same capacity
        if (!EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &args->window->preferences_raster,
                        .width = max_width, .height = max_height, .part = GUI_BLOCK_PREFERENCES) ||
            !EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &args->window->preferences_ground_raster,
                        .width = max_width, .height = max_height, .part = GUI_BLOCK_PREFERENCES_GROUND))
        {
            return;
        }
        args->window->preferences_capacity = (unsigned long long)max_width * max_height;
    }
    if (((unsigned long long)width * height) > args->window->preferences_capacity)
    {
        return;
    }
    args->window->preferences_raster.width = width;
    args->window->preferences_raster.height = height;
    // Preferences' own lattice positioned over its window at its scale, as the main window's is over the main window
    args->window->preferences_ground_raster.width = width;
    args->window->preferences_ground_raster.height = height;
    (void)EMBED_CALL(gui_background_raster.layout, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                     .background_fill = &args->window->preferences_ground,
                     .raster = &args->window->preferences_ground_raster, .width = width, .height = height,
                     .scale = scale, .palette = args->window->palette);
}

void gui_window_preferences_resize(const GuiWindowWidthCfg *args)
{
    window_frames_taken();
    window_preferences_resize_called(args);
    window_frames_given();
}

static void window_preferences_press(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    if (args->input->button != GUI_BUTTON_LEFT)
    {
        return;
    }
    GuiPreferenceChange change;
    (void)EMBED_CALL(gui_preferences_palette_change.press, GuiPreferencesPaletteChangeCfg,
                     .preferences = &window->preferences,
                     .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = window),
                     .x = args->input->x, .y = args->input->y, .change = &change, .time_ms = cli_clock_milliseconds());
    window->preferences_pending = 1;
    EMBED_CALL(window_preference_change, GuiWindowCtx, .window = window, .change = &change);
}

static void window_preferences_move(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    if (window->preferences.sliding || window->preferences.scrolling)
    {
        // a slider or the scrollbar's thumb pressed: the pointer drags it
        GuiPreferenceChange change = {GUI_PREFERENCE_NOTHING, 0u, 0, 0, 0u, 0u};
        if (EMBED_CALL(gui_preferences_palette_change.slide, GuiPreferencesPaletteChangeCfg,
                       .preferences = &window->preferences,
                       .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = window),
                       .x = args->input->x, .y = args->input->y, .change = &change))
        {
            EMBED_CALL(window_preference_change, GuiWindowCtx, .window = window, .change = &change);
        }
        return;
    }
    args->window->preferences_pending =
        EMBED_CALL(gui_preferences_palette_change.move, GuiPreferencesPaletteChangeCfg,
                   .preferences = &args->window->preferences,
                   .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = args->window),
                   .x = args->input->x, .y = args->input->y) ||
        args->window->preferences_pending;
}

// the left button let go: the press on a slider or the scrollbar's thumb ends
static void window_preferences_release(const GuiInputHandlerCfg *args)
{
    if (args->input->button != GUI_BUTTON_LEFT)
    {
        return;
    }
    GuiPreferenceChange change = {GUI_PREFERENCE_NOTHING, 0u, 0, 0, 0u, 0u};
    args->window->preferences_pending =
        EMBED_CALL(gui_preferences_palette_change.release, GuiPreferencesPaletteChangeCfg,
                   .preferences = &args->window->preferences,
                   .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = args->window),
                   .x = args->input->x, .y = args->input->y, .change = &change, .time_ms = cli_clock_milliseconds()) ||
        args->window->preferences_pending;
}

// the pointer gone from its window: nothing is under it
static void window_preferences_leave(const GuiInputHandlerCfg *args)
{
    EMBED_CALL(window_preferences_move, GuiInputHandlerCfg, .window = args->window, .input = GUI_MOVED_INPUT(-1, -1));
}

static void window_preferences_wheel(const GuiInputHandlerCfg *args)
{
    args->window->preferences_pending =
        EMBED_CALL(gui_preferences_palette.wheel, GuiPreferencesPaletteCfg, .preferences = &args->window->preferences,
                   .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = args->window),
                   .rows = args->input->rows) ||
        args->window->preferences_pending;
}

static void window_preferences_key(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    // the command's own keys close it from its own window as they open it from the main one
    CliItem item;
    if (cli_menus_keyed(&(CliMenusCfg){.name = args->input->name, .item = &item}) &&
        cellul.eq(&(CatenaFinitaCfg){.src = item.command, .other = "preferences", .cap = CLI_LABEL_MAX_LEN}))
    {
        EMBED_CALL(window_preferences_toggle, GuiWindowCtx, .window = window);
        return;
    }
    GuiPreferenceChange change;
    EMBED_CALL(gui_preferences_palette_name.key, GuiPreferencesPaletteNameCfg, .preferences = &window->preferences,
               .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = window),
               .name = args->input->name, .change = &change);
    EMBED_CALL(window_preference_change, GuiWindowCtx, .window = window, .change = &change);
}

static void window_preferences_text(const GuiInputHandlerCfg *args)
{
    args->window->preferences_pending =
        EMBED_CALL(gui_preferences_size.type, GuiPreferencesSizeCfg, .preferences = &args->window->preferences,
                   .text = args->input->text, .size = args->input->size) ||
        args->window->preferences_pending;
}

static void window_preferences_hits_called(const GuiWindowHitsCfg *args)
{
    const GuiPreferences *const preferences = &args->window->preferences;
    CliViewHits *const hits = args->hits;
    hits->width = preferences->width;
    hits->height = preferences->height;
    hits->border =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_BORDER, .scale = preferences->scale);
    hits->minimize = (GuiRect){0, 0, 0, 0};
    hits->maximize = (GuiRect){0, 0, 0, 0};
    hits->close = (GuiRect){0, 0, 0, 0};
    // The close mark and each section's tab take their presses; the rest of the head moves the window. The head runs
    // from the window's top to the foot of the tabs' row
    hits->client[0] = EMBED_CALL(gui_preferences_row.close_rect, GuiPreferencesRowCfg, .preferences_read = preferences);
    hits->clients = 1u;
    GuiRect tab = {0, 0, 0, 0};
    for (unsigned int section = 0u; (section < GUI_PREFERENCES_SECTIONS) && (hits->clients < GUI_WINDOW_HIT_CLIENTS);
         section += 1u)
    {
        tab = EMBED_CALL(gui_preferences_palette_values.section_rect, GuiPreferencesPaletteValuesCfg,
                         .preferences_read = preferences, .at = section);
        hits->client[hits->clients] = tab;
        hits->clients += 1u;
    }
    // a client's sides are far inside what an int represents
    hits->caption = (GuiRect){0, 0, (int)preferences->width, tab.y + tab.height};
}

void gui_window_preferences_hits(const GuiWindowHitsCfg *args)
{
    window_frames_taken();
    window_preferences_hits_called(args);
    window_frames_given();
}

static unsigned int window_preferences_hit_called(const GuiWindowInputCfg *args)
{
    GuiRect client[GUI_WINDOW_HIT_CLIENTS];
    CliViewHits hits = {.client = client};
    EMBED_CALL(gui_window_table.preferences_hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return cli_view_hit_of(&(CliViewThreadCfg){.hits = &hits, .x = args->input->x, .y = args->input->y});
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
    args->window->preferences_pending = 0;
    if (args->window->preferences_raster.pixels == NULL)
    {
        return;
    }
    args->window->preference_values.reduced = args->window->motion_still;
    // the lattice under the panes where its last layout was at the window's size, else none, with the deep color for
    // it
    const GuiRaster *const ground = &args->window->preferences_ground_raster;
    const int positioned = args->window->preferences_ground.positioned && (ground->pixels != NULL) &&
                           (ground->width == args->window->preferences_raster.width) &&
                           (ground->height == args->window->preferences_raster.height);
    EMBED_CALL(gui_preferences_palette_values.draw, GuiPreferencesPaletteValuesCfg,
               .preferences_read = &args->window->preferences, .raster = &args->window->preferences_raster,
               .glyphs = &args->window->glyphs,
               .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = args->window),
               .values = &args->window->preference_values, .ground = positioned ? ground : NULL,
               .buttons = &args->window->preferences.buttons, .time_ms = cli_clock_milliseconds());
}

void gui_window_preferences_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_preferences_draw_called(args);
    window_frames_given();
}

static void window_preferences_close_called(const GuiWindowCfg *args)
{
    if (args->window->preferences.displayed)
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

// The panels read again from the servers' panels: the hover, the completion and the signature. A panel that came or
// went owes a frame. A caller that changed a panel displayed owes the frame itself.
EMBED_INLINE void window_panels_take(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int hovered = window->hover.panel != NULL;
    const int suggested = window->suggest.panel != NULL;
    const int signature_displayed = window->signature.panel != NULL;
    window->hover.panel = cli_servers_panels_hover(&(CliServersPanelsCfg){.hover_out = &window->hover_panel})
                              ? &window->hover_panel
                              : NULL;
    window->suggest.panel = cli_servers_panels_completion(&(CliServersPanelsCfg){.panel = &window->completion_panel})
                                ? &window->completion_panel
                                : NULL;
    window->signature.panel = cli_servers_panels_signature();
    window->pending = ((window->hover.panel != NULL) != hovered) || ((window->suggest.panel != NULL) != suggested) ||
                      ((window->signature.panel != NULL) != signature_displayed) || window->pending;
}

// Every panel over the editor hidden. Where no panel shows, nothing changes and the window owes no frame
EMBED_INLINE void window_panels_hide(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window;
    if ((window->hover.panel == NULL) && (window->suggest.panel == NULL) && (window->signature.panel == NULL))
    {
        cli_servers_panels_hide();
        return;
    }
    cli_servers_panels_hide();
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = args->window);
}

// Whether the editor takes the keys, set as `on` asks, and never while no view is on display. The claim comes or goes
// with it
EMBED_INLINE void window_editing(const GuiWindowCtx *args)
{
    args->window->editing = args->on && (cli_view_displayed() >= 0);
    EMBED_CALL(window_autohide, GuiWindowCtx, .window = args->window, .on = args->window->editing);
    args->window->pending = 1;
}

// the menus open positioned again where they now are, a frame owed
EMBED_INLINE void window_menus_positioned(const GuiWindowCtx *args)
{
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = &args->window->menubar,
               .glyphs = &args->window->glyphs, .frame = &args->window->frame);
    args->window->pending = 1;
}

// the session of the views saved in orior's folder, and the side_menu's group where the tool displayed has the side
EMBED_INLINE void window_session_save(const GuiWindowCtx *args)
{
    cli_view_session_save(&(CliViewAtCfg){.root = cli_command_line_root()});
    const int tool = args->window->side_menu.displayed;
    // the tool displayed is among the tools
    if ((tool >= 0) && g_gui_tools[tool].side)
    {
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_GROUP_KEY, .value = g_gui_tools[tool].name);
    }
}

// another view displayed, or none: the panels hidden, its frame built, the editor let go of the keys where none is, the
// session saved
EMBED_INLINE void window_displayed(const GuiWindowCtx *args)
{
    EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = args->window, .edited = 1);
    if (cli_view_displayed() < 0)
    {
        EMBED_CALL(window_editing, GuiWindowCtx, .window = args->window, .on = 0);
    }
    EMBED_CALL(window_session_save, GuiWindowCtx, .window = args->window);
}

// The frame's telemetry line to the error stream: `frame <key> <view> line <cursor line> runs <count>`. Then up to
// eight of the cursor's row's runs as column:name, where `key` names what moved the frame. The harness reads it as it
// drives the window
EMBED_INLINE void window_frame_telemetry(const GuiWindowCtx *args)
{
    const CliViewFrame *const frame = args->window->editor.frame;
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
    const unsigned int runs = on_frame ? EMBED_CALL(cli_document_line_run_table.count, CliDocumentLineRunCfg,
                                                    .key = frame->key, .line = row_line, .mirrored = 1)
                                       : 0u;
    char text[CLI_ERR_MSG_MAX_LEN];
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
        (void)EMBED_CALL(cli_document_line_run_table.read, CliDocumentLineRunCfg, .key = frame->key, .line = row_line,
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
        const unsigned int character = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = args->name, .at = at,
                                                  .size = args->row, .length = &step);
        units += (character >= 0x10000u) ? 2ULL : 1ULL;
        at += (step != 0ULL) ? step : 1ULL;
    }
    return units;
}

// The block of Column Selection Mode set. The anchor goes at the unit `at` of the line `row`. The cursor goes at that
// unit of the line `place`'s, and the selection runs between
EMBED_INLINE void window_block_set(const GuiWindowCtx *args)
{
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key,
                     .input = &(CliViewInput){.type = CLI_VIEW_POSITION, .row = args->row, .column = args->at},
                     .err_msg = &err_msg);
    (void)EMBED_CALL(
        cli_view_input_table.input, CliViewInputCfg, .key = key,
        .input = &(CliViewInput){.type = CLI_VIEW_POSITION, .row = args->place->line, .column = args->at, .shift = 1},
        .err_msg = &err_msg);
}

// A block's copy into the clipboard: each line's span of the block as UTF-8, the lines joined by a line end. Where
// `on`, the block's spans then go, as Cut takes them. The text is in a cell of the temporary tier for this call alone
EMBED_INLINE void window_block_copied(const GuiWindowCtx *args)
{
    const CliViewFrame *const frame = args->window_read->editor.frame;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const unsigned long long first =
        (frame->anchor.line < frame->cursor.line) ? frame->anchor.line : frame->cursor.line;
    const unsigned long long last = (frame->anchor.line < frame->cursor.line) ? frame->cursor.line : frame->anchor.line;
    const unsigned long long low = (frame->anchor.col < frame->cursor.col) ? frame->anchor.col : frame->cursor.col;
    const unsigned long long high = (frame->anchor.col < frame->cursor.col) ? frame->cursor.col : frame->anchor.col;
    // a unit takes 3 bytes of UTF-8 at most, and each line its end
    const unsigned long long bytes = ((last - first + 1ULL) * (((high - low) * 3ULL) + 1ULL)) + 1ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_view_owner);
    unsigned short *const units =
        g_platform_guard->temporary_buf_alloc(((high - low) + 1ULL) * sizeof(unsigned short), g_cli_view_owner);
    if ((text != NULL) && (units != NULL))
    {
        VerbaLinea out = {text, bytes, 0ULL};
        for (unsigned long long line = first; line <= last; line += 1ULL)
        {
            unsigned long long count = 0ULL;
            (void)EMBED_CALL(cli_document_line.line_units, CliDocumentLineUnitsCfg, .key = key, .line = line,
                             .count = &count, .dst = units, .capacity = high - low, .from = low);
            const unsigned long long taken =
                (count > low) ? (((count - low) < (high - low)) ? (count - low) : (high - low)) : 0ULL;
            EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .units = units, .count = taken,
                       .out = &out);
            mmgr_line_put(&out, (line < last) ? "\n" : "");
        }
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = (mmgr_line_finish(&out) != 0ULL) ? text : "");
    }
    g_platform_guard->persistent_buf_release(units, g_cli_view_owner);
    g_platform_guard->persistent_buf_release(text, g_cli_view_owner);
}

// The input `view_input` taken by the block of Column Selection Mode, a selection across lines while the mode is on.
// Text typed goes over each line's span, with spaces before it on a line shorter than the block's left. Backspace and
// Delete take a block's spans, or one unit before or after a block of no width. Copy and Cut take the block's spans
// into the clipboard. The edits go in as one step, and the block then stands after the text typed. 1 where the block
// took the input
EMBED_INLINE int window_column_input(const GuiWindowCtx *args)
{
    const CliViewInput *const input = args->view_input;
    const CliViewFrame *const frame = args->window_read->editor.frame;
    if (!s_column_mode || (frame == NULL) || (frame->anchor.line == frame->cursor.line))
    {
        return 0;
    }
    const int typed = input->type == CLI_VIEW_TEXT;
    const int keyed = input->type == CLI_VIEW_KEY;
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
    CliEdit *const edits =
        g_platform_guard->temporary_buf_alloc((lines * sizeof(CliEdit)) + text_bytes, g_cli_view_owner);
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
        (void)EMBED_CALL(cli_document_line.line_units, CliDocumentLineUnitsCfg, .key = key, .line = line,
                         .count = &size, .dst = NULL, .capacity = 0ULL, .from = 0ULL);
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
        edits[count] = (CliEdit){(CliPosition){line, from}, (CliPosition){line, to}, text, pad + length};
        count += 1u;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int applied = (count == 0u) || EMBED_CALL(cli_view_edits.apply, CliViewEditsCfg, .key = key, .edit = edits,
                                                    .count = count, .err_msg = &err_msg);
    g_platform_guard->persistent_buf_release(edits, g_cli_view_owner);
    if (!applied)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot make the edit.", .failed = 1});
        return 1;
    }
    // the block stands after the text typed, or where its spans went
    const unsigned long long at = typed
                                      ? low + EMBED_CALL(window_units, GuiWindowCtx, .name = input->text, .row = length)
                                      : (((low == high) && back && (low > 0ULL)) ? low - 1ULL : low);
    const CliPosition end = {last, at};
    EMBED_CALL(window_block_set, GuiWindowCtx, .row = first, .at = at, .place = &end);
    return 1;
}

// `view_input` passed to the view displayed, its frame built anew; `edited` where it can edit the text
EMBED_INLINE void window_view_input(const GuiWindowCtx *args)
{
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if (key == NULL)
    {
        return;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(window_column_input, GuiWindowCtx, .window_read = args->window, .view_input = args->view_input))
    {
        (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = args->view_input,
                         .err_msg = &err_msg);
    }
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = args->window, .edited = args->edited);
    if (args->edited)
    {
        EMBED_CALL(window_frame_telemetry, GuiWindowCtx, .window = args->window, .key = "edit");
    }
}

// the view at `at` displayed, the one displayed before it saved
EMBED_INLINE void window_tab_show(const GuiWindowCtx *args)
{
    if (args->at < cli_view_count())
    {
        cli_view_show(&(CliViewAtCfg){.at = args->at});
        EMBED_CALL(window_displayed, GuiWindowCtx, .window = args->window);
    }
}

// The view at `at` closed and its text let go, as tabs.js closes one. A view with changes not saved closes on a second
// close. The view after it comes on display where it was the one on display
EMBED_INLINE void window_tab_close(const GuiWindowCtx *args)
{
    char key[CLI_NAME_MAX_LEN];
    if (!cli_view_key(&(CliViewAtCfg){.at = args->at, .key_out = key}))
    {
        return;
    }
    if (EMBED_CALL(cli_view_table.modified, CliViewCfg, .key = key) &&
        !cli_view_closing(&(CliViewAtCfg){.at = args->at}))
    {
        cli_view_closing_set(&(CliViewAtCfg){.at = args->at, .closing = 1});
        args->window->pending = 1;
        return;
    }
    cli_view_file_close(&(CliViewAtCfg){.at = args->at});
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = args->window);
}

// Every view closed once, the last first, and those before it stay where they were. A changed one stays, and its close
// waits on a second
EMBED_INLINE void window_tabs_close(const GuiWindowCtx *args)
{
    for (unsigned int at = cli_view_count(); at > 0u; at -= 1u)
    {
        EMBED_CALL(window_tab_close, GuiWindowCtx, .window = args->window, .at = at - 1u);
    }
}

// The view under `key`, the file at the whole path `value`, made ready for its file as the settings ask. It gets a
// format where Format on Save is on and a formatter formats its language. The blanks at its lines' ends go where the
// setting for them is on and the file is not Markdown. In Markdown, two spaces at a line's end break the line. A line
// end goes after its last line where Insert Final Newline is on. A failure goes out as a notice, and the save goes on
EMBED_INLINE void window_save_tidy(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char language[CLI_NAME_MAX_LEN];
    char program[CLI_NAME_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int known = EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = args->value, .id = language);
    if (window->format_on_save && known &&
        EMBED_CALL(cli_format_language.program_get, CliFormatLanguageCfg, .language = language, .program = program) &&
        !EMBED_CALL(cli_view_format_table.format, CliViewFormatCfg, .key = args->key, .full = args->value,
                    .language = language, .err_msg = &err_msg))
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot format the file.", .failed = 1});
        err_msg.at = 0ULL;
    }
    const int markdown = known && EMBED_CALL(window_is, GuiWindowCtx, .name = language, .key = "markdown");
    if ((window->trim || window->final_newline) &&
        !EMBED_CALL(cli_view_tidy_table.tidy, CliViewTidyCfg, .key = args->key, .trim = window->trim && !markdown,
                    .final_newline = window->final_newline, .err_msg = &err_msg))
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot clean up the text.", .failed = 1});
    }
}

// The view at `at` saved to its file as the tree writes every file, and its close waits no more. The save is a break
// for the notices in the queue, or a failed write goes out as a failure's notice. `on` 1 is auto save's write, which
// writes the text as it is. A save of the reader's own makes the text ready for its file first, as the settings ask
EMBED_INLINE void window_tab_save(const GuiWindowCtx *args)
{
    char key[CLI_NAME_MAX_LEN];
    char relative[CLI_PATH_MAX_LEN];
    const char *const root = cli_command_line_root();
    if (!cli_view_key(&(CliViewAtCfg){.at = args->at, .key_out = key}) ||
        !cli_view_path_at(&(CliViewAtCfg){.at = args->at, .path_out = relative}) || (root == NULL))
    {
        return;
    }
    // Line History reads the saved file again at the next step
    s_line_history_key[0] = '\0';
    char full[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = relative, .joined = full);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_view_closing_set(&(CliViewAtCfg){.at = args->at, .closing = 0});
    if (!args->on)
    {
        EMBED_CALL(window_save_tidy, GuiWindowCtx, .window = args->window, .key = key, .value = full);
    }
    // Local History: the file as it is before the write, and as written, stored as its snapshots after the save
    unsigned long long before_size = 0ULL;
    const unsigned char *const before = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = full,
                                                   .size_pointer = &before_size, .owner = g_cli_view_owner);
    if (EMBED_CALL(cli_view_save_table.save, CliViewSaveCfg, .key = key, .full = full, .err_msg = &err_msg))
    {
        cli_notices_break();
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = args->window, .event = GUI_PANE_SAVED);
        unsigned long long size = 0ULL;
        const unsigned char *const written = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = full,
                                                        .size_pointer = &size, .owner = g_cli_view_owner);
        if (written != NULL)
        {
            char history_why[CLI_ERR_MSG_MAX_LEN];
            VerbaLinea history_msg = {history_why, sizeof(history_why), 0ULL};
            (void)EMBED_CALL(cli_history_before.save, CliHistoryBeforeCfg, .root = root, .path = relative,
                             .before = (const char *)before, .before_size = before_size, .text = (const char *)written,
                             .size = size, .err_msg = &history_msg);
        }
        g_platform_guard->persistent_buf_release((void *)(embed_word)written, g_cli_view_owner);
    }
    else
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot save the file.", .failed = 1});
    }
    g_platform_guard->persistent_buf_release((void *)(embed_word)before, g_cli_view_owner);
    args->window->pending = 1;
}

// every view with changes not saved saved, `on` 1 for auto save's writes
EMBED_INLINE void window_tabs_save(const GuiWindowCtx *args)
{
    const unsigned int count = cli_view_count();
    char key[CLI_NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cli_view_key(&(CliViewAtCfg){.at = at, .key_out = key}) &&
            EMBED_CALL(cli_view_table.modified, CliViewCfg, .key = key))
        {
            EMBED_CALL(window_tab_save, GuiWindowCtx, .window = args->window, .at = at, .on = args->on);
        }
    }
}

static void window_save_all(void *context)
{
    EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = (GuiWindow *)context);
}

// The view open on the file at `path` closed and the file opened again, its cursor where it was. The view reads the
// file as the disk now has it, and the view on display before stays on display
static void window_file_reread(void *context, const char *path)
{
    GuiWindow *const window = (GuiWindow *)context;
    const unsigned int count = cli_view_count();
    char open[CLI_PATH_MAX_LEN];
    char key[CLI_NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (!cli_view_path_at(&(CliViewAtCfg){.at = at, .path_out = open}) ||
            !cli_view_key(&(CliViewAtCfg){.at = at, .key_out = key}) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = open, .other = path, .cap = CLI_PATH_MAX_LEN}))
        {
            continue;
        }
        const int displayed = cli_view_displayed();
        CliPosition cursor = {0ULL, 0ULL};
        CliPosition anchor = {0ULL, 0ULL};
        (void)cli_view_cursor(&(CliViewCursorCfg){.key = key, .cursor = &cursor, .anchor = &anchor});
        cli_view_file_close(&(CliViewAtCfg){.at = at});
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)cli_view_file_open(cli_command_line_root(), path, window->rows, window->columns, &cursor, &err_msg);
        // The view opened again is last. Where the one on display before was another and lay past the view closed, it
        // is one place nearer the front
        if ((displayed >= 0) && ((unsigned int)displayed != at))
        {
            cli_view_show(
                &(CliViewAtCfg){.at = (displayed > (int)at) ? (unsigned int)(displayed - 1) : (unsigned int)displayed});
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
    char path[CLI_PATH_MAX_LEN];
    CliPosition place;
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
EMBED_INLINE void window_place_kept(const GuiWindowCtx *args)
{
    WindowPlace *const slot = EMBED_CALL(window_place_slot, GuiWindowCtx, .at = args->at);
    unsigned long long line = 0ULL;
    if (EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = args->window_read, .value_out = slot->path,
                   .row_out = &line))
    {
        slot->place = (CliPosition){line, args->window_read->editor.frame->cursor.col};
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
    EMBED_CALL(window_place_kept, GuiWindowCtx, .window_read = args->window_read, .at = s_places_at);
}

// The window gone to the place before the one it is at, or where `on` is 1 the one after. The place it leaves keeps
// its cursor as it is now. 1, or 0 where there is none that way
EMBED_INLINE int window_place_go(const GuiWindowCtx *args)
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
    EMBED_CALL(window_place_kept, GuiWindowCtx, .window_read = args->window, .at = s_places_at);
    s_places_at = to;
    const CliPosition place = slot->place;
    s_places_going = 1;
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = slot->path, .place = &place);
    s_places_going = 0;
    return 1;
}

// The file at `name` opened as a view and on display, its cursor at `place` where it is not NULL. Else the cursor goes
// where the path's line and column put it. A file refused goes out as a failure's notice. The open records the place
// it left and the place it came to, for Back and Forward, but where they open it
EMBED_INLINE void window_file_open(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!s_places_going)
    {
        // the place the window leaves, kept where the window is at among the places
        if (s_places_count == 0u)
        {
            s_places_count = 1u;
            s_places_at = 0u;
            s_places[s_places_first].path[0] = '\0';
        }
        EMBED_CALL(window_place_kept, GuiWindowCtx, .window_read = window, .at = s_places_at);
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int opened =
        cli_view_file_open(cli_command_line_root(), args->name, window->rows, window->columns, args->place, &err_msg);
    // The far imp sends the file's text, and the window opens the file again as the text comes
    if (opened == CLI_VIEW_FILE_WAITS)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){
            .dst = window->remote_opening, .src = args->name, .cap = sizeof(window->remote_opening)});
        return;
    }
    if (opened < 0)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot open the file.", .failed = 1});
        return;
    }
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
    if (!s_places_going)
    {
        EMBED_CALL(window_place_jumped, GuiWindowCtx, .window_read = window);
    }
}

// A settings file opened, each made an empty object where it is not there yet. Where `on` is 1, it is the tree's
// `.orior/settings.json` in the editor. Else it is the reader's own in orior's folder, outside every tree, as the
// system opens it
EMBED_INLINE void window_settings_file_open(const GuiWindowCtx *args)
{
    char path[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    VerbaLinea line = {path, sizeof(path), 0ULL};
    const char *const root = cli_command_line_root();
    if (args->on && (root != NULL))
    {
        mmgr_line_put(&line, root);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, CLI_SETTINGS_TREE);
    }
    else if (!args->on && EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = path))
    {
        line.at = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)});
        mmgr_line_put(&line, "/settings.json");
    }
    if ((mmgr_line_finish(&line) == 0ULL) || !EMBED_CALL(cli_path_err_msg_type_internal.settings_ensure,
                                                         CliPathErrMsgTypeCtx, .path_out = path, .err_msg = &err_msg))
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot open the settings file.",
            .failed = 1});
        return;
    }
    if (args->on)
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = path, .place = NULL);
        return;
    }
    if (!EMBED_CALL(cli_path_err_msg_name_internal.home_reveal, CliPathErrMsgNameCtx, .path = path,
                    .err_msg = &err_msg))
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot open the settings file.",
            .failed = 1});
    }
}

// The tool `at` of the side_menu on display, or hidden where it shows. Then the terminal's panel opened or closed
// beside the side tool that shows, and the footer tool's pane in it goes. Then a footer tool's pane on display in the
// panel at the foot, the terminal closed where it was open, or hidden where it shows. Last, the explorer listed as it
// shows
EMBED_INLINE void window_tool_toggle(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if ((args->at >= g_gui_tools_count) || g_gui_tools[args->at].menu)
    {
        return;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[args->at].name, .other = "terminal", .cap = 16ULL}))
    {
        window->side_menu.foot = GUI_SIDE_MENU_NONE;
        (void)cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u});
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
        return;
    }
    const GuiPaneTable *const table = EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_gui_tools[args->at].name);
    if ((table != NULL) && table->foot)
    {
        // the tools are fewer than an int counts
        window->side_menu.foot = (window->side_menu.foot == (int)args->at) ? GUI_SIDE_MENU_NONE : (int)args->at;
        if (window->terminal.panel.open && (window->side_menu.foot >= 0))
        {
            (void)cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u});
        }
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = window);
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
        return;
    }
    // a side tool's pane displayed, or collapsed where it shows; another tool's window displayed or hidden; the tools
    // are fewer than an int counts
    if (g_gui_tools[args->at].side)
    {
        EMBED_CALL(gui_sides.toggle, GuiSidesCfg, .sides = &window->sides, .side_menu = &window->side_menu,
                   .at = args->at, .still = window->motion_still, .time_ms = cli_clock_milliseconds());
    }
    else
    {
        window->side_menu.displayed = (window->side_menu.displayed == (int)args->at) ? -1 : (int)args->at;
        window->side_menu.collapsed = 0;
    }
    EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
    EMBED_CALL(window_panels_hide, GuiWindowCtx, .window = window);
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
    EMBED_CALL(window_session_save, GuiWindowCtx, .window = window);
    EMBED_CALL(window_side, GuiWindowCtx, .window = window);
}

// whether the tool `at` of the side_menu shows: the terminal's panel open, or the tool's pane or window on display
EMBED_INLINE int window_tool_shown(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    if (args->at >= g_gui_tools_count)
    {
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[args->at].name, .other = "terminal", .cap = 16ULL}))
    {
        return window->terminal.panel.open;
    }
    // A side tool shows while its pane is in the work, and a side tool marked on display with its pane collapsed does
    // not. The tools are fewer than an int counts
    const int displayed = window->side_menu.displayed == (int)args->at;
    return (window->side_menu.foot == (int)args->at) ||
           (displayed &&
            (!g_gui_tools[args->at].side || EMBED_CALL(window_side_show, GuiWindowCtx, .window_read = window)));
}

// The menus' rows for a list's `fill` row, built as the part's own rows. The retained macros' rows play each by its
// name, then after a line forget each, at GUI_WINDOW_FILL_MACROS of each at max. The tool windows' rows open each tool
// that has a window, with its mark where it shows. Each row has the label of its command, or the tool's own label
#define GUI_WINDOW_FILL_MACROS 11u
static void window_menus_fill(const char *name)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "tool-windows", .cap = 32ULL}))
    {
        for (unsigned int at = 0u; at < g_gui_tools_count; at += 1u)
        {
            if (!g_gui_tools[at].menu)
            {
                cli_menus_own_row(&(CliMenusCfg){.item = &(CliItem){.label = g_gui_tools[at].label,
                                                                    .command = "pane-open",
                                                                    .keys = g_gui_tools[at].keys,
                                                                    .args = g_gui_tools[at].name,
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
    char folder[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        return;
    }
    CliStateEntries entries =
        cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_cli_view_owner});
    CliItem forget;
    const int forgets = cli_menus_named(&(CliMenusCfg){.name = "macro-forget", .item = &forget});
    for (unsigned int pass = 0u; pass < (forgets ? 2u : 1u); pass += 1u)
    {
        unsigned int rows = 0u;
        for (unsigned int at = 0u; (at < entries.count) && (rows < GUI_WINDOW_FILL_MACROS); at += 1u)
        {
            char key[CLI_PATH_MAX_LEN];
            const char *const read = cli_state_entry_key(
                &(CliStateEntryCfg){.entries = &entries, .at = at, .out = key, .capacity = sizeof(key)});
            if ((read == NULL) ||
                !cellul.starts(&(CatenaFinitaCfg){.src = read, .other = GUI_WINDOW_MACRO_KEY, .cap = CLI_PATH_MAX_LEN}))
            {
                continue;
            }
            const char *const macro = read + sizeof(GUI_WINDOW_MACRO_KEY) - 1u;
            if ((pass == 1u) && (rows == 0u))
            {
                cli_menus_own_line();
            }
            // a Forget row shows the catalog's label, then the macro's name
            char label[CLI_LABEL_MAX_LEN];
            VerbaLinea line = {label, sizeof(label), 0ULL};
            mmgr_line_put(&line, (pass == 1u) ? forget.label : "");
            mmgr_line_put(&line, (pass == 1u) ? "  " : "");
            mmgr_line_put(&line, macro);
            if (mmgr_line_finish(&line) != 0ULL)
            {
                cli_menus_own_row(
                    &(CliMenusCfg){.item = &(CliItem){.label = label,
                                                      .command = (pass == 1u) ? "macro-forget" : "macro-play",
                                                      .keys = "",
                                                      .args = macro,
                                                      .needs = "",
                                                      .checks = ""}});
                rows += 1u;
            }
        }
    }
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
}

// whether `name` is among `count` names
EMBED_INLINE int window_name_among(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->words[at], .cap = CLI_LABEL_MAX_LEN}))
        {
            return 1;
        }
    }
    return 0;
}

// The menus' answer to whether an item is off. It is off where it needs a file open and none is, or text chosen in the
// terminal and none is. It is off where it needs the view on display changed and it is not, or any view changed and
// none is. Else it is off where the reader can never choose it
static int window_item_disabled(const CliItem *item)
{
    const char *const needs = item->needs;
    const int needs_editor = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "editor") ||
                             EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "tab");
    const int needs_chosen = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "terminal-chosen");
    const int needs_displayed_changed = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "changed-active");
    const int needs_changed = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "changed");
    const int never = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "never");
    const int needs_tabs = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "tabs");
    const int needs_others = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "others");
    int changed = 0;
    const unsigned int count = cli_view_count();
    char key[CLI_NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        changed = changed || (cli_view_key(&(CliViewAtCfg){.at = at, .key_out = key}) &&
                              EMBED_CALL(cli_view_table.modified, CliViewCfg, .key = key));
    }
    const char *const displayed = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const int displayed_changed =
        (displayed != NULL) && EMBED_CALL(cli_view_table.modified, CliViewCfg, .key = displayed);
    return never || (needs_editor && (count == 0u)) || (needs_tabs && (count == 0u)) ||
           (needs_others && (count < 2u)) ||
           (needs_chosen && !cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = needs})) ||
           (needs_displayed_changed && !displayed_changed) || (needs_changed && !changed);
}

// The menus' answer to the state an item shows. Reduce Motion shows the saved setting or the system's wish, and Focus
// shows while it stops the notices. Then the terminal's own
static int window_item_checked(const CliItem *item)
{
    const char *const checks = item->checks;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_REDUCE_KEY))
    {
        return (s_window != NULL) && (s_window->motion_saved || s_window->motion_system);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "focus"))
    {
        return cli_notices_focused();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_AUTHORS_KEY))
    {
        return EMBED_CALL(cli_git_log.authors, CliGitLogCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = CLI_CRUMBS_KEY))
    {
        return EMBED_CALL(cli_crumbs.displayed, CliCrumbsCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "sticky-scroll"))
    {
        return cli_view_sticky();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_FUZZY_KEY))
    {
        return cli_quick_fuzzy();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_COLUMN_KEY))
    {
        return s_column_mode;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "line-history"))
    {
        return s_line_history != NULL;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "smooth-scroll"))
    {
        return (s_window != NULL) && s_window->scroll_smooth;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "whitespace"))
    {
        return (s_window != NULL) && s_window->editor.whitespace;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "tool-shown"))
    {
        // a tool window's row carries the tool's name as its word
        return (s_window != NULL) && EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = s_window,
                                                .at = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = item->args));
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "margin-line"))
    {
        return (s_window != NULL) && s_window->editor.margin_line;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "parallel-tests"))
    {
        return EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "auto-collapse"))
    {
        return (s_window != NULL) && s_window->autohide_wanted;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "auto-save"))
    {
        return (s_window != NULL) && s_window->autosave;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_FORMAT_ON_SAVE_KEY))
    {
        return (s_window != NULL) && s_window->format_on_save;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_TRIM_KEY))
    {
        return (s_window != NULL) && s_window->trim;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_FINAL_NEWLINE_KEY))
    {
        return (s_window != NULL) && s_window->final_newline;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "macro-recording"))
    {
        return (s_window != NULL) && s_window->macro_recording;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_OPERATOR_KEY))
    {
        return (s_window != NULL) && s_window->operator_next_line;
    }
    return cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = checks});
}

static void window_key_take(const GuiWindowCtx *args);

// the view whose key is `name`: its place, or the views' count where none is
EMBED_INLINE unsigned int window_tab_at(const GuiWindowCtx *args)
{
    const unsigned int count = cli_view_count();
    char key[CLI_NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cli_view_key(&(CliViewAtCfg){.at = at, .key_out = key}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = key, .other = args->name, .cap = CLI_NAME_MAX_LEN}))
        {
            return at;
        }
    }
    return count;
}

// `text` put on the system's clipboard
EMBED_INLINE void window_clipboard_put(const GuiWindowCtx *args)
{
    (void)cli_clipboard_text_write(&(CliSizeTextCtx){
        .size = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES}), .text = args->name});
}

// The folder under the tree of the row `name`, into `value_out`, sized for CLI_PATH_MAX_LEN. That is the row itself
// where it is a folder. A file's folder is its path up to its last slash, and the tree's top where it has none. 1, or 0
// where no tree is open
EMBED_INLINE int window_row_folder(const GuiWindowCtx *args)
{
    const char *const root = cli_command_line_root();
    if (root == NULL)
    {
        return 0;
    }
    char full[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = args->name, .joined = full);
    VerbaLinea folder = {args->value_out, CLI_PATH_MAX_LEN, 0ULL};
    const int is_folder = EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = full);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_PATH_MAX_LEN});
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = args->name, .cap = length, .byte = '/'});
    // the slash lies in the name
    mmgr_line_put_n(&folder, args->name,
                    is_folder ? length : ((slash != NULL) ? (unsigned long long)(slash - args->name) : 0ULL));
    (void)mmgr_line_finish(&folder);
    return mmgr_line_ok(&folder);
}

// The path under the tree that Cut or Copy kept, empty for none, and whether a paste moves it
static char s_files_kept[CLI_PATH_MAX_LEN];
static int s_files_kept_moves;

// The kept path pasted into the folder `name` of the tree, or into the folder of the file `name`. A path that moves
// is kept no more once it moves. The explorer lists again, and a notice tells why a paste failed
EMBED_INLINE void window_files_pasted(const GuiWindowCtx *args)
{
    if (s_files_kept[0] == '\0')
    {
        cli_notice_post(&(CliNoticesCfg){.text = "Cut or copy a file or a folder first.", .failed = 1});
        return;
    }
    const char *const root = cli_command_line_root();
    char into[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(window_row_folder, GuiWindowCtx, .name = args->name, .value_out = into))
    {
        return;
    }
    const char *const from[1] = {s_files_kept};
    char pairs[(2u * CLI_PATH_MAX_LEN) + 64u];
    VerbaLinea out = {pairs, sizeof(pairs), 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_files_paste, CliFilesPasteCfg, .root = root, .into = into, .from = from, .count = 1u,
                    .moving = s_files_kept_moves, .out = &out, .err_msg = &err_msg))
    {
        cli_notice_post(
            &(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The paste failed.", .failed = 1});
        return;
    }
    s_files_kept[0] = s_files_kept_moves ? '\0' : s_files_kept[0];
    cli_files_explorer_refresh();
    args->window->pending = 1;
}

// the file under the tree that Select for Compare kept, empty for none
static char s_files_compared[CLI_PATH_MAX_LEN];

// The diff view opened over the editor with the file `value` on the left and the file `name` on the right, both under
// the tree. A notice tells why it did not open
EMBED_INLINE void window_files_compared(const GuiWindowCtx *args)
{
    if ((args->value == NULL) || (args->value[0] == '\0'))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "Select a file to compare first.", .failed = 1});
        return;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = cli_command_line_root(),
                   .source = CLI_DIFF_VIEW_FILES, .path = args->value, .other_path = args->name, .err_msg = &err_msg))
    {
        EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &s_work, .table = &gui_diffview_table,
                   .frame = &args->window->frame);
        args->window->pending = 1;
        return;
    }
    cli_notice_post(
        &(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The comparison failed.", .failed = 1});
}

// The commands the parts' menus run with their rows' `words`, `count` of them. A path opens, or a folder of the tree
// opens or closes. A path, a commit's id or its message goes on the clipboard. The explorer lists again or its folders
// close.
//
// The tab of a path closes, or every tab but it. A commit's files open or close. Returns 1, or 0 where `name` is none
// of them
EMBED_INLINE int window_words_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
            EMBED_CALL(cli_git_log.message, CliGitLogCfg, .name = first, .out = &out,
                       .root = cli_command_line_root()) &&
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
        VerbaLinea kept = {s_files_kept, sizeof(s_files_kept), 0ULL};
        mmgr_line_put(&kept, first);
        s_files_kept_moves = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-cut");
        if (mmgr_line_finish(&kept) == 0ULL)
        {
            s_files_kept[0] = '\0';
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
        char folder[CLI_PATH_MAX_LEN];
        char whole[CLI_PATH_MAX_LEN];
        if (EMBED_CALL(window_row_folder, GuiWindowCtx, .name = first, .value_out = folder))
        {
            EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = cli_command_line_root(), .relative = folder,
                       .joined = whole);
            const char *const words[1] = {whole};
            (void)cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "new", .words = words, .count = 1u});
            EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
        }
        return 1;
    }
    // Select for Compare keeps the row's file, and Compare with Selected shows it beside the row's file
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-select-compare"))
    {
        VerbaLinea kept = {s_files_compared, sizeof(s_files_compared), 0ULL};
        mmgr_line_put(&kept, first);
        if (mmgr_line_finish(&kept) == 0ULL)
        {
            s_files_compared[0] = '\0';
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "file-compare"))
    {
        EMBED_CALL(window_files_compared, GuiWindowCtx, .window = window, .name = first,
                   .value = (args->count > 1u) ? args->words[1] : s_files_compared);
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
        if (at < cli_view_count())
        {
            EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = at);
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-close-others"))
    {
        // every other view closed once, the last first, a changed one located for a second close
        char key[CLI_NAME_MAX_LEN];
        for (unsigned int at = cli_view_count(); at > 0u; at -= 1u)
        {
            if (cli_view_key(&(CliViewAtCfg){.at = at - 1u, .key_out = key}) &&
                !cellul.eq(&(CatenaFinitaCfg){.src = key, .other = first, .cap = CLI_NAME_MAX_LEN}))
            {
                EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = at - 1u);
            }
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "commit-files"))
    {
        (void)EMBED_CALL(cli_git_log.toggle_id, CliGitLogCfg, .name = first, .root = cli_command_line_root());
        return 1;
    }
    return 0;
}

// A Comms command run by the CLI. The Comms pane shows in the panel at the foot where the command shows a view of it.
// The text it answers goes on the clipboard, and the file it answers opens. Returns 1, or 0 where `name` is no Comms
// command
EMBED_INLINE int window_comms_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char clipboard_text[GUI_WINDOW_MESSAGE_MAX];
    char open_text[CLI_PATH_MAX_LEN];
    VerbaLinea clipboard = {clipboard_text, sizeof(clipboard_text), 0ULL};
    VerbaLinea open_out = {open_text, sizeof(open_text), 0ULL};
    int displayed = 0;
    if (!EMBED_CALL(cli_comms_command.run, CliCommsCommandCfg, .name = args->name, .words = args->words,
                    .count = args->count, .clipboard = &clipboard, .open_out = &open_out, .displayed_out = &displayed))
    {
        return 0;
    }
    for (unsigned int at = 0u; displayed && (at < g_gui_tools_count); at += 1u)
    {
        // the tools are fewer than an int counts
        if (cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = "comms", .cap = 16ULL}) &&
            (window->side_menu.foot != (int)at))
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
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : "";
    const unsigned long long line = (window->editor.frame != NULL) ? window->editor.frame->cursor.line : 0ULL;
    const int next = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "next-change");
    CliPosition place = {0ULL, 0ULL};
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
        const CliViewInput positioned = {.type = CLI_VIEW_POSITION, .row = place.line, .column = place.col};
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &positioned, .edited = 0);
    }
    return 1;
}

// The name at `line`, `col` of the view displayed, the file at `path`, renamed to `name` in every file of the tree.
// Returns 1 with the count of places and files in a notice, or 0 with why in a notice
EMBED_INLINE int window_rename_applied(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned int files = 0u;
    // a place in a file is far inside what an unsigned int counts
    const int written = cli_references_rename(&(CliReferencesPlaceCfg){.path = args->key,
                                                                       .line = (unsigned int)args->place->line,
                                                                       .col = (unsigned int)args->place->col,
                                                                       .name = args->name,
                                                                       .root = cli_command_line_root(),
                                                                       .rows = window->rows,
                                                                       .columns = window->columns,
                                                                       .files_out = &files,
                                                                       .err_msg = &err_msg});
    if (written <= 0)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The cursor is not on a known symbol.", .failed = 1});
        return 0;
    }
    char said[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    // an int that is positive counts the places written
    mmgr_line_decimal(&line, (unsigned long long)written, 1u);
    mmgr_line_put(&line, (written == 1) ? " place in " : " places in ");
    mmgr_line_decimal(&line, files, 1u);
    mmgr_line_put(&line, (files == 1u) ? " file renamed to " : " files renamed to ");
    mmgr_line_put(&line, args->name);
    mmgr_line_ch(&line, '.');
    (void)mmgr_line_finish(&line);
    cli_notice_post(&(CliNoticesCfg){.text = said, .failed = 0});
    EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
    return 1;
}

// the rename box's name accepted: the name the box opened on renamed to the box's text, and the box closed
EMBED_INLINE void window_rename_accepted(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char path[CLI_PATH_MAX_LEN];
    const CliPosition place = window->rename.from;
    char name[CLI_NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = name, .src = window->rename.text, .bytes = sizeof(name)});
    EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->rename);
    if ((key != NULL) && EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = key, .path_out = path))
    {
        (void)EMBED_CALL(window_rename_applied, GuiWindowCtx, .window = window, .key = path, .place = &place,
                         .name = name);
    }
}

// Go to Definition, Find Usages and Rename Symbol, each on the name at the cursor of the view displayed. The first
// opens the file at the declaration the hover shows first. The second finds the references and shows the References
// pane. The third renames the name to the word given, or opens the rename box over the name where the words give none.
// Returns 1, or 0 with why in a notice
EMBED_INLINE int window_symbol_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char path[CLI_PATH_MAX_LEN];
    CliPosition cursor = {0ULL, 0ULL};
    if ((key == NULL) || !EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = key, .path_out = path) ||
        !cli_view_cursor(&(CliViewCursorCfg){.key = key, .cursor = &cursor, .anchor = NULL}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "No file is open in the editor.", .failed = 1});
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "definition"))
    {
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        char word_found[CLI_NAME_MAX_LEN];
        if (!EMBED_CALL(cli_view_line.word_at, CliViewLineCfg, .key = key, .line_value = cursor.line,
                        .col_value = cursor.col, .from = &from, .to = &to, .word_text = word_found,
                        .capacity = sizeof(word_found)))
        {
            cli_notice_post(&(CliNoticesCfg){.text = "The cursor is not on a symbol.", .failed = 1});
            return 0;
        }
        char found[CLI_PATH_MAX_LEN];
        unsigned long long line = 0ULL;
        unsigned long long col = 0ULL;
        // a line of a file is far inside what an unsigned int counts
        if (!cli_references_definition(&(CliReferencesPlaceCfg){.root = cli_command_line_root(),
                                                                .path = path,
                                                                .key = key,
                                                                .line = (unsigned int)cursor.line,
                                                                .name = word_found,
                                                                .path_out = found,
                                                                .line_out = &line,
                                                                .col_out = &col}))
        {
            cli_notice_post(
                &(CliNoticesCfg){.text = "The window cannot find a declaration of this symbol.", .failed = 1});
            return 0;
        }
        const CliPosition place = {line, col};
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = found, .place = &place);
        return 1;
    }
    // The references of the name at the cursor, or the callers of the function on the cursor's line, in the
    // References pane
    const int callers = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-callers");
    if (callers || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "usages"))
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        // a place in a file is far inside what an unsigned int counts
        const CliReferencesPlaceCfg place = {.path = path,
                                             .line = (unsigned int)cursor.line,
                                             .col = (unsigned int)cursor.col,
                                             .root = cli_command_line_root(),
                                             .err_msg = &err_msg};
        const int found = callers ? cli_references_callers(&place) : cli_references_find(&place);
        if (found != 1)
        {
            const char *const none =
                callers ? "The cursor is not on a known function." : "The cursor is not on a known symbol.";
            cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : none, .failed = 1});
            return 0;
        }
        // the References pane displayed where it is not, its rows read anew
        const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "references");
        // the tools are fewer than an int counts
        if ((tool < g_gui_tools_count) && (window->side_menu.displayed != (int)tool))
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
        cli_notice_post(&(CliNoticesCfg){.text = "The cursor is not on a symbol.", .failed = 1});
        return 0;
    }
    return 1;
}

// The Run menu's test commands, as the Testing pane's buttons run them. A run saves every view first. Run Failed Tests
// runs again the tests whose last outcome failed, and Stop Tests stops the run. Run Tests in Parallel turns the spread
// over the cores on or off, from its word or from where it is. 1 where `name` is one of them, else 0
EMBED_INLINE int window_tests_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "run-failed-tests"))
    {
        EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = window);
        (void)EMBED_CALL(cli_tests_pane.run, CliTestsPaneCfg, .root = cli_command_line_root(), .failed = 1);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "stop-tests"))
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

// The max words that a command the command line runs takes in its terminal tab, the command among them
#define GUI_WINDOW_TERMINAL_WORDS 32u

// A command of the catalog that impero runs at a terminal or in its console, run by impero in a terminal tab of its
// own. That is the program in the window's own folder, the command after it with its words. 1 where `name` is such a
// command, whether the tab starts or a notice tells why not; 0 where it is not one
EMBED_INLINE int window_terminal_item_run(const GuiWindowCtx *args)
{
    CliItem item;
    if (!(cli_menus_named(&(CliMenusCfg){.name = args->name, .item = &item}) ||
          cli_chain_item(&(CliCommandsMenuCfg){.word_text = args->name, .item = &item})) ||
        (!item.terminal && !item.console))
    {
        return 0;
    }
    char program[CLI_PATH_MAX_LEN];
    const unsigned long long length = EMBED_CALL(cli_path_capacity_internal.program_own, CliPathCapacityCtx,
                                                 .path_out = program, .capacity_bytes = sizeof(program))
                                          ? cellul.len(&(CatenaFinitaCfg){.src = program, .cap = sizeof(program)})
                                          : 0ULL;
    // the window's folder, the program's path to its last separator
    const unsigned long long folder =
        length - cellul.span_not_last(&(CatenaFinitaCfg){.src = program, .cap = length, .other = "/\\"});
    VerbaLinea line = {program, sizeof(program), folder};
    mmgr_line_put(&line, g_cli_install_names[0]);
    mmgr_line_put(&line, g_cli_system_facts.program_end);
    const char *words[GUI_WINDOW_TERMINAL_WORDS];
    words[0] = args->name;
    for (unsigned int at = 0u; (at < args->count) && (at + 1u < GUI_WINDOW_TERMINAL_WORDS); at += 1u)
    {
        words[at + 1u] = args->words[at];
    }
    if ((folder == 0ULL) || (mmgr_line_finish(&line) == 0ULL))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "The window cannot find impero in its folder.", .failed = 1});
        return 1;
    }
    if ((args->count + 1u > GUI_WINDOW_TERMINAL_WORDS) ||
        !cli_terminal_tabs_run(&(CliTerminalTabsCfg){.name = program, .words = words, .count = args->count + 1u}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = "The terminal has no room for the command.", .failed = 1});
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
    const unsigned int count = cli_view_count();
    const unsigned long long rooms = (unsigned long long)count * CLI_PATH_MAX_LEN;
    char *const cell = (count != 0u) ? g_platform_guard->temporary_buf_alloc(
                                           rooms + ((unsigned long long)count * sizeof(const char *)), g_cli_view_owner)
                                     : NULL;
    // Explicit cast reads the cell past the rooms, a whole number of pointers' alignment, as the pointers to them
    const char **const paths = (cell != NULL) ? (const char **)(void *)(cell + rooms) : NULL;
    unsigned int given = 0u;
    for (unsigned int at = 0u; (cell != NULL) && (at < count); at += 1u)
    {
        char *const path = cell + ((unsigned long long)at * CLI_PATH_MAX_LEN);
        if (cli_view_path_at(&(CliViewAtCfg){.at = at, .path_out = path}))
        {
            paths[given] = path;
            given += 1u;
        }
    }
    const unsigned int stopped = ((count == 0u) || (cell != NULL))
                                     ? cli_servers_stop_idle(&(CliServersPathsCfg){.paths = paths, .count = given})
                                     : 0u;
    g_platform_guard->persistent_buf_release(cell, g_cli_view_owner);
    char said[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    mmgr_line_put(&line, "Language servers stopped: ");
    mmgr_line_decimal(&line, stopped, 1u);
    (void)mmgr_line_finish(&line);
    cli_notice_post(&(CliNoticesCfg){.text = said, .failed = 0});
}

// the command `name` run with its `count` `words`, its keys `value`, whoever asked for it
static int window_command_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "preferences") && (args->count >= 2u))
    {
        // a setting the CLI wrote to settings.json as it sent it here, its key and its text the command's words
        EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = args->words[0],
                   .value = args->words[1]);
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "preferences"))
    {
        EMBED_CALL(window_preferences_toggle, GuiWindowCtx, .window = window);
        // Preferences opened lists its rows anew from the settings as they are, which the CLI writes to as it goes
        char folder[CLI_PATH_MAX_LEN];
        if (window->preferences.displayed &&
            EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
        {
            CliStateEntries fresh =
                cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_cli_view_owner});
            EMBED_CALL(window_preference_rows_read, GuiWindowCtx, .window = window, .entries = &fresh);
            cli_state_entries_release(&(CliStateEntriesCfg){.entries = &fresh});
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "settings-own") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "settings-tree"))
    {
        EMBED_CALL(window_settings_file_open, GuiWindowCtx, .window = window,
                   .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "settings-tree"));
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
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "maven-settings"))
    {
        // Maven's settings for the reader in the editor, made where they are not there yet
        char path[CLI_PATH_MAX_LEN];
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const int found = EMBED_CALL(cli_maven_out_internal.user_settings, CliMavenOutCtx, .out_capacity = path);
        if (!found)
        {
            mmgr_line_put(&err_msg, "impero cannot find the home folder that Maven's settings are in");
        }
        if (found && EMBED_CALL(cli_path_text_err_msg_internal.home_file_ensure, CliPathTextErrMsgCtx, .path = path,
                                .text = CLI_MAVEN_SETTINGS_EMPTY, .err_msg = &err_msg))
        {
            EMBED_CALL(window_own_file_open, GuiWindowCtx, .window = window, .name = path);
        }
        else
        {
            cli_notice_post(&(CliNoticesCfg){
                .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : "The window cannot open Maven's settings.",
                .failed = 1});
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "back") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "forward"))
    {
        ran = EMBED_CALL(window_place_go, GuiWindowCtx, .window = window,
                         .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "forward"));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "status-show") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "status-move") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "status-reset"))
    {
        ran = EMBED_CALL(window_status_run, GuiWindowCtx, .name = name, .words = args->words, .count = args->count);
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
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "quick-doc"))
    {
        // the hover of the word at the cursor
        cli_servers_panels_caret_hover();
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "parameter-info"))
    {
        // the signature of the call the cursor is in
        cli_servers_panels_signature_show();
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "side-bar"))
    {
        // the side pane collapsed where it shows, else shown with the side tool it had, the explorer where it had none
        const int displayed = window->side_menu.displayed;
        unsigned int at = 0u;
        if ((displayed >= 0) && ((unsigned int)displayed < g_gui_tools_count) && g_gui_tools[displayed].side)
        {
            // the tool displayed is among the tools where it is not negative
            at = (unsigned int)displayed;
        }
        else
        {
            while ((at < g_gui_tools_count) &&
                   !cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = "explorer", .cap = 16ULL}))
            {
                at += 1u;
            }
        }
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "next-problem") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "previous-problem"))
    {
        (void)EMBED_CALL(window_problem_go, GuiWindowCtx, .window = window,
                         .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "next-problem"));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "new-window"))
    {
        // a window of its own on the folder named, or on the same tree where the words name none
        char folder[CLI_PATH_MAX_LEN];
        if (args->count != 0u)
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = args->words[0], .value_out = folder);
        }
        ran = EMBED_CALL(window_folder_window_open, GuiWindowCtx,
                         .name = (args->count != 0u) ? folder : cli_command_line_root());
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "zoom-in") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "zoom-out") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "zoom-reset"))
    {
        EMBED_CALL(window_zoom_stepped, GuiWindowCtx, .window = window, .name = name);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "whats-new"))
    {
        // the notes of this release, written from the program to orior's folder and opened in the editor
        char path[CLI_PATH_MAX_LEN];
        VerbaLinea line = {path, sizeof(path), 0ULL};
        char home[CLI_PATH_MAX_LEN];
        if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = home))
        {
            mmgr_line_put(&line, home);
            mmgr_line_put(&line, "/release_notes.md");
        }
        if ((line.at != 0ULL) && (mmgr_line_finish(&line) != 0ULL) &&
            EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = path,
                       .bytes = (const char *)g_cli_release_notes, .size = g_cli_release_notes_size, .fresh = 1))
        {
            EMBED_CALL(window_own_file_open, GuiWindowCtx, .window = window, .name = path);
        }
        else
        {
            cli_notice_post(&(CliNoticesCfg){.text = "The window cannot write the release notes.", .failed = 1});
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "close-editor"))
    {
        // the view displayed is among the views
        const int displayed = cli_view_displayed();
        if (displayed >= 0)
        {
            EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = (unsigned int)displayed);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "close-all"))
    {
        EMBED_CALL(window_tabs_close, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "last-editor"))
    {
        // the view displayed before is among the views
        const int last = cli_view_last();
        if (last >= 0)
        {
            EMBED_CALL(window_tab_show, GuiWindowCtx, .window = window, .at = (unsigned int)last);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "save"))
    {
        // the view displayed is among the views
        const int displayed = cli_view_displayed();
        if (displayed >= 0)
        {
            EMBED_CALL(window_tab_save, GuiWindowCtx, .window = window, .at = (unsigned int)displayed);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "save-all"))
    {
        EMBED_CALL(window_tabs_save, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "focus"))
    {
        cli_notices_focus(&(CliNoticesCfg){.on = !cli_notices_focused()});
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "notice-show-again"))
    {
        if (args->count != 0u)
        {
            cli_notices_show_again(&(CliNoticesCfg){.type = args->words[0]});
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_REDUCE_KEY))
    {
        // on or off by its word, else turned from what shows, the saved setting or the system's wish
        const char *const first_word = (args->count != 0u) ? args->words[0] : "";
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "on");
        const int off = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "off");
        window->motion_saved = on || (!off && !(window->motion_saved || window->motion_system));
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_REDUCE_KEY,
                   .value = window->motion_saved ? "true" : "false");
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 0);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_AUTHORS_KEY))
    {
        // on or off by its word, else turned from what the Git pane shows
        const char *const first_word = (args->count != 0u) ? args->words[0] : "";
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "on");
        const int off = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "off");
        EMBED_CALL(cli_git_log.authors_set, CliGitLogCfg,
                   .on = on || (!off && !EMBED_CALL(cli_git_log.authors, CliGitLogCfg, .at = 0u)),
                   .now_ms = cli_clock_milliseconds());
        window->pending = 1;
    }
    else if (EMBED_CALL(cli_db_pane_tree.command, CliDbPaneTreeCfg, .name = name, .words = args->words,
                        .count = args->count, .root = cli_command_line_root()))
    {
        // the Database pane's own commands: db-choose, db-copy-name, db-first-rows and db-read-again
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
    else if (EMBED_CALL(window_print_run, GuiWindowCtx, .window = window, .name = name))
    {
        // a print command ran
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "debug"))
    {
        EMBED_CALL(window_debug_started, GuiWindowCtx, .window = window,
                   .name = (args->count != 0u) ? args->words[0] : NULL);
    }
    else if (EMBED_CALL(window_quick_is, GuiWindowCtx, .name = name))
    {
        // the quick open for the command, with the command's word typed after what it reads
        const char *const typed = (args->count != 0u) ? args->words[0] : "";
        (void)EMBED_CALL(cli_quick.open, CliQuickCfg, .command = name, .root = cli_command_line_root(),
                         .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .text = typed,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = typed, .cap = CLI_QUICK_TEXT_MAX}),
                         .displayed = EMBED_CALL(gui_quick.displayed, GuiQuickCfg, .frame = &window->frame),
                         .now_ms = cli_clock_milliseconds());
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "line-history"))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = s_line_history != NULL);
        if (!EMBED_CALL(window_line_history_set, GuiWindowCtx, .window = window, .on = on))
        {
            cli_notice_post(&(CliNoticesCfg){.text = "Line History cannot get the memory that it needs.", .failed = 1});
        }
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_COLUMN_KEY))
    {
        s_column_mode = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                   .on = s_column_mode);
        window->editor.column = s_column_mode;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_COLUMN_KEY,
                   .value = s_column_mode ? "true" : "false");
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "fuzzy-files"))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = cli_quick_fuzzy());
        cli_quick_fuzzy_set(&(CliQuickCfg){.on = on});
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_FUZZY_KEY, .value = on ? "true" : "false");
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "shape-search"))
    {
        // the Search pane displayed with the choice of a pattern of code on, and its field takes the keys
        if (!EMBED_CALL(cli_search_pane.on, CliSearchPaneCfg, .which = CLI_SEARCH_SHAPE))
        {
            EMBED_CALL(cli_search_pane.option, CliSearchPaneCfg, .which = CLI_SEARCH_SHAPE,
                       .now_ms = cli_clock_milliseconds());
        }
        const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "search");
        // the tools are fewer than an int counts
        if ((tool < g_gui_tools_count) && (window->side_menu.displayed != (int)tool))
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
        }
        if (tool < g_gui_tools_count)
        {
            window->panes[tool].keys = 1;
        }
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "definition") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "usages") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "peek-callers") ||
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
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "show-changes") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "change-show"))
    {
        // the file's changes against the last commit side by side over the editor, the displayed view's without a word
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = cli_command_line_root(),
                       .source = CLI_DIFF_VIEW_HEAD, .path = (args->count != 0u) ? args->words[0] : NULL,
                       .err_msg = &err_msg))
        {
            EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &s_work, .table = &gui_diffview_table,
                       .frame = &window->frame);
        }
        else if (mmgr_line_finish(&err_msg) != 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
        window->pending = 1;
    }
    else if (EMBED_CALL(window_comms_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        window->pending = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "preview") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "preview-alone"))
    {
        // the mode its word reads, else the command's own turned on or off; the step positions the frame for it
        EMBED_CALL(cli_preview.mode_set, CliPreviewCfg,
                   .mode = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "preview-alone")
                               ? CLI_PREVIEW_ALONE
                               : CLI_PREVIEW_BESIDE,
                   .mode_word = (args->count != 0u) ? args->words[0] : NULL);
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
    else if (cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = name, .words = args->words, .count = args->count}))
    {
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_tests_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a test command of the Run menu ran
    }
    else if (EMBED_CALL(window_terminal_item_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                        .count = args->count))
    {
        // a command of the command line runs in a terminal tab of its own
        part = "terminal";
    }
    else if (args->keyed)
    {
        // the keys brought a command with no branch here, and their own path goes on with them
        part = "keys";
        outcome = "passed";
        ran = 0;
    }
    else if ((args->value != NULL) && (args->value[0] != '\0'))
    {
        // a command with keys and no branch here runs as its keys do
        part = "keys";
        EMBED_CALL(window_key_take, GuiWindowCtx, .window = window, .name = args->value, .on = 0, .keyed = 1);
    }
    else
    {
        // a command of the editor with no keys and no branch here goes to the view by its name. The catalog's item
        // says that it needs the editor
        CliItem item;
        ran = cli_menus_named(&(CliMenusCfg){.name = name, .item = &item}) && (item.needs != NULL) &&
              EMBED_CALL(window_is, GuiWindowCtx, .name = item.needs, .key = "editor");
        part = ran ? "view" : "none";
        outcome = ran ? "ran" : "none";
        if (ran)
        {
            EMBED_CALL(window_key_take, GuiWindowCtx, .window = window, .name = name, .on = 0, .keyed = 1);
        }
    }
    // The command's telemetry line to the error stream: `command <chain> <part> <outcome>`. The part is where it got
    // to: a branch of the window, its keys, the view by its name, a terminal tab, or none. The outcome is ran, refused
    // where its part refused it, passed where its keys go on down their own path, or none
    if (window->telemetry)
    {
        char text[CLI_ERR_MSG_MAX_LEN];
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

// The input `input` put last on the queue of the inputs the window's own pointer drives. The view's thread takes them
// as the system's own after the step. Returns 1, or 0 where the queue is full
EMBED_INLINE int window_driven_put(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (window->driven_count >= GUI_WINDOW_DRIVEN)
    {
        return 0;
    }
    window->driven[window->driven_count] = *args->input;
    window->driven[window->driven_count].hand = args->hand;
    window->driven_count += 1u;
    return 1;
}

// the number the word `name` writes, a pixel or a count
EMBED_INLINE int window_word_number(const GuiWindowCtx *args)
{
    unsigned long long end = 0ULL;
    // a pixel of the client and a count of notches are far inside what an int represents
    return (int)EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = args->name, .at = 0ULL,
                           .size = CLI_POOL_BYTES, .end = &end);
}

// the button the word `name` names: the middle, the right, or the left for any other word and for none
EMBED_INLINE unsigned int window_word_button(const GuiWindowCtx *args)
{
    if (args->name == NULL)
    {
        return GUI_BUTTON_LEFT;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "middle"))
    {
        return GUI_BUTTON_MIDDLE;
    }
    return EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "right") ? GUI_BUTTON_RIGHT : GUI_BUTTON_LEFT;
}

// The hand named `name`, counted from 1, 0 where there is none. A hand in use under that name answers. Else the first
// hand not in use answers, taken for the name where `make` is 1 and the name fits
EMBED_INLINE unsigned int window_hand_named(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    unsigned int free_hand = 0u;
    for (unsigned int at = 0u; at < GUI_WINDOW_HANDS; at += 1u)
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
    hand->shape = GUI_POINTER_ARROW;
    return free_hand;
}

// The hand `hand`, counted from 1, put at x, y in the shape the window is in there where `on`, or taken off the window.
// The view's thread moves its surface, and the frame draws nothing for it
EMBED_INLINE void window_hand_track(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if ((args->hand == 0u) || (args->hand > GUI_WINDOW_HANDS))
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
    GuiWindow *const window = args->window;
    const GuiPaneTable *const table = args->table_read;
    GuiPane *const pane = &window->panes[args->at];
    const GuiPaneCfg shape = {.table = table,
                              .pane_read = pane,
                              .frame = &window->frame,
                              .glyphs = (GuiGlyphs *)&window->glyphs,
                              .root = cli_command_line_root()};
    const unsigned int count = (table->rows != NULL) ? table->rows(&shape) : 0u;
    const unsigned long long wanted = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_PATH_MAX_LEN});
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
        const GuiRect region = gui_pane.region(&shape);
        const int top = gui_pane.rows_top(&shape);
        GuiRect rect = gui_pane.row_rect(&each);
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
    GuiWindow *const window = args->window;
    const GuiFrame *const frame = &window->frame;
    const char *const type = args->key;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "tool"))
    {
        const unsigned int at = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = name);
        if (at == g_gui_tools_count)
        {
            return 0;
        }
        *args->rect_out = EMBED_CALL(gui_side_menu.button, GuiSideMenuCfg, .frame = frame, .at = at);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "bar"))
    {
        for (unsigned int which = 0u; which < GUI_TOP_MENU_TOOL_NONE; which += 1u)
        {
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = g_gui_top_menu_tools[which].name))
            {
                *args->rect_out = EMBED_CALL(gui_top_menu.tool_rect, GuiTopMenuCfg, .frame = frame, .which = which);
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
            const char *const title = cli_menu_title_text(
                &(CliMenusCfg){.menu = cli_menu_title_menu(&(CliMenusCfg){.at = window->menubar.title[at].menu})});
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
        for (unsigned int at = 0u; at < cli_view_count(); at += 1u)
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
        static const char *const s_controls[GUI_CONTROL_NONE] = {
            [GUI_CONTROL_MINIMIZE] = "minimize", [GUI_CONTROL_MAXIMIZE] = "maximize", [GUI_CONTROL_CLOSE] = "close"};
        for (unsigned int which = 0u; which < GUI_CONTROL_NONE; which += 1u)
        {
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = s_controls[which]))
            {
                *args->rect_out = EMBED_CALL(gui_controls.rect, GuiControlsCfg, .frame = frame, .which = which);
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "grip"))
    {
        if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = frame->terminal))
        {
            return 0;
        }
        *args->rect_out = (GuiRect){frame->terminal.x, frame->terminal.y, frame->terminal.width, 1};
        return 1;
    }
    const int row = EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "row");
    if (!row && !EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "action"))
    {
        return 0;
    }
    // Try the side pane first, then the foot pane.
    for (unsigned int foot = 0u; foot < 2u; foot += 1u)
    {
        const GuiPaneTable *const table = foot ? EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window)
                                               : EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
        const int index = foot ? window->side_menu.foot : window->side_menu.displayed;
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
        const GuiRect rect = EMBED_CALL(
            gui_pane.action_rect, GuiPaneCfg, .table = table, .pane_read = &window->panes[at], .frame = frame,
            .glyphs = (GuiGlyphs *)&window->glyphs, .which = which, .root = cli_command_line_root());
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
EMBED_INLINE void window_glide_step(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const unsigned long long now_ms = cli_clock_milliseconds();
    for (unsigned int hand = 0u; hand <= GUI_WINDOW_HANDS; hand += 1u)
    {
        GuiGlide *const glide = &window->glide[hand];
        if (!glide->active)
        {
            continue;
        }
        const unsigned long long since_ms = (now_ms > glide->last_ms) ? (now_ms - glide->last_ms) : 0ULL;
        // A frame's milliseconds and a speed in pixels a second are small whole numbers.
        const float covered =
            ((float)glide->speed * (float)((since_ms < GUI_GLIDE_STALL_MS) ? since_ms : GUI_GLIDE_STALL_MS)) / 1000.0f;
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
        (void)EMBED_CALL(
            window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
            .input = &(GuiInput){.type = GUI_INPUT_MOVED, .x = (int)(glide->x + 0.5f), .y = (int)(glide->y + 0.5f)});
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
EMBED_INLINE int window_pointer_drive(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
    const GuiInput *last = NULL;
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
        char name[CLI_PATH_MAX_LEN];
        VerbaLinea line = {name, sizeof(name), 0ULL};
        unsigned int speed = GUI_GLIDE_SPEED;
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
        GuiRect rect = {0, 0, 0, 0};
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
                              .input = &(GuiInput){.type = GUI_INPUT_MOVED, .x = to_x, .y = to_y});
        }
        window->glide[hand] = (GuiGlide){1, to_x, to_y, speed, cli_clock_milliseconds(), (float)x, (float)y};
        window->pending = 1;
        return 1;
    }
    const int press = EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "press");
    const int release = EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "release");
    if (press || release || EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "click"))
    {
        if ((window->driven_count + 2u) > GUI_WINDOW_DRIVEN)
        {
            return 0;
        }
        const unsigned int button = EMBED_CALL(window_word_button, GuiWindowCtx, .name = named);
        if (!release)
        {
            (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                             .input = &(GuiInput){.type = GUI_INPUT_DOWN, .x = x, .y = y, .button = button});
        }
        if (!press)
        {
            (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                             .input = &(GuiInput){.type = GUI_INPUT_UP, .x = x, .y = y, .button = button});
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "drag"))
    {
        const unsigned int places = (count - 1u) / 2u;
        if ((places == 0u) || (((count - 1u) % 2u) != 0u) || ((window->driven_count + places + 2u) > GUI_WINDOW_DRIVEN))
        {
            return 0;
        }
        (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                         .input = &(GuiInput){.type = GUI_INPUT_DOWN, .x = x, .y = y, .button = GUI_BUTTON_LEFT});
        int to_x = x;
        int to_y = y;
        for (unsigned int place = 0u; place < places; place += 1u)
        {
            to_x = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[1u + (2u * place)]);
            to_y = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[2u + (2u * place)]);
            (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                             .input = &(GuiInput){.type = GUI_INPUT_MOVED, .x = to_x, .y = to_y});
        }
        return EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                          .input = &(GuiInput){.type = GUI_INPUT_UP, .x = to_x, .y = to_y, .button = GUI_BUTTON_LEFT});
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
                          .input = GUI_WHEEL_INPUT(x, y, rows, rows * GUI_WHEEL_UNITS, 0));
    }
    if (count < 2u)
    {
        return 0;
    }
    return EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                      .input = &(GuiInput){.type = GUI_INPUT_MOVED,
                                           .x = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[0]),
                                           .y = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[1])});
}

// A command the command line asks for, through the interface or as the window started. A path's file opens, or a
// command of the menus, the window's or the view's runs. Returns 1, 0 where its part refused it, and CLI_REACH_NONE
// where it is none of them
static int window_command_named(const char *command, const char *const *words, unsigned int count)
{
    GuiWindow *const window = s_window;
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
        char text[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        const char *const first = (count > 0u) ? words[0] : NULL;
        int ok = 0;
        if (door_macros)
        {
            EMBED_CALL(cli_door_macro.list, CliDoorMacroCfg, .out = NULL);
            window->macro_held = 1;
            return CLI_REACH_HOLD;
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
                return CLI_REACH_HOLD;
            }
        }
        EMBED_CALL(cli_door_macro.answered, CliDoorMacroCfg, .out = &line, .ok = ok);
        window->macro_held = 1;
        return CLI_REACH_HOLD;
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
            (window->preferences.displayed && window->preferences.focused) ? CLI_VIEW_PREFERENCES : CLI_VIEW_MAIN;
        const int asked =
            (count >= first + 3u) &&
            EMBED_CALL(gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .window = window, .owner = owner,
                       .title = words[first], .body = words[first + 1u], .labels = words + first + 2u,
                       .count = count - first - 2u, .preferred = 0u, .held = 1, .error = error);
        return asked ? CLI_REACH_HOLD : 0;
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
            return CLI_REACH_HOLD;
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
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const char *const first = (count > 0u) ? words[0] : NULL;
        int begun = 1;
        if (session_join)
        {
            begun = EMBED_CALL(cli_sessions.join, CliSessionsCfg, .address = first, .root = cli_command_line_root(),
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
        return CLI_REACH_HOLD;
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
            cli_document_telemetry_on();
        }
        else
        {
            cli_document_telemetry_off();
        }
        return 1;
    }
    CliItem item;
    const int keyed = cli_menus_named(&(CliMenusCfg){.name = command, .item = &item});
    // a command under a group of its own, as Preferences' rows run it, has its chain joined by dots
    CliItem chained;
    const int known = keyed || cli_chain_item(&(CliCommandsMenuCfg){.word_text = command, .item = &chained});
    // the window refuses a command of the menus it runs no part for, and the interface answers that it is none of the
    // window's
    if (!known)
    {
        return CLI_REACH_NONE;
    }
    return EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = command,
                      .value = keyed ? item.keys : NULL, .words = words, .count = count);
}

// The bar's tool `at` pressed. Notifications presses the notice the status bar shows, as the page's bell opened the
// notices. Every other tool runs the command of its name, as the menus run theirs. The window refuses a command it has
// no part for, as it refuses any
EMBED_INLINE void window_bar_tool_pressed(const GuiWindowCtx *args)
{
    if (args->at >= GUI_TOP_MENU_TOOLS)
    {
        return;
    }
    if (args->at == GUI_TOP_MENU_TOOL_NOTIFICATIONS)
    {
        cli_notices_press(&(CliNoticesCfg){.part = CLI_NOTICES_PRESS_NOTICE});
        args->window->pending = 1;
        return;
    }
    (void)window_command_named(g_gui_top_menu_tools[args->at].name, NULL, 0u);
}

// the tool whose keys are the key `name`, -1 for none
EMBED_INLINE int window_tool_key(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < g_gui_tools_count; at += 1u)
    {
        const char *const keys = g_gui_tools[at].keys;
        if ((keys[0] != '\0') && cli_menus_keys_name(&(CliMenusCfg){.keys = keys, .name = args->name}))
        {
            // the tools are fewer than an int counts
            return (int)at;
        }
    }
    return -1;
}

// a menu's choice: the menus laid out again and, `on` where the reader chose an item, the `item`'s command run with
// its keys
EMBED_INLINE void window_menu_chosen(const GuiWindowCtx *args)
{
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = args->window);
    if (args->on)
    {
        // A part's own row runs with the words its args carry, a tab between two of them. A path or an id holds no
        // tab
        const char *const own_word = cli_menus_own_word(&(CliMenusCfg){.item_args = args->item->args});
        char copied[CLI_PATH_MAX_LEN];
        const char *words[GUI_WINDOW_WORDS];
        const unsigned int count = (own_word != NULL)
                                       ? EMBED_CALL(window_words_split, GuiWindowCtx, .name = own_word,
                                                    .value_out = copied, .words_out = words, .byte = '\t')
                                       : 0u;
        // a person chose the row, and a command that needs its words asks for them
        args->window->words_asking = 1;
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = args->window, .name = args->item->command,
                         .value = args->item->keys, .words = words, .count = count);
        args->window->words_asking = 0;
    }
}

// What a choice of the quick open opens: a file at its place where it has one, or a command run with its keys
EMBED_INLINE void window_quick_chosen(const GuiWindowCtx *args)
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
        args->window->words_asking = 1;
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = args->window, .name = choice->command,
                         .value = choice->keys);
        args->window->words_asking = 0;
    }
}

// The key `name` taken, `on` where the name's pane is and no view takes it. The menu key and Shift+F10 open the
// terminal's menu at its key field while the panel takes the keys. They open the view's menu under the caret while the
// editor has them. The panel takes the keys ahead of the window while no menu is open. Then the menus' keys, a
// command's own, a tool's, the panels' and else the view's
static void window_key_take(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    // The quick open takes every key while it is open, and the keys of its commands open it. A choice opens its file
    // or runs its command
    CliQuickChoice choice = {CLI_QUICK_CHOSE_NONE, "", {0ULL, 0ULL}, 0, "", ""};
    if (!window->rename.open && !window->remote.open && !window->words.open &&
        EMBED_CALL(gui_quick.key, GuiQuickCfg, .frame = &window->frame, .name = name, .root = cli_command_line_root(),
                   .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u), .now_ms = cli_clock_milliseconds(),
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
            char typed[CLI_NAME_MAX_LEN];
            char command[CLI_LABEL_MAX_LEN];
            char keys[CLI_LABEL_MAX_LEN];
            memor.cpy(&(MemoriaCfg){.dst = typed, .src = window->words.text, .bytes = sizeof(typed)});
            memor.cpy(&(MemoriaCfg){.dst = command, .src = window->words_command, .bytes = sizeof(command)});
            memor.cpy(&(MemoriaCfg){.dst = keys, .src = window->words_keys, .bytes = sizeof(keys)});
            // the pattern the box opened with, still whole, is no words the reader typed
            const int typed_some = !window->words.selected;
            EMBED_CALL(gui_rename.close, GuiRenameCfg, .rename = &window->words);
            if ((answer == GUI_RENAME_ACCEPTS) && typed_some)
            {
                char copied[CLI_PATH_MAX_LEN];
                const char *words[GUI_WINDOW_WORDS];
                const unsigned int count = EMBED_CALL(window_words_split, GuiWindowCtx, .name = typed,
                                                      .value_out = copied, .words_out = words, .byte = ' ');
                window->words_asking = 1;
                (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = command, .value = keys,
                                 .words = words, .count = count);
                window->words_asking = 0;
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
    const int menu_key = (cli_menus_levels() == 0u) && !args->on &&
                         (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "ContextMenu") ||
                          EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "Shift+F10"));
    if (menu_key && cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-keys"}))
    {
        cli_menus_own_open(&(CliMenusCfg){.rows = cli_terminal_tabs_menu(),
                                          .count = CLI_TERMINAL_MENU_ROWS,
                                          .place = CLI_MENU_PLACE_TERMINAL_KEYS,
                                          .x = 0,
                                          .y = 0});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    if (menu_key && window->editing && EMBED_CALL(window_editor_menu, GuiWindowCtx, .window_read = window))
    {
        const GuiRect caret =
            EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg, .editor_read = &window->editor,
                       .glyphs = &window->glyphs, .place = window->frame.editor, .scale = window->frame.scale);
        cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                          .count = cli_menus_own_count(),
                                          .place = CLI_MENU_PLACE_POINT,
                                          .x = caret.x,
                                          .y = caret.y + caret.height});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    if ((cli_menus_levels() == 0u) && !args->on && cli_terminal_tabs_key(&(CliTerminalTabsCfg){.name = name}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    CliItem chosen;
    int chose = 0;
    if (cli_menus_key(&(CliMenusCfg){.name = name, .chosen = &chosen, .chose = &chose}))
    {
        EMBED_CALL(window_menu_chosen, GuiWindowCtx, .window = window, .on = chose, .item = &chosen);
        return;
    }
    if (args->on)
    {
        return;
    }
    // the view over the editor takes its keys, Escape closing it
    if (EMBED_CALL(gui_work.key, GuiWorkCfg, .work = &s_work, .frame = &window->frame, .glyphs = &window->glyphs,
                   .name = name))
    {
        window->pending = 1;
        return;
    }
    // the displayed pane's field, the side's or the foot's, takes the key while it has the keys
    if (EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_pane, GuiWindowCtx, .window = window), .name = name,
                   .root = cli_command_line_root(), .save_all = window_save_all, .context = window) ||
        EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window), .name = name,
                   .root = cli_command_line_root(), .save_all = window_save_all, .context = window))
    {
        window->pending = 1;
        return;
    }
    CliItem item;
    // The catalog's item of the keys runs its command, where these keys are not the ones a command passed on. A person
    // pressed the keys, and a command that needs its words asks for them. A command with no branch here leaves the
    // keys to go on below
    if (!args->keyed && cli_menus_keyed(&(CliMenusCfg){.name = name, .item = &item}))
    {
        window->words_asking = 1;
        const int ran = EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = item.command,
                                   .value = item.keys, .keyed = 1);
        window->words_asking = 0;
        if (ran)
        {
            return;
        }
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
    const int tool = EMBED_CALL(window_tool_key, GuiWindowCtx, .name = name);
    if (tool >= 0)
    {
        // the tool is among the tools
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = (unsigned int)tool);
        return;
    }
    // the change peek takes Escape while it is, ahead of the panels
    if (EMBED_CALL(gui_change_peek.key, GuiChangePeekCfg, .name = name))
    {
        window->pending = 1;
        return;
    }
    if (cli_servers_panels_key(&(CliServersPanelsCfg){.name = name}))
    {
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        window->pending = 1;
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
        return;
    }
    const CliViewInput keyed = {.type = CLI_VIEW_KEY, .name = name};
    EMBED_CALL(window_macro_recorded, GuiWindowCtx, .window = window, .key = "key", .name = name,
               .row = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = GUI_WINDOW_MACRO_BYTES}));
    EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
    EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &keyed, .edited = 1);
}

// from any of the walk's threads: the walk colored lines, the frame, the map and the names taken again as the view's
// thread wakes
static void window_colored(void)
{
    EMBED_ATOMIC_STORE(&s_colored, 1u);
    if (s_woken != NULL)
    {
        s_woken();
    }
}

// What the name does in this session: it is on the first start in it, and goes home on any start after. The session on
// disk is `seconds logon`, and the boot time reads a few seconds either way from one start to the next
EMBED_INLINE void window_wordmark_read(const GuiWindowCtx *args)
{
    char logon[GUI_WINDOW_LOGON_MAX_LEN];
    EMBED_CALL(cli_capacity_logon_internal.logon_by_name, CliCapacityLogonCtx, .logon = logon,
               .capacity_bytes = sizeof(logon));
    const unsigned long long booted = cli_booted_seconds();
    char saved_text[GUI_WINDOW_LOGON_MAX_LEN + 64u];
    const char *const saved = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = args->entries, .key = GUI_WINDOW_WORDMARK_KEY, .out = saved_text, .capacity = sizeof(saved_text)});
    int same = 0;
    if (saved != NULL)
    {
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = CLI_POOL_BYTES});
        unsigned long long end = 0ULL;
        const unsigned long long then =
            EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = saved, .at = 0ULL, .size = size, .end = &end);
        const unsigned long long apart = (then > booted) ? (then - booted) : (booted - then);
        same = (end < size) && (saved[end] == ' ') && (apart < GUI_WINDOW_SESSION_SECONDS) &&
               cellul.eq(&(CatenaFinitaCfg){.src = saved + end + 1ULL, .other = logon, .cap = sizeof(logon)});
    }
    if (same)
    {
        EMBED_CALL(gui_wordmark_still_table.land, GuiWordmarkStillCfg, .wordmark = &args->window->wordmark);
    }
    else
    {
        EMBED_CALL(gui_wordmark_frame.are, GuiWordmarkFrameCfg, .wordmark = &args->window->wordmark,
                   .now_ms = cli_clock_milliseconds());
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
    const char *const group = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = args->entries, .key = GUI_WINDOW_GROUP_KEY, .out = group_text, .capacity = sizeof(group_text)});
    for (unsigned int at = 0u; (group != NULL) && (at < g_gui_tools_count); at += 1u)
    {
        if (g_gui_tools[at].side &&
            cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = group, .cap = 32ULL}))
        {
            // the tools are fewer than an int counts
            args->window->side_menu.displayed = (int)at;
        }
    }
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = args->window, .event = GUI_PANE_DISPLAYED);
}

static void window_start_called(const GuiWindowCfg *args)
{
    GuiWindow *const window = args->window;
    s_window = window;
    s_woken = args->woken;
    window->view_displayed = -1;
    const char *const root = cli_command_line_root();
    window->title = cli_command_line_tree_name();
    EMBED_CALL(cli_document_colored.colors_to, CliDocumentColoredCfg, .colored = window_colored, .threaded = 1);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_commands.read, CliCommandsCfg, .err_msg = &err_msg);
    cli_menus_answers(&(CliMenusOpenCfg){
        .disabled = window_item_disabled, .checked = window_item_checked, .fill = window_menus_fill});
    cli_servers_problems_begin(args->woken);
    cli_servers_panels_begin(&(CliServersPanelsCfg){.root = root});
    char folder[CLI_PATH_MAX_LEN];
    // The entries of orior's folder, read for this call. The modules restore from them, and each copies what it keeps.
    // The entries go back before the call returns
    CliStateEntries entries_read = {NULL, g_cli_view_owner, 0u};
    if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        entries_read = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_cli_view_owner});
    }
    const CliStateEntries *const entries = &entries_read;
    EMBED_CALL(window_macro_bindings_read, GuiWindowCtx, .entries = entries);
    EMBED_CALL(window_status_layout_read, GuiWindowCtx, .entries = entries);
    window_workspace_mounted();
    EMBED_CALL(cli_tests_pane.begin, CliTestsPaneCfg, .woken = args->woken, .entries = entries);
    EMBED_CALL(cli_runs_pane.begin, CliRunsPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_search_pane.begin, CliSearchPaneCfg, .woken = args->woken, .entries = entries);
    EMBED_CALL(cli_git_log.begin, CliGitLogCfg, .woken = args->woken, .entries = entries);
    EMBED_CALL(cli_changes.begin, CliGitChangesCfg, .woken = args->woken);
    EMBED_CALL(cli_preview.begin, CliPreviewCfg, .entries = entries);
    EMBED_CALL(cli_crumbs.begin, CliCrumbsCfg, .entries = entries);
    EMBED_CALL(cli_job_runs_woken.begin, CliJobRunsWokenCfg, .woken = args->woken);
    EMBED_CALL(cli_debug_pane_view.begin, CliDebugPaneViewCfg, .root = root, .woken = args->woken);
    EMBED_CALL(cli_comms_pane.begin, CliCommsPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_db_pane.begin, CliDbPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_breakpoints.begin, CliBreakpointsCfg, .root = root, .entries = entries);
    EMBED_CALL(cli_marks.begin, CliMarksCfg, .root = root, .entries = entries);
    EMBED_CALL(cli_diff_view_option_on.begin, CliDiffViewOptionOnCfg, .entries = entries);
    EMBED_CALL(window_settings_read, GuiWindowCtx, .window = window, .entries = entries);
    EMBED_CALL(window_wordmark_read, GuiWindowCtx, .window = window, .entries = entries);
    cli_notices_restore(&(CliNoticesCfg){.entries = entries});
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = entries, .root = root});
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = window, .starting = 1);
    if (root != NULL)
    {
        EMBED_CALL(window_group_read, GuiWindowCtx, .window = window, .entries = entries);
        cli_view_session_restore(root, entries, window->rows, window->columns);
    }
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries_read});
    // the command the window started with, run as the menus run it
    const CliOutcome *const launch = cli_command_line_launched();
    if (launch->command[0] != '\0')
    {
        const char *words[CLI_LAUNCH_ARGS];
        for (unsigned int at = 0u; at < launch->args; at += 1u)
        {
            words[at] = EMBED_CALL(cli_command_line_table.launch_arg, CliCommandLineCfg, .launch = launch, .at = at);
        }
        (void)window_command_named(launch->command, words, launch->args);
    }
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
    // the pane in sight collapses a rest after the window begins, where the pointer never comes to it
    EMBED_CALL(gui_sides.settle, GuiSidesCfg, .sides = &window->sides, .time_ms = cli_clock_milliseconds());
    if (window->wordmark.exists && !window->wordmark.tree_read)
    {
        EMBED_CALL(gui_wordmark_still_table.tree_read, GuiWordmarkStillCfg, .wordmark = &window->wordmark);
    }
    window->pending = 1;
}

void gui_window_start(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_start_called(args);
    window_frames_given();
}

static void window_step_called(const GuiWindowCfg *args)
{
    GuiWindow *const window = args->window;
    // each command owes the frame that window_command_named gives it
    (void)cli_reach_take(&(CliReachCfg){.run = window_command_named});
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
        cli_reach_held_answer(&(CliReachCfg){.done = 1, .text = counts});
    }
    // a door macro command's answer, given once its steps are all answered or its text is ready
    if (window->macro_held)
    {
        char text[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        int done = 0;
        if (EMBED_CALL(cli_door_macro.step, CliDoorMacroCfg, .out = &line, .done = &done))
        {
            (void)mmgr_line_finish(&line);
            window->macro_held = 0;
            cli_reach_held_answer(&(CliReachCfg){.done = done, .text = text});
        }
        window->pending = 1;
    }
    // a sessions command's answer, given once the module has every host's line
    if (window->sessions_held)
    {
        char text[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        int done = 0;
        if (EMBED_CALL(cli_sessions.step, CliSessionsCfg, .out = &line, .done = &done))
        {
            (void)mmgr_line_finish(&line);
            window->sessions_held = 0;
            cli_reach_held_answer(&(CliReachCfg){.done = done, .text = text});
        }
        window->pending = 1;
    }
    if (cli_servers_problems_step())
    {
        window->side_menu.problems_marked = cli_servers_problems_counts().errors != 0u;
        window->pending = 1;
    }
    if (cli_servers_panels_step())
    {
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        window->pending = 1;
    }
    if (cli_terminal_tabs_step())
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
    }
    window->pending = cli_notices_step() || window->pending;
    if (cli_menus_rest())
    {
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
    if (EMBED_ATOMIC_LOAD(&s_colored) != 0u)
    {
        EMBED_ATOMIC_STORE(&s_colored, 0u);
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
    const unsigned long long now_ms = cli_clock_milliseconds();
    // the query runs listed and the opened live runs read on their beats, and the side_menu's Runs mark goes with them
    if (EMBED_CALL(cli_runs_pane.step, CliRunsPaneCfg, .root = cli_command_line_root(), .now_ms = now_ms,
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = &gui_runs_table)))
    {
        EMBED_CALL(cli_runs_pane.marks, CliRunsPaneCfg, .live_out = &window->side_menu.runs_live,
                   .panicked_out = &window->side_menu.runs_panicked);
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
    if (cli_command_line_remote() && cli_remote_views_changed())
    {
        char opening[CLI_PATH_MAX_LEN];
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = opening, .src = window->remote_opening, .cap = sizeof(opening)});
        window->remote_opening[0] = '\0';
        if (opening[0] != '\0')
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = opening, .place = NULL);
        }
        char refused[CLI_ERR_MSG_MAX_LEN];
        if (cli_remote_views_refused(refused))
        {
            cli_notice_post(&(CliNoticesCfg){.text = refused, .failed = 1});
        }
        window->pending = 1;
    }
    // The Search pane's query runs as its rest passes, or as the watch marks what it found stale. The Git pane's graph
    // and the Changes read again the same way while each is in sight
    window->pending =
        EMBED_CALL(cli_search_pane.step, CliSearchPaneCfg, .root = cli_command_line_root(), .now_ms = now_ms) ||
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
        EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &s_work, .table = &gui_dbgrid_table, .frame = &window->frame);
        window->pending = 1;
    }
    s_db_running = db_running;
    window->pending = EMBED_CALL(cli_db_grid_step.step, CliDbGridStepCfg, .now_ms = now_ms) || window->pending;
    // Line History follows the displayed view
    EMBED_CALL(window_line_history_step, GuiWindowCtx, .window = window);
    // the displayed file's path, which the editor's rows read their breakpoints by
    static char s_editor_path[CLI_PATH_MAX_LEN];
    unsigned long long editor_row = 0ULL;
    window->editor.path = EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window,
                                     .value_out = s_editor_path, .row_out = &editor_row)
                              ? s_editor_path
                              : NULL;
    EMBED_CALL(window_margin_step, GuiWindowCtx, .window = window);
    window->pending = EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = cli_command_line_root(), .now_ms = now_ms,
                                 .on = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                                  .table_read = &gui_git_table)) ||
                      window->pending;
    window->pending = EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = cli_command_line_root(),
                                 .on = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                                  .table_read = &gui_changes_table)) ||
                      window->pending;
    window_clone_step();
    // the edits that a server asked the window to write, taken and written into the tree's views
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const int written = cli_servers_edits_take(&(CliServersEditsCfg){
            .root = cli_command_line_root(), .rows = window->rows, .columns = window->columns, .err_msg = &err_msg});
        if (written < 0)
        {
            why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
            EMBED_CALL(window_failed_notice, GuiWindowCtx,
                       .key = "The language server's edits did not apply: ", .name = why);
        }
        else if (written > 0)
        {
            EMBED_CALL(window_displayed, GuiWindowCtx, .window = window);
        }
    }
    // what the jobs' runs reported on their threads, taken into the Run pane's rows, and the pane in the foot goes with
    // its last row
    if (EMBED_CALL(cli_job_runs_woken.step, CliJobRunsWokenCfg, .woken = NULL))
    {
        if (EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window) == &gui_run_table)
        {
            EMBED_CALL(gui_run_pane.follow, GuiPaneCfg, .table = &gui_run_table,
                       .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window), .frame = &window->frame);
        }
        window->pending = 1;
    }
    // the Debug pane's events read as its sessions' adapters report them
    window->pending =
        EMBED_CALL(cli_debug_pane_view.step, CliDebugPaneViewCfg, .root = cli_command_line_root(), .now_ms = now_ms) ||
        window->pending;
    // the Comms pane listed again as the comms layer moves while in sight, and a send's answer taken in
    window->pending =
        EMBED_CALL(cli_comms_pane.step, CliCommsPaneCfg, .root = cli_command_line_root(), .now_ms = now_ms,
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = &gui_comms_table)) ||
        window->pending;
    // The preview's rectangle laid out again where its mode moved, and the editor's size passed on. Its items step for
    // the view displayed in it, and draw anew where they moved
    {
        // a mode is one of three
        const int preview_mode = (int)EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = now_ms);
        if (preview_mode != window->frame.preview_mode)
        {
            EMBED_CALL(gui_frame_displayed.preview, GuiFrameDisplayedCfg, .frame = &window->frame,
                       .displayed = preview_mode);
            if (window->stage != NULL)
            {
                window->stages_stale = 1;
                EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
            }
            EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
            window->pending = 1;
        }
        window->pending =
            EMBED_CALL(cli_preview.step, CliPreviewCfg, .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u),
                       .now_ms = now_ms, .width_px = window->frame.preview.width,
                       .height_px = window->frame.preview.height, .scale = window->frame.scale) ||
            window->pending;
    }
    // The RAM readout reads the working set on every tick, and a change the readout shows, a tenth of a megabyte,
    // draws it. Nothing here sets a deadline, and an idle window draws no frame for it
    CliProcessMemory measured;
    const unsigned long long was = window->memory_bytes;
    window->memory_bytes =
        EMBED_CALL(cli_pid_internal.process_memory, CliPidCtx, .pid = cli_process_own(), .memory = &measured)
            ? measured.working
            : 0ULL;
    // a readout that changes draws the status bar alone, as a change of the frame, and not a whole frame
    if ((window->memory_bytes / GUI_MEMORY_TENTH) != (was / GUI_MEMORY_TENTH))
    {
        EMBED_CALL(window_damage_add, GuiWindowCtx, .window = window, .caret = window->frame.status);
    }
    // The pages of the cellblock no cell holds go back to the system, and the working set then reads the live cells.
    // The release runs on a tick that runs for another reason, at most once in GUI_MEMORY_MS. It closes the cellblock
    // and walks every free page. Thus it runs only where the working set grew by GUI_MEMORY_GROWN after the last
    // release. A working set that did not grow holds no pages that a take touched again. It also waits for
    // GUI_MEMORY_MS without input: a take in use touches its pages again, and each page given back faults in once more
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
            cli_pool_telemetry_log();
        }
        if ((now_ms >= window->input_ms + GUI_MEMORY_MS) &&
            (window->memory_bytes >= window->memory_released_bytes + GUI_MEMORY_GROWN))
        {
            cli_pool_idle_released();
            window->memory_released_bytes =
                EMBED_CALL(cli_pid_internal.process_memory, CliPidCtx, .pid = cli_process_own(), .memory = &measured)
                    ? measured.working
                    : 0ULL;
        }
        window->memory_due_ms = now_ms + GUI_MEMORY_MS;
    }
    EMBED_CALL(gui_busy_running.work, GuiBusyRunningCfg, .busy = &window->busy,
               .running = cli_servers_problems_checking(), .now_ms = cli_clock_milliseconds());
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
    const GuiFrame *const frame = &args->window->frame;
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = frame->scale);
    const float cell = EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg,
                                  .glyphs = &args->window->glyphs, .size = size);
    GuiRect anchor;
    const CliHoverPanel *const hover = args->window->hover.panel;
    args->window->hover.rect = (GuiRect){0, 0, 0, 0};
    if ((hover != NULL) && EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                                      .editor_read = &args->window->editor, .place = frame->editor, .cell = cell,
                                      .scale = frame->scale, .line = hover->line, .col = hover->from, .rect = &anchor))
    {
        EMBED_CALL(gui_hover_raster.draw, GuiHoverRasterCfg, .hover = &args->window->hover,
                   .raster = args->window->raster, .glyphs = &args->window->glyphs, .palette = args->window->palette,
                   .anchor = anchor, .bounds = frame->inside, .scale = frame->scale);
    }
    const CliCompletionPanel *const completions = args->window->suggest.panel;
    args->window->suggest.rect = (GuiRect){0, 0, 0, 0};
    args->window->suggest.list = (GuiRect){0, 0, 0, 0};
    if ((completions != NULL) &&
        EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                   .editor_read = &args->window->editor, .place = frame->editor, .cell = cell, .scale = frame->scale,
                   .line = completions->line, .col = completions->from, .rect = &anchor))
    {
        EMBED_CALL(gui_suggest_raster.draw, GuiSuggestRasterCfg, .suggest = &args->window->suggest,
                   .raster = args->window->raster, .glyphs = &args->window->glyphs, .palette = args->window->palette,
                   .anchor = anchor, .bounds = frame->inside, .scale = frame->scale);
    }
    args->window->signature.rect = (GuiRect){0, 0, 0, 0};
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
            EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = frame->scale);
        const GuiRect top = {frame->inside.x + (frame->inside.width / 4), frame->inside.y + line, 0, line};
        EMBED_CALL(gui_rename.draw, GuiRenameCfg, .rename = &args->window->remote, .raster = args->window->raster,
                   .glyphs = &args->window->glyphs, .palette = args->window->palette, .anchor = top,
                   .bounds = frame->inside, .scale = frame->scale);
    }
    // the box of a command's words where the far tree's box goes
    if (args->window->words.open)
    {
        const int line =
            EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = frame->scale);
        const GuiRect top = {frame->inside.x + (frame->inside.width / 4), frame->inside.y + line, 0, line};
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
EMBED_INLINE GuiStatus window_status_read(const GuiWindowCtx *args)
{
    const CliViewFrame *const displayed = args->window_read->editor.frame;
    const int at = cli_view_displayed();
    // the view displayed is among the views: its path copied into the window thread's own buffer, which the status
    // reads
    static char s_status_path[CLI_PATH_MAX_LEN];
    char key[CLI_NAME_MAX_LEN];
    const int named = (at >= 0) &&
                      cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)at, .path_out = s_status_path}) &&
                      cli_view_key(&(CliViewAtCfg){.at = (unsigned int)at, .key_out = key});
    // the notice on show: its first line copied into the window thread's own buffer, which the status reads
    static char s_status_notice[CLI_PATH_MAX_LEN];
    const int noticed = cli_notice_displayed(&(CliNoticesCfg){.text_out = s_status_notice});
    const CliPosition none = {0ULL, 0ULL};
    const CliPosition cursor = (displayed != NULL) ? displayed->cursor : none;
    const CliPosition anchor = (displayed != NULL) ? displayed->anchor : none;
    return (GuiStatus){named ? s_status_path : "",
                       displayed != NULL,
                       cursor.line,
                       cursor.col,
                       anchor.line,
                       anchor.col,
                       named && EMBED_CALL(cli_document.crlf, CliDocumentCfg, .key = key),
                       (displayed != NULL) ? displayed->indent_tabs : -1,
                       (displayed != NULL) ? displayed->indent_size : 4u,
                       args->window_read->memory_bytes,
                       noticed ? s_status_notice : "",
                       cli_notice_failed(),
                       cli_notices_focused(),
                       cli_notices_waiting(),
                       &s_status_layout};
}

// The view drawn: the tabs row, the editor with the map beside it, and the side where one is on display. Each goes on
// the ground where the base put it, and the panels go over them
EMBED_INLINE void window_view_draw(const GuiWindowCtx *args)
{
    const GuiFrame *const frame = &args->window->frame;
    const GuiPalette *const palette = args->window->palette;
    GuiRaster *const raster = args->window->raster;
    EMBED_CALL(window_tabs_follow, GuiWindowCtx, .window = args->window);
    // the tabs' beads bake one a frame, and the window owes a frame while any waits
    args->window->pending =
        (EMBED_CALL(gui_tabs_glyphs_frame.draw, GuiTabsGlyphsFrameCfg, .raster = raster,
                    .glyphs = &args->window->glyphs, .palette = palette, .frame = frame,
                    .buttons = &args->window->tab_buttons, .time_ms = cli_clock_milliseconds()) != 0u) ||
        args->window->pending;
    // The view over the editor drawn in its place, else the editor. The displayed file's diagnostics get a line under
    // them on the rows drawn, and the map goes beside it
    if (EMBED_CALL(gui_work.is_open, GuiWorkCfg, .work_read = &s_work))
    {
        EMBED_CALL(gui_work.draw, GuiWorkCfg, .work_read = &s_work, .frame = frame, .raster = raster,
                   .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = palette);
    }
    else
    {
        // the token names' colors retained for the editor's text and the map, read again only where the names change
        EMBED_CALL(gui_editor_palette.colors_retain, GuiEditorPaletteCfg, .editor = &args->window->editor,
                   .palette = palette);
        EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .editor = &args->window->editor,
                   .raster = raster, .glyphs = &args->window->glyphs, .palette = palette, .place = frame->editor,
                   .notch = (frame->controls_pane_share > 0) ? frame->controls_pane : (GuiRect){0, 0, 0, 0},
                   .radius = frame->radius, .scale = frame->scale,
                   .key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u));
        const unsigned int code_size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                                .pixels = GUI_CODE_SIZE, .scale = frame->scale);
        EMBED_CALL(gui_problems_path_raster.underlined, GuiProblemsPathRasterCfg, .editor = &args->window->editor,
                   .raster = raster, .palette = palette, .place = frame->editor,
                   .cell = EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg,
                                      .glyphs = &args->window->glyphs, .size = code_size),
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
            EMBED_CALL(gui_scrollbar.draw, GuiScrollbarCfg,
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
    if (frame->tabs_share >= GUI_FIXED_ONE)
    {
        EMBED_CALL(window_tabs_bar_layout, GuiWindowCtx, .window = args->window);
        unsigned long long whole = 0ULL;
        unsigned long long width = 0ULL;
        unsigned long long left = 0ULL;
        EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = args->window, .total_out = &whole,
                   .displayed_out = &width, .first_out = &left);
        // the band the row grows down by takes the row's own ground, as the page's row does
        if (EMBED_CALL(gui_scrollbar.needed, GuiScrollbarCfg, .total = whole, .displayed = width))
        {
            EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                       .rect = args->window->tabs_bar.rect, .color = palette->surface);
        }
        EMBED_CALL(gui_scrollbar.draw, GuiScrollbarCfg, .bar_read = &args->window->tabs_bar, .raster = raster,
                   .palette = palette, .total = whole, .displayed = width, .first = left,
                   .pointed = args->window->editor_bar_dragged == 3u);
    }
    if (!EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = frame->side) &&
        (args->window->side_menu.displayed >= 0))
    {
        // the tool displayed is among the tools; its pane drawn where it is as it slides, the side its rectangle moved
        // by its way gone
        const GuiTool *const tool = EMBED_CALL(window_tool, GuiWindowCtx, .window_read = args->window);
        GuiFrame slid = *frame;
        slid.side = frame->side_pane;
        EMBED_CALL(gui_pane.draw, GuiPaneCfg,
                   .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = args->window),
                   .pane_read = EMBED_CALL(window_pane, GuiWindowCtx, .window = args->window), .frame = &slid,
                   .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = palette,
                   .title = tool->label, .tree = (args->window->title != NULL) ? args->window->title : "",
                   .cursor_line =
                       (args->window->editor.frame != NULL) ? args->window->editor.frame->cursor.line : 0ULL);
    }
    // The panel drawn where it is as it arrives, its rectangle and its views' moved down by its way left. It is the
    // footer tool's pane where one is in it, else the terminal
    GuiFrame arriving = *frame;
    arriving.terminal = frame->terminal_drawn;
    arriving.terminal_views = frame->terminal_views_drawn;
    const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window);
    if (foot != NULL)
    {
        // the footer tool is among the tools
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = foot,
                   .pane_read = EMBED_CALL(window_foot_pane_read, GuiWindowCtx, .window_read = args->window),
                   .frame = &arriving, .raster = raster, .glyphs = &args->window->glyphs, .icons = &args->window->icons,
                   .palette = palette, .title = g_gui_tools[args->window->side_menu.foot].label,
                   .tree = (args->window->title != NULL) ? args->window->title : "",
                   .cursor_line =
                       (args->window->editor.frame != NULL) ? args->window->editor.frame->cursor.line : 0ULL);
    }
    else
    {
        EMBED_CALL(gui_terminal.draw, GuiTerminalCfg, .terminal_read = &args->window->terminal, .frame = &arriving,
                   .glyphs = &args->window->glyphs, .raster = raster, .palette = palette);
    }
    // the change peek over the editor, under the lines of the change the CLI shows
    {
        const unsigned int peek_size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                                .pixels = GUI_CODE_SIZE, .scale = frame->scale);
        EMBED_CALL(gui_change_peek.draw, GuiChangePeekCfg, .raster = raster, .glyphs = &args->window->glyphs,
                   .icons = &args->window->icons, .palette = palette, .editor_read = &args->window->editor,
                   .place = frame->editor, .bounds = frame->inside,
                   .cell = EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg,
                                      .glyphs = &args->window->glyphs, .size = peek_size),
                   .scale = frame->scale);
    }
    window_panels_draw(args);
}

// The base the frame just laid on the window's raster, kept whole. The kept raster comes again at the window's size
// where the size moved. Where no raster is there to take, no base stays, and the frames of changes lay their own base
EMBED_INLINE void window_base_retain(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiRaster *const raster = window->raster;
    GuiRaster *const retained = &window->base_retained;
    window->base_retained_whole = 0;
    if ((retained->pixels == NULL) || (retained->width != raster->width) || (retained->height != raster->height))
    {
        retained->pixels = NULL;
        if (!EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = retained, .width = raster->width,
                        .height = raster->height, .part = GUI_BLOCK_BASE_RETAINED))
        {
            retained->pixels = NULL;
            return;
        }
    }
    memor.cpy(&(MemoriaCfg){.dst = retained->pixels,
                            .src = raster->pixels,
                            .bytes = (embed_word)raster->width * raster->height * sizeof(GuiColor)});
    window->base_retained_whole = 1;
}

// The part `caret` of the kept base copied onto the window's raster, row by row. The part lies on both rasters, both of
// the same size, and its sides are not negative
EMBED_INLINE void window_base_copy(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window;
    const GuiRaster *const retained = &window->base_retained;
    GuiRaster *const raster = window->raster;
    const GuiRect part = args->caret;
    for (int y = part.y; y < part.y + part.height; y += 1)
    {
        const embed_word at = ((embed_word)y * raster->width) + (embed_word)part.x;
        memor.cpy(&(MemoriaCfg){.dst = raster->pixels + at,
                                .src = retained->pixels + at,
                                .bytes = (embed_word)part.width * sizeof(GuiColor)});
    }
}

static void window_draw_called(const GuiWindowCfg *args)
{
    const GuiFrame *const frame = &args->window->frame;
    const GuiPalette *const palette = args->window->palette;
    GuiRaster *const raster = args->window->raster;
    // A frame with a clip draws again only the frame's changes, and the caret and the circle are as they were
    // outside it
    const GuiRect clip = raster->clip;
    const int clipped = (clip.width > 0) && (clip.height > 0);
    args->window->pending = 0;
    if (!clipped)
    {
        // a whole frame draws every change
        args->window->caret_alone = 0;
        args->window->busy_alone = 0;
        args->window->damage = (GuiRect){0, 0, 0, 0};
    }
    if (raster->pixels == NULL)
    {
        return;
    }
    // The base: the lattice as it is where its raster is the window's size, else the deep color. One pass through the
    // map lays the glass sheet about the work over it. The work's parts' grounds and the panes that slid in go over it
    // in the same pass. The controls' pane is the base's once it is there. While the name's pane is there, the view
    // does not draw and the lattice shows through the work
    const GuiRaster *background_fill = &args->window->background_fill.raster;
    if ((background_fill->pixels == NULL) || (background_fill->width != raster->width) ||
        (background_fill->height != raster->height))
    {
        background_fill = NULL;
    }
    const int view_displayed = !args->window->wordmark.exists;
    // a stage of the claim's movement brings its map and its holes; only a frame at rest positions them
    const GuiStage *const stage = view_displayed ? args->window->stage : NULL;
    const GuiRaster *const retained = &args->window->base_retained;
    const int retained_fits = args->window->base_retained_whole && (retained->pixels != NULL) &&
                              (retained->width == raster->width) && (retained->height == raster->height);
    if (clipped && retained_fits)
    {
        // a frame of changes alone copies its part of the base the last whole frame positioned
        EMBED_CALL(window_base_copy, GuiWindowCtx, .window = args->window, .caret = clip);
    }
    else if (stage != NULL)
    {
        EMBED_CALL(gui_base_frame.paint, GuiBaseFrameCfg, .base = &args->window->base, .palette = palette);
        EMBED_CALL(gui_base_raster.map_draw, GuiBaseRasterCfg, .base_read = &args->window->base, .map = &stage->map,
                   .raster = raster, .background_fill = background_fill, .color = palette->deep);
    }
    else
    {
        const GuiFrame *based = frame;
        GuiFrame bare;
        if (!view_displayed)
        {
            bare = *frame;
            bare.side = (GuiRect){0, 0, 0, 0};
            bare.tabs = (GuiRect){0, 0, 0, 0};
            bare.editor = (GuiRect){0, 0, 0, 0};
            bare.map = (GuiRect){0, 0, 0, 0};
            based = &bare;
        }
        (void)EMBED_CALL(gui_base_frame.layout, GuiBaseFrameCfg, .base = &args->window->base, .frame = based,
                         .palette = palette, .controls_steady = frame->controls_pane_share >= GUI_FIXED_ONE);
        EMBED_CALL(gui_base_raster.draw, GuiBaseRasterCfg, .base_read = &args->window->base, .raster = raster,
                   .background_fill = background_fill, .color = palette->deep);
    }
    if (!clipped)
    {
        // the base a whole frame positioned retained for the frames of changes alone after it
        EMBED_CALL(window_base_retain, GuiWindowCtx, .window = args->window);
    }
    // the table the panes lie on: the lattice with the sheet's tint and grain; each pane's corners rounded on it
    const GuiUnder table = EMBED_CALL(gui_glass.table, GuiGlassCfg, .background_fill = background_fill,
                                      .color = palette->deep, .glass = palette->glass, .grain = palette->grain);
    const GuiColor pane = EMBED_CALL(gui_glass.pane_tint, GuiGlassCfg, .glass = palette->glass);
    // each pane as it draws, stretched by its bead's lag, gets round corners
    EMBED_CALL(gui_raster_rect_radius_background.pane, GuiRasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = table, .rect = frame->top_menu_pane, .radius = frame->pane_radius, .inner = pane,
               .corners_only = 1);
    EMBED_CALL(gui_raster_rect_radius_background.pane, GuiRasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = table, .rect = frame->side_menu_pane, .radius = frame->pane_radius, .inner = pane,
               .corners_only = 1);
    EMBED_CALL(gui_raster_rect_radius_background.pane, GuiRasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = table, .rect = frame->status_pane, .radius = frame->pane_radius, .inner = pane,
               .corners_only = 1);
    // The work's inside: the tabs row, the editor with the map beside it, and the side where one is on display. Each
    // goes on the ground where the base put it
    if (view_displayed)
    {
        EMBED_CALL(window_view_draw, GuiWindowCtx, .window = args->window);
    }
    // The work's outline is a layer over the work's inside. First the holes that the parts make take the base again,
    // and a pane that comes down is over the rows under it. Then the outline goes over the rows and the holes, in the
    // lines the page draws. The signal goes along its head, with a thin line of it down its left. The link goes darker
    // down its right and along its foot, bent round its corners and round the holes. While
    // Preferences' window holds the focus, the signal is on its sheet's outline and the work's head and left take the
    // right's line
    const GuiColor right_line = palette->work_line;
    const int work_focused = !(args->window->preferences.displayed && args->window->preferences.focused);
    const GuiOutline lines = {
        work_focused ? palette->signal : right_line,
        right_line,
        right_line,
        work_focused ? palette->work_left : right_line,
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_WORK_PAD_TOP, .scale = frame->scale),
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_WORK_PAD_RIGHT, .scale = frame->scale),
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_WORK_PAD_BOTTOM, .scale = frame->scale),
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_WORK_PAD_LEFT, .scale = frame->scale)};
    const GuiUnder clear = {background_fill, 0u, NULL, 0u, palette->deep};
    GuiRect holes_positioned[4];
    const unsigned int count = (stage != NULL) ? stage->hole_count
                                               : EMBED_CALL(gui_frame_holes_table.holes, GuiFrameHolesCfg,
                                                            .frame_read = frame, .holes = holes_positioned);
    const GuiRect *const holes = (stage != NULL) ? stage->holes : holes_positioned;
    const int base_fits = args->window->base_retained_whole && (retained->pixels != NULL) &&
                          (retained->width == raster->width) && (retained->height == raster->height);
    // a raster's sides are far inside what an int represents
    const GuiRect whole = clipped ? clip : (GuiRect){0, 0, (int)raster->width, (int)raster->height};
    for (unsigned int hole = 0u; base_fits && view_displayed && (hole < count); hole += 1u)
    {
        const GuiRect part =
            EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = holes[hole],
                       .other = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = whole,
                                           .other = (GuiRect){0, 0, (int)raster->width, (int)raster->height}));
        if (!EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = part))
        {
            EMBED_CALL(window_base_copy, GuiWindowCtx, .window = args->window, .caret = part);
        }
    }
    EMBED_CALL(gui_raster_radius_work.outline, GuiRasterRadiusWorkCfg, .raster = raster, .work = frame->work,
               .inside = frame->inside, .radius = frame->radius, .lines = &lines, .holes = holes, .count = count,
               .table = table, .clear = clear);
    // the parts about the work, each on its pane: the side_menu, the bar with the menu bar's titles and the controls,
    // and the status bar
    EMBED_CALL(gui_side_menu_frame_raster.draw, GuiSideMenuFrameRasterCfg, .raster = raster,
               .icons = &args->window->icons, .palette = palette, .frame = frame,
               .side_menu_read = &args->window->side_menu, .buttons = &args->window->side_menu.buttons,
               .time_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_top_menu_raster.draw, GuiTopMenuRasterCfg, .raster = raster, .glyphs = &args->window->glyphs,
               .icons = &args->window->icons, .palette = palette, .frame = frame,
               .title = (args->window->title != NULL) ? args->window->title : "",
               .buttons = &args->window->top_menu_buttons, .time_ms = cli_clock_milliseconds(),
               .pointed = args->window->top_menu_tool_pointed,
               .unread = (cli_notices_waiting() != 0u) || cli_notice_displayed(&(CliNoticesCfg){.text_out = NULL}));
    EMBED_CALL(gui_controls_raster.draw, GuiControlsRasterCfg, .raster = raster, .palette = palette, .frame = frame,
               .buttons = &args->window->controls_buttons, .time_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_menubar_glyphs_frame.titles_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &args->window->menubar,
               .raster = raster, .glyphs = &args->window->glyphs, .palette = palette, .frame = frame);
    const GuiStatus status = EMBED_CALL(window_status_read, GuiWindowCtx, .window_read = args->window);
    EMBED_CALL(gui_statusbar_status.draw, GuiStatusbarStatusCfg, .raster = raster, .glyphs = &args->window->glyphs,
               .icons = &args->window->icons, .palette = palette, .frame = frame, .status = &status);
    // the large name as it is or goes, the funnel over the whole window, and the eye over the bar and the side_menu
    EMBED_CALL(gui_wordmark_frame.draw, GuiWordmarkFrameCfg, .wordmark = &args->window->wordmark, .raster = raster,
               .glyphs = &args->window->glyphs, .icons = &args->window->icons, .palette = palette, .frame = frame,
               .now_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_wordmark_frame.logo_draw, GuiWordmarkFrameCfg, .wordmark_read = &args->window->wordmark,
               .raster = raster, .icons = &args->window->icons, .palette = palette, .frame = frame,
               .now_ms = cli_clock_milliseconds());
    // the menus open go over every part, and the tip over them
    EMBED_CALL(gui_menubar_glyphs_frame.menus_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &args->window->menubar,
               .raster = raster, .glyphs = &args->window->glyphs, .palette = palette, .frame = frame);
    // the frame's size is pixels, well inside an int
    EMBED_CALL(gui_tip_raster.draw, GuiTipRasterCfg, .tip = &args->window->tip, .raster = raster,
               .glyphs = &args->window->glyphs, .palette = palette,
               .bounds = (GuiRect){0, 0, (int)frame->width, (int)frame->height}, .scale = frame->scale);
    // The caret last, at the ink its blink is at, where no panel or menu lies over it. It draws over the frame whole,
    // and its blink's flips draw it again alone. No caret shows while the view does not draw
    args->window->caret_color = EMBED_CALL(window_caret_color, GuiWindowCtx, .window_read = args->window);
    args->window->editor.caret_color = args->window->caret_color;
    const GuiRect caret =
        EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg, .editor_read = &args->window->editor,
                   .glyphs = &args->window->glyphs, .place = frame->editor, .scale = frame->scale);
    // A clipped frame draws the caret only where the clip holds the caret and the caret drawn last. The caret writes
    // its pixels itself and saves those under it, and outside the clip it is as it was
    const GuiRect caret_in = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = caret, .other = clip);
    const GuiRect drawn = args->window->editor.caret_rect;
    const GuiRect drawn_in = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = drawn, .other = clip);
    const int caret_held = (caret_in.width == caret.width) && (caret_in.height == caret.height);
    const int drawn_held =
        !args->window->editor.caret_saved || ((drawn_in.width == drawn.width) && (drawn_in.height == drawn.height));
    const int caret_reached = !clipped || (caret_held && drawn_held);
    if (caret_reached && view_displayed && !EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = caret) &&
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
    if (!clipped || !EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg,
                                .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                                   .one = args->window->busy.under_rect, .other = clip)))
    {
        EMBED_CALL(gui_busy_frame.draw, GuiBusyFrameCfg, .now_ms = cli_clock_milliseconds(),
                   .busy = &args->window->busy, .raster = raster, .palette = palette, .frame = frame);
    }
}

void gui_window_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_draw_called(args);
    window_frames_given();
}

static GuiRect window_damage_draw_called(const GuiWindowCfg *args)
{
    GuiWindow *const window = args->window;
    GuiRaster *const back = window->raster;
    GuiRaster *const displayed = (window->displayed != NULL) ? window->displayed : back;
    const GuiRect damage = window->damage;
    window->damage = (GuiRect){0, 0, 0, 0};
    if (displayed->pixels == NULL)
    {
        return (GuiRect){0, 0, 0, 0};
    }
    // a raster's sides are far inside what an int represents
    const GuiRect cut = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = damage,
                                   .other = (GuiRect){0, 0, (int)displayed->width, (int)displayed->height});
    if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = cut))
    {
        return cut;
    }
    // the frame drawn as a whole frame is, on the raster displayed, every write cut to the changes
    window->raster = displayed;
    displayed->clip = cut;
    gui_window_draw(args);
    displayed->clip = (GuiRect){0, 0, 0, 0};
    window->raster = back;
    return cut;
}

GuiRect gui_window_damage_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    const GuiRect answer = window_damage_draw_called(args);
    window_frames_given();
    return answer;
}

static void window_hits_called(const GuiWindowHitsCfg *args)
{
    const GuiWindow *const window = args->window;
    const GuiFrame *const frame = &window->frame;
    CliViewHits *const hits = args->hits;
    hits->width = frame->width;
    hits->height = frame->height;
    hits->border = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_BORDER, .scale = frame->scale);
    hits->minimize = EMBED_CALL(gui_controls.rect, GuiControlsCfg, .frame = frame, .which = GUI_CONTROL_MINIMIZE);
    hits->maximize = EMBED_CALL(gui_controls.rect, GuiControlsCfg, .frame = frame, .which = GUI_CONTROL_MAXIMIZE);
    hits->close = EMBED_CALL(gui_controls.rect, GuiControlsCfg, .frame = frame, .which = GUI_CONTROL_CLOSE);
    // the menu bar's titles and its open menus are the client's, not the caption's, and the eye in the bar is too
    unsigned int clients = 0u;
    for (unsigned int at = 0u; at < window->menubar.titles; at += 1u)
    {
        hits->client[clients] = window->menubar.title[at].rect;
        clients += 1u;
    }
    const unsigned int levels = cli_menus_levels();
    for (unsigned int level = 0u; (level < levels) && (level < GUI_MENU_LEVELS); level += 1u)
    {
        hits->client[clients] = window->menubar.menu_rect[level];
        clients += 1u;
    }
    if (window->wordmark.home)
    {
        hits->client[clients] = EMBED_CALL(gui_wordmark_frame.logo_square, GuiWordmarkFrameCfg, .frame = frame,
                                           .now_ms = cli_clock_milliseconds());
        clients += 1u;
    }
    // the bar's tools are the client's, each a button, not the caption's
    for (unsigned int at = 0u; at < GUI_TOP_MENU_TOOLS; at += 1u)
    {
        hits->client[clients] = EMBED_CALL(gui_top_menu.tool_rect, GuiTopMenuCfg, .frame = frame, .which = at);
        clients += 1u;
    }
    hits->clients = clients;
    hits->caption = frame->top_menu;
}

void gui_window_hits(const GuiWindowHitsCfg *args)
{
    window_frames_taken();
    window_hits_called(args);
    window_frames_given();
}

static unsigned int window_hit_called(const GuiWindowInputCfg *args)
{
    GuiRect client[GUI_WINDOW_HIT_CLIENTS];
    CliViewHits hits = {.client = client};
    EMBED_CALL(gui_window_table.hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return cli_view_hit_of(&(CliViewThreadCfg){.hits = &hits, .x = args->input->x, .y = args->input->y});
}

unsigned int gui_window_hit(const GuiWindowInputCfg *args)
{
    window_frames_taken();
    const unsigned int answer = window_hit_called(args);
    window_frames_given();
    return answer;
}

// What the pixel at x, y is on, written into `hit`: its hit, and its place among the rows. In the editor, it is its row
// and cell
EMBED_INLINE void window_hit_read(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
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
    input->hit =
        EMBED_CALL(gui_menubar_x.hit, GuiMenubarXCfg, .menubar_read = &window->menubar, .scale = window->frame.scale,
                   .x = x, .y = y, .level = &input->level, .index = &input->index);
    if (input->hit != CLI_HIT_NONE)
    {
        return;
    }
    // a tool of the bar's, before the controls
    input->index = EMBED_CALL(gui_top_menu.tools_hit, GuiTopMenuCfg, .frame = &window->frame, .x = x, .y = y);
    if (input->index < GUI_TOP_MENU_TOOLS)
    {
        input->hit = CLI_HIT_BAR_TOOL;
        return;
    }
    input->index = 0u;
    if (EMBED_CALL(gui_wordmark_frame.holds, GuiWordmarkFrameCfg, .wordmark_read = &window->wordmark,
                   .frame = &window->frame, .x = x, .y = y, .now_ms = cli_clock_milliseconds()))
    {
        input->hit = CLI_HIT_WORDMARK;
        return;
    }
    // the rest of the name's pane takes a press to no view
    if (window->wordmark.exists &&
        EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.work, .x = x, .y = y))
    {
        return;
    }
    if (EMBED_CALL(gui_side_menu_frame.hit, GuiSideMenuFrameCfg, .frame = &window->frame, .x = x, .y = y,
                   .at_pointer = &input->index))
    {
        input->hit = CLI_HIT_TOOL;
        return;
    }
    // the status bar takes every press on it, those on none of its pressable items to nothing
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.status, .x = x, .y = y))
    {
        const GuiStatus status = EMBED_CALL(window_status_read, GuiWindowCtx, .window_read = window);
        input->hit =
            EMBED_CALL(gui_statusbar_x.hit, GuiStatusbarXCfg, .status = &status, .glyphs = (GuiGlyphs *)&window->glyphs,
                       .icons = (GuiIcons *)&window->icons, .frame = &window->frame, .x = x, .y = y);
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
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.terminal, .x = x, .y = y))
    {
        const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
        if (foot == NULL)
        {
            input->hit = EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .terminal_read = &window->terminal,
                                    .frame = &window->frame, .glyphs = (GuiGlyphs *)&window->glyphs, .x = x, .y = y,
                                    .index = &input->index, .row = &input->row, .column = &input->column);
            return;
        }
        const GuiPane *const pane = EMBED_CALL(window_foot_pane_read, GuiWindowCtx, .window_read = window);
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = foot, .pane_read = pane,
                                  .frame = &window->frame, .glyphs = (GuiGlyphs *)&window->glyphs, .x = x, .y = y);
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
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.side, .x = x, .y = y))
    {
        // the pane's head's action where the pixel is on one, else its row
        const GuiPaneTable *const table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
        if (table == NULL)
        {
            return;
        }
        const GuiPane *const pane = EMBED_CALL(window_pane_read, GuiWindowCtx, .window_read = window);
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = pane,
                                  .frame = &window->frame, .glyphs = (GuiGlyphs *)&window->glyphs, .x = x, .y = y);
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
    int closing = 0;
    if (EMBED_CALL(gui_tabs_glyphs_frame_count.hit, GuiTabsGlyphsFrameCountCfg, .glyphs = (GuiGlyphs *)&window->glyphs,
                   .frame = &window->frame, .x = x, .y = y, .at_pointer = &input->index, .closing = &closing))
    {
        input->hit = closing ? CLI_HIT_TAB_CLOSE : CLI_HIT_TAB;
        return;
    }
    // the view over the editor takes every pixel of the editor and the map while it is there
    const unsigned int work = EMBED_CALL(gui_work.hit, GuiWorkCfg, .work_read = &s_work, .frame = &window->frame,
                                         .glyphs = (GuiGlyphs *)&window->glyphs, .x = x, .y = y);
    if (work != GUI_WORK_OUTSIDE)
    {
        input->hit = CLI_HIT_WORK;
        input->index = work;
        return;
    }
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.preview, .x = x, .y = y))
    {
        input->hit = CLI_HIT_PREVIEW;
        return;
    }
    if (window->editor.frame == NULL)
    {
        return;
    }
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell = EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg,
                                  .glyphs = (GuiGlyphs *)&window->glyphs, .size = size);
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

// The pointer's shape for what the system's hit map gives a pixel `at`. It is a resize arrow on the border and on its
// corners, and the hand on a control. GUI_POINTER_SHAPES is for the client and the caption, which the window shapes
EMBED_INLINE unsigned int window_pointer_border_shape(const GuiWindowCtx *args)
{
    static const unsigned char s_shapes[GUI_HIT_CLOSE + 1u] = {
        [GUI_HIT_CLIENT] = GUI_POINTER_SHAPES,
        [GUI_HIT_CAPTION] = GUI_POINTER_SHAPES,
        [GUI_HIT_LEFT] = GUI_POINTER_RESIZE_EW,
        [GUI_HIT_RIGHT] = GUI_POINTER_RESIZE_EW,
        [GUI_HIT_TOP] = GUI_POINTER_RESIZE_NS,
        [GUI_HIT_BOTTOM] = GUI_POINTER_RESIZE_NS,
        [GUI_HIT_TOP_LEFT] = GUI_POINTER_RESIZE_NWSE,
        [GUI_HIT_BOTTOM_RIGHT] = GUI_POINTER_RESIZE_NWSE,
        [GUI_HIT_TOP_RIGHT] = GUI_POINTER_RESIZE_NESW,
        [GUI_HIT_BOTTOM_LEFT] = GUI_POINTER_RESIZE_NESW,
        [GUI_HIT_MINIMIZE] = GUI_POINTER_HAND,
        [GUI_HIT_MAXIMIZE] = GUI_POINTER_HAND,
        [GUI_HIT_CLOSE] = GUI_POINTER_HAND,
    };
    return (args->at <= GUI_HIT_CLOSE) ? s_shapes[args->at] : GUI_POINTER_SHAPES;
}

// The compass of the autoscroll for the pointer at x, y. It is at rest inside the rest pixels each way. Else it is the
// compass with the arrow lit the way the pointer lies from the press point.
//
// A way is one of eight. A distance across less than 0.414 of the distance down is north or south. That figure is the
// tangent of an eighth of a half turn. The same test the other way gives east or west, and any other way is a diagonal
EMBED_INLINE unsigned int window_autoscroll_compass(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    const int across = EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->x - window->autoscroll_x);
    const int down = EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->y - window->autoscroll_y);
    if ((across == 0) && (down == 0))
    {
        return GUI_POINTER_MOVE;
    }
    // a pointer's distance from the press point is a few thousand pixels at the most, far inside an int
    const long long wide = (across < 0) ? -(long long)across : (long long)across;
    const long long tall = (down < 0) ? -(long long)down : (long long)down;
    if ((wide * 1000LL) <= (tall * 414LL))
    {
        return (down < 0) ? GUI_POINTER_GLIDE_N : GUI_POINTER_GLIDE_S;
    }
    if ((tall * 1000LL) <= (wide * 414LL))
    {
        return (across < 0) ? GUI_POINTER_GLIDE_W : GUI_POINTER_GLIDE_E;
    }
    if (down < 0)
    {
        return (across < 0) ? GUI_POINTER_GLIDE_NW : GUI_POINTER_GLIDE_NE;
    }
    return (across < 0) ? GUI_POINTER_GLIDE_SW : GUI_POINTER_GLIDE_SE;
}

// Return 1 if the pixel at x, y is on the terminal's top edge, which drags its height. The edge is the panel's top
// line and the grip's reach on each side of it.
EMBED_INLINE int window_terminal_grip(const GuiWindowCtx *args)
{
    const GuiFrame *const frame = &args->window_read->frame;
    const int reach =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TERMINAL_GRIP, .scale = frame->scale);
    return !EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = frame->terminal) &&
           EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                      .rect = (GuiRect){frame->terminal.x, frame->terminal.y - reach, frame->terminal.width, 2 * reach},
                      .x = args->x, .y = args->y);
}

// The pointer's shape on the main window at x, y. The compass while the autoscroll runs, and the shape of the
// border, a corner or a control where the pixel is on one. Then a drag's own shape. The arrow left and right shows
// while a drag moves a table's column line, and the beam while a drag moves the editor's choice. Else it is the text
// beam where a press puts the caret, and the arrow up and down on the terminal's top edge. It is the hand on a part a
// press acts on, and elsewhere the arrow, with the hourglass while the busy circle shows
EMBED_INLINE unsigned int window_pointer_shape(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    if (window->autoscroll)
    {
        return EMBED_CALL(window_autoscroll_compass, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y);
    }
    const GuiInput at = {.type = GUI_INPUT_MOVED, .x = args->x, .y = args->y};
    const unsigned int border =
        EMBED_CALL(window_pointer_border_shape, GuiWindowCtx,
                   .at = EMBED_CALL(cli_window_input.hit, GuiWindowInputCfg, .window_read = window, .input = &at));
    if (border != GUI_POINTER_SHAPES)
    {
        return border;
    }
    if (window->column_drag != 0u)
    {
        return GUI_POINTER_RESIZE_EW;
    }
    if (window->dragging)
    {
        return GUI_POINTER_TEXT;
    }
    if (window->terminal_gripped ||
        EMBED_CALL(window_terminal_grip, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y))
    {
        return GUI_POINTER_RESIZE_NS;
    }
    GuiWindowHit hit = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y, .hit = &hit);
    // each hit's shape, the arrow for a hit not named
    static const unsigned char s_hit_shapes[CLI_HIT_BAR_TOOL + 1u] = {
        [CLI_HIT_EDITOR] = GUI_POINTER_TEXT,
        [CLI_HIT_TERMINAL] = GUI_POINTER_TEXT,
        [CLI_HIT_QUICK_BOX] = GUI_POINTER_TEXT,
        [CLI_HIT_TERMINAL_PANEL] = GUI_POINTER_RESIZE_NS,
        [CLI_HIT_MENU_TITLE] = GUI_POINTER_HAND,
        [CLI_HIT_MENU_ROW] = GUI_POINTER_HAND,
        [CLI_HIT_TAB] = GUI_POINTER_HAND,
        [CLI_HIT_TAB_CLOSE] = GUI_POINTER_HAND,
        [CLI_HIT_TOOL] = GUI_POINTER_HAND,
        [CLI_HIT_PANE_ROW] = GUI_POINTER_HAND,
        [CLI_HIT_PANE_ACTION] = GUI_POINTER_HAND,
        [CLI_HIT_SUGGEST_ROW] = GUI_POINTER_HAND,
        [CLI_HIT_WORDMARK] = GUI_POINTER_HAND,
        [CLI_HIT_TERMINAL_TAB] = GUI_POINTER_HAND,
        [CLI_HIT_TERMINAL_TAB_CLOSE] = GUI_POINTER_HAND,
        [CLI_HIT_TERMINAL_NEW] = GUI_POINTER_HAND,
        [CLI_HIT_TERMINAL_SPLIT] = GUI_POINTER_HAND,
        [CLI_HIT_STATUS_NOTICE] = GUI_POINTER_HAND,
        [CLI_HIT_STATUS_SILENCE] = GUI_POINTER_HAND,
        [CLI_HIT_STATUS_FOCUS] = GUI_POINTER_HAND,
        [CLI_HIT_FOOT_ROW] = GUI_POINTER_HAND,
        [CLI_HIT_FOOT_ACTION] = GUI_POINTER_HAND,
        [CLI_HIT_QUICK_ROW] = GUI_POINTER_HAND,
        [CLI_HIT_STATUS_CRUMB] = GUI_POINTER_HAND,
        [CLI_HIT_CHANGE_PEEK] = GUI_POINTER_HAND,
        [CLI_HIT_STICKY] = GUI_POINTER_HAND,
        [CLI_HIT_BAR_TOOL] = GUI_POINTER_HAND,
    };
    const unsigned int shape = (hit.hit <= CLI_HIT_BAR_TOOL) ? s_hit_shapes[hit.hit] : GUI_POINTER_ARROW;
    return ((shape == GUI_POINTER_ARROW) && window->busy.displayed) ? GUI_POINTER_BUSY : shape;
}

// The main window's pointer put at x, y in the shape it is in there where `on`, or taken off the window at its last
// place. A pointer that changed owes a draw of its move alone
EMBED_INLINE void window_pointer_track(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int x = args->on ? args->x : window->pointer.x;
    const int y = args->on ? args->y : window->pointer.y;
    const unsigned int shape =
        args->on ? EMBED_CALL(window_pointer_shape, GuiWindowCtx, .window_read = window, .x = x, .y = y)
                 : window->pointer.shape;
    // the view's thread moves the pointer's own surface to the place: the frame draws nothing for it
    (void)EMBED_CALL(gui_pointer_place_table.place, GuiPointerPlaceCfg, .pointer = &window->pointer, .x = x, .y = y,
                     .shape = shape, .shown = args->on);
}

static int window_pointer_surface_called(const GuiWindowPointerCfg *args)
{
    GuiPointer *const pointer = args->pointer;
    const GuiInput *const input = args->input;
    if (input->type == GUI_INPUT_LEFT)
    {
        return EMBED_CALL(gui_pointer_place_table.place, GuiPointerPlaceCfg, .pointer = pointer, .x = pointer->x,
                          .y = pointer->y, .shape = pointer->shape, .shown = 0);
    }
    const int placed = (input->type == GUI_INPUT_MOVED) || (input->type == GUI_INPUT_DOWN) ||
                       (input->type == GUI_INPUT_UP) || (input->type == GUI_INPUT_WHEEL);
    if (!placed)
    {
        return 0;
    }
    const unsigned int border = EMBED_CALL(window_pointer_border_shape, GuiWindowCtx, .at = args->hit);
    return EMBED_CALL(gui_pointer_place_table.place, GuiPointerPlaceCfg, .pointer = pointer, .x = input->x,
                      .y = input->y, .shape = (border != GUI_POINTER_SHAPES) ? border : GUI_POINTER_ARROW, .shown = 1);
}

int gui_window_pointer_surface(const GuiWindowPointerCfg *args)
{
    window_frames_taken();
    const int answer = window_pointer_surface_called(args);
    window_frames_given();
    return answer;
}

// whether Shift is down on the input
EMBED_INLINE int window_shift(const GuiWindowCtx *args)
{
    return (args->input->mods & GUI_MOD_SHIFT) != 0u;
}

// The right button pressed or the wheel turned at x, y. Away from the open menus it closes them, as menu.js closes them
// on any press or wheel outside them. On a menu, or on the bar's titles while the bar's menu is open, it does nothing
EMBED_INLINE void window_menus_away(const GuiWindowCtx *args)
{
    if (cli_menus_levels() == 0u)
    {
        return;
    }
    GuiWindowHit pressed = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = args->window, .x = args->x, .y = args->y, .hit = &pressed);
    if ((pressed.hit != CLI_HIT_MENU_ROW) && ((pressed.hit != CLI_HIT_MENU_TITLE) || (cli_menus_open_title() < 0)))
    {
        EMBED_CALL(window_menus_close, GuiWindowCtx, .window = args->window);
    }
}

// The press a terminal's part names, its place among the terminal's hits, which go in the order the window's go. It is
// 0 for a press on none of the terminal's parts
EMBED_INLINE unsigned int window_terminal_hit(const GuiWindowCtx *args)
{
    const unsigned int hit = args->hit->hit;
    return ((hit >= CLI_HIT_TERMINAL) && (hit <= CLI_HIT_TERMINAL_PANEL))
               ? (CLI_TERMINAL_HIT_PANE + (hit - CLI_HIT_TERMINAL))
               : 0u;
}

// the view displayed scrolled to put the line `row` of `hit` at its top
EMBED_INLINE void window_view_scroll(const GuiWindowCtx *args)
{
    const CliViewInput scrolled = {.type = CLI_VIEW_SCROLL, .top = args->hit->row};
    EMBED_CALL(window_view_input, GuiWindowCtx, .window = args->window, .view_input = &scrolled, .edited = 0);
}

// The control `at` of the change peek pressed. Revert writes the CLI's edits into the view displayed as one step and
// closes the peek. The change before or after comes on display with the cursor on its first line. Close closes it, and
// a press on the box off its controls does nothing
EMBED_INLINE void window_change_peek_pressed(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    window->pending = 1;
    if ((args->at == GUI_CHANGE_PEEK_REVERT) && (key != NULL))
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const int reverted = EMBED_CALL(gui_change_peek.revert, GuiChangePeekCfg, .key = key, .err_msg = &err_msg);
        if (!reverted && (mmgr_line_finish(&err_msg) != 0ULL))
        {
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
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
            const CliViewInput positioned = {.type = CLI_VIEW_POSITION, .row = line, .column = 0ULL};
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
    const GuiWindow *const window = args->window_read;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell = EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg,
                                  .glyphs = (GuiGlyphs *)&window->glyphs, .size = size);
    const int text_x =
        window->frame.editor.x + EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                            .editor_read = &window->editor, .cell = cell, .scale = window->frame.scale);
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    return (key != NULL) &&
           EMBED_CALL(gui_gutter.mark_hit, GuiGutterCfg, .x = args->hit->x, .text_x = text_x,
                      .scale = window->frame.scale) &&
           EMBED_CALL(cli_view_row.position_at, CliViewRowCfg, .key = key, .row = args->hit->row, .column = 0ULL,
                      .line = &line, .col = &col) &&
           EMBED_CALL(gui_change_peek.show, GuiChangePeekCfg, .key = key, .line = line);
}

// A press on what the window's layout found under it at `hit`, `on` where Shift is down. It goes to the menus, the
// panels, the status bar, the terminal, and else the part it is on
EMBED_INLINE void window_pressed(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiWindowHit *const hit = args->hit;
    cli_notices_pointer();
    if (hit->hit == CLI_HIT_MENU_TITLE)
    {
        cli_menus_title_press(&(CliMenusCfg){.at = hit->index});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    if (hit->hit == CLI_HIT_MENU_ROW)
    {
        CliItem chosen;
        const int chose = (hit->level < cli_menus_levels()) &&
                          cli_menus_row_press(&(CliMenusCfg){.level = hit->level, .at = hit->index, .chosen = &chosen});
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
        cli_servers_panels_accept(&(CliServersPanelsCfg){.at = hit->index});
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
        return;
    case CLI_HIT_STATUS_NOTICE:
    case CLI_HIT_STATUS_SILENCE:
    case CLI_HIT_STATUS_FOCUS:
        cli_notices_press(&(CliNoticesCfg){.part = CLI_NOTICES_PRESS_NOTICE + (hit->hit - CLI_HIT_STATUS_NOTICE)});
        window->pending = 1;
        return;
    case CLI_HIT_CHANGE_PEEK:
        EMBED_CALL(window_change_peek_pressed, GuiWindowCtx, .window = window, .at = hit->index);
        return;
    case CLI_HIT_STATUS_CRUMB:
        // what is beside the crumb opened as a menu at the crumb
        if (EMBED_CALL(cli_crumbs.menu, CliCrumbsCfg, .at = hit->index, .root = cli_command_line_root()))
        {
            const GuiRect crumb = EMBED_CALL(gui_crumbs.place, GuiCrumbsCfg, .index = hit->index);
            cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                              .count = cli_menus_own_count(),
                                              .place = CLI_MENU_PLACE_POINT,
                                              .x = crumb.x,
                                              .y = crumb.y});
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
        const CliTerminalTabsPressCfg pressed = {terminal_hit,   hit->index, hit->row, hit->column,
                                                 window->clicks, args->on,   0};
        cli_terminal_tabs_press(&pressed);
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    if (terminal_hit != 0u)
    {
        return;
    }
    switch (hit->hit)
    {
    case CLI_HIT_WORDMARK: {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)EMBED_CALL(cli_report_err_msg.open_page, CliReportErrMsgCfg, .url = GUI_WINDOW_REPOSITORY,
                         .err_msg = &err_msg);
        break;
    }
    case CLI_HIT_TOOL:
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = hit->index);
        break;
    case CLI_HIT_BAR_TOOL:
        EMBED_CALL(gui_buttons_move.press, GuiButtonsMoveCfg, .buttons = &window->top_menu_buttons, .tool = hit->index,
                   .time_ms = cli_clock_milliseconds());
        window->buttons_moving = 1;
        EMBED_CALL(window_bar_tool_pressed, GuiWindowCtx, .window = window, .at = hit->index);
        break;
    case CLI_HIT_PANE_ACTION:
    case CLI_HIT_FOOT_ACTION: {
        // the pane head's action run, and a run of the tree's code saves every view first
        const int foot = hit->hit == CLI_HIT_FOOT_ACTION;
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        EMBED_CALL(gui_pane.action, GuiPaneCfg,
                   .table = foot ? EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window)
                                 : EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                   .pane = foot ? EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window)
                                : EMBED_CALL(window_pane, GuiWindowCtx, .window = window),
                   .which = hit->index, .root = cli_command_line_root(), .save_all = window_save_all,
                   .file_reread = window_file_reread, .context = window);
        window->pending = 1;
        break;
    }
    case CLI_HIT_PANE_ROW:
    case CLI_HIT_FOOT_ROW: {
        // the pane's row pressed: the file it opens, where it opens one
        const int foot = hit->hit == CLI_HIT_FOOT_ROW;
        EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 0);
        GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0};
        if (EMBED_CALL(gui_pane.press, GuiPaneCfg,
                       .table = foot ? EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window)
                                     : EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                       .row = hit->index, .frame = &window->frame,
                       .pane = foot ? EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window)
                                    : EMBED_CALL(window_pane, GuiWindowCtx, .window = window),
                       .pane_read = foot ? EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window)
                                         : EMBED_CALL(window_pane, GuiWindowCtx, .window = window),
                       .x = hit->x, .y = hit->y, .glyphs = &window->glyphs, .root = cli_command_line_root(),
                       .open_out = &open))
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path,
                       .place = open.placed ? &open.place : NULL);
        }
        window->pending = 1;
        break;
    }
    case CLI_HIT_TAB:
        EMBED_CALL(window_tab_show, GuiWindowCtx, .window = window, .at = hit->index);
        EMBED_CALL(gui_buttons_move.press, GuiButtonsMoveCfg, .buttons = &window->tab_buttons, .tool = hit->index,
                   .time_ms = cli_clock_milliseconds());
        break;
    case CLI_HIT_TAB_CLOSE:
        EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = hit->index);
        break;
    case CLI_HIT_WORK:
        (void)EMBED_CALL(gui_work.press, GuiWorkCfg, .work = &s_work, .frame = &window->frame,
                         .glyphs = &window->glyphs, .index = hit->index, .x = hit->x, .y = hit->y);
        window->pending = 1;
        break;
    case CLI_HIT_PREVIEW: {
        // a link pressed: a file of the tree opened, or a place of the preview already scrolled to, the view it led
        // taken anew
        CliPreviewOpen open;
        const unsigned int target = EMBED_CALL(gui_preview.press, GuiPreviewCfg, .frame = &window->frame, .x = hit->x,
                                               .y = hit->y, .open_out = &open);
        if (target == CLI_PREVIEW_OPEN_FILE)
        {
            const CliPosition place = {open.line, 0ULL};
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
        const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                           .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
        const float cell = EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg,
                                      .glyphs = (GuiGlyphs *)&window->glyphs, .size = size);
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
        const CliViewInput pointed = {.type = CLI_VIEW_POINTER,
                                      .pointer = CLI_VIEW_POINTER_DOWN,
                                      .row = hit->row,
                                      .column = hit->column,
                                      .clicks = window->clicks,
                                      .shift = args->on,
                                      .gutter = hit->hit == CLI_HIT_GUTTER};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &pointed, .edited = 0);
        break;
    }
    default:
        break;
    }
}

static void window_wheel(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    // while the name's pane is no view takes the wheel
    if (window->wordmark.exists)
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
        EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                   .rect = EMBED_CALL(gui_pane.region, GuiPaneCfg, .table = foot, .frame = &window->frame),
                   .x = args->input->x, .y = args->input->y))
    {
        const int moved = EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = foot,
                                     .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window),
                                     .frame = &window->frame, .rows = args->input->rows);
        window->pending = moved || window->pending;
        return;
    }
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.side, .x = args->input->x,
                   .y = args->input->y))
    {
        const GuiPaneTable *const table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
        const int moved = (table != NULL) && EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = table,
                                                        .pane = EMBED_CALL(window_pane, GuiWindowCtx, .window = window),
                                                        .frame = &window->frame, .rows = args->input->rows);
        window->pending = moved || window->pending;
        return;
    }
    // Over the tabs row, the row moves along its side_menu, GUI_TABS_STEP pixels a row of a notch. A turn toward the
    // reader and the sideways wheel's turn to the right move it to the right
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.tabs_row, .x = args->input->x,
                   .y = args->input->y))
    {
        const long long step = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TABS_STEP,
                                          .scale = window->frame.scale);
        const long long units = (long long)args->input->wheel_down + (long long)args->input->wheel_across;
        EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window,
                   .pixels = (long long)window->frame.tabs_left +
                             ((units * step * (long long)GUI_SCROLL_NOTCH_ROWS) / (long long)GUI_WHEEL_UNITS));
        return;
    }
    if (EMBED_CALL(gui_suggest_x.holds, GuiSuggestXCfg, .suggest_read = &window->suggest, .x = args->input->x,
                   .y = args->input->y))
    {
        cli_servers_panels_wheel(&(CliServersPanelsCfg){.rows = args->input->rows});
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
        return;
    }
    // over a terminal's pane, its view
    unsigned int pane = 0u;
    if (EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .terminal_read = &window->terminal, .frame = &window->frame,
                   .glyphs = (GuiGlyphs *)&window->glyphs, .x = args->input->x, .y = args->input->y,
                   .index = &pane) == CLI_HIT_TERMINAL)
    {
        cli_terminal_tabs_wheel(&(CliTerminalTabsCfg){.view = pane, .notches = args->input->rows});
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    // over the preview, its items, the view beside them led along and taken anew
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.preview, .x = args->input->x,
                   .y = args->input->y))
    {
        if (EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &window->frame, .rows = args->input->rows))
        {
            EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0);
        }
        return;
    }
    // over the view that is over the editor, its rows
    if (EMBED_CALL(gui_work.wheel, GuiWorkCfg, .work = &s_work, .frame = &window->frame, .glyphs = &window->glyphs,
                   .x = args->input->x, .y = args->input->y, .rows = args->input->rows))
    {
        window->pending = 1;
        return;
    }
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if ((key != NULL) && (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.editor,
                                     .x = args->input->x, .y = args->input->y) ||
                          EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.map,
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
        const double notch = (double)GUI_SCROLL_NOTCH_ROWS * (double)line / (double)GUI_WHEEL_UNITS;
        const int sideways = (args->input->mods & GUI_MOD_SHIFT) != 0u;
        const double down = sideways ? 0.0 : (double)args->input->wheel_down * notch;
        const double across =
            ((double)args->input->wheel_across + (sideways ? (double)args->input->wheel_down : 0.0)) * notch;
        EMBED_CALL(window_scroll_to, GuiWindowCtx, .window = window, .on = 1, .down = window->scroll_down_to + down,
                   .across = window->scroll_across_to + across);
    }
}

// A press of the middle button. On an editor's tab it closes the tab. On a terminal's tab it ends the tab's shell and
// closes the tab, each as its × does. In the editor's text or gutter it starts the autoscroll, and elsewhere it does
// nothing
EMBED_INLINE void window_middle_press(const GuiWindowCtx *args)
{
    GuiWindowHit pressed = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = args->window, .x = args->x, .y = args->y, .hit = &pressed);
    // the minimap is the text's too: a middle press on the part of it that shows starts the autoscroll
    const GuiRect map = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->window->frame.map_whole,
                                   .other = args->window->frame.map);
    const int on_map = (pressed.hit == CLI_HIT_NONE) && EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                                                                   .rect = map, .x = args->x, .y = args->y);
    if ((pressed.hit == CLI_HIT_EDITOR) || (pressed.hit == CLI_HIT_GUTTER) || on_map)
    {
        args->window->autoscroll = 1;
        args->window->autoscroll_x = args->x;
        args->window->autoscroll_y = args->y;
        args->window->autoscroll_pointer_x = args->x;
        args->window->autoscroll_pointer_y = args->y;
        args->window->autoscroll_dragged = 0;
        args->window->autoscroll_stepped_ms = cli_clock_milliseconds();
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
    GuiWindow *const window = args->window;
    const GuiFrame *const frame = &window->frame;
    const int foot = frame->terminal.y + frame->terminal.height;
    const int scale = (frame->scale > 0) ? frame->scale : GUI_SCALE_ONE;
    // a height in the frame's pixels comes back to the page's at the scale
    const int asked = ((foot - args->y) * GUI_SCALE_ONE) / scale;
    // the window's height in the page's pixels, of which the panel takes no more than its share and what leaves the
    // views their least
    const int window_height = ((int)frame->height * GUI_SCALE_ONE) / scale;
    const int share = (window_height * GUI_TERMINAL_MAX_PERCENT) / 100;
    const int leaves = window_height - GUI_TERMINAL_SHELL_MIN;
    const int max = (share < leaves) ? share : leaves;
    const int bounded = (asked < max) ? asked : max;
    const int height = (bounded > GUI_TERMINAL_MIN) ? bounded : GUI_TERMINAL_MIN;
    // the height is not negative
    if ((unsigned int)height != window->terminal_height)
    {
        window->terminal_height = (unsigned int)height;
        cli_terminal_tabs_height(&(CliTerminalTabsCfg){.height = (unsigned int)height});
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
}

// The file as a grid of lines by cells, and the editor's view a window on it. Along one of its scrollbars, down or
// `on` across: the grid's whole, the part the view shows and the first line or cell column in view. The grid's width
// is the widest line the view showed, and no less than the cells in view after the first
EMBED_INLINE void window_editor_bar_numbers(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    const CliViewFrame *const frame = window->editor.frame;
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
EMBED_INLINE void window_editor_bar_layout(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!args->on)
    {
        // The controls' box comes down over the editor's top right corner. The bar down the editor's side starts under
        // the box where the box is over it, and the box is never under the bar's thumb
        GuiRect down = window->frame.editor_bar;
        const GuiRect box = window->frame.controls_pane;
        const int box_foot = box.y + box.height;
        if ((box.width > 0) && (box.height > 0) && (box.x < down.x + down.width) && (box.x + box.width > down.x) &&
            (box_foot > down.y) && (box_foot < down.y + down.height))
        {
            down.height -= box_foot - down.y;
            down.y = box_foot;
        }
        EMBED_CALL(gui_scrollbar.layout, GuiScrollbarCfg, .bar = &window->editor_down, .rect = down, .across = 0,
                   .scale = window->frame.scale);
        return;
    }
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell =
        EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg, .glyphs = &window->glyphs, .size = size);
    const int gutter = EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                  .editor_read = &window->editor, .cell = cell, .scale = window->frame.scale);
    const GuiRect bar = window->frame.editor_bar_across;
    const int from = (gutter < bar.width) ? gutter : bar.width;
    EMBED_CALL(gui_scrollbar.layout, GuiScrollbarCfg, .bar = &window->editor_across,
               .rect = (GuiRect){bar.x + from, bar.y, bar.width - from, bar.height}, .across = 1,
               .scale = window->frame.scale);
}

// The view's first line `row` put down, or `on` across its first cell column. A thumb's drag, `edited` 1, puts the view
// there at the next frame. An arrow and the track ease the scroll there
EMBED_INLINE void window_editor_bar_send(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
    const CliViewFrame *const frame = window->editor.frame;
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
    GuiWindow *const window = args->window;
    const GuiScrollbar *const bar = args->on ? &window->editor_across : &window->editor_down;
    unsigned long long total = 0ULL;
    unsigned long long displayed = 0ULL;
    unsigned long long first = 0ULL;
    EMBED_CALL(window_editor_bar_numbers, GuiWindowCtx, .window_read = window, .on = args->on, .total_out = &total,
               .displayed_out = &displayed, .first_out = &first);
    const unsigned int hit = EMBED_CALL(gui_scrollbar.hit, GuiScrollbarCfg, .bar_read = bar, .total = total,
                                        .displayed = displayed, .first = first, .x = args->x, .y = args->y);
    if (hit == GUI_SCROLLBAR_NONE)
    {
        return 0;
    }
    if (hit == GUI_SCROLLBAR_THUMB)
    {
        const GuiRect thumb = EMBED_CALL(gui_scrollbar.thumb, GuiScrollbarCfg, .bar_read = bar, .total = total,
                                         .displayed = displayed, .first = first);
        window->editor_bar_dragged = args->on ? 2u : 1u;
        window->editor_bar_grab = args->on ? (args->x - thumb.x) : (args->y - thumb.y);
        window->pending = 1;
        return 1;
    }
    const unsigned long long page = (displayed != 0ULL) ? displayed : 1ULL;
    unsigned long long moved;
    if (hit == GUI_SCROLLBAR_UP)
    {
        moved = (first > 0ULL) ? first - 1ULL : 0ULL;
    }
    else if (hit == GUI_SCROLLBAR_DOWN)
    {
        moved = first + 1ULL;
    }
    else if (hit == GUI_SCROLLBAR_ABOVE)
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
    GuiWindow *const window = args->window;
    const int across = window->editor_bar_dragged == 2u;
    const GuiScrollbar *const bar = across ? &window->editor_across : &window->editor_down;
    unsigned long long total = 0ULL;
    unsigned long long displayed = 0ULL;
    unsigned long long first = 0ULL;
    EMBED_CALL(window_editor_bar_numbers, GuiWindowCtx, .window_read = window, .on = across, .total_out = &total,
               .displayed_out = &displayed, .first_out = &first);
    unsigned long long wanted = first;
    EMBED_CALL(gui_scrollbar.first_at, GuiScrollbarCfg, .bar_read = bar, .total = total, .displayed = displayed,
               .x = args->x - (across ? window->editor_bar_grab : 0),
               .y = args->y - (across ? 0 : window->editor_bar_grab), .first_out = &wanted);
    if (wanted != first)
    {
        EMBED_CALL(window_editor_bar_send, GuiWindowCtx, .window = window, .on = across, .row = wanted, .edited = 1);
    }
}

// The tabs are in one side_menu, and the tabs row is a window on it. Along the row's scrollbar: the side_menu's
// width, the row's width and the pixels of the side_menu left of the row
EMBED_INLINE void window_tabs_bar_numbers(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    const int whole = EMBED_CALL(gui_tabs_glyphs.whole, GuiTabsGlyphsCfg, .glyphs = (GuiGlyphs *)&window->glyphs,
                                 .frame = &window->frame);
    const int width = window->frame.tabs.width;
    // each count is 0 or more, and the change to unsigned retains its value
    *args->total_out = (whole > 0) ? (unsigned long long)whole : 0ULL;
    *args->displayed_out = (width > 0) ? (unsigned long long)width : 0ULL;
    *args->first_out = (window->frame.tabs_left > 0) ? (unsigned long long)window->frame.tabs_left : 0ULL;
}

// The tabs row's scrollbar hangs below the row, over the editor's top, a scrollbar's thickness tall, as the page hangs
// it. The editor does not move for it
EMBED_INLINE void window_tabs_bar_layout(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int bar = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_SCROLLBAR_WIDTH,
                               .scale = window->frame.scale);
    const GuiRect row = window->frame.tabs_row;
    EMBED_CALL(gui_scrollbar.layout, GuiScrollbarCfg, .bar = &window->tabs_bar,
               .rect = (GuiRect){window->frame.tabs.x, row.y + row.height, window->frame.tabs.width, bar}, .across = 1,
               .scale = window->frame.scale);
}

// the tabs row moved to show the side_menu from `pixels`, retained between the side_menu's start and its end less the
// row's width
EMBED_INLINE void window_tabs_slide(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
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
EMBED_INLINE void window_tabs_follow(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    long long left = window->frame.tabs_left;
    const int displayed = cli_view_displayed();
    if (displayed != window->tabs_displayed_seen)
    {
        window->tabs_displayed_seen = displayed;
        if (displayed >= 0)
        {
            // the tab displayed is a place among the tabs, 0 or more
            const GuiRect tab = EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &window->glyphs,
                                           .frame = &window->frame, .at = (unsigned int)displayed);
            const GuiRect row = window->frame.tabs;
            if (tab.x < row.x)
            {
                left -= row.x - tab.x;
            }
            else if (tab.x + tab.width > row.x + row.width)
            {
                left += (tab.x + tab.width) - (row.x + row.width);
            }
        }
    }
    EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window, .pixels = left);
}

// A press at x, y on the tabs row's scrollbar. An arrow moves the row by GUI_TABS_STEP pixels, the track by the row's
// width, and the thumb begins a drag. It returns 1 where the press was on the scrollbar
EMBED_INLINE int window_tabs_bar_press(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    unsigned long long whole = 0ULL;
    unsigned long long width = 0ULL;
    unsigned long long left = 0ULL;
    EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = window, .total_out = &whole,
               .displayed_out = &width, .first_out = &left);
    if (window->frame.tabs_share < GUI_FIXED_ONE)
    {
        return 0;
    }
    const unsigned int hit = EMBED_CALL(gui_scrollbar.hit, GuiScrollbarCfg, .bar_read = &window->tabs_bar,
                                        .total = whole, .displayed = width, .first = left, .x = args->x, .y = args->y);
    if (hit == GUI_SCROLLBAR_NONE)
    {
        return 0;
    }
    if (hit == GUI_SCROLLBAR_THUMB)
    {
        const GuiRect thumb = EMBED_CALL(gui_scrollbar.thumb, GuiScrollbarCfg, .bar_read = &window->tabs_bar,
                                         .total = whole, .displayed = width, .first = left);
        window->editor_bar_dragged = 3u;
        window->editor_bar_grab = args->x - thumb.x;
        window->pending = 1;
        return 1;
    }
    const long long step =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TABS_STEP, .scale = window->frame.scale);
    // the row's width is pixels on the screen, and it fits in a long long
    const long long page = (long long)width;
    const long long from = (long long)left;
    const long long moved = (hit == GUI_SCROLLBAR_UP)      ? from - step
                            : (hit == GUI_SCROLLBAR_DOWN)  ? from + step
                            : (hit == GUI_SCROLLBAR_ABOVE) ? from - page
                                                           : from + page;
    EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window, .pixels = moved);
    return 1;
}

// the tabs row's thumb dragged to x, the row moved to show the side_menu where the thumb puts it
EMBED_INLINE void window_tabs_bar_drag(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    unsigned long long whole = 0ULL;
    unsigned long long width = 0ULL;
    unsigned long long left = 0ULL;
    EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = window, .total_out = &whole,
               .displayed_out = &width, .first_out = &left);
    unsigned long long wanted = left;
    EMBED_CALL(gui_scrollbar.first_at, GuiScrollbarCfg, .bar_read = &window->tabs_bar, .total = whole,
               .displayed = width, .x = args->x - window->editor_bar_grab, .y = args->y, .first_out = &wanted);
    // the side_menu is pixels on the screen, and the place fits in a long long
    EMBED_CALL(window_tabs_slide, GuiWindowCtx, .window = window, .pixels = (long long)wanted);
}

// the tip gone, as a press, a key, the pointer's leave or the focus's loss takes it
EMBED_INLINE void window_tip_cleared(const GuiWindowCtx *args)
{
    args->window->pending = EMBED_CALL(gui_tip_pointer.point, GuiTipPointCfg, .tip = &args->window->tip, .label = NULL,
                                       .time_ms = cli_clock_milliseconds()) ||
                            args->window->pending;
}

static void window_press(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    const GuiInput *input = args->input;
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
    if (input->button == GUI_BUTTON_MIDDLE)
    {
        EMBED_CALL(window_middle_press, GuiWindowCtx, .window = window, .x = input->x, .y = input->y);
        return;
    }
    if (input->button == GUI_BUTTON_RIGHT)
    {
        EMBED_CALL(window_menus_away, GuiWindowCtx, .window = window, .x = input->x, .y = input->y);
        return;
    }
    if (EMBED_CALL(window_terminal_grip, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y))
    {
        window->terminal_gripped = 1;
        window->terminal_height = 0u;
        return;
    }
    // A press in the top band while the claim retains the bar away shows the bar at once, with no rest and no slide.
    // The press then goes to the bar's title under it, and not to the editor under the band. The bar displayed is lower
    // than the band, and the window reads the press at the middle of the titles' row
    GuiInput aimed;
    if (window->claim.autohidden && (window->claim.displayed != GUI_AUTOHIDE_TOP) &&
        (EMBED_CALL(gui_autohide_width.zone, GuiAutohideWidthCfg, .width = window->frame.width,
                    .height = window->frame.height, .scale = window->frame.scale,
                    .controls_width = window->frame.controls.width, .x = input->x, .y = input->y,
                    .work_top = window->frame.inside.y) == GUI_AUTOHIDE_TOP))
    {
        EMBED_CALL(gui_autohide_pointer.show_now, GuiAutohidePointerCfg, .claim = &window->claim, .x = input->x,
                   .y = input->y, .zone = GUI_AUTOHIDE_TOP, .now_ms = cli_clock_milliseconds());
        window->autohide_moving = 1;
        EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
        if (window->menubar.titles > 0u)
        {
            const GuiRect row = window->menubar.title[0].rect;
            aimed = *input;
            aimed.y = (input->y < row.y) ? (row.y + (row.height / 2)) : input->y;
            input = &aimed;
        }
    }
    const unsigned int hit = EMBED_CALL(cli_window_input.hit, GuiWindowInputCfg, .window_read = window, .input = input);
    window->pressed =
        ((hit == GUI_HIT_MINIMIZE) || (hit == GUI_HIT_MAXIMIZE) || (hit == GUI_HIT_CLOSE)) ? hit : GUI_HIT_CLIENT;
    if (window->pressed != GUI_HIT_CLIENT)
    {
        // the control's bead flattens with the press the system acts on at the release
        const unsigned int control =
            EMBED_CALL(gui_controls.hit, GuiControlsCfg, .frame = &window->frame, .x = input->x, .y = input->y);
        if (control < GUI_CONTROLS)
        {
            EMBED_CALL(gui_buttons_move.press, GuiButtonsMoveCfg, .buttons = &window->controls_buttons, .tool = control,
                       .time_ms = cli_clock_milliseconds());
            window->buttons_moving = 1;
        }
    }
    if (hit != GUI_HIT_CLIENT)
    {
        return;
    }
    // A press on the tabs row's scrollbar moves the row over the side_menu of tabs. A press on either of the editor's
    // scrollbars moves the view over the file's grid. Neither press goes anywhere else
    if (EMBED_CALL(window_tabs_bar_press, GuiWindowCtx, .window = window, .x = input->x, .y = input->y))
    {
        return;
    }
    if (!EMBED_CALL(gui_work.is_open, GuiWorkCfg, .work_read = &s_work) &&
        (EMBED_CALL(window_editor_bar_press, GuiWindowCtx, .window = window, .on = 0, .x = input->x, .y = input->y) ||
         EMBED_CALL(window_editor_bar_press, GuiWindowCtx, .window = window, .on = 1, .x = input->x, .y = input->y)))
    {
        return;
    }
    GuiWindowHit pressed = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = input->x, .y = input->y, .hit = &pressed);
    // a press anywhere takes the keys from the displayed pane's field; the field's own action takes them back
    EMBED_CALL(window_pane, GuiWindowCtx, .window = window)->keys = 0;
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
    // presses in a row within the time and near the place count up
    const unsigned long long now_ms = cli_clock_milliseconds();
    const int adjacent = ((input->x - window->clicked_x) <= GUI_CLICK_ADJACENT) &&
                         ((window->clicked_x - input->x) <= GUI_CLICK_ADJACENT) &&
                         ((input->y - window->clicked_y) <= GUI_CLICK_ADJACENT) &&
                         ((window->clicked_y - input->y) <= GUI_CLICK_ADJACENT);
    window->clicks = (now_ms <= window->double_click_deadline_ms) && adjacent ? window->clicks + 1u : 1u;
    window->double_click_deadline_ms = now_ms + GUI_DOUBLE_CLICK_MS;
    window->clicked_x = input->x;
    window->clicked_y = input->y;
    window->dragging = (pressed.hit == CLI_HIT_EDITOR) || (pressed.hit == CLI_HIT_GUTTER);
    window->terminal_dragged = (pressed.hit == CLI_HIT_TERMINAL) ? (pressed.index + 1u) : 0u;
    window->moved = pressed;
    // a press on a tool flattens its bead whatever the press does after
    if (pressed.hit == CLI_HIT_TOOL)
    {
        // the tools are fewer than an int counts
        EMBED_CALL(gui_side_menu_frame_x.press, GuiSideMenuFrameXCfg, .side_menu = &window->side_menu,
                   .frame = &window->frame, .at = (int)pressed.index, .time_ms = now_ms);
        window->buttons_moving = 1;
    }
    // a press on the icon a preview shows ends the preview with its pane located and does nothing else
    if (EMBED_CALL(gui_sides.press, GuiSidesCfg, .sides = &window->sides, .side_menu = &window->side_menu,
                   .frame = &window->frame, .x = input->x, .y = input->y))
    {
        return;
    }
    EMBED_CALL(window_pressed, GuiWindowCtx, .window = window, .hit = &pressed,
               .on = EMBED_CALL(window_shift, GuiWindowCtx, .input = input));
}

// The tip for the button the pointer at x, y is on, read from `hit`. A tool's label and keys go over its button, and a
// control's name over it. The terminal's new and split buttons and a terminal tab's close show theirs at the pointer.
// No tip shows elsewhere. The controls are on no hit, and this asks for their rectangles
EMBED_INLINE int window_tip_point(const GuiWindowCtx *args)
{
    static const char *const s_control_labels[GUI_CONTROLS] = {"Minimize", "Maximize", "Close"};
    GuiWindow *const window = args->window;
    const GuiFrame *const frame = &window->frame;
    const GuiWindowHit *const hit = args->hit;
    const char *label = NULL;
    const char *keys = NULL;
    GuiRect anchor = {args->x, args->y, 1, 1};
    int beside = 0;
    const unsigned int control =
        EMBED_CALL(gui_controls.hit, GuiControlsCfg, .frame = frame, .x = args->x, .y = args->y);
    if ((hit->hit == CLI_HIT_TOOL) && (hit->index < g_gui_tools_count))
    {
        // a side_menu tool's tip is at its right, off the side_menu, where it covers no tool
        label = g_gui_tools[hit->index].label;
        keys = g_gui_tools[hit->index].keys;
        anchor = EMBED_CALL(gui_side_menu.button, GuiSideMenuCfg, .frame = frame, .at = hit->index);
        beside = 1;
    }
    else if ((hit->hit == CLI_HIT_BAR_TOOL) && (hit->index < GUI_TOP_MENU_TOOLS))
    {
        label = g_gui_top_menu_tools[hit->index].label;
        keys = g_gui_top_menu_tools[hit->index].keys;
        anchor = EMBED_CALL(gui_top_menu.tool_rect, GuiTopMenuCfg, .frame = frame, .which = hit->index);
    }
    else if (control < GUI_CONTROLS)
    {
        label = s_control_labels[control];
        anchor = EMBED_CALL(gui_controls.rect, GuiControlsCfg, .frame = frame, .which = control);
    }
    else if (hit->hit == CLI_HIT_WORDMARK)
    {
        label = "orior";
        anchor = EMBED_CALL(gui_wordmark_frame.logo_square, GuiWordmarkFrameCfg, .frame = frame,
                            .now_ms = cli_clock_milliseconds());
    }
    else if (hit->hit == CLI_HIT_TERMINAL_NEW)
    {
        label = "New Terminal";
        keys = "Ctrl+Shift+`";
    }
    else if (hit->hit == CLI_HIT_TERMINAL_SPLIT)
    {
        label = "Split Terminal";
    }
    else if (hit->hit == CLI_HIT_TERMINAL_TAB_CLOSE)
    {
        label = "End the shell and close its tab";
    }
    return EMBED_CALL(gui_tip_pointer.point, GuiTipPointCfg, .tip = &window->tip, .label = label, .keys = keys,
                      .anchor = anchor, .beside = beside, .time_ms = cli_clock_milliseconds());
}

static void window_move(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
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
    // a drag that began in a terminal's pane goes on with its choice in it, the pointer clamped to its rows and columns
    if (window->terminal_dragged != 0u)
    {
        GuiWindowHit moved = {CLI_HIT_TERMINAL, 0u, window->terminal_dragged - 1u, 0ULL, 0ULL};
        if (EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .terminal_read = &window->terminal,
                       .frame = &window->frame, .glyphs = (GuiGlyphs *)&window->glyphs, .view = moved.index,
                       .x = args->input->x, .y = args->input->y, .row = &moved.row, .column = &moved.column) &&
            ((moved.row != window->moved.row) || (moved.column != window->moved.column)))
        {
            window->moved = moved;
            const CliTerminalTabsPressCfg pointed = {CLI_TERMINAL_HIT_PANE, moved.index, moved.row, moved.column,
                                                     window->clicks,        0,           0};
            if (cli_terminal_tabs_pointer(&pointed))
            {
                EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
            }
        }
        return;
    }
    if (window->claim.autohidden)
    {
        const GuiFrame *const frame = &window->frame;
        const unsigned long long now_ms = cli_clock_milliseconds();
        EMBED_CALL(gui_autohide_pointer.move, GuiAutohidePointerCfg, .claim = &window->claim, .x = args->input->x,
                   .y = args->input->y,
                   .zone = EMBED_CALL(gui_autohide_width.zone, GuiAutohideWidthCfg, .width = frame->width,
                                      .height = frame->height, .scale = frame->scale,
                                      .controls_width = frame->controls.width, .x = args->input->x, .y = args->input->y,
                                      .work_top = frame->inside.y),
                   .over_parts = EMBED_CALL(window_over_parts, GuiWindowCtx, .window_read = window, .x = args->input->x,
                                            .y = args->input->y),
                   .menu_open = cli_menus_levels() > 0u, .now_ms = cli_clock_milliseconds());
        if (EMBED_CALL(gui_autohide.moving, GuiAutohideCfg, .autohide_read = &window->claim, .time_ms = now_ms))
        {
            window->autohide_moving = 1;
            EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
        }
    }
    // the marks the pointer leaves on what it is over are the window's own
    window->pending =
        EMBED_CALL(gui_menubar_glyphs_frame_x.move, GuiMenubarGlyphsFrameXCfg, .menubar = &window->menubar,
                   .glyphs = &window->glyphs, .frame = &window->frame, .x = args->input->x, .y = args->input->y) ||
        window->pending;
    window->pending = EMBED_CALL(gui_side_menu_frame_x.move, GuiSideMenuFrameXCfg, .side_menu = &window->side_menu,
                                 .frame = &window->frame, .x = args->input->x, .y = args->input->y,
                                 .time_ms = cli_clock_milliseconds()) ||
                      window->pending;
    // the side pane's waits begun and ended by where the pointer is, and a preview it left taken back
    if (EMBED_CALL(gui_sides.move, GuiSidesCfg, .sides = &window->sides, .side_menu = &window->side_menu,
                   .still = window->motion_still, .frame = &window->frame, .x = args->input->x, .y = args->input->y,
                   .time_ms = cli_clock_milliseconds()))
    {
        EMBED_CALL(window_sides_positioned, GuiWindowCtx, .window = window);
    }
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
    window->pending = pane_moved || foot_moved || window->pending;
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
        const CliViewFrame *const frame = window->editor.frame;
        if ((moved.hit == CLI_HIT_EDITOR) && (frame != NULL) && (frame->table != 0u) &&
            (window->column_drag <= frame->column_count))
        {
            const unsigned long long from = frame->column_offset[window->column_drag - 1u];
            const unsigned long long width = (moved.column > from) ? moved.column - from : 1ULL;
            // a column's width in cells is far inside what an unsigned int represents
            const CliViewInput sized = {
                .type = CLI_VIEW_COLUMN, .column = window->column_drag - 1u, .columns = (unsigned int)width};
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
    // the bar's tool the pointer is on lights
    const unsigned int top_menu_tool = (moved.hit == CLI_HIT_BAR_TOOL) ? moved.index : GUI_TOP_MENU_TOOL_NONE;
    if (top_menu_tool != window->top_menu_tool_pointed)
    {
        window->top_menu_tool_pointed = top_menu_tool;
        window->pending = 1;
    }
    // the menus mark the title or the row the pointer moved onto
    if (moved.hit == CLI_HIT_MENU_TITLE)
    {
        cli_menus_title_move(&(CliMenusCfg){.at = moved.index});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
    else if (moved.hit == CLI_HIT_MENU_ROW)
    {
        cli_menus_row_move(&(CliMenusCfg){.level = moved.level, .at = moved.index});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
    // a drag in the editor chooses in it; else the panels follow the pointer
    if (window->dragging)
    {
        const CliViewInput pointed = {.type = CLI_VIEW_POINTER,
                                      .pointer = CLI_VIEW_POINTER_MOVED,
                                      .row = moved.row,
                                      .column = moved.column,
                                      .clicks = window->clicks,
                                      .gutter = moved.hit == CLI_HIT_GUTTER};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &pointed, .edited = 0);
        return;
    }
    const CliServersPanelsPointerCfg pointer = {moved.hit == CLI_HIT_EDITOR, moved.row, moved.column,
                                                moved.hit == CLI_HIT_HOVER_BOX};
    cli_servers_panels_pointer(&pointer);
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
}

static void window_leave(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    // the window's own pointer, while a test moves it, does not leave with the system's cursor
    if (window->pointer_own)
    {
        return;
    }
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window = window);
    EMBED_CALL(gui_autohide_still_table.leave, GuiAutohideStillCfg, .claim = &window->claim,
               .now_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_sides.leave, GuiSidesCfg, .sides = &window->sides, .time_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_side_menu_frame_x.leave, GuiSideMenuFrameXCfg, .side_menu = &window->side_menu,
               .frame = &window->frame);
    window->pending = 1;
}

static void window_release(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    // The middle button let go ends the autoscroll where the pointer dragged while it ran, in the window or out of it.
    // It leaves a click's scroll to run, and it ends no drag of the left button's
    if (args->input->button == GUI_BUTTON_MIDDLE)
    {
        if (window->autoscroll && window->autoscroll_dragged)
        {
            window->autoscroll = 0;
        }
        return;
    }
    if (window->editor_bar_dragged != 0u)
    {
        window->editor_bar_dragged = 0u;
        window->pending = 1;
    }
    // a bead let go springs back where a press flattened it, on the side_menu or on the bar
    EMBED_CALL(gui_side_menu_frame_x.release, GuiSideMenuFrameXCfg, .side_menu = &window->side_menu,
               .frame = &window->frame, .time_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_buttons_move.release, GuiButtonsMoveCfg, .buttons = &window->top_menu_buttons,
               .time_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_buttons_move.release, GuiButtonsMoveCfg, .buttons = &window->controls_buttons,
               .time_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_buttons_move.release, GuiButtonsMoveCfg, .buttons = &window->tab_buttons,
               .time_ms = cli_clock_milliseconds());
    window->buttons_moving = 1;
    window->terminal_gripped = 0;
    if (window->terminal_dragged != 0u)
    {
        GuiWindowHit released = {CLI_HIT_TERMINAL, 0u, window->terminal_dragged - 1u, 0ULL, 0ULL};
        (void)EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .terminal_read = &window->terminal,
                         .frame = &window->frame, .glyphs = (GuiGlyphs *)&window->glyphs, .view = released.index,
                         .x = args->input->x, .y = args->input->y, .row = &released.row, .column = &released.column);
        window->terminal_dragged = 0u;
        const CliTerminalTabsPressCfg pointed = {
            CLI_TERMINAL_HIT_PANE, released.index, released.row, released.column, window->clicks, 0, 1};
        if (cli_terminal_tabs_pointer(&pointed))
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
        const CliViewInput pointed = {.type = CLI_VIEW_POINTER,
                                      .pointer = CLI_VIEW_POINTER_UP,
                                      .row = released.row,
                                      .column = released.column,
                                      .clicks = window->clicks,
                                      .gutter = released.hit == CLI_HIT_GUTTER};
        EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &pointed, .edited = 0);
    }
}

static void window_key(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window = window);
    cli_notices_key(&(CliNoticesCfg){.name = args->input->name, .editing = window->editing});
    EMBED_CALL(window_key_take, GuiWindowCtx, .window = window, .name = args->input->name,
               .on = window->wordmark.exists);
}

// The keys gone to another window: the menus open close, and the caret stands still until the keys come back.
static void window_blur(const GuiInputHandlerCfg *args)
{
    args->window->blurred = 1;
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
static void window_focus(const GuiInputHandlerCfg *args)
{
    args->window->blurred = 0;
    args->window->caret_blink_start_ms = cli_clock_milliseconds() + GUI_CARET_INPUT_REST_MS;
    args->window->preferences.focused = 0;
    args->window->pending = 1;
    args->window->preferences_pending = 1;
}

static void window_preferences_focus(const GuiInputHandlerCfg *args)
{
    args->window->preferences.focused = 1;
    args->window->pending = 1;
    args->window->preferences_pending = 1;
}

// The menu of the tab at `at` built as the menus' own rows, as tabs.js gives it. The rows are Close, Close others,
// Close All, a line and Copy path, and one tab alone has no Close others. Returns 1, or 0 where no view is at `at`
EMBED_INLINE int window_tab_menu(const GuiWindowCtx *args)
{
    // the rows run with the view's key, copied into the window thread's own buffer, which is while the menu does
    static char s_menu_key[CLI_NAME_MAX_LEN];
    const char *const key = s_menu_key;
    if (!cli_view_key(&(CliViewAtCfg){.at = args->at, .key_out = s_menu_key}))
    {
        return 0;
    }
    // the rows the list's Tab popup gives, each run with the view's key
    cli_menus_own_begin();
    return cli_menus_popup(&(CliMenusCfg){.title = "Tab", .item_args = key});
}

// The editor's menu built as the menus' own rows from the catalog's items. First Go to Definition, Peek Definition,
// Find Usages, Rename Symbol, Select All Occurrences, Quick Fix and Format Document. Then a line, and Cut, Copy and
// Paste. Then a line, and Select All, Find, Replace and Go to Line. Then a line, and Save and the Command Palette.
// Returns 1, or 0 where no view is on display
EMBED_INLINE int window_editor_menu(const GuiWindowCtx *args)
{
    static const char *const s_items[] = {"definition",
                                          "peek-definition",
                                          "usages",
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
    cli_menus_own_begin();
    for (unsigned int at = 0u; at < sizeof(s_items) / sizeof(s_items[0]); at += 1u)
    {
        if (s_items[at][0] == '-')
        {
            cli_menus_own_line();
        }
        else
        {
            (void)cli_menus_own_named(&(CliMenusCfg){.command = s_items[at], .item_args = ""});
        }
    }
    return 1;
}

// The system's gesture for a menu. The open menus close first, and the menu of what is at the pointer opens there. No
// menu opens on an open menu. The terminal's panel gives its own for every place on it. Then a tab's, the editor's,
// and the displayed pane's table's for a row of it or for the pane off its rows
static void window_menu(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    const int x = args->input->x;
    const int y = args->input->y;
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
        cli_menus_own_open(&(CliMenusCfg){.rows = cli_terminal_tabs_menu(),
                                          .count = CLI_TERMINAL_MENU_ROWS,
                                          .place = CLI_MENU_PLACE_POINT,
                                          .x = x,
                                          .y = y});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return;
    }
    if ((asked.hit == CLI_HIT_TAB) || (asked.hit == CLI_HIT_TAB_CLOSE))
    {
        built = EMBED_CALL(window_tab_menu, GuiWindowCtx, .at = asked.index);
    }
    else if ((asked.hit == CLI_HIT_EDITOR) || (asked.hit == CLI_HIT_GUTTER))
    {
        built = EMBED_CALL(window_editor_menu, GuiWindowCtx, .window_read = window);
    }
    else if (asked.hit == CLI_HIT_WORK)
    {
        built = EMBED_CALL(gui_work.menu, GuiWorkCfg, .work_read = &s_work, .frame = &window->frame,
                           .glyphs = &window->glyphs, .index = asked.index, .x = x, .y = y);
    }
    else if ((asked.hit == CLI_HIT_PANE_ROW) || (asked.hit == CLI_HIT_PANE_ACTION) ||
             ((asked.hit == CLI_HIT_NONE) &&
              EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.side, .x = x, .y = y)))
    {
        built = EMBED_CALL(
            gui_pane.menu, GuiPaneCfg, .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
            .row = (asked.hit == CLI_HIT_PANE_ROW) ? asked.index : GUI_PANE_OFF_ROWS, .root = cli_command_line_root());
    }
    else if ((asked.hit == CLI_HIT_FOOT_ROW) || (asked.hit == CLI_HIT_FOOT_ACTION) ||
             ((asked.hit == CLI_HIT_NONE) &&
              (EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window) != NULL) &&
              EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = window->frame.terminal, .x = x, .y = y)))
    {
        built = EMBED_CALL(
            gui_pane.menu, GuiPaneCfg, .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
            .row = (asked.hit == CLI_HIT_FOOT_ROW) ? asked.index : GUI_PANE_OFF_ROWS, .root = cli_command_line_root());
    }
    if (built)
    {
        cli_menus_own_open(&(CliMenusCfg){
            .rows = NULL, .count = cli_menus_own_count(), .place = CLI_MENU_PLACE_POINT, .x = x, .y = y});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    }
}

static void window_text(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    cli_notices_input();
    // while the name's pane is no view takes the text
    if (window->wordmark.exists)
    {
        return;
    }
    // The quick open and the rename box take all text while one is open. The box of the far tree and the box of a
    // command's words do too
    if (EMBED_CALL(gui_quick.text, GuiQuickCfg, .text = args->input->text, .length = args->input->size,
                   .now_ms = cli_clock_milliseconds()) ||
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
    if (cli_terminal_tabs_text(&(CliTerminalTabsCfg){.bytes = args->input->text, .length = args->input->size}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    // the view over the editor takes the text while it is there
    if (EMBED_CALL(gui_work.text, GuiWorkCfg, .work = &s_work, .frame = &window->frame, .glyphs = &window->glyphs,
                   .text = args->input->text, .length = args->input->size))
    {
        window->pending = 1;
        return;
    }
    // the displayed pane's field, the side's or the foot's, takes the text while it has the keys
    if (EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_pane, GuiWindowCtx, .window = window), .text = args->input->text,
                   .length = args->input->size, .root = cli_command_line_root()) ||
        EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_foot_pane, GuiWindowCtx, .window = window), .text = args->input->text,
                   .length = args->input->size, .root = cli_command_line_root()))
    {
        window->pending = 1;
        return;
    }
    const CliViewInput typed = {.type = CLI_VIEW_TEXT, .text = args->input->text, .length = args->input->size};
    EMBED_CALL(window_macro_recorded, GuiWindowCtx, .window = window, .key = "text", .name = args->input->text,
               .row = args->input->size);
    EMBED_CALL(window_editing, GuiWindowCtx, .window = window, .on = 1);
    cli_servers_panels_text(&(CliServersPanelsCfg){.text = args->input->text, .length = args->input->size});
    EMBED_CALL(window_view_input, GuiWindowCtx, .window = window, .view_input = &typed, .edited = 1);
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window = window);
}

// The mouse's own motion while the window reads raw input, added up for the door's read. The window's parts take no
// relative motion, and a game's surface reads it
static void window_relative(const GuiInputHandlerCfg *args)
{
    args->window->relative_x += args->input->x;
    args->window->relative_y += args->input->y;
}

// what answers each table of input, in the main window and in Preferences' window
static const GuiInputHandlers s_window_handlers = {{[GUI_INPUT_RELATIVE] = window_relative,
                                                    [GUI_INPUT_MOVED] = window_move,
                                                    [GUI_INPUT_DOWN] = window_press,
                                                    [GUI_INPUT_UP] = window_release,
                                                    [GUI_INPUT_LEFT] = window_leave,
                                                    [GUI_INPUT_WHEEL] = window_wheel,
                                                    [GUI_INPUT_KEY] = window_key,
                                                    [GUI_INPUT_TEXT] = window_text,
                                                    [GUI_INPUT_MENU] = window_menu,
                                                    [GUI_INPUT_BLUR] = window_blur,
                                                    [GUI_INPUT_FOCUS] = window_focus}};
static const GuiInputHandlers s_preferences_handlers = {{[GUI_INPUT_MOVED] = window_preferences_move,
                                                         [GUI_INPUT_DOWN] = window_preferences_press,
                                                         [GUI_INPUT_UP] = window_preferences_release,
                                                         [GUI_INPUT_LEFT] = window_preferences_leave,
                                                         [GUI_INPUT_WHEEL] = window_preferences_wheel,
                                                         [GUI_INPUT_KEY] = window_preferences_key,
                                                         [GUI_INPUT_TEXT] = window_preferences_text,
                                                         [GUI_INPUT_FOCUS] = window_preferences_focus}};

static void window_input_called(const GuiWindowInputTypeCfg *args)
{
    GuiWindow *window = args->window;
    const GuiInput *input = args->input;
    window->input_ms = cli_clock_milliseconds();
    EMBED_CALL(gui_input_event.handle, GuiInputEventCfg, .handlers = &s_window_handlers, .window = window,
               .input = input);
    // The pointer the input names follows each input with a place, in the shape the window is in after the input. A
    // leave takes it off the window, but the window's own pointer stays while a test drives it
    const int placed = (input->type == GUI_INPUT_MOVED) || (input->type == GUI_INPUT_DOWN) ||
                       (input->type == GUI_INPUT_UP) || (input->type == GUI_INPUT_WHEEL);
    if (input->hand != 0u)
    {
        if (placed || (input->type == GUI_INPUT_LEFT))
        {
            EMBED_CALL(window_hand_track, GuiWindowCtx, .window = window, .hand = input->hand, .x = input->x,
                       .y = input->y, .on = placed);
        }
    }
    else if (placed)
    {
        EMBED_CALL(window_pointer_track, GuiWindowCtx, .window = window, .x = input->x, .y = input->y, .on = 1);
    }
    else if ((input->type == GUI_INPUT_LEFT) && !window->pointer_own)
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
    GuiWindow *window = args->window;
    const GuiInput *input = args->input;
    EMBED_CALL(gui_input_event.handle, GuiInputEventCfg, .handlers = &s_preferences_handlers, .window = window,
               .input = input);
    // the pointer is on a surface of its own: its move draws nothing on Preferences' frame
    (void)EMBED_CALL(
        gui_window_pointer_table.surface, GuiWindowPointerCfg, .pointer = &window->preferences_pointer, .input = input,
        .hit = EMBED_CALL(cli_window_input.preferences_hit, GuiWindowInputCfg, .window_read = window, .input = input));
}

void gui_window_preferences_input(const GuiWindowInputTypeCfg *args)
{
    window_frames_taken();
    window_preferences_input_called(args);
    window_frames_given();
}
