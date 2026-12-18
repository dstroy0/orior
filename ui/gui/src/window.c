// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window.c: the window on the view's thread. This file holds the begin and the end of the window, the frames that
// it reads, its scroll, its size and its tick. The other window_*.c files hold the rest of the window, and
// window_internal.h holds what they share.
//
// The window's own state is what moves on the screen, and the side_menu's displayed tool. Also whether the editor
// takes the keys, and the settings that it draws with. Last, the rows' scroll offsets, and the marks that the
// pointer leaves on them
#include "../../../includes/window/lights.h"
#include "../../cli/src/editor/definitions.h"
#include "../../../includes/messages/messages.h"
#include "../../cli/src/servers/sheets.h"
#include "definitions.h"
#include "window_internal.h"

// The window, which the menus' answers and the walk's threads reach. Then whether the walk colored a line since the
// window last took the frame, set on the walk's threads. Last, what wakes the view's thread
GuiWindow *g_window;

// The frames the window reads for one call: the editor's, each terminal pane's and the second split's. Each is in a
// cell of the call or NULL. Then how deep the window's calls run now. The cells go back as the outermost call returns
typedef struct
{
    void *cell[4];
    unsigned int depth;
} WindowFrames;
static WindowFrames s_frames;
embed_atomic_u32 g_window_colored;
void (*g_window_woken)(void);
// the view located over the editor in its place, none while its table is NULL
GuiWork g_window_work;
// whether Column Selection Mode is on, as its switch and the settings set it
int g_window_column_mode;

static int window_begin_called(const GuiWindowWokenCfg *args)
{
    VerbaLinea *err_msg = args->err_msg;
    memor.set(&(MemoriaCfg){.dst = args->window, .val = 0, .bytes = sizeof(*args->window)});
    // the block reserved for the largest monitor before any part positions a raster: every raster the window draws is a
    // part of it
    if (!EMBED_CALL(gui_block_size.init, GuiBlockSizeCfg, .pages = &g_gui_pages, .width = args->display_width,
                    .height = args->display_height))
    {
        mmgr_line_put(err_msg, cli_message("window.cannot-reserve-memory-block"));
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
    args->window->editor.hints = cli_servers_panels_hints();
    EMBED_CALL(gui_menubar.init, GuiMenubarCfg, .menubar = &args->window->menubar);
    EMBED_CALL(gui_side_menu_table.init, GuiSideMenuInitCfg, .side_menu = &args->window->side_menu);
    args->window->top_menu_tool_pointed = GUI_TOP_MENU_TOOL_NONE;
    args->window->reader_bar_pointed = -1;
    EMBED_CALL(gui_sides.init, GuiSidesCfg, .sides = &args->window->sides);
    EMBED_CALL(gui_docks.init, GuiDocksCfg, .docks = &args->window->docks);
    EMBED_CALL(gui_icons.init, GuiIconsCfg, .icons = &args->window->icons);
    for (unsigned int at = 0u; at < GUI_PANE_TOOLS; at += 1u)
    {
        EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &args->window->panes[at]);
    }
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &args->window->definitions_pane);
    EMBED_CALL(gui_autohide_still_table.init, GuiAutohideStillCfg, .claim = &args->window->claim,
               .now_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_wordmark_still_table.init, GuiWordmarkStillCfg, .wordmark = &args->window->wordmark);
    EMBED_CALL(gui_busy_still_table.init, GuiBusyStillCfg, .busy = &args->window->busy);
    EMBED_CALL(gui_pointer.init, GuiPointerCfg, .pointer = &args->window->pointer);
    EMBED_CALL(gui_pointer.init, GuiPointerCfg, .pointer = &args->window->preferences_pointer);
    EMBED_CALL(gui_pointer.init, GuiPointerCfg, .pointer = &args->window->dialog_pointer);
    EMBED_CALL(gui_pointer.init, GuiPointerCfg, .pointer = &args->window->floated_pointer);
    args->window->floated_tool = GUI_SIDE_MENU_NONE;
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
        mmgr_line_put(err_msg, cli_message("window.lattice-no-slot-left"));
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
    // the font plugins that pass the broker are the chain of pen faces, in the order of the plugins. They draw at the
    // base locale and the pen's whole width. A refused font posts its notice, and the window goes on without it
    _Static_assert(CLI_PLUGINS_FONTS <= GUI_PEN_FACES, "the window's chain of pen faces holds every font that loads");
    const FontProgram *fonts[CLI_PLUGINS_FONTS];
    unsigned int font_count = 0u;
    EMBED_CALL(cli_plugins_font.load, CliPluginsFontCfg, .programs_out = fonts, .count_out = &font_count);
    (void)EMBED_CALL(gui_glyphs_pen.put, GuiGlyphsPenCfg, .glyphs = &args->window->glyphs, .programs = fonts,
                     .count = font_count, .tag = "", .pen = 100u);
    args->window->pressed = GUI_HIT_CLIENT;
    // no thumb's drag waits for a frame, and the first frame the view passes on sets where the scroll is
    args->window->scroll_drag_top = ~0ULL;
    args->window->scroll_top_sent = ~0ULL;
    args->window->display_width = args->display_width;
    args->window->display_height = args->display_height;
    // the lights placed over the largest monitor, once: a size of the window moves no light
    EMBED_CALL(gui_lights_table.display, GuiLightsCfg, .width = args->display_width, .height = args->display_height);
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
    GuiWindow *const window = args->window;
    cli_view_session_save(&(CliViewAtCfg){.root = cli_command_line_root()});
    cli_terminal_tabs_end();
    cli_build_snapshots_waited();
    cli_command_job_waited();
    // the job of the pull request's comments ends before the pool closes
    EMBED_CALL(cli_forge_comments.waited, CliForgeCommentsCfg, .at = 0u);
    cli_servers_problems_end();
    cli_servers_panels_end();
    cli_servers_sheets_ended();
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
    g_window = NULL;
    // no paint draws into a ground as the window lets its rasters go
    EMBED_CALL(window_ground_settled, GuiWindowCtx, .ground = &window->background_fill);
    EMBED_CALL(window_ground_settled, GuiWindowCtx, .ground = &window->preferences_ground);
    EMBED_CALL(window_ground_settled, GuiWindowCtx, .ground = &window->dialog_ground);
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
    args->window->theme_image = (GuiRaster){0};
    args->window->theme_image_path[0] = '\0';
    args->window->preferences_raster.pixels = NULL;
    args->window->preferences_raster.width = 0u;
    args->window->preferences_raster.height = 0u;
    EMBED_CALL(gui_background.free, GuiBackgroundCfg, .background_fill = &args->window->preferences_ground,
               .now_ms = cli_clock_milliseconds());
    args->window->preferences_ground_raster.pixels = NULL;
    args->window->preferences_ground_raster.width = 0u;
    args->window->preferences_ground_raster.height = 0u;
    args->window->preferences_ground_next = (GuiRaster){0};
    args->window->dialog_raster.pixels = NULL;
    args->window->dialog_raster.width = 0u;
    args->window->dialog_raster.height = 0u;
    EMBED_CALL(gui_background.free, GuiBackgroundCfg, .background_fill = &args->window->dialog_ground,
               .now_ms = cli_clock_milliseconds());
    args->window->dialog_ground_raster.pixels = NULL;
    args->window->dialog_ground_raster.width = 0u;
    args->window->dialog_ground_raster.height = 0u;
    args->window->dialog_ground_next = (GuiRaster){0};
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
const GuiTool *window_tool(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools, which are fewer than the pane states
    return (args->window_read->side_menu.displayed >= 0) ? &g_gui_tools[args->window_read->side_menu.displayed] : NULL;
}

const GuiPaneTable *window_pane_table(const GuiWindowCtx *args)
{
    const GuiTool *const tool = window_tool(args);
    return (tool != NULL) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = tool->name) : NULL;
}

GuiPane *window_pane(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools
    return &args->window
                ->panes[(args->window->side_menu.displayed >= 0) ? (unsigned int)args->window->side_menu.displayed
                                                                 : 0u];
}

const GuiPane *window_pane_read(const GuiWindowCtx *args)
{
    // the tool displayed is among the tools
    return &args->window_read->panes[(args->window_read->side_menu.displayed >= 0)
                                         ? (unsigned int)args->window_read->side_menu.displayed
                                         : 0u];
}

// The footer tool whose pane is in the panel at the work's foot, NULL where none is. Then its foot table. Last, the
// pane's own state, one state for each tool
const GuiPaneTable *window_foot_table(const GuiWindowCtx *args)
{
    const int at = args->window_read->side_menu.foot;
    // the tool is among the tools
    const GuiPaneTable *const table =
        (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_gui_tools[at].name) : NULL;
    return ((table != NULL) &&
            (EMBED_CALL(gui_side_menu.dock, GuiSideMenuCfg, .at = (unsigned int)at) == GUI_TOOL_DOCK_BOTTOM))
               ? table
               : NULL;
}

// The tool whose pane is in the side at the right of the work, NULL where none is. Then its pane
const GuiPaneTable *window_right_table(const GuiWindowCtx *args)
{
    const int at = args->window_read->side_menu.right;
    // the tool is among the tools
    const GuiPaneTable *const table =
        (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_gui_tools[at].name) : NULL;
    return ((table != NULL) &&
            (EMBED_CALL(gui_side_menu.dock, GuiSideMenuCfg, .at = (unsigned int)at) == GUI_TOOL_DOCK_RIGHT))
               ? table
               : NULL;
}

GuiPane *window_right_pane(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window
                ->panes[(args->window->side_menu.right >= 0) ? (unsigned int)args->window->side_menu.right : 0u];
}

const GuiPane *window_right_pane_read(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window_read
                ->panes[(args->window_read->side_menu.right >= 0) ? (unsigned int)args->window_read->side_menu.right
                                                                  : 0u];
}

GuiPane *window_foot_pane(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window->panes[(args->window->side_menu.foot >= 0) ? (unsigned int)args->window->side_menu.foot : 0u];
}

const GuiPane *window_foot_pane_read(const GuiWindowCtx *args)
{
    // the tool is among the tools
    return &args->window_read
                ->panes[(args->window_read->side_menu.foot >= 0) ? (unsigned int)args->window_read->side_menu.foot
                                                                 : 0u];
}

// The Definitions pane's table where its column shows, NULL where it does not
const GuiPaneTable *window_definitions_table(const GuiWindowCtx *args)
{
    return args->window_read->frame.definitions_displayed ? &gui_definitions_table : NULL;
}

// the table of the tool in the floated window, NULL where no tool floats
const GuiPaneTable *window_floated_table(const GuiWindowCtx *args)
{
    const int at = args->window_read->floated_tool;
    // the floated tool is among the tools
    return (at >= 0) ? EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_gui_tools[at].name) : NULL;
}

// The definitions read again where the word under the displayed view's cursor moved, while their column shows. They
// also read again as a command's job ends, which can write the bridge. Rows that changed draw anew, and the Write
// button draws anew as a job starts and ends
void window_definitions_follow(const GuiWindowCtx *args)
{
    if (!args->window->frame.definitions_displayed)
    {
        return;
    }
    const int runs = EMBED_CALL(cli_command_job.runs, CliCommandJobCfg, .name = NULL);
    const int ended = args->window->definitions_job && !runs;
    args->window->pending = (runs != args->window->definitions_job) || args->window->pending;
    args->window->definitions_job = runs;
    const int displayed = cli_view_displayed();
    // the view displayed is among the views: its key and path copied out of the views table
    char displayed_key[CLI_NAME_MAX_LEN];
    char displayed_path[CLI_PATH_MAX_LEN];
    const int named = (displayed >= 0) &&
                      cli_view_key(&(CliViewAtCfg){.at = (unsigned int)displayed, .key_out = displayed_key}) &&
                      cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path});
    if (EMBED_CALL(cli_definitions.read, CliDefinitionsCfg, .root = cli_command_line_root(),
                   .key = named ? displayed_key : NULL, .path = named ? displayed_path : NULL, .again = ended))
    {
        args->window->definitions_pane.scroll = 0u;
        args->window->definitions_pane.pointed = GUI_PANE_NONE;
        args->window->pending = 1;
    }
}

// The definitions' column shown where it does not show, else taken away. The frame positions the work's inside again,
// and the view takes the editor's new size. The column shown reads the definitions of the displayed view
void window_definitions_toggle(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    EMBED_CALL(gui_frame_displayed.definitions, GuiFrameDisplayedCfg, .frame = &window->frame,
               .displayed = !window->frame.definitions_displayed);
    if (window->stage != NULL)
    {
        window->stages_stale = 1;
        EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
    }
    EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &window->definitions_pane);
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
    window->pending = 1;
}

// Whether the pane of `table_read` is in sight. It is where its tool's window is the side's and the side is open. It is
// also where its tool's pane is in the panel at the foot, or in the side at the right
int window_table_displayed(const GuiWindowCtx *args)
{
    return ((window_pane_table(args) == args->table_read) && !args->window_read->side_menu.collapsed) ||
           (window_foot_table(args) == args->table_read) || (window_right_table(args) == args->table_read);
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
float window_on_screen(const GuiWindowCtx *args)
{
    const int line_height = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE,
                                       .scale = args->window_read->frame.scale);
    return (line_height > 0) ? (float)args->window_read->frame.editor.height / (float)line_height : 0.0f;
}

// the key of the view displayed, copied into the window thread's own buffer, NULL for none
static char s_displayed_key[CLI_NAME_MAX_LEN];

const char *window_displayed_key(const GuiWindowCtx *args)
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
        g_platform_guard->buf_release(cell, g_cli_view_owner);
        return NULL;
    }
    *cell_out = cell;
    return frame;
}

// The editor's frame read anew for the view on display, in place of the one the call read before
void window_editor_frame_read(const GuiWindowCtx *args)
{
    g_platform_guard->buf_release(s_frames.cell[0], g_cli_view_owner);
    s_frames.cell[0] = NULL;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    args->window->editor.frame = (key != NULL) ? window_frame_read(key, &s_frames.cell[0]) : NULL;
}

// the key of the view of the editor's second split, copied into the window thread's own buffer, NULL for none
static char s_beside_key[CLI_NAME_MAX_LEN];

const char *window_beside_key(const GuiWindowCtx *args)
{
    (void)args;
    const int beside = cli_view_beside();
    // the view beside is among the views
    return ((beside >= 0) && cli_view_key(&(CliViewAtCfg){.at = (unsigned int)beside, .key_out = s_beside_key}))
               ? s_beside_key
               : NULL;
}

// The frame of the view of the editor's second split read anew, in place of the one the call read before. There is
// none while the split has no rectangle
void window_beside_frame_read(const GuiWindowCtx *args)
{
    g_platform_guard->buf_release(s_frames.cell[3], g_cli_view_owner);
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
    g_platform_guard->buf_release(s_frames.cell[1u + args->at], g_cli_view_owner);
    s_frames.cell[1u + args->at] = NULL;
    terminal->frame[args->at] = terminal->framed[args->at]
                                    ? window_frame_read(terminal->view[args->at].key, &s_frames.cell[1u + args->at])
                                    : NULL;
}

// A call of the window begins: the outermost call reads the frames of the editor, of the terminal's panes and of the
// second split
void window_frames_taken(void)
{
    if (g_window == NULL)
    {
        return;
    }
    s_frames.depth += 1u;
    if (s_frames.depth == 1u)
    {
        EMBED_CALL(window_editor_frame_read, GuiWindowCtx, .window = g_window);
        EMBED_CALL(window_terminal_frame_read, GuiWindowCtx, .window = g_window, .at = 0u);
        EMBED_CALL(window_terminal_frame_read, GuiWindowCtx, .window = g_window, .at = 1u);
        EMBED_CALL(window_beside_frame_read, GuiWindowCtx, .window = g_window);
    }
}

// A call of the window ends: as the outermost call ends, every frame it read goes back and no frame stays
void window_frames_given(void)
{
    s_frames.depth = (s_frames.depth != 0u) ? s_frames.depth - 1u : 0u;
    if (s_frames.depth != 0u)
    {
        return;
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        g_platform_guard->buf_release(s_frames.cell[at], g_cli_view_owner);
        s_frames.cell[at] = NULL;
    }
    if (g_window != NULL)
    {
        g_window->editor.frame = NULL;
        g_window->terminal.frame[0] = NULL;
        g_window->terminal.frame[1] = NULL;
        g_window->beside.frame = NULL;
    }
}

// The terminal read again of its tabs: the panel and its panes. Then each pane's frame of its tab's text and the table
// of its runs' tokens, taken anew in place of those it gave back
void window_terminal_take(const GuiWindowCtx *args)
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
    // the floated terminal's screens are in its own window's frame
    const GuiFrame *const frame = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window)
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

// The data of each pane in sight read anew on `event`, one of the pane's events, for the tree and the view displayed.
// The floated tool's pane is in sight in its own window. A pane's table reads on the events that change its data and
// no other. With `on` 1 only the tokens changed and the text did not. Then the changes against the last commit stay as
// the last read left them
void window_pane_read_event(const GuiWindowCtx *args)
{
    const GuiPaneTable *const tables[5] = {
        EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = args->window),
        EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window),
        EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = args->window),
        EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = args->window),
        EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = args->window)};
    const int displayed = cli_view_displayed();
    // the view displayed is among the views: its key and path copied out of the views table
    char displayed_key[CLI_NAME_MAX_LEN];
    char displayed_path[CLI_PATH_MAX_LEN];
    const int named = (displayed >= 0) &&
                      cli_view_key(&(CliViewAtCfg){.at = (unsigned int)displayed, .key_out = displayed_key}) &&
                      cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path});
    const char *const key = named ? displayed_key : NULL;
    const char *const path = named ? displayed_path : NULL;
    for (unsigned int at = 0u; at < sizeof(tables) / sizeof(tables[0]); at += 1u)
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

EMBED_INLINE void window_scroll_damage(const GuiWindowCtx *args);

// a line's height and a cell's width of the editor's code, in pixels at the frame's scale, into `line_out` and
// `cell_out`
void window_scroll_units(const GuiWindowCtx *args)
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
void window_token_each(const CliPluginColorCfg *args)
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
void window_tokens_load(const GuiWindowCtx *args)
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
        // the language's tokens, one concern, put in the colors of the scheme once each token is in
        EMBED_CALL(gui_palette_own.tokens_place, GuiPaletteOwnCfg, .own = &window->palette_own);
    }
    else
    {
        window->tokens_id[0] = '\0';
    }
}

// The view of the second split takes the split's rows and columns where they moved, or where another view went
// there. A view in both splits keeps the size of the editor. Then the view builds its frame, and the window reads the
// frame and the names of its colors
void window_beside_take(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const shown = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    char displayed_key[CLI_NAME_MAX_LEN];
    displayed_key[0] = '\0';
    if (shown != NULL)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = displayed_key,
                          .src = shown,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = shown, .cap = CLI_NAME_MAX_LEN - 1u}) + 1u});
    }
    const char *const key =
        (window->frame.split.width > 0) ? EMBED_CALL(window_beside_key, GuiWindowCtx, .window = window) : NULL;
    if (key == NULL)
    {
        window->beside_sized = -1;
        EMBED_CALL(window_beside_frame_read, GuiWindowCtx, .window = window);
        return;
    }
    const int own = !cellul.eq(&(CatenaFinitaCfg){.src = key, .other = displayed_key, .cap = CLI_NAME_MAX_LEN});
    const int line_height =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = window->frame.scale);
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell =
        EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg, .glyphs = &window->glyphs, .size = size);
    const int gutter = EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                  .editor_read = &window->beside, .cell = cell, .scale = window->frame.scale);
    const int rows = (line_height > 0) ? (window->frame.split.height / line_height) : 0;
    const float across = (float)(window->frame.split.width - gutter);
    // each count takes in rows and columns only where there is room for them
    const unsigned int row_count = (rows > 0) ? (unsigned int)rows : 0u;
    const unsigned int column_count = ((cell > 0.0f) && (across > 0.0f)) ? (unsigned int)(across / cell) : 0u;
    const int beside = cli_view_beside();
    if (own && ((beside != window->beside_sized) || (row_count != window->beside_rows) ||
                (column_count != window->beside_columns)))
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const CliViewInput sized = {.type = CLI_VIEW_SIZE, .rows = row_count, .columns = column_count};
        (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = &sized, .err_msg = &err_msg);
        window->beside_sized = beside;
        window->beside_rows = row_count;
        window->beside_columns = column_count;
    }
    window->beside_sized = own ? window->beside_sized : -1;
    if (own)
    {
        (void)cli_view_frame_build(&(CliViewAtCfg){.key = key});
    }
    EMBED_CALL(window_beside_frame_read, GuiWindowCtx, .window = window);
    memor.cpy(&(MemoriaCfg){.dst = window->beside.names_key,
                            .src = key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_NAME_MAX_LEN - 1u}) + 1u});
    window->beside.names_count =
        EMBED_CALL(cli_document_names.count, CliDocumentNamesCfg, .key = key, .serial = &window->beside.names_serial);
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
void window_split_follow(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int displayed = cli_view_displayed();
    const int beside = cli_view_beside();
    if ((displayed == window->split_displayed_seen) && (beside == window->split_beside_seen))
    {
        return;
    }
    const int traded = (beside >= 0) && (displayed != beside) && (displayed == window->split_beside_seen) &&
                       (beside == window->split_displayed_seen);
    window->split_displayed_seen = displayed;
    window->split_beside_seen = beside;
    const int open =
        (window->frame.split_mode != GUI_FRAME_SPLIT_OFF) ? window->frame.split_mode : GUI_FRAME_SPLIT_RIGHT;
    const int mode = (beside >= 0) ? open : GUI_FRAME_SPLIT_OFF;
    const int second = (beside >= 0) && (traded ? !window->frame.split_second : window->frame.split_second);
    if ((mode != window->frame.split_mode) || (second != window->frame.split_second))
    {
        EMBED_CALL(gui_frame_displayed.split, GuiFrameDisplayedCfg, .frame = &window->frame, .displayed = mode,
                   .second = second);
        if (window->stage != NULL)
        {
            window->stages_stale = 1;
            EMBED_CALL(window_autohide_layout, GuiWindowCtx, .window = window);
        }
        EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
    }
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
}

// The keys go to the other half of the split, where the split is open. Two views trade places, and the editor takes
// the other half. One view in both halves stays, and only the editor moves
void window_split_move(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int beside = cli_view_beside();
    if (beside < 0)
    {
        return;
    }
    if (beside != cli_view_displayed())
    {
        cli_view_beside_swap();
        EMBED_CALL(window_split_follow, GuiWindowCtx, .window = window);
        return;
    }
    EMBED_CALL(gui_frame_displayed.split, GuiFrameDisplayedCfg, .frame = &window->frame,
               .displayed = window->frame.split_mode, .second = !window->frame.split_second);
    EMBED_CALL(window_view_resize, GuiWindowCtx, .window = window);
    EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
}

void window_view_take(const GuiWindowCtx *args)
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
void window_damage_add(const GuiWindowCtx *args)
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
void window_scroll_to(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const CliViewFrame *const frame = window->editor.frame;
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
int window_autoscroll_past(const GuiWindowCtx *args)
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
            window->flick_down = 0.0;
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
void window_view_resize(const GuiWindowCtx *args)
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

void window_autohide_layout(const GuiWindowCtx *args)
{
    GuiWindow *window = args->window;
    EMBED_CALL(gui_window_autohide.autohide_layout, GuiWindowAutohideCfg, .window = window,
               .time_ms = cli_clock_milliseconds());
}

// The claim made, as the editor takes the keys, or let go, as they leave it. It is never made while the switch is off.
// The strip's switch makes a claim of the strip alone at all other times
void window_autohide(const GuiWindowCtx *args)
{
    const int whole = args->on && args->window->autohide_wanted;
    const int on = whole || args->window->strip_edge;
    const int left_alone = !whole && args->window->strip_edge;
    if ((on == args->window->claim.autohidden) && (left_alone == args->window->claim.left_alone))
    {
        return;
    }
    EMBED_CALL(gui_autohide_on.set, GuiAutohideOnCfg, .claim = &args->window->claim, .on = on, .left_alone = left_alone,
               .now_ms = cli_clock_milliseconds());
    args->window->autohide_moving = 1;
    window_autohide_layout(args);
}

// whether the pointer at x, y is over the part the claim shows
int window_over_parts(const GuiWindowCtx *args)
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
int window_side_show(const GuiWindowCtx *args)
{
    return EMBED_CALL(gui_sides.is, GuiSidesCfg, .sides_read = &args->window_read->sides,
                      .side_menu_read = &args->window_read->side_menu, .time_ms = cli_clock_milliseconds());
}

// The terminal read again of its tabs, and the work's inside laid out again with its panel at its foot. The panel is
// open for the terminal, or for a footer tool's pane at the terminal panel's height. A panel that opens comes in from
// the foot unless the window is `starting`. The editor's and the screens' sizes go on where they moved
void window_terminal(const GuiWindowCtx *args)
{
    EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = args->window);
    const CliTerminalPanel *const panel = &args->window->terminal.panel;
    const int foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window) != NULL;
    // The floated terminal is in its own window, and the main window has no panel for it. A closed panel ends the float
    const int floated = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = args->window);
    if (floated && !panel->open)
    {
        args->window->floated_tool = GUI_SIDE_MENU_NONE;
    }
    // a panel's height in the page's pixels is far inside what an int represents
    const int height = ((panel->open && !floated) || foot) ? (int)panel->height : 0;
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
void window_side(const GuiWindowCtx *args)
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
void window_sides_positioned(const GuiWindowCtx *args)
{
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = args->window, .event = GUI_PANE_DISPLAYED);
    EMBED_CALL(window_side, GuiWindowCtx, .window = args->window);
}

// The open menus closed, as menu.js closes them on a press or the wheel away from them. They also close as the window
// resizes or its keys go to another window
void window_menus_close(const GuiWindowCtx *args)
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
    EMBED_CALL(window_ground_settled, GuiWindowCtx, .ground = &args->window->background_fill);
    const int positioned =
        EMBED_CALL(gui_background_raster.layout, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                   .background_fill = &args->window->background_fill,
                   .raster = &args->window->framebuffer.raster[GUI_FRAMEBUFFER_BACKGROUND],
                   .raster_next = &args->window->framebuffer.raster[GUI_FRAMEBUFFER_BACKGROUND_NEXT], .width = width,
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
void window_motion_layout(const GuiWindowCtx *args)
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

void gui_window_scheme_wish(const GuiWindowReducedCfg *args)
{
    window_frames_taken();
    GuiWindow *const window = args->window;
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
unsigned int window_caret_color(const GuiWindowCtx *args)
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
    EMBED_CALL(window_plugin_opened, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_plugin_colors_answered, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_plugin_chrome, GuiWindowCtx, .window = args->window);
    EMBED_CALL(window_plugin_panels, GuiWindowCtx, .window = args->window);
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
    args->window->pending = EMBED_CALL(window_ground_tick, GuiWindowCtx, .window_read = args->window,
                                       .ground = &args->window->background_fill) ||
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
        args->window->preferences_pending = EMBED_CALL(window_ground_tick, GuiWindowCtx, .window_read = args->window,
                                                       .ground = &args->window->preferences_ground) ||
                                            tab_beads_moving || args->window->preferences.buttons_moving ||
                                            args->window->preferences_pending;
        args->window->preferences.buttons_moving = tab_beads_moving;
    }
    if (args->window->dialog.displayed)
    {
        args->window->dialog_pending = EMBED_CALL(window_ground_tick, GuiWindowCtx, .window_read = args->window,
                                                  .ground = &args->window->dialog_ground) ||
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
int window_caret_cover(const GuiWindowCtx *args)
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
    "autohide", "scroll", "slide",    "ground",  "preferences", "dialog",   "wordmark", "caret", "sides",
    "busy",     "panels", "terminal", "notices", "menus",       "runs",     "search",   "git",   "preview",
    "comms",    "debug",  "profile",  "tip",     "bead",        "overseer", "glide",    "quick", "grid", "skeleton",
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
        EMBED_CALL(cli_profile_pane.deadline_ms, CliProfilePaneCfg, .now_ms = now_ms),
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
        // the next frame of the play of the skeleton editor on show
        window_skeleton_due_ms(),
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
