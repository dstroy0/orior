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
#include "../../includes/develop/editor/document.h"
#include "../../includes/develop/editor/view.h"
#include "../../includes/develop/servers/servers_internal.h"
#include "../../includes/graphics/raster/raster.h"
#include "../../includes/program/command_line/command_line_base.h"
#include "../../includes/program/command_line/commands.h"
#include "../../includes/program/machine/reach.h"
#include "../../includes/program/machine/report.h"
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
#include "../reddo2d/reddo_icon.h"
#include "console.h"
#include "game/game_editor.h"
#include "r2d_bar.h"
#include "r2d_icons.h"
#include "r2d_pace.h"
#include "r2d_project.h"
#include "r2d_settings.h"
#include "r2d_started.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "skeleton/skeleton_ground.h"
#include "skeleton/skeleton_size.h"
#include "view/gameview.h"
#include "view/gameview_play.h"
#include "view/projectview.h"
#include "view/skeletonview.h"
#include "view/viewpanels.h"

// the line of the eye in the bar, as a share of its side
#define R2D_MARK_LINE (6.75f / 255.2f)

// the color that r2d adds to the palette: that of the eye in the bar, on the rung of 88 of the ladder
static const TokenColor s_mark_color = {"wordmark.eye", FORMATS_RGB(0xdcu, 0xddu, 0xecu)};

// 1 where the reader cannot choose `item` in r2d. No menu has it, or it works on the other kind of file.
// Else the selection of the game gives it no use
static int r2d_item_disabled(const CommandLineItem *item);
// each open menu closed
static void r2d_menus_closed(const R2dCfg *args);
// The press `input` on a title or on a row of an open menu. A press on neither closes each open menu. 1 where the menus
// took the press
static int r2d_menus_pressed(const R2dCfg *args);
// the move `input` over the menus, which marks the title or the row under the pointer
static void r2d_menus_moved(const R2dCfg *args);
// The wheel `input` over an open menu, which scrolls its rows. A wheel off the menus closes them. 1 where the menus
// took it
static int r2d_menus_wheeled(const R2dCfg *args);
// the key `text` where the menus take it: 1, and else 0
static int r2d_menus_keyed(const R2dCfg *args);
// the menu that the view has at the place of `input`, opened at that place. Nothing where the view has none
static void r2d_menus_popped(const R2dCfg *args);
// the end of a rest on a row, which opens the rows beside it
static void r2d_menus_ticked(const R2dCfg *args);

// the press `input` on a button of the toolbar, which runs its command. 1 where a button took it
static int r2d_toolbar_pressed(const R2dCfg *args);
// the button under the move `input` marked, and none for a NULL input
static void r2d_toolbar_moved(const R2dCfg *args);
// the command `text` run where it is one of the toolbar: 1, and else 0
static int r2d_toolbar_run(const R2dCfg *args);
// the buttons of the toolbar drawn, after a read of the state `shown` of the skeleton editor
static void r2d_toolbar_drawn(const R2dCfg *args);
// The command `text` of the menus run with its `words`, as the strip, a key or the door gives it. Undo and redo
// step the undo of the view, and save writes the view to its file. A tool's command sets the mode, the view at the foot
// or the play, or opens and closes Preview or Preferences. Import Spine Skeleton imports the files that its words name.
// 1 where r2d ran it, 0 with the reason said where it refused it, and REACH_NONE where r2d has no such command
static int r2d_command_run(const R2dCfg *args);
// The tool `at` of the strip used. For a skeleton, a mode set, a view put at the foot, or the play started or stopped.
// Preview and Preferences each open or close their window. For a game, the light batches or the 2D profiler opened
// or closed
static void r2d_tool_used(const R2dCfg *args);
// The tools of the strip lit by the state of the editor. The tool of the mode is lit, and in animate mode the tool of
// the view at the foot. The play is lit while it plays. Preview, Preferences, the light batches and the 2D profiler
// are each lit while they are open
static void r2d_tools_lit(const R2dCfg *args);
// The command `text` of Import Spine Skeleton, with the paths of its files from the top of the tree as its words. The
// files import as r2d_import_files gives it. Where a person chose the command with no word, the picker of the system
// opens. 1 where each file went, 0 with each reason shown, and REACH_NONE where `text` is another command
static int r2d_import_run(const R2dCfg *args);
// The file outside the tree at the whole path `text`, opened in the window of tab, which puts it beside its tree. Tab
// starts where no window of it is open on the tree. 1, or 0 with the reason shown
static int r2d_mount_opened(const R2dCfg *args);
// The command `text` of the Help menu. 1 where it ran, 0 with the reason said, and REACH_NONE where `text` is no
// command of that menu
static int r2d_help_run(const R2dCfg *args);
// The end of the system's picker of Import Spine Skeleton, which runs the import on the file that the person chose. The
// path of the file goes from the top of the tree, and a file outside the tree is a refusal
static void r2d_import_ticked(const R2dCfg *args);
// The worker of the baker started: 1, or 0 where the system starts none. A bake is a job of its ring, and a job that
// wakes the window follows it. A new count or the end of r2d stops a bake before its next frame
static int r2d_baker_begun(void);
// the end of the last bake waited for
static void r2d_baker_ended(void);
// the end of a task of the Export pane, which wakes the window
static void r2d_export_woken(void);
// The folder at `path` opened in the file manager of the system. 1, or 0 with the reason on `said`
static int r2d_export_opened(const char *path, VerbaLinea *said);
// The call of the watch of the folder of the skeleton at a change, on the thread of the watch. The next frame asks the
// baker, which bakes where the art changed
static void r2d_art_changed(void);

// the bit of the setting `Backface culling` in the word `looks`, over the way of an image that no art has
#define R2D_LOOK_CULLED 4u
// The frame of the window: the baker asked for the sheet where the text changed, the editor stepped, and the chrome
// ticked. Where the window owes a frame, the chrome and the view drawn and the raster shown. Then the pacer told the
// next deadline
static void r2d_framed(const R2dCfg *args);
// the worker of the pacer started: 1, or 0 where the system starts none
static int r2d_pacer_begun(void);
// the last wait of the pacer ended
static void r2d_pacer_ended(void);
// the pacer given its next wait, where the word of the next wake changed or the last wait ended
static void r2d_pace_told(const R2dCfg *args);
// The chrome begun with the tools of r2d, its eye home in the bar and the claim's switch on. The frame holds one view,
// with no tools in the bar. The paint of the lattice wakes the window. 1, or 0 where the lattice has no place
static int r2d_chrome_begun(const R2dCfg *args);
// the chrome let go and the rasters given back
static void r2d_chrome_ended(const R2dCfg *args);
// The rasters, the chrome and the frame at the client's `width` by `height`. The frame has the scale `scale` of the
// system times the zoom of Preferences. The first size makes the
// claim. 1, or 0 where the rasters have no room for the size, which then stays as it was
static int r2d_chrome_sized(const R2dCfg *args);
// The press `input` where the chrome takes it: the top band, a control, the caption, a border and the strip's tools.
// A tool of the strip runs its command of the menus. 1 where the chrome took the press
static int r2d_chrome_pressed(const R2dCfg *args);
// The release `input`: the beads spring back, and a control pressed and let go over itself acts
static void r2d_chrome_released(const R2dCfg *args);
// A move of the pointer to the place of `input`, or the pointer gone from the window where `input` is NULL. The tip
// follows the tool, the control or the eye that the pointer is on, as the tip of tab does (ui/gui/src/window.c).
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
// The pointer of r2d put at the place of `input`, or off the window where `input` is NULL. Its shape is that of the
// chrome on a side or a control, the hand on a tool of the strip, and else the arrow. 1 where the pointer changed
static int r2d_chrome_pointed(const R2dCfg *args);
// A press of the right button at the place of `input`: to the view, which can take it and hold it. Where the view
// passes it, the menu of the view opens there
static void r2d_right_pressed(const R2dCfg *args);
// The release of a button at the place of `input`. The release of the button that holds the view ends the hold, and
// the release of another button does nothing. After a hold of the right button, a menu of the view opens there
static void r2d_released(const R2dCfg *args);
// The pointer over the main window, or the one over Preferences while it shows there, sent to the surface. Tab sends
// its own in the same way (ui/gui/src/thread.c). A new shape or bake sends the picture,
// and a move sends the place alone. On the window thread alone
static void r2d_pointer_sent(const R2dCfg *args);

// Preferences begun over the glyphs, the colors and the chrome of r2d. 1, or 0 where its lattice has no place
static int r2d_preferences_begun(const R2dCfg *args);
// the settings of orior's folder read, and r2d drawn with them
static void r2d_preferences_read(const R2dCfg *args);
// Preferences opens where it is not open, and closes where it is open. The next frame opens or closes its window
static void r2d_preferences_toggled(const R2dCfg *args);
// The window of Preferences opened or closed as the last command left it. Where it owes a frame, the frame drawn and
// shown. The frame of the main window calls it
static void r2d_preferences_framed(const R2dCfg *args);
// the size of each panel that a drag changed, saved in orior's folder
static void r2d_preferences_panels_saved(void);
// the mode of Play, Mute Audio and Unity Shortcuts saved in orior's folder, each where it changed
static void r2d_preferences_play_saved(void);
// The state of the Scene of the game put back from orior's folder, once the editor shows the game. Each frame calls it
static void r2d_scene_begun(const R2dCfg *args);
// the backup of the text of the view, where its time came
static void r2d_backup_framed(R2d *r2d);
// the state of the Scene saved in orior's folder, before the editor closes the game
static void r2d_scene_ended(const R2dCfg *args);
// the window of Preferences closed, and its lattice and rasters let go
static void r2d_preferences_ended(const R2dCfg *args);

// the one r2d of the program
static R2d s_r2d;

// the events of the window of r2d
static const SystemEvents s_r2d_events;

// The word and the settings of r2d read into `r2d`. They are the path of the file, the top of the tree, and the width
// of the window of tab. The whole path of the file goes into the state too. 1, or 0 where the path or the top does not
// read
static int r2d_words_read(R2d *r2d, int word_count, char **words)
{
    r2d->relative = (word_count == 2) ? words[1] : NULL;
    if ((r2d->relative == NULL) || !r2d_setting_read(R2D_SETTING_ROOT, r2d->root, sizeof(r2d->root)))
    {
        return 0;
    }
    // the width of tab is a number of pixels below the largest monitor, and a width that does not read gives none
    char width[32];
    const unsigned long long width_size =
        r2d_setting_read(R2D_SETTING_WIDTH, width, sizeof(width))
            ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = width, .cap = sizeof(width))
            : 0ULL;
    unsigned long long width_end = 0ULL;
    const unsigned long long pixels = (width_size != 0ULL)
                                          ? EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = width, .at = 0ULL,
                                                       .size = width_size, .end = &width_end)
                                          : 0ULL;
    // a width that fits 32 bits narrows whole into an unsigned int
    r2d->tab_width = ((width_end == width_size) && (pixels <= 0xffffffffULL)) ? (unsigned int)pixels : 0u;
    // a path that ends in `.game` after a name of its own is a game, as r2d_bake.c names one
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = r2d->relative, .cap = PATH_MAX_LEN);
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
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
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
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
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
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    r2d->view_place = view_file_open(r2d->root, r2d->relative, 40u, 120u, NULL, &why);
    // the place of a view is not negative where the open took the file
    if ((r2d->view_place < 0) ||
        !editor_view_key(&(ViewAtCfg){.at = (unsigned int)r2d->view_place, .key_out = r2d->view_key}))
    {
        (void)mmgr_line_finish(&why);
        r2d->view_place = -1;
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
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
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
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    r2d->title = r2d->path + name;
    r2d->system = EMBED_CALL(system_position_title.open, SystemPositionTitleCfg, .place = &place, .title = r2d->title,
                             .events = &s_r2d_events, .context = r2d, .err_msg = &why);
    if (r2d->system == NULL)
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
        VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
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
                   .opened = r2d_export_opened);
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
    if (r2d->system != NULL)
    {
        if (r2d->work.open != NULL)
        {
            EMBED_CALL(window_work.close, WorkCfg, .work = &r2d->work, .frame = &r2d->frame);
        }
        // the surface of the pointer closes before the window that it is over
        EMBED_CALL(window_system_pointer.close, SystemPointerCfg, .shown = 0);
        EMBED_CALL(system_table.free, SystemCfg, .system = r2d->system);
    }
    r2d_projectview_ended();
    if (r2d->view_place >= 0)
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
        // the place of the view is not negative, as tested
        view_file_close(&(ViewAtCfg){.at = (unsigned int)r2d->view_place});
    }
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
}

int r2d_ran(const R2dWordsCfg *args)
{
    R2d *const r2d = &s_r2d;
    r2d->view_place = -1;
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

// whether the baker must stop the bake `run`: the window asked for a later one, or r2d ends
static int r2d_bake_stopped(unsigned long long run)
{
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_r2d.baked) != run;
}

// the window woken at the end of a task of the Export pane, on its worker. No wake comes where r2d ends first
static void r2d_export_woken(void)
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
    const size_t length = EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = own, .src = path, .cap = sizeof(own));
    for (size_t at = 0u; at < length; at += 1u)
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

// the window woken to show the setup pose, which the bake puts before the whole sheet
static void r2d_bake_put(void)
{
    EMBED_CALL(system_table.wake, SystemCfg, .system = s_r2d.system);
}

// A bake: its count, and the settings `Missing images` and `Backface culling` for it. The window writes them while no
// bake runs
typedef struct
{
    embed_atomic_word_value run;
    embed_atomic_word_value looks;
} R2dBake;

// The whole text of the view baked into its sheet, inside the call that reads the text. The bake reads the whole
// path, and the editor reads the sheet at that path
static void r2d_text_baked(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the bake that the job gave
    const R2dBake *const bake = (const R2dBake *)args->context;
    const R2d *const r2d = &s_r2d;
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .root = r2d->root, .path = r2d->path, .text = args->text,
               .size = args->length, .run = bake->run, .stopped = r2d_bake_stopped, .put = r2d_bake_put,
               // the word holds a REDDO2D_MISSING_* under R2D_LOOK_CULLED, and each fits an unsigned int
               .missing = (unsigned int)(bake->looks & (R2D_LOOK_CULLED - 1u)),
               .culled = ((bake->looks & R2D_LOOK_CULLED) != 0u) ? 1u : 0u);
}

static void r2d_bake_ran(void *context)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_r2d.view_key, .each = r2d_text_baked,
                     .context = context);
}

static void r2d_bake_woken(void *context)
{
    (void)context;
    EMBED_CALL(system_table.wake, SystemCfg, .system = s_r2d.system);
}

// a job of a ring of r2d run. The worker stays for the next one
static int r2d_job_ran(void *job)
{
    // Explicit cast reads the job of the ring as the job that the window pushed
    const RingJob *const own = (const RingJob *)job;
    own->run(own->context);
    return 1;
}

// the places of each ring of r2d, as a shift
#define R2D_JOBS_SHIFT 2u

// One worker, which runs the jobs in the order of their tickets. Thus a bake ended before the wake of the window
static EmbedTicketRingSlot s_bake_jobs[1u << R2D_JOBS_SHIFT];
static JobWorkers s_bake_workers = JOB_WORKERS_INIT(r2d_job_ran, s_bake_jobs, R2D_JOBS_SHIFT);
static R2dBake s_bake;
static RingJob s_bake_work = {r2d_bake_ran, &s_bake};
static RingJob s_bake_wakes = {r2d_bake_woken, NULL};
// the tickets of the last bake and of its wake, and whether the window pushed one
static embed_u32 s_bake_tickets[2];
static int s_bake_pushed;

static int r2d_baker_begun(void)
{
    return job_workers_started(&s_bake_workers, 1u) != 0u;
}

static void r2d_baker_ended(void)
{
    if (s_bake_pushed)
    {
        job_workers_waited(&s_bake_workers, s_bake_tickets[0]);
        job_workers_waited(&s_bake_workers, s_bake_tickets[1]);
    }
}

// The bake of the last count that the window asked for, pushed where no bake runs and none had that count. The wake at
// the end of a bake brings the frame that pushes the next one
static void r2d_bake_due(const R2d *r2d)
{
    // Explicit cast takes the count of the bakes as a word, which no run of r2d fills
    const embed_atomic_word_value asked = (embed_atomic_word_value)r2d->bakes;
    if ((s_bake_pushed && !ticket_order_done(&s_bake_workers.jobs, s_bake_tickets[0])) || (asked == s_bake.run))
    {
        return;
    }
    s_bake = (R2dBake){.run = asked, .looks = r2d->looks};
    s_bake_tickets[0] = job_workers_push(&s_bake_workers, &s_bake_work);
    s_bake_tickets[1] = job_workers_push(&s_bake_workers, &s_bake_wakes);
    s_bake_pushed = 1;
}

static void r2d_art_changed(void)
{
    // the watch has one thread, and so the count has one writer. A count that wraps still changes
    const embed_atomic_word_value count =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_r2d.art_changed);
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_r2d.art_changed, .value = count + 1u);
    EMBED_CALL(system_table.wake, SystemCfg, .system = s_r2d.system);
}

// The baker asked for the sheet where the serial of the text moved, or a file in the folder of the skeleton changed. A
// change of the settings `Missing images` and `Backface culling` asks for it too. A text and art as the last bake read
// them bake no more (servers_sheets_bake.c)
static void r2d_sheet_baked(R2d *r2d)
{
    DocumentMarks marks;
    const embed_atomic_word_value art =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->art_changed);
    const int shows = EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_MISSING);
    const int culls = EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_BACKFACE);
    const embed_atomic_word_value looks =
        (shows ? REDDO2D_MISSING_SHOWN : REDDO2D_MISSING_BLACK) | (culls ? R2D_LOOK_CULLED : 0u);
    const int same = looks == r2d->looks;
    if (!document_marks(r2d->view_key, &marks) ||
        (same && (marks.serial == r2d->baked_serial) && (art == r2d->art_baked)))
    {
        // the bake of a change that came while another bake ran
        r2d_bake_due(r2d);
        return;
    }
    r2d->looks = looks;
    r2d->baked_serial = marks.serial;
    if (art != r2d->art_baked)
    {
        EMBED_CALL(r2d_skeleton_files.refreshed, R2dSkeletonEditorCfg, .key = r2d->view_key);
    }
    r2d->art_baked = art;
    r2d->bakes += 1ULL;
    // Explicit cast takes the count of the bakes as a word, which no run of r2d fills
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->baked,
               .value = (embed_atomic_word_value)r2d->bakes);
    r2d_bake_due(r2d);
}

// The frame drawn: the base, the view where the large name is not there, and the chrome's parts and the eye over them.
// Then the raster shown with the borders of the window
static void r2d_drawn(R2d *r2d)
{
    r2d->owed = 0;
    if (!r2d->game)
    {
        EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .key = NULL, .shown_out = &r2d->shown);
    }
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
    if (r2d->work.open == NULL)
    {
        return;
    }
    (void)reach_take(&(ReachCfg){.run = r2d_door_run});
    r2d_import_ticked(args);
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
        EMBED_CALL(r2d_skeleton_editor.shown, R2dSkeletonEditorCfg, .key = r2d->view_key, .root = NULL,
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
    if (r2d->owed && (r2d->frame.width != 0u) && (r2d->raster != NULL) && (r2d->raster->pixels != NULL))
    {
        r2d_drawn(r2d);
    }
    r2d_preferences_framed(args);
    EMBED_CALL(r2d_pace_told, R2dCfg, .r2d = r2d);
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

static void r2d_pointer_sent(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // the pointer is over one window at a time: Preferences while its own shows, and else the main window
    const int preferring = (r2d->preferences_system != NULL) && r2d->preferences_view.pointer.shown;
    Pointer *const pointer = preferring ? &r2d->preferences_view.pointer : &r2d->pointer;
    System *const system = preferring ? r2d->preferences_system : r2d->system;
    const int scale = preferring ? r2d->preferences_view.preferences.scale : r2d->frame.scale;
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
               .picture = pictured ? NULL : picture, .width = (unsigned int)part.width,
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
    // the system can give the focus while it makes the window, before r2d has the window and its view
    if (r2d->system == NULL)
    {
        return;
    }
    r2d->owed = 1;
    // the pointer follows each move, press, release and wheel, and goes off the window as the pointer leaves
    if ((input->type == INPUT_MOVED) || (input->type == INPUT_DOWN) || (input->type == INPUT_UP) ||
        (input->type == INPUT_WHEEL) || (input->type == INPUT_LEFT))
    {
        (void)EMBED_CALL(r2d_chrome_pointed, R2dCfg, .r2d = r2d, .input = (input->type == INPUT_LEFT) ? NULL : input);
        EMBED_CALL(r2d_pointer_sent, R2dCfg, .r2d = r2d);
    }
    // F1 shows the tip with no rest, as in Spine. A press or another key takes the tip away, as in tab
    // (ui/gui/src/window.c)
    const int asks = (input->type == INPUT_KEY) && (EMBED_CALL(window_tip_read.state, TipCfg)->label != NULL) &&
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
        EMBED_CALL(r2d_chrome_moved, R2dCfg, .r2d = r2d, .input = NULL);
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
        const int answer =
            EMBED_CALL(r2d_menus_keyed, R2dCfg, .r2d = r2d, .text = input->name) ||
            EMBED_CALL(window_work.key, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .name = input->name);
        if (answer == 0)
        {
            r2d_key_passed(r2d, input->name);
        }
    }
    else if (input->type == INPUT_TEXT)
    {
        // the text of a key that an open menu takes is not a text of the view
        if (menus_levels() == 0u)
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

// a wake from the reader or the pacer: the window closes where the link ended, else r2d draws the frame
static void r2d_woken(void *context)
{
    R2d *const r2d = (R2d *)context;
    if (!r2d_closed(r2d))
    {
        EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
    }
}

// The client sized: the rasters, the chrome and the frame take the size, in the order of tab (ui/gui/src/window.c). A
// size that they do not take keeps the size that the window has. Then the frame drawn
static void r2d_sized(const EachWidthHeightScaleCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    (void)EMBED_CALL(r2d_chrome_sized, R2dCfg, .r2d = r2d, .width = args->width, .height = args->height,
                     .scale = args->scale);
    // a new scale bakes the pointer again at that scale
    EMBED_CALL(r2d_pointer_sent, R2dCfg, .r2d = r2d);
    EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
}

// the system asks the window to close: r2d ends
static void r2d_closing(void *context)
{
    R2d *const r2d = (R2d *)context;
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

// the commands of the menu of r2d that step the undo of the view, and the command that writes the view to its file
#define R2D_COMMAND_UNDO "undo"
#define R2D_COMMAND_REDO "redo"
#define R2D_COMMAND_SAVE "save"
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
    VerbaLinea line = {args->text, args->size, 0ULL};
    if ((shown->mode == R2D_SKELETON_EDITOR_ANIMATE) && (shown->span != NULL))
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
    r2d->pointer_sent = NULL;
    window_ground_waking(r2d_ground_painted);
    menus_answers(&(MenusOpenCfg){.disabled = r2d_item_disabled});
    return r2d_preferences_begun(args);
}

static void r2d_chrome_ended(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // no paint wakes the window as the chrome lets its rasters go
    window_ground_waking(NULL);
    r2d_preferences_ended(args);
    EMBED_CALL(window_chrome.end, WindowChromeCfg, .chrome = &r2d->chrome, .time_ms = clock_milliseconds());
    EMBED_CALL(framebuffer_rings.free, FramebufferRingsCfg);
    r2d->raster = NULL;
}

static int r2d_chrome_sized(const R2dCfg *args)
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
    const R2dConsoleRow *row = NULL;
    const unsigned int last = EMBED_CALL(r2d_console.last, R2dConsoleCfg, .at = 0u);
    const int filled = EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = last, .row_out = &row);
    return (WindowStatus){.path = r2d->relative,
                          .indent_tabs = -1,
                          .notice = filled ? row->text : NULL,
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
    if (input == NULL)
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
    const ViewInput keyed = {.type = EDITOR_VIEW_KEY, .name = name};
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    if (!EMBED_CALL(view_input_table.input, ViewInputCfg, .key = r2d->view_key, .input = &keyed, .err_msg = &why))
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
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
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
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    if (!EMBED_CALL(view_save_table.save, ViewSaveCfg, .key = r2d->view_key, .full = r2d->path, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    return 1;
}

static int r2d_command_run(const R2dCfg *args)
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
    // the skeleton view frames its selection with its key F (ui/r2d/view/skeletonview_keys.c)
    if ((r2d->work.open == r2d_skeletonview_work_table()) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = GAME_CAMERA_FRAME, .cap = LABEL_MAX_LEN))
    {
        return EMBED_CALL(window_work.key, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .name = "F") !=
               (int)WORK_PASSED;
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
    if ((pane < R2D_SKELETON_PANES) && !r2d->game)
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
               .buttons_more = NULL, .time_ms = clock_milliseconds());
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
    r2d->owed = EMBED_CALL(tip_pointer.point, TipPointCfg, .label = NULL, .time_ms = clock_milliseconds()) || r2d->owed;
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
    if (args->input == NULL)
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
                   .palette = r2d->palette, .menubar = &r2d->menubar, .buttons_more_read = NULL,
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

static void r2d_chrome_parts(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    r2d_tools_lit(args);
    const WindowStatus status = r2d_status(r2d);
    const unsigned long long now_ms = clock_milliseconds();
    EMBED_CALL(window_chrome.parts, WindowChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .palette = r2d->palette, .raster = r2d->raster, .title = r2d->title, .top_tools = NULL,
               .marked = TOP_MENU_TOOL_NONE,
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

// The menu bar of r2d, on the thread of the window. It is the menu bar of tab (ui/gui/src/menubar.h) over
// the catalog of r2d (commands.json), with the titles of the Unity editor. The calls stand in the order of tab
// (window.c in ui/gui/src).
//
// A press on a title opens its menu, and a press on a row runs its command. A press on neither closes each open menu.
// A right press on the Hierarchy opens the menu of the row at the pointer, as in the Unity editor.
//
// Alt with the first letter of a title opens its menu, and the arrows, Enter and Escape work in an open menu. A row
// that is of no use to the file on show does nothing and shows faded

// the open menus placed under their titles or beside their rows, and a frame owed
static void menus_placed(R2d *r2d)
{
    EMBED_CALL(window_menubar_bar.menus_layout, WindowMenubarBarCfg, .menubar = &r2d->menubar, .frame = &r2d->frame);
    r2d->owed = 1;
}

// each open menu closed, and a frame owed where one was open
static void menus_shut(R2d *r2d)
{
    if (menus_levels() != 0u)
    {
        menus_close(&(MenusCfg){.level = 0u});
        r2d->owed = 1;
    }
}

static int r2d_item_disabled(const CommandLineItem *item)
{
    // a skeleton takes Frame Selected too
    if ((s_r2d.work.open == r2d_skeletonview_work_table()) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = item->command, .other = GAME_CAMERA_FRAME, .cap = LABEL_MAX_LEN))
    {
        return 0;
    }
    return !EMBED_CALL(r2d_command_named, R2dReadCfg, .text = item->command) ||
           EMBED_CALL(r2d_toolbar_off, R2dReadCfg, .r2d = &s_r2d, .text = item->command) ||
           EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = item->command);
}

static void r2d_menus_closed(const R2dCfg *args)
{
    menus_shut(args->r2d);
}

static int r2d_menus_pressed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    unsigned int level = 0u;
    unsigned int index = 0u;
    const unsigned int hit = r2d_menus_hit(r2d, args->input, &level, &index);
    if (hit == WINDOW_HIT_NONE)
    {
        menus_shut(r2d);
        return 0;
    }
    if (args->input->button != BUTTON_LEFT)
    {
        return 1;
    }
    if (hit == WINDOW_HIT_MENU_TITLE)
    {
        menus_title_press(&(MenusCfg){.at = index});
        menus_placed(r2d);
        return 1;
    }
    CommandLineItem chosen;
    const int chose =
        (level < menus_levels()) && menus_row_press(&(MenusCfg){.level = level, .at = index, .chosen = &chosen});
    menus_placed(r2d);
    if (chose)
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = chosen.command, .asking = 1);
    }
    return 1;
}

static void r2d_menus_popped(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame,
                                          .x = input->x, .y = input->y);
    if (EMBED_CALL(window_work.menu, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame, .index = index,
                   .x = input->x, .y = input->y))
    {
        menus_own_open(&(MenusCfg){
            .rows = NULL, .count = menus_own_count(), .place = MENU_PLACE_POINT, .x = input->x, .y = input->y});
        menus_placed(r2d);
    }
}

static void r2d_menus_moved(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    r2d->owed = EMBED_CALL(window_menubar_glyphs_frame_x.move, WindowMenubarGlyphsFrameXCfg, .menubar = &r2d->menubar,
                           .frame = &r2d->frame, .x = args->input->x, .y = args->input->y) ||
                r2d->owed;
    unsigned int level = 0u;
    unsigned int index = 0u;
    const unsigned int hit = r2d_menus_hit(r2d, args->input, &level, &index);
    if (hit == WINDOW_HIT_MENU_TITLE)
    {
        menus_title_move(&(MenusCfg){.at = index});
        menus_placed(r2d);
    }
    else if (hit == WINDOW_HIT_MENU_ROW)
    {
        menus_row_move(&(MenusCfg){.level = level, .at = index});
        menus_placed(r2d);
    }
}

static int r2d_menus_wheeled(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    if (EMBED_CALL(window_menubar_glyphs_frame_x.wheel, WindowMenubarGlyphsFrameXCfg, .menubar = &r2d->menubar,
                   .frame = &r2d->frame, .x = input->x, .y = input->y, .rows = input->rows))
    {
        r2d->owed = 1;
        return 1;
    }
    menus_shut(r2d);
    return 0;
}

static int r2d_menus_keyed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    CommandLineItem chosen;
    int chose = 0;
    if (!command_line_menus_key(&(MenusCfg){.name = args->text, .chosen = &chosen, .chose = &chose}))
    {
        return 0;
    }
    menus_placed(r2d);
    if (chose)
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = chosen.command, .asking = 1);
    }
    return 1;
}

static void r2d_menus_ticked(const R2dCfg *args)
{
    if (menus_rest())
    {
        menus_placed(args->r2d);
    }
}

// The toolbar of r2d, a row under the titles of the bar. Play, Pause and Step stand at its middle, as in
// the Unity editor. The row is that of the reader's toolbar of tab, and the shape copies its drawing
// (ui/gui/src/reader_bar.c).
//
// Each button runs its command of the menus. Play and Pause are lit while they are on, and a button of no use now shows
// faded. A game plays its world, and a skeleton plays its animation. A pause of a skeleton keeps the way that the
// animation went, and the pause taken off goes on that way

static int r2d_toolbar_pressed(const R2dCfg *args)
{
    const unsigned int at = r2d_toolbar_hit(args->r2d, args->input);
    if ((at == TOOLBAR_BUTTONS) || (args->input->button != BUTTON_LEFT))
    {
        return at < TOOLBAR_BUTTONS;
    }
    if (!EMBED_CALL(r2d_toolbar_off, R2dReadCfg, .r2d = args->r2d, .text = r2d_toolbar_entry(at)->command))
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = args->r2d, .text = r2d_toolbar_entry(at)->command,
                         .asking = 1);
    }
    return 1;
}

static void r2d_toolbar_moved(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const unsigned int at = (args->input != NULL) ? r2d_toolbar_hit(r2d, args->input) : TOOLBAR_BUTTONS;
    r2d->owed = (at != r2d->toolbar_pointed) || r2d->owed;
    r2d->toolbar_pointed = at;
}

// The Play, the Pause or the Step of the animation of a skeleton. The foot shows in animate mode alone, and thus a play
// puts the editor in that mode
static void toolbar_skeleton_run(R2d *r2d, unsigned int at)
{
    const unsigned long long now_ms = clock_milliseconds();
    // two commands can come between two frames, and thus the code reads the state of the editor here again
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .key = NULL, .shown_out = &r2d->shown);
    const int way = r2d->shown.playing;
    const int held = r2d->paused_way;
    if (at == TOOLBAR_PLAY)
    {
        r2d->paused_way = 0;
        if (held == 0)
        {
            EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
            // a play that goes backward ends as one that goes forward does
            (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg,
                             .control = (way < 0) ? R2D_SKELETON_EDITOR_REVERSE : R2D_SKELETON_EDITOR_PLAY,
                             .now_ms = now_ms);
        }
    }
    else if (at == TOOLBAR_STEP)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_NEXT,
                         .now_ms = now_ms);
        r2d->paused_way = (way != 0) ? way : held;
    }
    else if ((way != 0) || (held != 0))
    {
        const int turned = (way != 0) ? way : held;
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg,
                         .control = (turned < 0) ? R2D_SKELETON_EDITOR_REVERSE : R2D_SKELETON_EDITOR_PLAY,
                         .now_ms = now_ms);
        r2d->paused_way = (way != 0) ? way : 0;
    }
}

static int r2d_toolbar_run(const R2dCfg *args)
{
    const unsigned int at = r2d_toolbar_place(args->text);
    if (at == TOOLBAR_BUTTONS)
    {
        return 0;
    }
    if (!args->r2d->game)
    {
        toolbar_skeleton_run(args->r2d, at);
    }
    else if (at == TOOLBAR_PLAY)
    {
        EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = NULL);
        EMBED_CALL(gameview_play.turned, GameviewPlayCfg, .name = NULL);
    }
    else if (at == TOOLBAR_PAUSE)
    {
        EMBED_CALL(r2d_game_play.paused, R2dGameEditorCfg, .key = NULL);
    }
    else
    {
        EMBED_CALL(r2d_game_play.stepped, R2dGameEditorCfg, .key = NULL);
    }
    return 1;
}

static void r2d_toolbar_drawn(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const WindowFrame *const frame = &r2d->frame;
    const Palette *const palette = r2d->palette;
    // a play that another control starts ends the pause, and so does the setup mode
    r2d->paused_way =
        ((r2d->shown.playing != 0) || (r2d->shown.mode != R2D_SKELETON_EDITOR_ANIMATE)) ? 0 : r2d->paused_way;
    const unsigned int radius =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 4, .scale = frame->scale);
    const unsigned int icon_side = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                            .pixels = R2D_TOOLBAR_ICON, .scale = frame->scale);
    for (unsigned int at = 0u; at < TOOLBAR_BUTTONS; at += 1u)
    {
        const Rect button = r2d_toolbar_button(frame, at);
        const int off = EMBED_CALL(r2d_toolbar_off, R2dReadCfg, .r2d = r2d, .text = r2d_toolbar_entry(at)->command);
        const int lit = r2d_toolbar_lit(r2d, at);
        const int pointed = !off && (r2d->toolbar_pointed == at);
        if (lit || pointed)
        {
            // no corner's bit rounds all four
            EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = r2d->raster, .rect = button,
                       .radius = radius, .color = lit ? palette->signal : palette->top_menu_title_hover, .corners = 0u);
        }
        const RasterMask *const mask_bits =
            EMBED_CALL(window_icons.icon, IconsCfg, .name = r2d_toolbar_entry(at)->icon, .size = icon_side,
                       .stroke = ICON_STROKE * (float)icon_side / ICON_UNITS);
        if (mask_bits != NULL)
        {
            const Color drawn = lit ? palette->well : (pointed ? palette->top_menu_bright : palette->top_menu_text);
            // the icon's side is far inside what an int represents
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = r2d->raster, .mask_bits = mask_bits,
                       .x = button.x + ((button.width - (int)icon_side) / 2),
                       .y = button.y + ((button.height - (int)icon_side) / 2), .color = off ? palette->text_3 : drawn,
                       .clip = button);
        }
    }
}

// The tools of the strip of r2d (r2d.c draws the strip). Each tool runs its command of the
// menus, as a key or the door runs it. The strip holds the tools of the editor that takes the file.
//
// For a skeleton, Setup and Animate set the mode of the editor, and the tool of the mode is lit. Dopesheet and Graph
// set the view at the foot, and the tool of that view is lit. Play starts and stops the play, and its tool is lit while
// the animation plays. Preview and Weights open and close the two floating panes of the editor. Preferences, at the
// foot of the strip, opens and closes the window of Preferences. The tool of each is lit while it is open.
//
// For a game, one tool opens and closes the light batches of the frame, and one the 2D profiler. Preferences is at the
// foot of the strip there too. Each is lit while its own is open

static void r2d_tool_used(const R2dCfg *args)
{
    if (args->at == (args->r2d->game ? R2D_GAME_TOOL_PREFERENCES : R2D_TOOL_PREFERENCES))
    {
        r2d_preferences_toggled(args);
    }
    else if (!args->r2d->game)
    {
        r2d_tools_skeleton_used(args->at);
    }
    else if (args->at == R2D_GAME_TOOL_BATCHING)
    {
        EMBED_CALL(r2d_game_editor.batched, R2dGameEditorCfg, .key = NULL);
    }
    else if (args->at == R2D_GAME_TOOL_PROFILER)
    {
        EMBED_CALL(r2d_game_editor.profiled, R2dGameEditorCfg, .key = NULL);
    }
}

static void r2d_tools_lit(const R2dCfg *args)
{
    SideMenu *const strip = &args->r2d->chrome.side_menu;
    const R2dToolsLit lit = r2d_tools_lit_of(args->r2d);
    strip->panes->collapsed = 0;
    strip->panes->displayed = lit.displayed;
    strip->panes->foot = lit.foot;
    strip->panes->right = lit.right;
    strip->window_lit = lit.window_lit;
}

// The commands of the Help menu of r2d. Keyboard Shortcuts opens Preferences at its shortcuts. Report Issue
// opens the page of a new issue in the browser. Show Release Notes opens the notes of this release in the window of
// tab. About puts the name and the version of r2d into the Console

#define R2D_COMMAND_KEYS "r2d-keys"
#define R2D_COMMAND_REPORT "report-issue"
#define R2D_COMMAND_NOTES "show-release-notes"
#define R2D_COMMAND_ABOUT "about"

// the name and the version of r2d, as About shows them
static const char s_about[] = "r2d " VERSION;

// Preferences on show at its shortcuts. Where it is open already, it stays open and shows them
static void help_keys_shown(const R2dCfg *args)
{
    WindowPreferences *const preferences = &args->r2d->preferences_view.preferences;
    if (!preferences->displayed)
    {
        r2d_preferences_toggled(args);
    }
    preferences->section = WINDOW_PREFERENCES_SHORTCUTS;
    window_preferences_shown(&(WindowPreferencesSizeCfg){.preferences = preferences});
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
    const Report report = {"ui", "", "", "", "", "r2d"};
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
        !EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path,
                    .bytes = (const char *)bundled_release_notes(), .size = bundled_release_notes_size(), .fresh = 1))
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = args->r2d,
                          .text = command_line_message("help.release-notes-not-written")) == 0;
    }
    return EMBED_CALL(r2d_mount_opened, R2dCfg, .r2d = args->r2d, .text = path);
}

static int r2d_help_run(const R2dCfg *args)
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

// Import Spine Skeleton, the command `import-spine <json|skel>...` of r2d. Each word is the path of the
// JSON or the binary of a skeleton of Spine, from the top of the tree. The files import in the order of the words
// (r2d_import_file.c). Then r2d starts on the first skeleton that went, as tab starts it (ui/gui/src/window.c).
//
// A person who chooses the command with no path chooses the file in the picker of the system. The picker is a job on a
// worker, and the window answers while it is open.
//
// Here too is the open of a file from the tree, in an r2d of its own or in the window of tab

// the command of Import Spine Skeleton in the menus
#define R2D_COMMAND_IMPORT "import-spine"

// The one picker of the program: the path that the person chose, and whether the person chose one. Then come whether
// the window waits for the picker, and the ticket of its job. The window reads the path after that ticket ends
typedef struct
{
    char path[PATH_MAX_LEN];
    int chosen;
    int open;
    embed_u32 ticket;
} R2dPick;

static R2dPick s_pick;

// The command `command` of the File menu of tab run on the path `path`. The request goes to the other windows of the
// tree, as this thread answers the door of r2d. Where no window of tab is open on the tree, tab starts and runs the
// command itself. 1, or 0 with the reason shown
static int r2d_tab_asked(R2d *r2d, const char *command, const char *path)
{
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    ReachAnswer answer = {0, {'\0'}, 0};
    const char *const words[1u] = {path};
    const int asked = EMBED_CALL(reach_menu.request, ReachMenuCfg, .root = r2d->root, .err_msg = &why, .menu = "file",
                                 .command = command, .request = words, .count = 1u, .answer = &answer, .others = 1);
    (void)mmgr_line_finish(&why);
    const int closed = (asked < 0) || answer.other;
    if (((asked == 1) && (answer.done != 0)) || (closed && r2d_tab_started(r2d->root, command, path)))
    {
        return 1;
    }
    // where tab did not start, the reason is that of this program, and no window gave one
    const char *const cause = closed ? "" : (answer.text[0] != '\0') ? answer.text : reason;
    (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d,
                     .text = (cause[0] != '\0') ? cause : command_line_message("window-notice.cannot-open-file"));
    return 0;
}

int r2d_file_opened(const R2dCfg *args)
{
    R2d *const r2d = &s_r2d;
    if (r2d_path_ends(args->text, ".game") || r2d_path_ends(args->text, ".skeleton"))
    {
        return r2d_import_started(r2d->root, args->text) ||
               (EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d,
                           .text = command_line_message("window-notice.cannot-open-file")) == 0);
    }
    return r2d_tab_asked(r2d, "open-file", args->text);
}

static int r2d_mount_opened(const R2dCfg *args)
{
    return r2d_tab_asked(args->r2d, "add-file", args->text);
}

// the picker on its worker
static void r2d_import_picked(void *context)
{
    // Explicit cast reads the context as the picker that the job gave
    R2dPick *const pick = (R2dPick *)context;
    pick->chosen = EMBED_CALL(path_capacity_internal.file_pick, PathCapacityCtx, .path_out = pick->path,
                              .capacity_bytes = sizeof(pick->path), .type = PICK_FILE);
}

// the wake of the window after the picker. No wake comes where r2d ends first
static void r2d_import_woken(void *context)
{
    (void)context;
    r2d_export_woken();
}

static EmbedTicketRingSlot s_pick_jobs[1u << R2D_JOBS_SHIFT];
static JobWorkers s_pick_workers = JOB_WORKERS_INIT(r2d_job_ran, s_pick_jobs, R2D_JOBS_SHIFT);
static RingJob s_pick_work = {r2d_import_picked, &s_pick};
static RingJob s_pick_wakes = {r2d_import_woken, NULL};

// the picker of the system opened: 1, or 0 with the reason shown where one is open or none starts
static int r2d_import_asked(R2d *r2d)
{
    if (s_pick.open)
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d,
                          .text = command_line_message("window-runs.system-s-picker-open")) == 0;
    }
    if (job_workers_started(&s_pick_workers, 1u) == 0u)
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = command_line_message("dialog.picker-failed")) == 0;
    }
    s_pick.ticket = job_workers_push(&s_pick_workers, &s_pick_work);
    (void)job_workers_push(&s_pick_workers, &s_pick_wakes);
    s_pick.open = 1;
    return 1;
}

static void r2d_import_ticked(const R2dCfg *args)
{
    if (!s_pick.open || !ticket_order_done(&s_pick_workers.jobs, s_pick.ticket))
    {
        return;
    }
    char relative[PATH_MAX_LEN];
    char whole[PATH_MAX_LEN];
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea relative_line = mmgr_line_over(relative, sizeof(relative));
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    const int chosen = s_pick.chosen;
    if (chosen)
    {
        EMBED_CALL(servers_path_err_msg_internal.tree_path, ServersPathErrMsgCtx, .tree = args->r2d->root,
                   .path = s_pick.path, .out = &relative_line);
    }
    s_pick.open = 0;
    if (!chosen)
    {
        return;
    }
    const int fits = mmgr_line_finish(&relative_line) != 0ULL;
    if (!fits || !EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->r2d->root, .relative = relative,
                             .joined = whole, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = args->r2d, .text = reason);
        return;
    }
    const char *const words[1u] = {relative};
    (void)EMBED_CALL(r2d_import_run, R2dCfg, .r2d = args->r2d, .text = R2D_COMMAND_IMPORT, .words = words, .count = 1u);
}

static int r2d_import_run(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->text, .other = R2D_COMMAND_IMPORT, .cap = LABEL_MAX_LEN))
    {
        return REACH_NONE;
    }
    if ((args->count == 0u) && args->asking)
    {
        return r2d_import_asked(r2d);
    }
    if (args->count == 0u)
    {
        EMBED_CALL(r2d_said, R2dCfg, .text = command_line_message("r2d.import-spine-usage"));
        EMBED_CALL(r2d_said, R2dCfg, .text = "\n");
        return 0;
    }
    return EMBED_CALL(r2d_import_files, R2dCfg, .r2d = r2d, .words = args->words, .count = args->count);
}

// Preferences of r2d, the window that tab opens (ui/gui/src/preferences_view.c). Its rows come from
// the menu of settings in the catalog of r2d, and its settings are those of orior's folder. The settings under `spine`
// are the view settings of the skeleton editor.
//
// The window of Preferences is on the thread of the window of r2d. An event of that window changes the record and
// wakes the main window. The frame of the main window opens it, draws it and closes it. Thus no event of the window of
// Preferences closes that window.
//
// The system moves the focus while it opens or closes a window, and so it can call the main window inside that call.
// The frame of such a call leaves Preferences alone (preferences_turning)

// the view settings that orior's folder has, a bit for each that is on
static unsigned int s_spine_on = R2D_SKELETON_SETTINGS_FIRST;

// The keys of the sizes of the panels in orior's folder, in the order of R2D_PANEL_*, and the size of each that the
// folder has
static const char *const s_panel_keys[R2D_PANEL_SIZED] = {"r2d.hierarchy-width", "r2d.inspector-width",
                                                          "r2d.animation-height"};
static int s_panel_sizes[R2D_PANEL_SIZED] = {R2D_PANEL_HIERARCHY_WIDTH, R2D_PANEL_INSPECTOR_WIDTH,
                                             R2D_PANEL_FOOT_HEIGHT};

// the size of a panel taken from the setting `key`. 1 where the key names a panel, or 0
static int r2d_panel_applied(const char *key, const char *value)
{
    unsigned int at = 0u;
    while ((at < R2D_PANEL_SIZED) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = s_panel_keys[at], .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    if (at == R2D_PANEL_SIZED)
    {
        return 0;
    }
    const unsigned long long size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = 8ULL);
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = value, .at = 0ULL, .size = size, .end = &end);
    if ((size != 0ULL) && (size <= 5ULL) && (end == size))
    {
        // no more than five digits, far inside what an int represents
        EMBED_CALL(r2d_view_panels.size_set, R2dViewPanelsCfg, .at = at, .size = (int)number);
        s_panel_sizes[at] = EMBED_CALL(r2d_view_panels.size, R2dViewPanelsCfg, .at = at);
    }
    return 1;
}

static void r2d_preferences_panels_saved(void)
{
    for (unsigned int at = 0u; at < R2D_PANEL_SIZED; at += 1u)
    {
        const int size = EMBED_CALL(r2d_view_panels.size, R2dViewPanelsCfg, .at = at);
        if (size == s_panel_sizes[at])
        {
            continue;
        }
        char text[16];
        VerbaLinea value = {text, sizeof(text), 0ULL};
        // a size is at least the least side of a panel, and so not negative
        mmgr_line_decimal(&value, (unsigned long long)size, 1u);
        (void)mmgr_line_finish(&value);
        s_panel_sizes[at] = size;
        EMBED_CALL(window_preferences_view.setting_save, WindowPreferencesViewCfg, .key = s_panel_keys[at],
                   .value = text);
    }
}

#define R2D_PLAY_SHORTCUTS 2u
#define R2D_PLAY_STATES 3u
static const char *const s_play_keys[R2D_PLAY_STATES] = {"r2d.play-mode", "r2d.mute-audio", "r2d.unity-shortcuts"};
static const char *const s_play_values[R2D_PLAY_STATES][R2D_GAMEVIEW_PLAYS] = {
    {"focused", "maximized", "unfocused"}, {"false", "true", NULL}, {"false", "true", NULL}};
static unsigned int s_play_states[R2D_PLAY_STATES];

// The state of the play taken from the setting `key`. A value that the state does not have changes nothing. 1 where the
// key names a state, or 0
static int r2d_play_applied(const char *key, const char *value)
{
    unsigned int at = 0u;
    while ((at < R2D_PLAY_STATES) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = s_play_keys[at], .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    if (at == R2D_PLAY_STATES)
    {
        return 0;
    }
    for (unsigned int number = 0u; (number < R2D_GAMEVIEW_PLAYS) && (s_play_values[at][number] != NULL); number += 1u)
    {
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = value, .other = s_play_values[at][number],
                        .cap = LABEL_MAX_LEN))
        {
            continue;
        }
        s_play_states[at] = number;
        if (at == R2D_PLAY_MODE)
        {
            EMBED_CALL(gameview_play.moded, GameviewPlayCfg, .at = number);
        }
        else if (at == R2D_PLAY_MUTE)
        {
            EMBED_CALL(r2d_game_play.muted, R2dGameEditorCfg, .on = number != 0u);
        }
        else
        {
            EMBED_CALL(gameview_play.shortcuts, GameviewPlayCfg, .on = number != 0u);
        }
    }
    return 1;
}

// The number of the skeleton editor taken from the setting `key`. 1 where the key names one, or 0
static int r2d_number_applied(const char *key, const char *value)
{
    const unsigned int at = r2d_spine_number(key);
    if (at == R2D_SKELETON_SIZES)
    {
        return 0;
    }
    const unsigned long long size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = 8ULL);
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = value, .at = 0ULL, .size = size, .end = &end);
    if ((size != 0ULL) && (size <= 5ULL) && (end == size))
    {
        // no more than five digits, far inside an unsigned int
        EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = at, .value = (unsigned int)number);
    }
    return 1;
}

// The color of the background taken from the setting `key`. 1 where the key names one, or 0
static int r2d_ground_applied(const char *key, const char *value)
{
    const unsigned int at = r2d_spine_ground(key);
    if (at == R2D_SKELETON_GROUNDS)
    {
        return 0;
    }
    const unsigned long long size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = 16ULL);
    (void)EMBED_CALL(r2d_skeleton_ground.put, R2dSkeletonGroundCfg, .at = at, .text = value, .length = size);
    return 1;
}

static void r2d_preferences_play_saved(void)
{
    for (unsigned int at = 0u; at < R2D_PLAY_STATES; at += 1u)
    {
        const unsigned int number = r2d_play_state(at);
        if (number != s_play_states[at])
        {
            s_play_states[at] = number;
            EMBED_CALL(window_preferences_view.setting_save, WindowPreferencesViewCfg, .key = s_play_keys[at],
                       .value = s_play_values[at][number]);
        }
    }
    // a button of the skeleton editor can turn a view setting too, as Auto scroll does
    const unsigned int on = r2d_spine_states();
    for (unsigned int at = 0u; at < R2D_SKELETON_SETTINGS; at += 1u)
    {
        if ((((on ^ s_spine_on) >> at) & 1u) != 0u)
        {
            EMBED_CALL(window_preferences_view.setting_save, WindowPreferencesViewCfg, .key = r2d_spine_key(at),
                       .value = (((on >> at) & 1u) != 0u) ? "true" : "false");
        }
    }
    s_spine_on = on;
}

// the r2d of a call of Preferences
EMBED_INLINE R2d *r2d_of_preferences(const WindowPreferencesViewCfg *args)
{
    // Explicit cast reads the context as the state that r2d_preferences_begun gave
    return (R2d *)args->view->context;
}

// The opacities, less motion and the lattice taken from the settings. Where `on` is 1, a zoom or a color changed, and
// the frame lays out again. The shape copies window_settings_layout of tab (ui/gui/src/window.c)
static void r2d_preferences_layout(const WindowPreferencesViewCfg *args)
{
    R2d *const r2d = r2d_of_preferences(args);
    WindowPreferencesView *const view = args->view;
    EMBED_CALL(palette_own_bar_percent.opacity_layout, PaletteOwnBarPercentCfg, .own = &r2d->palette_own,
               .bar_percent = view->values.bar_percent, .editor_percent = view->values.editor_percent);
    EMBED_CALL(window_chrome.motion, WindowChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
               .palette = r2d->palette, .menubar = &r2d->menubar, .time_ms = clock_milliseconds());
    EMBED_CALL(window_preferences_view.paused, WindowPreferencesViewCfg,
               .on = !view->preferences.displayed || r2d->chrome.lattice_frozen);
    view->pending = 1;
    if ((r2d->frame.width != 0u) && args->on)
    {
        (void)EMBED_CALL(r2d_chrome_sized, R2dCfg, .r2d = r2d, .width = r2d->frame.width, .height = r2d->frame.height,
                         .scale = r2d->system_scale);
        EMBED_CALL(window_preferences_view.layout, WindowPreferencesViewCfg, .view = view);
    }
    r2d->owed = 1;
}

// The setting `key` taken: one that each program takes, or a view setting of the skeleton editor. A game shows no
// skeleton, and the setting then waits in orior's folder for the next skeleton
static void r2d_preferences_applied(const WindowPreferencesViewCfg *args)
{
    R2d *const r2d = r2d_of_preferences(args);
    if (EMBED_CALL(window_preferences_view.setting_apply, WindowPreferencesViewCfg, .view = args->view,
                   .key = args->key, .value = args->value))
    {
        EMBED_CALL(r2d_preferences_layout, WindowPreferencesViewCfg, .view = args->view, .on = 0);
        return;
    }
    if (r2d_panel_applied(args->key, args->value) || r2d_play_applied(args->key, args->value) ||
        r2d_number_applied(args->key, args->value) || r2d_ground_applied(args->key, args->value))
    {
        r2d->owed = 1;
        return;
    }
    const unsigned int at = r2d_spine_setting(args->key);
    if ((at < R2D_SKELETON_SETTINGS) && !r2d->game)
    {
        EMBED_CALL(
            r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = at,
            .on = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->value, .other = "true", .cap = LABEL_MAX_LEN));
        s_spine_on = r2d_spine_states();
        r2d->owed = 1;
    }
}

static int r2d_preferences_run(const WindowPreferencesViewCfg *args)
{
    return EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d_of_preferences(args), .text = args->name,
                      .words = args->words, .count = args->count) == 1;
}

static const WindowPreferencesProgram s_r2d_program = {
    .applied = r2d_preferences_applied,
    .run = r2d_preferences_run,
    .layout = r2d_preferences_layout,
    .switched = r2d_preferences_switched,
    .ranged = r2d_preferences_ranged,
    .command = R2D_COMMAND_PREFERENCES,
};

static int r2d_preferences_begun(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    WindowPreferencesView *const view = &r2d->preferences_view;
    view->palette_own = &r2d->palette_own;
    view->chrome = &r2d->chrome;
    view->program = &s_r2d_program;
    view->context = r2d;
    return EMBED_CALL(window_preferences_view.begin, WindowPreferencesViewCfg, .view = view);
}

static void r2d_preferences_read(const R2dCfg *args)
{
    WindowPreferencesView *const view = &args->r2d->preferences_view;
    char folder[PATH_MAX_LEN];
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
        EMBED_CALL(window_preferences_view.settings_read, WindowPreferencesViewCfg, .view = view, .entries = &entries);
        state_entries_release(&(StateEntriesCfg){.entries = &entries});
    }
    else
    {
        EMBED_CALL(window_preferences_view.settings_read, WindowPreferencesViewCfg, .view = view);
    }
    EMBED_CALL(r2d_preferences_layout, WindowPreferencesViewCfg, .view = view, .on = 1);
}

// the main window woken, whose frame draws Preferences or closes it
static void r2d_preferences_told(R2d *r2d)
{
    EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
}

static void r2d_preferences_sized(const EachWidthHeightScaleCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    EMBED_CALL(window_preferences_view.resize, WindowPreferencesViewCfg, .view = &r2d->preferences_view,
               .width = args->width, .height = args->height, .system_scale = args->scale);
    r2d_preferences_told(r2d);
}

static void r2d_preferences_input(const EachInputCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    EMBED_CALL(window_preferences_view.input, WindowPreferencesViewCfg, .view = &r2d->preferences_view,
               .input = args->input);
    // the outline of the main window follows the focus
    r2d->owed = (args->input->type == INPUT_FOCUS) || r2d->owed;
    EMBED_CALL(r2d_pointer_sent, R2dCfg, .r2d = r2d);
    r2d_preferences_told(r2d);
}

static void r2d_preferences_closing(void *context)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)context;
    if (r2d->preferences_view.preferences.displayed)
    {
        EMBED_CALL(window_preferences_view.toggle, WindowPreferencesViewCfg, .view = &r2d->preferences_view);
    }
    r2d_preferences_told(r2d);
}

static unsigned int r2d_preferences_hit(const EachInputCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    return EMBED_CALL(window_preferences_view.hit, WindowPreferencesViewCfg, .view = &r2d->preferences_view,
                      .input = args->input);
}

static void r2d_preferences_displayed(const CallbackCfgEachDisplayedCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    r2d->preferences_view.pending = 1;
    r2d_preferences_told(r2d);
}

// The window of Preferences opened in the middle of the main window. It has the size that its rows want, no taller than
// the main window. The shape copies main_preferences_open of tab (ui/gui/src/main.c). Where the system refuses it,
// r2d says the reason and Preferences closes
static void r2d_preferences_opened(R2d *r2d)
{
    static const SystemEvents s_events = {.sized = r2d_preferences_sized,
                                          .input = r2d_preferences_input,
                                          .woken = r2d_preferences_nothing,
                                          .closing = r2d_preferences_closing,
                                          .hit = r2d_preferences_hit,
                                          .displayed = r2d_preferences_displayed,
                                          .motion = r2d_preferences_nothing};
    WindowPreferencesView *const view = &r2d->preferences_view;
    WindowPosition over;
    EMBED_CALL(window_system_position.place, SystemPositionCfg, .system_read = r2d->system, .position_out = &over);
    unsigned int width = 0u;
    unsigned int wanted = 0u;
    EMBED_CALL(window_preferences_view.want, WindowPreferencesViewCfg, .view = view, .system_scale = r2d->system_scale,
               .width_out = &width, .height_out = &wanted);
    const unsigned int height = (wanted < over.height) ? wanted : over.height;
    const WindowPosition place = {r2d_middle_of(over.x, over.width, width), r2d_middle_of(over.y, over.height, height),
                                  width, height, 0};
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    r2d->preferences_turning = 1;
    r2d->preferences_system = EMBED_CALL(system_position_title.owner_open, SystemPositionTitleCfg, .owner = r2d->system,
                                         .place = &place, .title = command_line_message("menu.preferences"),
                                         .events = &s_events, .context = r2d, .err_msg = &why);
    r2d->preferences_turning = 0;
    if (r2d->preferences_system == NULL)
    {
        (void)mmgr_line_finish(&why);
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason);
        EMBED_CALL(window_preferences_view.toggle, WindowPreferencesViewCfg, .view = view);
        return;
    }
    EMBED_CALL(window_preferences_view.resize, WindowPreferencesViewCfg, .view = view, .width = width, .height = height,
               .system_scale =
                   EMBED_CALL(window_system_position.scale, SystemPositionCfg, .system_read = r2d->preferences_system));
}

// the window of Preferences closed where it is open, and its rasters given back
static void r2d_preferences_closed(R2d *r2d)
{
    if (r2d->preferences_system != NULL)
    {
        r2d->preferences_turning = 1;
        EMBED_CALL(system_table.close, SystemCfg, .system = r2d->preferences_system);
        EMBED_CALL(system_table.free, SystemCfg, .system = r2d->preferences_system);
        r2d->preferences_system = NULL;
        r2d->preferences_turning = 0;
        EMBED_CALL(window_preferences_view.given, WindowPreferencesViewCfg, .view = &r2d->preferences_view);
        // the main window has the focus again, and its outline is lit
        r2d->owed = 1;
    }
}

static void r2d_preferences_toggled(const R2dCfg *args)
{
    WindowPreferencesView *const view = &args->r2d->preferences_view;
    EMBED_CALL(window_preferences_view.toggle, WindowPreferencesViewCfg, .view = view);
    // Preferences opened lists its rows from the settings as they are, which another program can write
    char folder[PATH_MAX_LEN];
    if (view->preferences.displayed && EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        StateEntries fresh = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
        EMBED_CALL(window_preferences_view.rows_read, WindowPreferencesViewCfg, .view = view, .entries = &fresh);
        state_entries_release(&(StateEntriesCfg){.entries = &fresh});
    }
    args->r2d->owed = 1;
}

static void r2d_preferences_framed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    WindowPreferencesView *const view = &r2d->preferences_view;
    if (r2d->preferences_turning)
    {
        return;
    }
    if (!view->preferences.displayed)
    {
        r2d_preferences_closed(r2d);
        return;
    }
    if (r2d->preferences_system == NULL)
    {
        r2d_preferences_opened(r2d);
    }
    if (r2d->preferences_system == NULL)
    {
        return;
    }
    EMBED_CALL(window_preferences_view.shown, WindowPreferencesViewCfg, .view = view);
    EMBED_CALL(window_preferences_view.tick, WindowPreferencesViewCfg, .view = view);
    const Raster *const raster = EMBED_CALL(window_preferences_view.raster, WindowPreferencesViewCfg);
    if (view->pending && (raster->pixels != NULL))
    {
        EMBED_CALL(window_preferences_view.draw, WindowPreferencesViewCfg, .view = view);
        EMBED_CALL(system_raster.present, SystemRasterCfg, .system = r2d->preferences_system, .raster = raster,
                   .border_active = r2d->palette->signal, .border_inactive = r2d->palette->line);
    }
}

static void r2d_preferences_ended(const R2dCfg *args)
{
    r2d_preferences_closed(args->r2d);
    EMBED_CALL(window_preferences_view.end, WindowPreferencesViewCfg, .view = &args->r2d->preferences_view);
}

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
    char key[PATH_MAX_LEN + sizeof(SCENE_KEY)];
    if (r2d_scene_keyed(r2d, key, sizeof(key), folder))
    {
        r2d_scene_put(folder, key);
        r2d->owed = 1;
    }
}

static void r2d_scene_ended(const R2dCfg *args)
{
    char reason[ERR_MSG_MAX_LEN];
    if (!r2d_scene_saved(args->r2d, reason, sizeof(reason)))
    {
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = args->r2d, .text = reason);
    }
}

// The pacer of r2d: a job on its worker for each wake of the window. While a part moves, an animation plays or a game
// plays, the job waits for the refresh. Else it waits for the next deadline of the chrome. The window pushes the next
// wait at the end of each frame

// the pause of the pacer where the system has no refresh to wait for
#define R2D_PAUSE_MS 16ULL

// A wait of the pacer: its word, R2D_PACER_*, and the generation of the wake that the window read before the push. Then
// come its ticket and whether the window pushed it
typedef struct
{
    embed_atomic_word_value word;
    unsigned int seen;
    embed_u32 ticket;
    int pushed;
} R2dPace;

// the wake that ends a wait for a deadline, where the window gives another one
static Wake s_pace_wake = WAKE_INIT;

static int r2d_pace_ran(void *job)
{
    // Explicit cast reads the job of the ring as the wait that the window pushed
    const R2dPace *const pace = (const R2dPace *)job;
    if (pace->word == R2D_PACER_REFRESH)
    {
        if (system_refresh_wait() == 0)
        {
            platform_paused(R2D_PAUSE_MS);
        }
    }
    else if (EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &s_pace_wake, .seen = pace->seen,
                        .milliseconds_u64 = pace->word - R2D_PACER_DELAYED))
    {
        // the window gave another deadline, or r2d ends
        return 1;
    }
    EMBED_CALL(system_table.wake, SystemCfg, .system = s_r2d.system);
    return 1;
}

// the waits of the pacer, one for each place of its ring, and the place of the last one
static R2dPace s_paces[1u << R2D_JOBS_SHIFT];
static unsigned int s_pace_last;
static EmbedTicketRingSlot s_pace_jobs[1u << R2D_JOBS_SHIFT];
static JobWorkers s_pace_workers = JOB_WORKERS_INIT(r2d_pace_ran, s_pace_jobs, R2D_JOBS_SHIFT);
static int s_pacer_runs;

static int r2d_pacer_begun(void)
{
    s_pacer_runs = job_workers_started(&s_pace_workers, 1u) != 0u;
    return s_pacer_runs;
}

static void r2d_pacer_ended(void)
{
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_pace_wake);
    if (s_paces[s_pace_last].pushed)
    {
        job_workers_waited(&s_pace_workers, s_paces[s_pace_last].ticket);
    }
}

static void r2d_pace_told(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const embed_atomic_word_value next = EMBED_CALL(r2d_chrome_paced, R2dReadCfg, .r2d = args->r2d);
    const R2dPace *const last = &s_paces[s_pace_last];
    const int waits = last->pushed && !ticket_order_done(&s_pace_workers.jobs, last->ticket);
    // with no worker, no job can run. A wait for the same word goes on
    if (!s_pacer_runs || (waits && (next == r2d->paced)))
    {
        return;
    }
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_pace_wake);
    r2d->paced = next;
    if (next == R2D_PACER_STILL)
    {
        return;
    }
    s_pace_last = (s_pace_last + 1u) % (1u << R2D_JOBS_SHIFT);
    R2dPace *const pace = &s_paces[s_pace_last];
    if (pace->pushed)
    {
        // the wait that had this place a lap ago reads it until its end
        job_workers_waited(&s_pace_workers, pace->ticket);
    }
    pace->word = next;
    pace->seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_pace_wake);
    pace->ticket = job_workers_push(&s_pace_workers, pace);
    pace->pushed = 1;
}
