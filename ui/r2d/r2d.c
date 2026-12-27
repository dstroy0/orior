// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d.c: the program r2d. Its one word is the path of a .skeleton or a .game from the top of the tree. Its settings
// name the top of the tree and the width of the window of tab. It opens a view of the file, and the skeleton editor or
// the game editor on that view. The state of the program is one static record of this file, and each part below steps
// it.
//
// It reads the catalog of the commands first. It takes the block and the glyphs at the size of the largest monitor, and
// begins the chrome. It opens the window at the width of tab on that monitor, opens its door on the tree, and runs
// the window until it closes. As the window closes, it closes the door and gives each part back. The shape copies the
// game compositor (ui/reddo2d/main.c)
#include "r2d.h"
#include "../../includes/base/job_ring/job_ring.h"
#include "../../includes/base/job_ring/job_workers.h"
#include "../../includes/base/pool/pool.h"
#include "../../includes/base/system_calls/query_calls.h"
#include "../../includes/base/system_calls/system_calls.h"
#include "../../includes/base/ticket_order/ticket_order.h"
#include "../../includes/graphics/raster/raster.h"
#include "../../includes/program/command_line/command_line_base.h"
#include "../../includes/program/command_line/commands.h"
#include "../../includes/program/machine/reach.h"
#include "../../includes/program/machine/report.h"
#include "../../includes/reddo/icon/reddo_icon.h"
#include "../../includes/text/messages/messages.h"
#include "../../includes/text/text.h"
#include "../../includes/window/bar_mark.h"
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
#include "../../includes/window/path_icon.h"
#include "../../includes/window/pointer.h"
#include "../../includes/window/preferences_view.h"
#include "../../includes/window/statusbar.h"
#include "../../includes/window/system.h"
#include "../../includes/window/tip.h"
#include "../../includes/window/window_ground.h"
#include "../../includes/window/work.h"
#include "console.h"
#include "game/game_camera.h"
#include "game/game_editor.h"
#include "game/game_scene.h"
#include "r2d_bar.h"
#include "r2d_icons.h"
#include "r2d_pace.h"
#include "r2d_parts.h"
#include "r2d_project.h"
#include "r2d_settings.h"
#include "r2d_started.h"
#include "r2d_text.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "skeleton/skeleton_editor_keys.h"
#include "skeleton/skeleton_editor_pane.h"
#include "skeleton/skeleton_editor_tree.h"
#include "skeleton/skeleton_ground.h"
#include "skeleton/skeleton_size.h"
#include "skeleton/skeleton_text.h"
#include "view/gameview.h"
#include "view/gameview_play.h"
#include "view/projectview.h"
#include "view/skeletonview.h"
#include "view/viewpanels.h"

// the line of the eye in the bar, as a share of its side
#define R2D_MARK_LINE (6.75f / 255.2f)

// the color that r2d adds to the palette: that of the eye in the bar, on the rung of 88 of the ladder
static const TokenColor s_mark_color = {"wordmark.eye", FORMATS_RGB(0xdcu, 0xddu, 0xecu)};

// The folder at `path` opened in the file manager of the system. 1, or 0 with the reason on `said`
static int r2d_export_opened(const char *path, VerbaLinea *said);

// The frame of the window: the baker asked for the sheet where the text changed, the editor stepped, and the chrome
// ticked. Where the window owes a frame, the chrome and the view drawn and the raster shown. Then the pacer told the
// next deadline
static void r2d_framed(const R2dCfg *args);
// The chrome begun with the tools of r2d, its eye home in the bar and the claim's switch on. The frame holds one view,
// with no tools in the bar. The paint of the lattice wakes the window. 1, or 0 where the lattice has no place
static int r2d_chrome_begun(const R2dCfg *args);
// the chrome let go and the rasters given back
static void r2d_chrome_ended(const R2dCfg *args);
// The press `input` where the chrome takes it: the top band, a control, the caption, a border and the strip's tools.
// A tool of the strip runs its command of the menus. 1 where the chrome took the press
static int r2d_chrome_pressed(const R2dCfg *args);
// The release `input`: the beads spring back, and a control pressed and let go over itself acts
static void r2d_chrome_released(const R2dCfg *args);
// A move of the pointer to the place of `input`, or the pointer gone from the window where `input` is EMBED_NULL. The
// tip follows the tool, the control or the eye that the pointer is on, as the tip of tab does (ui/gui/src/window.c).
// The window then owes a frame where the chrome moved or a tip went
static void r2d_chrome_moved(const R2dCfg *args);
// the tip gone, as a press or a key takes it. The window owes a frame where a tip showed
static void r2d_chrome_tip_cleared(const R2dCfg *args);
// The chrome's tick. The window owes a frame where the chrome moved, the lattice painted or the rest of a tip ended
static void r2d_chrome_ticked(const R2dCfg *args);
// the base of the frame under the view, then the corners of the panes
static void r2d_chrome_ground(const R2dCfg *args);
// The parts over the view: the outline, and the strip with the tools of the editor's state lit. Then the bar, the
// controls, the status bar, and the eye. Last the tip, over every part
static void r2d_chrome_parts(const R2dCfg *args);
// where the place of `input` is on the window, one of HIT_*
static unsigned int r2d_chrome_hit(const R2dCfg *args);
// The pointer of r2d put at the place of `input`, or off the window where `input` is EMBED_NULL. Its shape is that of
// the chrome on a side or a control, the hand on a tool of the strip, and else the arrow. 1 where the pointer changed
static int r2d_chrome_pointed(const R2dCfg *args);
// A press of the right button at the place of `input`: to the view, which can take it and hold it. Where the view
// passes it, the menu of the view opens there
static void r2d_right_pressed(const R2dCfg *args);
// The release of a button at the place of `input`. The release of the button that holds the view ends the hold, and
// the release of another button does nothing. After a hold of the right button, a menu of the view opens there
static void r2d_released(const R2dCfg *args);

// The state of the Scene of the game put back from orior's folder, once the editor shows the game. Each frame calls it
static void r2d_scene_begun(const R2dCfg *args);
// the backup of the text of the view, where its time came
static void r2d_backup_framed(R2d *r2d);
// the state of the Scene saved in orior's folder, before the editor closes the game
static void r2d_scene_ended(const R2dCfg *args);

// the one r2d of the program
static R2d s_r2d;

R2d *r2d_state(void)
{
    return &s_r2d;
}

// the events of the window of r2d
static const SystemEvents s_r2d_events;

// The word and the settings of r2d read into `r2d`. They are the path of the file, the top of the tree, and the width
// of the window of tab. The whole path of the file goes into the state too. 1, or 0 where the path or the top does not
// read
static int r2d_words_read(R2d *r2d, int word_count, char **words)
{
    r2d->relative = (word_count == 2) ? words[1] : EMBED_NULL;
    // the whole path of the top, as each program writes it. The door finds a window by that path
    char named[PATH_MAX_LEN];
    if ((r2d->relative == EMBED_NULL) || !r2d_setting_read(R2D_SETTING_ROOT, named, EMBED_SIZEOF(named)) ||
        !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = named, .full = r2d->root,
                    .capacity = EMBED_SIZEOF(r2d->root)))
    {
        return 0;
    }
    // the width of tab is a number of pixels below the largest monitor, and a width that does not read gives none
    char width[32];
    const unsigned long long width_size =
        r2d_setting_read(R2D_SETTING_WIDTH, width, EMBED_SIZEOF(width))
            ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = width, .cap = EMBED_SIZEOF(width))
            : 0ULL;
    unsigned long long width_end = 0ULL;
    const unsigned long long pixels = (width_size != 0ULL)
                                          ? EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = width, .at = 0ULL,
                                                       .size = width_size, .end = &width_end)
                                          : 0ULL;
    // a width that fits 32 bits narrows whole into an unsigned int
    r2d->tab_width = ((width_end == width_size) && (pixels <= 0xffffffffULL)) ? (unsigned int)pixels : 0u;
    // a path that ends in `.game` after a name of its own is a game, as r2d_bake.c names one
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = r2d->relative, .cap = PATH_MAX_LEN);
    r2d->game = (length > 5u) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = r2d->relative + length - 5u,
                                            .other = ".game", .cap = PATH_MAX_LEN);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = r2d->root, .relative = r2d->relative, .joined = r2d->path);
    return 1;
}

// the window woken where a command comes to the door. The thread of the door calls it
static void r2d_door_woken(void)
{
    EMBED_CALL(system_table.wake, SystemCfg, .system = s_r2d.system);
}

// The door of r2d opened for the tree, as tab opens its own (ui/cli/src/command_line/command_line_window.c). 1, or 0
// with the reason said
static int r2d_door_opened(R2d *r2d)
{
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    r2d->door = reach_open(&(ReachCfg){.root = r2d->root, .woken = r2d_door_woken, .err_msg = &why});
    if (!r2d->door)
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    return 1;
}

// the file of the door taken away and the door closed, where it opened
static void r2d_door_closed(R2d *r2d)
{
    if (r2d->door)
    {
        reach_forget();
        reach_close();
        r2d->door = 0;
    }
}

// The catalog of the commands read, as tab reads it, for the commands of the strip and the keys. 1, or 0 with the
// reason said
static int r2d_commands_read(R2d *r2d)
{
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    if (!EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    return 1;
}

// The view of the file opened, its key read, and the skeleton editor opened on it. 1, or 0 with the reason said
static int r2d_view_opened(R2d *r2d)
{
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    r2d->viewed = EMBED_CALL(r2d_text.opened, R2dTextCfg, .root = r2d->root, .path = r2d->relative,
                             .key_out = r2d->view_key, .err_msg = &why);
    if (!r2d->viewed)
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d,
                          .text = (reason[0] != '\0') ? reason : command_line_message("r2d.view-not-open")) == 0;
    }
    const int opened = r2d->game ? EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = r2d->view_key)
                                 : EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = r2d->view_key);
    if (!opened)
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = command_line_message("r2d.editor-not-open")) == 0;
    }
    EMBED_CALL(r2d_projectview_begun, WorkCfg, .root = r2d->root, .text = r2d->relative);
    r2d_recent_put(r2d->path);
    return 1;
}

// The parts of the window taken at the size of the largest monitor: the block, the glyphs, the icons and the colors.
// Then the chrome begun, and the settings of orior's folder read. The rasters come at the first size. 1, or 0 with the
// reason said
static int r2d_parts_taken(R2d *r2d)
{
    EMBED_CALL(system_width.display_max, SystemWidthCfg, .width = &r2d->monitor_width, .height = &r2d->monitor_height);
    if (!EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(), .width = r2d->monitor_width,
                    .height = r2d->monitor_height))
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = command_line_message("r2d.block-not-there")) == 0;
    }
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    EMBED_CALL(window_icons.init, IconsCfg, .shapes = r2d_icons, .shapes_count = R2D_ICONS_COUNT);
    EMBED_CALL(palette_program.colors, PaletteProgramCfg, .colors = &s_mark_color, .count = 1u);
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &r2d->palette_own, .scheme = SCHEME_DARK);
    r2d->palette = &r2d->palette_own.colors;
    if (!EMBED_CALL(r2d_chrome_begun, R2dCfg, .r2d = r2d))
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = command_line_message("r2d.lattice-no-place")) == 0;
    }
    EMBED_CALL(r2d_preferences_read, R2dCfg, .r2d = r2d);
    return 1;
}

// The window opened at the width of the window of tab and three quarters of the height of the largest monitor, at
// its middle. A width wider than the monitor is the width of the monitor. Where tab gave no width, the window takes
// three quarters of the width of the monitor. Its title is the name of the file, and the skeleton view opens in its
// frame. 1, or 0 with the reason said
static int r2d_window_opened(R2d *r2d)
{
    const unsigned int tab = (r2d->tab_width < r2d->monitor_width) ? r2d->tab_width : r2d->monitor_width;
    const unsigned int width = (tab != 0u) ? tab : ((r2d->monitor_width * 3u) / 4u);
    const unsigned int height = (r2d->monitor_height * 3u) / 4u;
    // a window inside a monitor has sides far below the range of an int
    const WindowPosition place = {(int)((r2d->monitor_width - width) / 2u), (int)((r2d->monitor_height - height) / 2u),
                                  width, height, 0};
    const unsigned long long size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = r2d->path, .cap = PATH_MAX_LEN);
    const unsigned long long name = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = r2d->path,
                                               .at = size, .size = size, .set = "/\\");
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    r2d->title = r2d->path + name;
    r2d->system = EMBED_CALL(system_position_title.open, SystemPositionTitleCfg, .place = &place, .title = r2d->title,
                             .events = &s_r2d_events, .context = r2d, .err_msg = &why);
    if (r2d->system == EMBED_NULL)
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    // the system copies both icons, and the window opens without them where the pool has no cell
    Raster title;
    Raster taskbar;
    if (EMBED_CALL(path_icon.window, PathIconCfg, .icon = &s_reddo_icon, .title = &title, .taskbar = &taskbar,
                   .owner = g_r2d_owner))
    {
        EMBED_CALL(system_title_icon.icon, SystemTitleIconCfg, .system = r2d->system, .title_icon = &title,
                   .taskbar_icon = &taskbar);
        g_platform_guard->buf_release(title.pixels, g_r2d_owner);
    }
    // the system's wish for less motion, as the window opens
    r2d->chrome.motion_system =
        EMBED_CALL(window_system_position.motion_reduce, SystemPositionCfg, .system_read = r2d->system);
    EMBED_CALL(window_chrome.motion, WindowChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
               .palette = r2d->palette, .menubar = &r2d->menubar, .time_ms = clock_milliseconds());
    EMBED_CALL(window_work.init, WorkCfg, .work = &r2d->work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &r2d->work,
               .table = r2d->game ? r2d_gameview_work_table() : r2d_skeletonview_work_table(), .frame = &r2d->frame);
    return 1;
}

// The window run until it closes, with the pacer and the baker beside it. Both stop after the window. A skeleton needs
// the baker, and a game has no sheet. A watch of the folder of the skeleton runs too, for its art. 1, or 0 with the
// reason said where the system starts no baker
static int r2d_run(R2d *r2d)
{
    if (!r2d->game && !r2d_baker_begun())
    {
        char reason[ERR_MSG_MAX_LEN];
        VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
        command_line_message_put(&(MessageCfg){.id = "r2d.no-baker", .out = &why});
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    char folder[PATH_MAX_LEN];
    const int watched =
        !r2d->game &&
        EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = r2d->path, .out = folder) &&
        EMBED_CALL(folder_watch_internal.start, FolderWatchCtx, .folder = folder, .changed = r2d_art_changed);
    if (!r2d->game)
    {
        EMBED_CALL(r2d_skeleton_exporter.begun, R2dSkeletonExporterCfg, .path = r2d->path, .woken = r2d_export_woken,
                   .opened = r2d_export_opened, .imported = r2d_import_chosen);
    }
    // with no worker, the window draws its frames at the inputs alone
    (void)r2d_pacer_begun();
    // The first frame, as tab draws it before its run (ui/gui/src/main.c). The size of the window came before the view
    // opened, and that frame did not draw. No wake comes before an input
    EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
    EMBED_CALL(system_table.run, SystemCfg, .system = r2d->system);
    if (watched)
    {
        folder_watch_stop();
    }
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->ended, .value = 1u);
    r2d_pacer_ended();
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->baked, .value = R2D_BAKER_ENDED);
    r2d_baker_ended();
    // an export that runs writes its files whole
    EMBED_CALL(r2d_skeleton_exporter.ended, R2dSkeletonExporterCfg, .at = 0u);
    return 1;
}

// Each part given back that the start took, in the opposite order
static void r2d_given(R2d *r2d)
{
    // no paint of the lattice wakes the window from here on
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->ended, .value = 1u);
    EMBED_CALL(r2d_chrome_ended, R2dCfg, .r2d = r2d);
    EMBED_CALL(r2d_unsaved_ended, R2dCfg, .r2d = r2d);
    if (r2d->system != EMBED_NULL)
    {
        if (r2d->work.open != EMBED_NULL)
        {
            EMBED_CALL(window_work.close, WorkCfg, .work = &r2d->work, .frame = &r2d->frame);
        }
        // the surface of the pointer closes before the window that it is over
        EMBED_CALL(window_system_pointer.close, SystemPointerCfg, .shown = 0);
        EMBED_CALL(system_table.free, SystemCfg, .system = r2d->system);
    }
    r2d_projectview_ended();
    if (r2d->viewed)
    {
        if (r2d->game)
        {
            EMBED_CALL(r2d_scene_ended, R2dCfg, .r2d = r2d);
            EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = r2d->view_key);
        }
        else
        {
            EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = r2d->view_key);
        }
        EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = r2d->view_key);
    }
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
}

int r2d_ran(const R2dWordsCfg *args)
{
    R2d *const r2d = &s_r2d;
    if (!r2d_words_read(r2d, args->count, args->words))
    {
        r2d_message_said("r2d.usage");
        return 2;
    }
    int exit = 1;
    if (r2d_commands_read(r2d) && r2d_view_opened(r2d) && r2d_parts_taken(r2d) && r2d_window_opened(r2d) &&
        r2d_door_opened(r2d))
    {
        exit = r2d_run(r2d) ? 0 : 1;
    }
    r2d_door_closed(r2d);
    r2d_given(r2d);
    return exit;
}

// The frames of r2d, on the thread of the window. The menus take an input first, and then
// the chrome. An input that the chrome does not take goes to the skeleton view as the floated view of
// tab routes it (ui/gui/src/window.c). A key that the view passes runs its command of the catalog of r2d.
//
// Each frame runs the commands of the door, and asks the baker for the sheet where the text or the art changed. The
// baker bakes on its worker, and the editor shows the last sheet until the new one is there. Then the frame
// steps the editor and ticks the chrome. Where the window owes a frame, it draws the base, the view, and the chrome's
// parts over them, in the order of tab (ui/gui/src/window.c). Then the window of Preferences follows. Last it
// tells the pacer the next wake

// the time and the distance of a double press, those of the main window of tab
#define R2D_DOUBLE_CLICK_MS 500ULL
#define R2D_CLICK_ADJACENT 4

// the window woken at the end of a task of the Export pane, on its worker. No wake comes where r2d ends first
void r2d_export_woken(void)
{
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_r2d.ended) == 0u)
    {
        EMBED_CALL(system_table.wake, SystemCfg, .system = s_r2d.system);
    }
}

static int r2d_export_opened(const char *path, VerbaLinea *said)
{
    // the file manager reads the separator of the system alone
    char own[PATH_MAX_LEN];
    const char separator = system_facts()->path_separator;
    const embed_word length =
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = own, .src = path, .cap = EMBED_SIZEOF(own));
    for (embed_word at = 0u; at < length; at += 1u)
    {
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = own + at, .cap = length - at, .other = "/");
        own[at] = (at < length) ? separator : '\0';
    }
    return EMBED_CALL(path_err_msg_name_internal.home_reveal, PathErrMsgNameCtx, .path = own, .err_msg = said);
}

// The end of a task of the Export pane taken, and its refusal said. The end of a draw of its preview goes first
static void r2d_export_ticked(R2d *r2d)
{
    if (EMBED_CALL(r2d_skeleton_export_preview.ticked, R2dSkeletonExportPreviewCfg, .at = 0u))
    {
        r2d->owed = 1;
    }
    if (!EMBED_CALL(r2d_skeleton_exporter.ticked, R2dSkeletonExporterCfg, .at = 0u))
    {
        return;
    }
    r2d->owed = 1;
    (void)EMBED_CALL(r2d_skeleton_files.browsed, R2dSkeletonEditorCfg, .key = r2d->view_key);
    R2dSkeletonExporterShown shown;
    EMBED_CALL(r2d_skeleton_exporter.shown, R2dSkeletonExporterCfg, .shown_out = &shown);
    if (shown.refusal[0] != '\0')
    {
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = shown.refusal);
    }
}

// The frame drawn: the base, the view where the large name is not there, and the chrome's parts and the eye over them.
// Then the raster shown with the borders of the window
static void r2d_drawn(R2d *r2d)
{
    r2d->owed = 0;
    if (!r2d->game)
    {
        EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .key = EMBED_NULL, .shown_out = &r2d->shown);
    }
    r2d_rate_drawn(&r2d->rate,
                   r2d->game ? EMBED_CALL(r2d_game_editor.moving, R2dGameEditorCfg, .key = EMBED_NULL)
                             : r2d->shown.playing,
                   platform_clock_ns());
    EMBED_CALL(r2d_chrome_ground, R2dCfg, .r2d = r2d);
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame, .raster = r2d->raster,
               .palette = r2d->palette);
    EMBED_CALL(r2d_chrome_parts, R2dCfg, .r2d = r2d);
    EMBED_CALL(system_raster.present, SystemRasterCfg, .system = r2d->system, .raster = r2d->raster,
               .border_active = r2d->palette->signal, .border_inactive = r2d->palette->line);
}

// A command of the door run on the window thread, as the strip and the keys run it. The window then owes a frame
static int r2d_door_run(const char *command, const char *const *words, unsigned int count)
{
    const int ran = EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &s_r2d, .text = command, .words = words, .count = count);
    s_r2d.owed = 1;
    return ran;
}

static void r2d_framed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if (r2d->work.open == EMBED_NULL)
    {
        return;
    }
    (void)reach_take(&(ReachCfg){.run = r2d_door_run});
    r2d_import_ticked(args);
    r2d->owed = r2d_text_refreshed() || r2d->owed;
    r2d_backup_framed(r2d);
    if (r2d->game)
    {
        // the game editor reads the game again where its texts changed, and bakes no sheet
        r2d->owed =
            EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = r2d->view_key, .path = r2d->path) || r2d->owed;
        r2d_scene_begun(args);
    }
    else
    {
        r2d_sheet_baked(r2d);
        r2d_export_ticked(r2d);
        EMBED_CALL(r2d_skeleton_editor.shown, R2dSkeletonEditorCfg, .key = r2d->view_key, .root = EMBED_NULL,
                   .path = r2d->path);
        r2d->owed = EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = r2d->view_key,
                               .now_ms = clock_milliseconds()) ||
                    r2d->owed;
        r2d->owed = r2d_skeletonview_slides_stepped(clock_milliseconds()) || r2d->owed;
        // a drag in the tree goes on while its pointer stands still
        int x = 0;
        int y = 0;
        if ((r2d->held == R2D_HELD_LEFT) && r2d_skeletonview_drag_due(&x, &y))
        {
            (void)EMBED_CALL(window_work.moved, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .x = x, .y = y);
            r2d->owed = 1;
        }
    }
    EMBED_CALL(r2d_chrome_ticked, R2dCfg, .r2d = r2d);
    const int drawable =
        r2d->owed && (r2d->frame.width != 0u) && (r2d->raster != EMBED_NULL) && (r2d->raster->pixels != EMBED_NULL);
    const int due =
        r2d_rate_due(&r2d->rate, EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_RATE),
                     platform_clock_ns());
    // a frame before its time at Editor frame rate stays owed, and the pacer wakes the window at each refresh for it
    r2d->rate_waits = drawable && !due;
    if (drawable && due)
    {
        r2d_drawn(r2d);
    }
    r2d_preferences_framed(args);
    EMBED_CALL(r2d_pace_told, R2dCfg, .r2d = r2d);
    if (r2d_unsaved_framed(args))
    {
        EMBED_CALL(system_table.close, SystemCfg, .system = r2d->system);
    }
}

// The window closed where the view closed. The answer is 1 where it closes
static int r2d_closed(R2d *r2d)
{
    if (EMBED_CALL(window_work.is_open, WorkCfg, .work_read = &r2d->work))
    {
        return 0;
    }
    EMBED_CALL(system_table.close, SystemCfg, .system = r2d->system);
    return 1;
}

// The presses in a row counted at the press `input`. A press of the button of the last one counts up within the time of
// a double press and near its place. Each other press counts 1. The count copies the one of tab
// (ui/gui/src/window_internal.h)
static void r2d_clicks_counted(R2d *r2d, const Input *input)
{
    const unsigned long long now_ms = clock_milliseconds();
    const int adjacent =
        ((input->x - r2d->clicked_x) <= R2D_CLICK_ADJACENT) && ((r2d->clicked_x - input->x) <= R2D_CLICK_ADJACENT) &&
        ((input->y - r2d->clicked_y) <= R2D_CLICK_ADJACENT) && ((r2d->clicked_y - input->y) <= R2D_CLICK_ADJACENT);
    const int again = adjacent && (input->button == r2d->clicked_button);
    r2d->clicks = ((now_ms <= r2d->double_click_deadline_ms) && again) ? (r2d->clicks + 1u) : 1u;
    r2d->clicked_button = input->button;
    r2d->double_click_deadline_ms = now_ms + R2D_DOUBLE_CLICK_MS;
    r2d->clicked_x = input->x;
    r2d->clicked_y = input->y;
}

static void r2d_right_pressed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame,
                                          .x = input->x, .y = input->y);
    const unsigned int answer =
        EMBED_CALL(window_work.right_press, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .index = index,
                   .x = input->x, .y = input->y, .mods = input->mods, .clicks = 1u);
    r2d->held = (answer != WORK_PASSED) ? R2D_HELD_RIGHT : R2D_HELD_NONE;
    if (answer == WORK_PASSED)
    {
        r2d_menus_popped(args);
    }
}

// A press of the right or the middle button, where the view takes it, holds the view until the release of it. A press
// of the left button on the view holds it until the release. Each move while it holds goes to the view
static void r2d_pressed(R2d *r2d, const Input *input)
{
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame,
                                          .x = input->x, .y = input->y);
    // a right press in a drag of the left button goes to the view, and the left button keeps its hold
    if ((r2d->held == R2D_HELD_LEFT) && (input->button == BUTTON_RIGHT) && !r2d->game && r2d_skeletonview_drag_held())
    {
        (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .index = index,
                         .x = input->x, .y = input->y, .mods = input->mods, .clicks = 1u);
        return;
    }
    if (r2d->held != R2D_HELD_NONE)
    {
        return;
    }
    if (input->button == BUTTON_RIGHT)
    {
        EMBED_CALL(r2d_right_pressed, R2dCfg, .r2d = r2d, .input = input);
        return;
    }
    if (input->button == BUTTON_MIDDLE)
    {
        r2d_clicks_counted(r2d, input);
        const unsigned int answer =
            EMBED_CALL(window_work.middle_press, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .index = index,
                       .x = input->x, .y = input->y, .mods = input->mods, .clicks = r2d->clicks);
        r2d->held = (answer != WORK_PASSED) ? R2D_HELD_MIDDLE : R2D_HELD_NONE;
        return;
    }
    if ((input->button != BUTTON_LEFT) || (index == WORK_OUTSIDE))
    {
        return;
    }
    r2d_clicks_counted(r2d, input);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .index = index,
                     .x = input->x, .y = input->y, .mods = input->mods, .clicks = r2d->clicks);
    r2d->held = R2D_HELD_LEFT;
}

static void r2d_released(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    const unsigned int other = (input->button == BUTTON_RIGHT) ? R2D_HELD_RIGHT : R2D_HELD_MIDDLE;
    const unsigned int held = (input->button == BUTTON_LEFT) ? R2D_HELD_LEFT : other;
    if (r2d->held != held)
    {
        return;
    }
    EMBED_CALL(window_work.released, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .x = input->x, .y = input->y);
    r2d_preferences_panels_saved();
    r2d_preferences_play_saved();
    r2d->held = R2D_HELD_NONE;
    if (input->button == BUTTON_RIGHT)
    {
        r2d_menus_popped(args);
    }
}

// A key that the view passes runs the command of its item in the catalog of r2d, as the keys of tab do
// (window.c)
static void r2d_key_passed(R2d *r2d, const char *name)
{
    CommandLineItem item;
    if (menus_keyed(&(MenusCfg){.name = name, .item = &item}))
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = item.command, .asking = 1);
    }
}

void r2d_pointer_sent(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // the pointer is over one window at a time: that of the unsaved changes or Preferences while its own shows, and
    // else the main window
    System *asking = EMBED_NULL;
    Pointer *const asked = r2d_unsaved_pointed(&asking);
    const int preferring = (r2d->preferences_system != EMBED_NULL) && r2d->preferences_view.pointer.shown;
    Pointer *const under = preferring ? &r2d->preferences_view.pointer : &r2d->pointer;
    Pointer *const pointer = (asked != EMBED_NULL) ? asked : under;
    System *const below = preferring ? r2d->preferences_system : r2d->system;
    System *const system = (asked != EMBED_NULL) ? asking : below;
    const int behind = preferring ? r2d->preferences_view.preferences.scale : r2d->frame.scale;
    const int scale = (asked != EMBED_NULL) ? r2d->system_scale : behind;
    const Rect part = EMBED_CALL(window_pointer_read.rect, PointerReadCfg, .pointer_read = pointer, .scale = scale);
    const int shown = pointer->shown && (part.width > 0) && (part.height > 0);
    if (!shown)
    {
        if (r2d->pointer_shown_sent)
        {
            EMBED_CALL(window_system_pointer.put, SystemPointerCfg, .at = 0u, .system_read = system, .shown = 0);
            r2d->pointer_shown_sent = 0;
        }
        return;
    }
    // The picture bakes the sheet where the scale or a pointer color changed. Then the count of bakes tells a new
    // picture from the one on the surface
    const Color *const picture = EMBED_CALL(pointer_raster.picture, PointerRasterCfg, .pointer = pointer,
                                            .palette = r2d->palette, .scale = scale);
    const int pictured = (r2d->pointer_sent == pointer) && (r2d->pointer_shape_sent == pointer->shape) &&
                         (r2d->pointer_bakes_sent == pointer->sheet.bakes) && (r2d->pointer_scale_sent == scale);
    // a picture's sides are a few dozen pixels, not negative
    EMBED_CALL(window_system_pointer.put, SystemPointerCfg, .at = 0u, .system_read = system,
               .picture = pictured ? EMBED_NULL : picture, .width = (unsigned int)part.width,
               .height = (unsigned int)part.height, .x = part.x, .y = part.y, .shown = 1);
    r2d->pointer_sent = pointer;
    r2d->pointer_shape_sent = pointer->shape;
    r2d->pointer_bakes_sent = pointer->sheet.bakes;
    r2d->pointer_scale_sent = scale;
    r2d->pointer_shown_sent = 1;
}

// An input of the window: to the chrome, then to the skeleton view where the chrome does not take it. Then the frame
// drawn again. A move goes to the chrome and to the view that holds the pointer. A press or a key takes the tip away
static void r2d_input(const EachInputCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    const Input *const input = args->input;
    // The system can give the focus while it makes the window, before r2d has the window and its view. A leave of the
    // system does not take away a pointer that the door drives
    if ((r2d->system == EMBED_NULL) || ((input->type == INPUT_LEFT) && window_hands.state()->own))
    {
        return;
    }
    if (r2d_unsaved_displayed() && ((input->type == INPUT_DOWN) || (input->type == INPUT_WHEEL) ||
                                    (input->type == INPUT_KEY) || (input->type == INPUT_TEXT)))
    {
        if (input->type == INPUT_KEY)
        {
            EMBED_CALL(r2d_unsaved_keyed, R2dCfg, .r2d = r2d, .text = input->name);
        }
        EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
        return;
    }
    r2d->owed = 1;
    // the pointer follows each move, press, release and wheel, and goes off the window as the pointer leaves
    if ((input->type == INPUT_MOVED) || (input->type == INPUT_DOWN) || (input->type == INPUT_UP) ||
        (input->type == INPUT_WHEEL) || (input->type == INPUT_LEFT))
    {
        (void)EMBED_CALL(r2d_chrome_pointed, R2dCfg, .r2d = r2d,
                         .input = (input->type == INPUT_LEFT) ? EMBED_NULL : input);
        EMBED_CALL(r2d_pointer_sent, R2dCfg, .r2d = r2d);
    }
    // F1 shows the tip with no rest, as in Spine. A press or another key takes the tip away, as in tab
    // (ui/gui/src/window.c)
    const int asks = (input->type == INPUT_KEY) && (EMBED_CALL(window_tip_read.state, TipCfg)->label != EMBED_NULL) &&
                     EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = input->name, .other = "F1", .cap = 8ULL);
    if (asks)
    {
        (void)EMBED_CALL(tip_time.tick, TipCfg, .at_once = 1, .time_ms = clock_milliseconds());
    }
    else if ((input->type == INPUT_DOWN) || (input->type == INPUT_KEY))
    {
        EMBED_CALL(r2d_chrome_tip_cleared, R2dCfg, .r2d = r2d);
    }
    if (input->type == INPUT_DOWN)
    {
        const int taken =
            (r2d->held == R2D_HELD_NONE) && (EMBED_CALL(r2d_menus_pressed, R2dCfg, .r2d = r2d, .input = input) ||
                                             EMBED_CALL(r2d_chrome_pressed, R2dCfg, .r2d = r2d, .input = input));
        if (!taken)
        {
            r2d_pressed(r2d, input);
        }
    }
    else if (input->type == INPUT_UP)
    {
        EMBED_CALL(r2d_chrome_released, R2dCfg, .r2d = r2d, .input = input);
        EMBED_CALL(r2d_released, R2dCfg, .r2d = r2d, .input = input);
    }
    else if (input->type == INPUT_MOVED)
    {
        EMBED_CALL(r2d_chrome_moved, R2dCfg, .r2d = r2d, .input = input);
        if (r2d->held != R2D_HELD_NONE)
        {
            (void)EMBED_CALL(window_work.moved, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .x = input->x,
                             .y = input->y, .mods = input->mods);
        }
        else
        {
            EMBED_CALL(r2d_menus_moved, R2dCfg, .r2d = r2d, .input = input);
            EMBED_CALL(window_work.pointed, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .x = input->x,
                       .y = input->y, .mods = input->mods);
        }
    }
    else if (input->type == INPUT_LEFT)
    {
        EMBED_CALL(r2d_chrome_moved, R2dCfg, .r2d = r2d, .input = EMBED_NULL);
        // a place off the window is on no part of the view
        EMBED_CALL(window_work.pointed, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .x = -1, .y = -1);
    }
    else if (input->type == INPUT_WHEEL)
    {
        if (!EMBED_CALL(r2d_menus_wheeled, R2dCfg, .r2d = r2d, .input = input))
        {
            (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .x = input->x,
                             .y = input->y, .rows = input->rows, .mods = input->mods);
        }
    }
    else if (input->type == INPUT_KEY)
    {
        r2d->text_taken = 0;
        const int answer =
            EMBED_CALL(r2d_menus_keyed, R2dCfg, .r2d = r2d, .text = input->name) ||
            EMBED_CALL(r2d_hotkey_keyed, R2dCfg, .r2d = r2d, .text = input->name) ||
            EMBED_CALL(window_work.key, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .name = input->name);
        if (answer == 0)
        {
            r2d_key_passed(r2d, input->name);
        }
    }
    else if (input->type == INPUT_TEXT)
    {
        // the text of a key that an open menu takes is not a text of the view
        const int taken = r2d->text_taken;
        r2d->text_taken = 0;
        if ((menus_levels() == 0u) && !taken)
        {
            (void)EMBED_CALL(window_work.text, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .text = input->text,
                             .length = input->size);
        }
    }
    else if (input->type == INPUT_FOCUS)
    {
        // the focus is on the main window, and not on Preferences
        r2d->preferences_view.preferences.focused = 0;
        // another program can change the files, and so the Project lists its folders again, as the Unity editor does
        EMBED_CALL(r2d_project.stale, R2dProjectCfg, .open = 0);
        r2d->preferences_view.pending = 1;
    }
    else if (!r2d->game || (menus_levels() != 0u) || !EMBED_CALL(gameview_play.given, GameviewPlayCfg, .input = input))
    {
        // the next press in the viewport reads the keys that are down, and Alt alone can change the frame before it
        if (!r2d_skeletonview_camera_given(input))
        {
            return;
        }
    }
    if (!r2d_closed(r2d))
    {
        EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
    }
}

// A wake from the reader or the pacer. The window closes where the link ended, else r2d draws the frame. The frame
// takes the commands of the door, and the inputs that they gave go to the window after it. An input can close the
// window
static void r2d_woken(void *context)
{
    R2d *const r2d = (R2d *)context;
    if (r2d_closed(r2d))
    {
        return;
    }
    EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
    window_hands.glide();
    Input driven;
    while (EMBED_CALL(window_work.is_open, WorkCfg, .work_read = &r2d->work) && r2d_drive_next(&driven))
    {
        r2d_input(&(EachInputCfg){.context = r2d, .input = &driven});
    }
    EMBED_CALL(r2d_pace_told, R2dCfg, .r2d = r2d);
}

// The client sized: the rasters, the chrome and the frame take the size, in the order of tab (ui/gui/src/window.c). A
// size that they do not take keeps the size that the window has. Then the frame drawn
static void r2d_sized(const EachWidthHeightScaleCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    (void)EMBED_CALL(r2d_chrome_sized, R2dCfg, .r2d = r2d, .width = args->width, .height = args->height,
                     .scale = args->scale);
    // the window has no picture at its new size, and thus the next frame waits for no rate
    r2d->rate.drawn_ns = 0ULL;
    // a new scale bakes the pointer again at that scale
    EMBED_CALL(r2d_pointer_sent, R2dCfg, .r2d = r2d);
    EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
}

// The system asks the window to close. A file with unsaved changes asks the question of Spine first (r2d_unsaved.c),
// and else r2d ends
static void r2d_closing(void *context)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)context;
    if (EMBED_CALL(r2d_unsaved_asked, R2dCfg, .r2d = r2d))
    {
        EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
        return;
    }
    EMBED_CALL(system_table.close, SystemCfg, .system = r2d->system);
}

// The place of the pointer on the window: the sizes, the controls, the caption and the client, as the chrome lays them.
// The system asks on the thread of the window
static unsigned int r2d_hit(const EachInputCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    return EMBED_CALL(r2d_chrome_hit, R2dCfg, .r2d = (R2d *)args->context, .input = args->input);
}

// the window gone off the screen or back on it: the lattice's clock stands still while it is off
static void r2d_displayed(const CallbackCfgEachDisplayedCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    EMBED_CALL(window_chrome.shown, WindowChromeCfg, .chrome = &r2d->chrome, .on = args->displayed,
               .time_ms = clock_milliseconds());
    r2d->owed = 1;
    EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
}

// a change of the system's wish for less motion: the claim, the eye and the lattice take it
static void r2d_motion(void *context)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)context;
    r2d->chrome.motion_system =
        EMBED_CALL(window_system_position.motion_reduce, SystemPositionCfg, .system_read = r2d->system);
    EMBED_CALL(window_chrome.motion, WindowChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
               .palette = r2d->palette, .menubar = &r2d->menubar, .time_ms = clock_milliseconds());
    r2d->owed = 1;
    EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
}

static const SystemEvents s_r2d_events = {
    .sized = r2d_sized,
    .input = r2d_input,
    .woken = r2d_woken,
    .closing = r2d_closing,
    .hit = r2d_hit,
    .displayed = r2d_displayed,
    .motion = r2d_motion,
};

// The chrome of r2d, on the thread of the window. R2d holds one WindowChrome, as tab does, and makes the
// calls of tab in the order of tab (ui/gui/src/window.c and thread.c). The frame holds
// one view alone, with no tools in the bar. The bar, the strip and the status bar always show, as in the Unity editor.
// The menu bar stands in the bar, and the toolbar in the row under it.
//
// The strip holds the tools of the editor of the file. Each tool runs its command of the menus, as a key
// or the door runs it.
//
// A rest on a tool shows the label of its command in a tip at the right of the tool. A rest on a control or on the eye
// shows its name in a tip over it. The status bar shows the active animation and its frame.
// The last row of the Console shows at its left, and a press on it shows the Console

// The items of the status bar, from the right: the frame on show, then the active animation
#define R2D_ITEM_FRAME 0u
#define R2D_ITEM_ANIMATION 1u
#define R2D_ITEMS 2u

// the commands of the menu of r2d that step the undo of the view
#define R2D_COMMAND_UNDO "undo"
#define R2D_COMMAND_REDO "redo"
// the command that opens the folder of the backups
#define R2D_COMMAND_BACKUPS "r2d-backups"

static const WindowStatusItem s_r2d_items[R2D_ITEMS] = {
    {"r2d.frame", WINDOW_STATUS_ITEM_HOST},
    {"r2d.animation", WINDOW_STATUS_ITEM_HOST},
};

// The end of a paint of the lattice wakes the window, until r2d ends. The grounds' thread calls it
static void r2d_ground_painted(void)
{
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_r2d.ended) == 0u)
    {
        EMBED_CALL(system_table.wake, SystemCfg, .system = s_r2d.system);
    }
}

// The text of the item `item`: the active animation's name, or its frame on show and its count of frames. An item is
// empty in setup mode and where no animation is active
static void r2d_item_text(const WindowStatusbarCfg *args)
{
    const R2dSkeletonEditorShown *const shown = &s_r2d.shown;
    VerbaLinea line = mmgr_line_over(args->text, args->size);
    if ((shown->mode == R2D_SKELETON_EDITOR_ANIMATE) && (shown->span != EMBED_NULL))
    {
        if (args->item == R2D_ITEM_ANIMATION)
        {
            mmgr_line_put(&line, shown->span->name);
        }
        else
        {
            mmgr_line_decimal(&line, shown->at, 1u);
            mmgr_line_ch(&line, '/');
            mmgr_line_decimal(&line, shown->span->frames, 1u);
        }
    }
    (void)mmgr_line_finish(&line);
}

// the tools whose panes the strip shows, as r2d_tools_lit gives them
static SidePanes s_r2d_panes;

static int r2d_chrome_begun(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const R2dToolSet *const set = EMBED_CALL(r2d_tool_set, R2dReadCfg, .r2d = args->r2d);
    window_hands.begin();
    // the lights placed over the largest monitor, once: a size of the window moves no light
    EMBED_CALL(lights_table.display, LightsCfg, .width = r2d->monitor_width, .height = r2d->monitor_height);
    r2d->raster = EMBED_CALL(frame_buffer_framebuffer.raster, FramebufferCfg, .at = 0u);
    if (!EMBED_CALL(window_chrome.begin, WindowChromeCfg, .chrome = &r2d->chrome, .tools = set->tools,
                    .tools_count = set->count, .panes = &s_r2d_panes, .time_ms = clock_milliseconds()))
    {
        return 0;
    }
    // each tool docks where its window is, as the settings of tab start
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        EMBED_CALL(window_side_menu.dock_set, SideMenuCfg, .side_menu = &r2d->chrome.side_menu, .at = at,
                   .dock = TOOL_DOCK_OWN);
    }
    // the claim takes no edge: the bar, the strip and the status bar stay, as in the Unity editor
    r2d->chrome.autohide_wanted = 0;
    r2d->chrome.strip_edge = 0;
    r2d->frame.single_view = 1;
    // the row of the toolbar stands under the titles from the first size on
    r2d->frame.tool_row_shown = 1;
    EMBED_CALL(r2d_toolbar_moved, R2dCfg, .r2d = r2d);
    r2d->frame.top_menu_tools_count = 0u;
    EMBED_CALL(window_menubar.init, WindowMenubarCfg, .menubar = &r2d->menubar);
    EMBED_CALL(window_tip.init, TipCfg);
    EMBED_CALL(window_pointer.init, PointerCfg, .pointer = &r2d->pointer);
    // no shape is POINTER_SHAPES. Thus the first send carries the picture
    r2d->pointer_shape_sent = POINTER_SHAPES;
    r2d->pointer_shown_sent = 0;
    r2d->pointer_sent = EMBED_NULL;
    window_ground_waking(r2d_ground_painted);
    menus_answers(&(MenusOpenCfg){.disabled = r2d_item_disabled, .fill = r2d_recent_filled});
    return r2d_preferences_begun(args);
}

static void r2d_chrome_ended(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // no paint wakes the window as the chrome lets its rasters go
    window_ground_waking(EMBED_NULL);
    r2d_preferences_ended(args);
    EMBED_CALL(window_chrome.end, WindowChromeCfg, .chrome = &r2d->chrome, .time_ms = clock_milliseconds());
    EMBED_CALL(framebuffer_rings.free, FramebufferRingsCfg);
    r2d->raster = EMBED_NULL;
}

int r2d_chrome_sized(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const int system_scale = (args->scale > 0) ? args->scale : SCALE_ONE;
    // the frame takes the scale of the system times the zoom of Preferences
    const int scale = EMBED_CALL(window_preferences_view.scale, WindowPreferencesViewCfg,
                                 .view_read = &r2d->preferences_view, .system_scale = system_scale);
    // Every take of the size comes first, and nothing of the window changes before them. A size past the capacity of
    // the rasters, or a take that the block refuses, keeps the size that the window has
    if (!EMBED_CALL(frame_buffer_framebuffer.ready, FramebufferCfg) &&
        !EMBED_CALL(block_framebuffer.init, BlockFramebufferCfg, .width = args->width, .height = args->height))
    {
        return 0;
    }
    if (!EMBED_CALL(frame_buffer_framebuffer.fits, FramebufferCfg, .width = args->width, .height = args->height))
    {
        return 0;
    }
    if (!EMBED_CALL(window_chrome.taken, WindowChromeCfg, .chrome = &r2d->chrome, .width = args->width,
                    .height = args->height))
    {
        return 0;
    }
    EMBED_CALL(r2d_menus_closed, R2dCfg, .r2d = r2d);
    r2d->system_scale = system_scale;
    (void)EMBED_CALL(block_framebuffer.fit, BlockFramebufferCfg, .width = args->width, .height = args->height);
    (void)EMBED_CALL(
        window_chrome.resized, WindowChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
        .ground = EMBED_CALL(frame_buffer_framebuffer.raster, FramebufferCfg, .at = FRAMEBUFFER_BACKGROUND),
        .ground_next = EMBED_CALL(frame_buffer_framebuffer.raster, FramebufferCfg, .at = FRAMEBUFFER_BACKGROUND_NEXT),
        .palette = r2d->palette, .menubar = &r2d->menubar, .width = args->width, .height = args->height, .scale = scale,
        .time_ms = clock_milliseconds());
    // the claim follows its switch, which is off
    (void)EMBED_CALL(window_chrome.claim, WindowChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                     .palette = r2d->palette, .menubar = &r2d->menubar, .on = 1, .time_ms = clock_milliseconds());
    EMBED_CALL(r2d_menus_laid, R2dReadCfg, .r2d = r2d);
    r2d->owed = 1;
    return 1;
}

static unsigned int r2d_chrome_hit(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    Rect client[R2D_HIT_CLIENTS];
    ViewHits hits = {.client = client,
                     .clients = EMBED_CALL(r2d_menus_clients, R2dReadCfg, .r2d = args->r2d, .rects_out = client)};
    // the row of the toolbar is the client's too, as in tab
    client[hits.clients] = r2d->frame.tool_row;
    hits.clients += 1u;
    const unsigned long long now_ms = clock_milliseconds();
    EMBED_CALL(window_chrome.hits, WindowChromeCfg, .chrome_read = &r2d->chrome, .frame_read = &r2d->frame,
               .hits = &hits, .mark = EMBED_CALL(window_bar_mark.rect, BarMarkCfg, .frame = &r2d->frame),
               .time_ms = now_ms);
    return EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = args->input->x,
                      .y = args->input->y);
}

// What the status bar shows: the name of the file, the last row of the Console and the items of r2d
static WindowStatus r2d_status(const R2d *r2d)
{
    const R2dConsoleRow *row = EMBED_NULL;
    const unsigned int last = EMBED_CALL(r2d_console.last, R2dConsoleCfg, .at = 0u);
    const int filled = EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = last, .row_out = &row);
    return (WindowStatus){.path = r2d->relative,
                          .indent_tabs = -1,
                          .notice = filled ? row->text : EMBED_NULL,
                          .notice_failed = filled && (row->type == R2D_CONSOLE_ERROR),
                          .notice_alone = 1,
                          .items = s_r2d_items,
                          .items_count = R2D_ITEMS,
                          .item_text = r2d_item_text};
}

// 1 where the place of `input` is on the row of the Console in the status bar
static int r2d_status_noticed(R2d *r2d, const Input *input)
{
    const WindowStatus status = r2d_status(r2d);
    return EMBED_CALL(window_statusbar_x.hit, WindowStatusbarXCfg, .status = &status, .frame = &r2d->frame,
                      .x = input->x, .y = input->y) == WINDOW_HIT_STATUS_NOTICE;
}

// The shape of the pointer over the view: a resize shape on a space between two panels and through its drag. A pane of
// the view that covers the space keeps the arrow
static unsigned int r2d_panel_shape(R2d *r2d, const Input *input)
{
    const unsigned int shape = EMBED_CALL(r2d_view_panels.pointed, R2dViewPanelsCfg, .x = input->x, .y = input->y);
    if ((shape == POINTER_ARROW) || (r2d->held != R2D_HELD_NONE))
    {
        return shape;
    }
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame,
                                          .x = input->x, .y = input->y);
    return ((index >= R2D_PANEL_SPACES) && (index < R2D_PANEL_SPACES + R2D_PANEL_SIZED)) ? shape : POINTER_ARROW;
}

static int r2d_chrome_pointed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    if (input == EMBED_NULL)
    {
        return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &r2d->pointer, .x = r2d->pointer.x,
                          .y = r2d->pointer.y, .shape = r2d->pointer.shape, .shown = 0);
    }
    // over an open menu and over a title the pointer is the arrow, whatever is under the menu
    if (EMBED_CALL(r2d_menus_holds, R2dReadCfg, .r2d = r2d, .input = input))
    {
        return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &r2d->pointer, .x = input->x,
                          .y = input->y, .shape = POINTER_ARROW, .shown = 1);
    }
    if (EMBED_CALL(r2d_toolbar_holds, R2dReadCfg, .r2d = args->r2d, .input = args->input))
    {
        return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &r2d->pointer, .x = input->x,
                          .y = input->y, .shape = POINTER_HAND, .shown = 1);
    }
    unsigned int shape = EMBED_CALL(window_chrome.pointer_shape, WindowChromeCfg, .hit = r2d_chrome_hit(args));
    unsigned int at = 0u;
    if (shape == POINTER_SHAPES)
    {
        shape = EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &r2d->chrome.side_menu,
                           .frame = &r2d->frame, .x = input->x, .y = input->y, .at_pointer = &at) ||
                        r2d_status_noticed(r2d, input)
                    ? POINTER_HAND
                    : r2d_panel_shape(r2d, input);
    }
    return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &r2d->pointer, .x = input->x,
                      .y = input->y, .shape = shape, .shown = 1);
}

static int r2d_chrome_pressed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    // a press in the top band while the claim keeps the bar away shows the bar at once
    if (EMBED_CALL(window_chrome.top_band, WindowChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                   .palette = r2d->palette, .menubar = &r2d->menubar, .x = input->x, .y = input->y,
                   .time_ms = clock_milliseconds()))
    {
        r2d->owed = 1;
        return 1;
    }
    if (r2d_toolbar_pressed(args))
    {
        r2d->owed = 1;
        return 1;
    }
    const unsigned int hit = r2d_chrome_hit(args);
    // the control's bead flattens with the press, and the system acts on it at the release
    (void)EMBED_CALL(window_chrome.press, WindowChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
                     .hit = hit, .x = input->x, .y = input->y, .time_ms = clock_milliseconds());
    if (hit != HIT_CLIENT)
    {
        r2d->owed = 1;
        return 1;
    }
    // a press on the row of the Console shows the Console, as in the Unity editor
    if ((input->button == BUTTON_LEFT) && r2d_status_noticed(r2d, input))
    {
        return EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = R2D_COMMAND_CONSOLE);
    }
    unsigned int at = 0u;
    if ((input->button != BUTTON_LEFT) ||
        !EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &r2d->chrome.side_menu,
                    .frame = &r2d->frame, .x = input->x, .y = input->y, .at_pointer = &at))
    {
        return 0;
    }
    // the tools are fewer than an int counts
    EMBED_CALL(window_chrome.tool_press, WindowChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .at = (int)at, .time_ms = clock_milliseconds());
    const R2dToolSet *const set = EMBED_CALL(r2d_tool_set, R2dReadCfg, .r2d = args->r2d);
    if (at < set->count)
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = set->tools[at].command);
    }
    r2d->owed = 1;
    return 1;
}

// The undo or the redo that `name` names, sent to the view as a key, as the keys of tab send it (window.c). 1, or
// 0 with the reason said
static int r2d_view_stepped(R2d *r2d, const char *name)
{
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    if (!EMBED_CALL(skeleton_text_stepped, R2dTextCfg, .key = r2d->view_key, .name = name, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    return 1;
}

// the refusal of a backup said, where `written` is 0
static void r2d_backup_told(R2d *r2d, int written)
{
    if (!written)
    {
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = command_line_message("r2d.backup-not-written"));
    }
}

static void r2d_backup_framed(R2d *r2d)
{
    r2d_backup_told(r2d, EMBED_CALL(r2d_backup.ticked, R2dBackupCfg, .backup = &r2d->backup, .key = r2d->view_key,
                                    .path = r2d->path, .now_ms = clock_milliseconds(),
                                    .minutes = EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg,
                                                          .at = R2D_SKELETON_SIZE_BACKUP)));
}

// The folder of the backups opened in the file manager of the system, made where it is not there. 1, or 0 with the
// reason said
static int r2d_backups_opened(R2d *r2d)
{
    char folder[PATH_MAX_LEN];
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    if (!EMBED_CALL(r2d_backup.folder, R2dBackupCfg, .folder_out = folder) || !platform_folders_made(folder, 0755u))
    {
        r2d_backup_told(r2d, 0);
        return 0;
    }
    if (!r2d_export_opened(folder, &why))
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    return 1;
}

// The view written to its file, as tab saves a tab (window.c). A backup of the file goes first, and the save goes on
// where that backup fails. 1, or 0 with the reason said
static int r2d_view_saved(R2d *r2d)
{
    r2d_backup_told(r2d, EMBED_CALL(r2d_backup.copied, R2dBackupCfg, .path = r2d->path));
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    if (!EMBED_CALL(r2d_text.saved, R2dTextCfg, .key = r2d->view_key, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    return 1;
}

int r2d_command_run(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const char *const name = args->text;
    if (!EMBED_CALL(r2d_command_named, R2dReadCfg, .text = name))
    {
        return REACH_NONE;
    }
    r2d->owed = 1;
    const int undo =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_UNDO, .cap = LABEL_MAX_LEN);
    if (undo || EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_REDO, .cap = LABEL_MAX_LEN))
    {
        return r2d_view_stepped(r2d, name);
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_SAVE, .cap = LABEL_MAX_LEN))
    {
        return r2d_view_saved(r2d);
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_BACKUPS, .cap = LABEL_MAX_LEN))
    {
        return r2d_backups_opened(r2d);
    }
    const int filed = r2d_files_run(args);
    if (filed != REACH_NONE)
    {
        return filed;
    }
    const int driven = r2d_drive_run(args);
    if (driven != REACH_NONE)
    {
        return driven;
    }
    const int hotkeyed = r2d_hotkey_run(args);
    if (hotkeyed != REACH_NONE)
    {
        return hotkeyed;
    }
    if (r2d_chrome_panel_run(name) || r2d_toolbar_run(args) ||
        EMBED_CALL(r2d_game_camera.commanded, R2dGameEditorCfg, .name = name))
    {
        return 1;
    }
    const int created = EMBED_CALL(r2d_game_selection.created, R2dGameEditorCfg, .name = name);
    if (created != R2D_GAME_EDITOR_PASSED)
    {
        return created == R2D_GAME_EDITOR_WRITTEN;
    }
    const int helped = r2d_help_run(args);
    if (helped != REACH_NONE)
    {
        return helped;
    }
    const unsigned int pane = r2d_panes_place(name);
    // Import PSD with the paths of its files imports them, and with none it opens its pane
    if ((pane < R2D_SKELETON_PANES) && !r2d->game && (args->count == 0u))
    {
        EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = pane);
        return 1;
    }
    if (!r2d->game &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_EXPORT_AGAIN, .cap = LABEL_MAX_LEN))
    {
        return EMBED_CALL(r2d_skeleton_exports.ran, R2dSkeletonEditorCfg, .key = r2d->view_key, .on = 1);
    }
    const unsigned int at = EMBED_CALL(r2d_tool_of, R2dReadCfg, .r2d = args->r2d, .text = args->text);
    if (at == EMBED_CALL(r2d_tool_set, R2dReadCfg, .r2d = args->r2d)->count)
    {
        return r2d_import_run(args);
    }
    EMBED_CALL(r2d_tool_used, R2dCfg, .r2d = r2d, .at = at);
    return 1;
}

static void r2d_chrome_released(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    const unsigned int pressed = r2d->chrome.pressed;
    if (input->button != BUTTON_RIGHT)
    {
        r2d->chrome.pressed = HIT_CLIENT;
    }
    // a bead that a press flattened springs back
    EMBED_CALL(window_chrome.release, WindowChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .buttons_more = EMBED_NULL, .time_ms = clock_milliseconds());
    r2d->owed = 1;
    // a control pressed and let go over itself acts, as the view of tab acts (ui/gui/src/thread.c)
    if ((input->button == BUTTON_RIGHT) || (pressed == HIT_CLIENT) || (r2d_chrome_hit(args) != pressed))
    {
        return;
    }
    const unsigned int act =
        (pressed == HIT_MINIMIZE) ? ACT_MINIMIZE : ((pressed == HIT_MAXIMIZE) ? ACT_MAXIMIZE : ACT_CLOSE);
    EMBED_CALL(system_table.act, SystemCfg, .system = r2d->system, .act = act);
}

static void r2d_chrome_tip_cleared(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    r2d->owed =
        EMBED_CALL(tip_pointer.point, TipPointCfg, .label = EMBED_NULL, .time_ms = clock_milliseconds()) || r2d->owed;
}

// The tip for the pointer at x, y, as the tips of tab are (ui/gui/src/window.c). A tool of the strip shows the
// label and the keys of its command at the right of its button. A control shows its name over it, and the eye in the
// bar shows the name of the program over it. No tip shows elsewhere
static void r2d_tip_pointed(R2d *r2d, int x, int y)
{
    const unsigned long long now_ms = clock_milliseconds();
    const R2dTipPlace place = r2d_tip_place(r2d, x, y);
    r2d->owed = EMBED_CALL(tip_pointer.point, TipPointCfg, .label = place.label, .keys = place.keys,
                           .anchor = place.anchor, .beside = place.beside, .time_ms = now_ms) ||
                r2d->owed;
}

static void r2d_chrome_moved(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    r2d_toolbar_moved(args);
    if (args->input == EMBED_NULL)
    {
        EMBED_CALL(r2d_chrome_tip_cleared, R2dCfg, .r2d = r2d);
        EMBED_CALL(window_chrome.leave, WindowChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
                   .time_ms = clock_milliseconds());
        r2d->owed = 1;
        return;
    }
    const unsigned long long now_ms = clock_milliseconds();
    const Rect mark = EMBED_CALL(window_bar_mark.rect, BarMarkCfg, .frame = &r2d->frame);
    const unsigned int bits =
        EMBED_CALL(window_chrome.move, WindowChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                   .palette = r2d->palette, .menubar = &r2d->menubar, .menu_open = menus_levels() > 0u, .mark = mark,
                   .x = args->input->x, .y = args->input->y, .time_ms = now_ms);
    r2d->owed = ((bits & WINDOW_CHROME_OWED) != 0u) || r2d->owed;
    // a menu that is open, or a title, has no tip
    if ((menus_levels() != 0u) || EMBED_CALL(r2d_menus_holds, R2dReadCfg, .r2d = r2d, .input = args->input))
    {
        EMBED_CALL(r2d_chrome_tip_cleared, R2dCfg, .r2d = r2d);
        return;
    }
    r2d_tip_pointed(r2d, args->input->x, args->input->y);
}

static void r2d_chrome_ticked(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if (r2d->frame.width == 0u)
    {
        return;
    }
    r2d_menus_ticked(args);
    // the paint of the lattice that ended, shown
    r2d->owed = EMBED_CALL(window_chrome_ground_table.shown, WindowChromeCfg, .chrome = &r2d->chrome) || r2d->owed;
    const unsigned int bits =
        EMBED_CALL(window_chrome.tick, WindowChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                   .palette = r2d->palette, .menubar = &r2d->menubar, .buttons_more_read = EMBED_NULL,
                   .menu_open = menus_levels() > 0u, .time_ms = clock_milliseconds());
    r2d->owed = ((bits & WINDOW_CHROME_OWED) != 0u) || r2d->owed;
    // with Tooltips off, F1 alone shows the tip
    r2d->owed = (r2d_tips_rest() && EMBED_CALL(tip_time.tick, TipCfg, .time_ms = clock_milliseconds())) || r2d->owed;
}

static void r2d_chrome_ground(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const unsigned long long now_ms = clock_milliseconds();
    (void)EMBED_CALL(window_chrome.ground, WindowChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
                     .palette = r2d->palette, .raster = r2d->raster, .time_ms = now_ms);
    EMBED_CALL(window_chrome.panes, WindowChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .palette = r2d->palette, .raster = r2d->raster, .time_ms = now_ms);
}

// The title of the bar: the name of the file. With Show FPS on, a play adds the frames a second of the window, in the
// `capacity` bytes of `text`
static const char *r2d_titled(const R2d *r2d, char *text, embed_word capacity)
{
    if ((r2d->rate.shown == 0u) ||
        !EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SHOW_FPS))
    {
        return r2d->title;
    }
    VerbaLinea line = mmgr_line_over(text, capacity);
    command_line_message_put(&(MessageCfg){.id = "r2d.title-fps",
                                           .out = &line,
                                           .names = (const char *const[]){"file"},
                                           .values = (const char *const[]){r2d->title},
                                           .count = 1u,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = (const unsigned long long[]){r2d->rate.shown},
                                           .number_count = 1u});
    return (mmgr_line_finish(&line) != 0ULL) ? text : r2d->title;
}

static void r2d_chrome_parts(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    char titled[PATH_MAX_LEN];
    r2d_tools_lit(args);
    const WindowStatus status = r2d_status(r2d);
    const unsigned long long now_ms = clock_milliseconds();
    EMBED_CALL(window_chrome.parts, WindowChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .palette = r2d->palette, .raster = r2d->raster, .title = r2d_titled(r2d, titled, EMBED_SIZEOF(titled)),
               .top_tools = EMBED_NULL, .marked = TOP_MENU_TOOL_NONE,
               .focused = !(r2d->preferences_view.preferences.displayed && r2d->preferences_view.preferences.focused),
               .status = &status, .time_ms = now_ms);
    EMBED_CALL(window_menubar_glyphs_frame.titles_draw, WindowMenubarGlyphsFrameCfg, .menubar_read = &r2d->menubar,
               .raster = r2d->raster, .palette = r2d->palette, .frame = &r2d->frame);
    r2d_toolbar_drawn(args);
    EMBED_CALL(window_bar_mark.draw, BarMarkCfg, .frame = &r2d->frame, .raster = r2d->raster, .name = "eye",
               .line = R2D_MARK_LINE, .color = r2d->palette->program[0]);
    // the open menus go over every part, and the tip over them
    EMBED_CALL(window_menubar_glyphs_frame.menus_draw, WindowMenubarGlyphsFrameCfg, .menubar_read = &r2d->menubar,
               .raster = r2d->raster, .palette = r2d->palette, .frame = &r2d->frame);
    // the frame's size is pixels, well inside an int
    EMBED_CALL(tip_raster.draw, TipRasterCfg, .raster = r2d->raster, .palette = r2d->palette,
               .bounds = (Rect){0, 0, (int)r2d->frame.width, (int)r2d->frame.height}, .scale = r2d->frame.scale);
}

#define R2D_PLAY_SHORTCUTS 2u

// The state of the Scene of each game in orior's folder (game/game_editor.h). It has a key for each file of
// a game, as the bookmarks have one for each tree (ui/cli/src/editor/bookmarks.c). The first frame that shows the game
// puts the state back, and the end of r2d saves it

static void r2d_scene_begun(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // an empty text puts nothing back, and tells whether the editor shows its game
    if (!r2d->game || r2d->scene_begun || !EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = "", .length = 0u))
    {
        return;
    }
    r2d->scene_begun = 1;
    char folder[PATH_MAX_LEN];
    char key[PATH_MAX_LEN + EMBED_SIZEOF(SCENE_KEY)];
    if (r2d_scene_keyed(r2d, key, EMBED_SIZEOF(key), folder))
    {
        r2d_scene_put(folder, key);
        r2d->owed = 1;
    }
}

static void r2d_scene_ended(const R2dCfg *args)
{
    char reason[ERR_MSG_MAX_LEN];
    if (!r2d_scene_saved(args->r2d, reason, EMBED_SIZEOF(reason)))
    {
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = args->r2d, .text = reason);
    }
}
