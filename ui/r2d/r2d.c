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
// game compositor (includes/reddo/reddo2d/game_compositor/main.c)
#include "r2d.h"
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
#include "../../includes/window/controls.h"
#include "../../includes/window/frame.h"
#include "../../includes/window/glyphs.h"
#include "../../includes/window/icons.h"
#include "../../includes/window/input_event.h"
#include "../../includes/window/lights.h"
#include "../../includes/window/palette.h"
#include "../../includes/window/pointer.h"
#include "../../includes/window/system.h"
#include "../../includes/window/tip.h"
#include "../../includes/window/work.h"
#include "../cli/src/editor/files.h"
#include "../gui/src/chrome.h"
#include "../gui/src/faces.h"
#include "../gui/src/menubar.h"
#include "../gui/src/pages.h"
#include "../gui/src/preferences_view.h"
#include "../gui/src/reader_bar.h"
#include "../gui/src/statusbar.h"
#include "../gui/src/thread.h"
#include "../gui/src/window_ground.h"
#include "console.h"
#include "game/game_camera.h"
#include "game/game_editor.h"
#include "game/game_state.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "view/gameview.h"
#include "view/gameview_play.h"
#include "view/projectview.h"
#include "view/skeletonview.h"
#include "view/viewpanels.h"

// 1 where a menu of the bar or a popup menu has a row whose command is `text`, and else 0. A setting of Preferences is
// no command
static int r2d_command_named(const R2dCfg *args);
// 1 where the reader cannot choose `item` in r2d. No menu has it, or it works on the other kind of file.
// Else the selection of the game gives it no use
static int r2d_item_disabled(const CommandLineItem *item);
// the count of the titles that the bar shows given to the menus, after the titles took their places
static void r2d_menus_laid(const R2dCfg *args);
// each open menu closed
static void r2d_menus_closed(const R2dCfg *args);
// The rectangles of the titles and of the open menus into `rects_out`, sized for R2D_HIT_CLIENTS. The caption gives
// way to them. The answer is their count
static unsigned int r2d_menus_clients(const R2dCfg *args);
// 1 where the place of `input` is on a title or on an open menu, and else 0
static int r2d_menus_holds(const R2dCfg *args);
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

// 1 where the command `text` is of no use now, and else 0. Step needs a game that plays, or the animate mode of a
// skeleton. Pause needs the play of a skeleton. No command of the other type of file is of use
static int r2d_toolbar_off(const R2dCfg *args);
// 1 where the place of `input` is on a button of the toolbar, and else 0
static int r2d_toolbar_holds(const R2dCfg *args);
// the press `input` on a button of the toolbar, which runs its command. 1 where a button took it
static int r2d_toolbar_pressed(const R2dCfg *args);
// the button under the move `input` marked, and none for a NULL input
static void r2d_toolbar_moved(const R2dCfg *args);
// The label of the button at the place of `input`, with its rectangle in `rects_out` and its command in `command_out`.
// NULL where no button is there
static const char *r2d_toolbar_tip(const R2dCfg *args);
// the command `text` run where it is one of the toolbar: 1, and else 0
static int r2d_toolbar_run(const R2dCfg *args);
// the buttons of the toolbar drawn, after a read of the state `shown` of the skeleton editor
static void r2d_toolbar_drawn(const R2dCfg *args);
// The command `text` of the menus run with its `words`, as the strip, a key or the door gives it. Undo and redo
// step the undo of the view, and save writes the view to its file. A tool's command sets the mode, the view at the foot
// or the play, or opens and closes Preview or Preferences. Import Spine Skeleton imports the files that its words name.
// 1 where r2d ran it, 0 with the reason said where it refused it, and REACH_NONE where r2d has no such command
static int r2d_command_run(const R2dCfg *args);
// The tools of the strip: those of the game editor where the file of `r2d` is a .game, and else those of the skeleton
// editor
static const R2dToolSet *r2d_tool_set(const R2dCfg *args);
// the place among the tools of `r2d` of the tool whose command is `text`, their count where no tool has it
static unsigned int r2d_tool_of(const R2dCfg *args);
// 1 where `text` is the command of a tool of the other kind of file alone, and else 0
static int r2d_tool_foreign(const R2dCfg *args);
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
// The baker: it bakes the sheet of the skeleton for each count that the window asks for, and wakes the window. A new
// count or the end of r2d stops a bake before its next frame
static void r2d_baker(void *context);
// The call of the watch of the folder of the skeleton at a change, on the thread of the watch. The next frame asks the
// baker, which bakes where the art changed
static void r2d_art_changed(void);
// The frame of the window: the baker asked for the sheet where the text changed, the editor stepped, and the chrome
// ticked. Where the window owes a frame, the chrome and the view drawn and the raster shown. Then the pacer told the
// next deadline
static void r2d_framed(const R2dCfg *args);
// the pacer, which wakes the window at each deadline that the window gives it, until r2d ends
static void r2d_paced(void *context);
// the word of the pacer for the next wake: each refresh, a wait to the next deadline, or still
static embed_atomic_word_value r2d_chrome_paced(const R2dCfg *args);
// the pacer told the word of the next wake, where the word changed and r2d does not end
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
// the state of the Scene saved in orior's folder, before the editor closes the game
static void r2d_scene_ended(const R2dCfg *args);
// the time of the next frame of Preferences, 0 where none is due
static unsigned long long r2d_preferences_deadline_ms(const R2dCfg *args);
// the window of Preferences closed, and its lattice and rasters let go
static void r2d_preferences_ended(const R2dCfg *args);

// the one r2d of the program
static R2d s_r2d;

// the events of the window of r2d
static const SystemEvents s_r2d_events;

// The message `id` said with the end of a line
static void r2d_message_said(const char *id)
{
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea said = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&said, command_line_message(id));
    mmgr_line_ch(&said, '\n');
    (void)mmgr_line_finish(&said);
    EMBED_CALL(r2d_said, R2dCfg, .text = text);
}

// The setting `name` read into `value`, sized for `capacity`. 1, or 0 where the setting is not there or is empty
static int r2d_setting_read(const char *name, char *value, size_t capacity)
{
    return EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = name, .value_out = value,
                      .capacity = capacity) &&
           (value[0] != '\0');
}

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
    if (!EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = gui_block_pages(), .width = r2d->monitor_width,
                    .height = r2d->monitor_height))
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = command_line_message("r2d.block-not-there")) == 0;
    }
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &r2d->glyphs, .faces = gui_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &r2d->icons);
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
    if (EMBED_CALL(reddo_icon.window, ReddoIconCfg, .title = &title, .taskbar = &taskbar, .owner = g_r2d_owner))
    {
        EMBED_CALL(system_title_icon.icon, SystemTitleIconCfg, .system = r2d->system, .title_icon = &title,
                   .taskbar_icon = &taskbar);
        g_platform_guard->buf_release(title.pixels, g_r2d_owner);
    }
    // the system's wish for less motion, as the window opens
    r2d->chrome.motion_system =
        EMBED_CALL(window_system_position.motion_reduce, SystemPositionCfg, .system_read = r2d->system);
    EMBED_CALL(gui_chrome.motion, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame, .palette = r2d->palette,
               .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .time_ms = clock_milliseconds());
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
    if (!r2d->game && !platform_worker_started(&r2d->baker, r2d_baker, r2d))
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
    const int paced = platform_worker_started(&r2d->pacer, r2d_paced, r2d);
    // The first frame, as tab draws it before its run (ui/gui/src/main.c). The size of the window came before the view
    // opened, and that frame did not draw. No wake comes before an input
    EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
    EMBED_CALL(system_table.run, SystemCfg, .system = r2d->system);
    if (watched)
    {
        folder_watch_stop();
    }
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->paced, .value = R2D_PACER_ENDED);
    embed_word_wake(&(EmbedWordWakeCfg){.word = &r2d->paced});
    if (paced)
    {
        platform_worker_joined(&r2d->pacer);
    }
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->baked, .value = R2D_BAKER_ENDED);
    embed_word_wake(&(EmbedWordWakeCfg){.word = &r2d->baked});
    // a worker that did not start is no wait
    platform_worker_joined(&r2d->baker);
    return 1;
}

// Each part given back that the start took, in the opposite order
static void r2d_given(R2d *r2d)
{
    // no paint of the lattice wakes the window from here on
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->paced, .value = R2D_PACER_ENDED);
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
    EMBED_CALL(window_glyphs.free, GlyphsCfg, .glyphs = &r2d->glyphs);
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
// baker bakes on a thread of its own, and the editor shows the last sheet until the new one is there. Then the frame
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

// the window woken to show the setup pose, which the bake puts before the whole sheet
static void r2d_bake_put(void)
{
    EMBED_CALL(system_table.wake, SystemCfg, .system = s_r2d.system);
}

// The whole text of the view baked into its sheet, inside the call that reads the text. The bake reads the whole
// path, and the editor reads the sheet at that path
static void r2d_text_baked(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the count that the baker gave
    const embed_atomic_word_value *const run = (const embed_atomic_word_value *)args->context;
    const R2d *const r2d = &s_r2d;
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .root = r2d->root, .path = r2d->path, .text = args->text,
               .size = args->length, .run = *run, .stopped = r2d_bake_stopped, .put = r2d_bake_put);
}

static void r2d_baker(void *context)
{
    // Explicit cast reads the context as the state that the start gave
    R2d *const r2d = (R2d *)context;
    embed_atomic_word_value done = 0u;
    for (;;)
    {
        embed_atomic_word_value asked =
            EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->baked);
        if (asked == R2D_BAKER_ENDED)
        {
            return;
        }
        if (asked == done)
        {
            (void)embed_word_wait(
                &(EmbedWordWaitCfg){.word = &r2d->baked, .old_value = asked, .nanoseconds = EMBED_WAIT_INFINITE});
            continue;
        }
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = r2d->view_key, .each = r2d_text_baked,
                         .context = &asked);
        done = asked;
        EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
    }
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
// text and art as the last bake read them bake no more (servers_sheets_bake.c)
static void r2d_sheet_baked(R2d *r2d)
{
    DocumentMarks marks;
    const embed_atomic_word_value art =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->art_changed);
    if (!document_marks(r2d->view_key, &marks) || ((marks.serial == r2d->baked_serial) && (art == r2d->art_baked)))
    {
        return;
    }
    r2d->baked_serial = marks.serial;
    r2d->art_baked = art;
    r2d->bakes += 1ULL;
    // Explicit cast takes the count of the bakes as a word, which no run of r2d fills
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->baked,
               .value = (embed_atomic_word_value)r2d->bakes);
    embed_word_wake(&(EmbedWordWakeCfg){.word = &r2d->baked});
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
    if (!r2d->chrome.wordmark.exists)
    {
        EMBED_CALL(window_work.draw, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame, .raster = r2d->raster,
                   .glyphs = &r2d->glyphs, .icons = &r2d->icons, .palette = r2d->palette);
    }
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
        EMBED_CALL(r2d_skeleton_editor.shown, R2dSkeletonEditorCfg, .key = r2d->view_key, .root = NULL,
                   .path = r2d->path);
        r2d->owed = EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = r2d->view_key,
                               .now_ms = clock_milliseconds()) ||
                    r2d->owed;
        // a drag in the tree goes on while its pointer stands still
        int x = 0;
        int y = 0;
        if ((r2d->held == R2D_HELD_LEFT) && r2d_skeletonview_drag_due(&x, &y))
        {
            (void)EMBED_CALL(window_work.moved, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                             .glyphs = &r2d->glyphs, .x = x, .y = y);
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

// The presses in a row counted at the press `input`. A press within the time of a double press of the last, and near
// its place, counts up. Each other press counts 1. The count copies the one of tab (ui/gui/src/window_internal.h)
static void r2d_clicks_counted(R2d *r2d, const Input *input)
{
    const unsigned long long now_ms = clock_milliseconds();
    const int adjacent =
        ((input->x - r2d->clicked_x) <= R2D_CLICK_ADJACENT) && ((r2d->clicked_x - input->x) <= R2D_CLICK_ADJACENT) &&
        ((input->y - r2d->clicked_y) <= R2D_CLICK_ADJACENT) && ((r2d->clicked_y - input->y) <= R2D_CLICK_ADJACENT);
    r2d->clicks = ((now_ms <= r2d->double_click_deadline_ms) && adjacent) ? (r2d->clicks + 1u) : 1u;
    r2d->double_click_deadline_ms = now_ms + R2D_DOUBLE_CLICK_MS;
    r2d->clicked_x = input->x;
    r2d->clicked_y = input->y;
}

static void r2d_right_pressed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame,
                                          .glyphs = &r2d->glyphs, .x = input->x, .y = input->y);
    const unsigned int answer =
        EMBED_CALL(window_work.right_press, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                   .index = index, .x = input->x, .y = input->y, .mods = input->mods, .clicks = 1u);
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
                                          .glyphs = &r2d->glyphs, .x = input->x, .y = input->y);
    // a right press in a drag of the left button goes to the view, and the left button keeps its hold
    if ((r2d->held == R2D_HELD_LEFT) && (input->button == BUTTON_RIGHT) && !r2d->game && r2d_skeletonview_drag_held())
    {
        (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                         .glyphs = &r2d->glyphs, .index = index, .x = input->x, .y = input->y, .mods = input->mods,
                         .clicks = 1u);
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
        const unsigned int answer = EMBED_CALL(window_work.middle_press, WorkCfg, .work = &r2d->work,
                                               .frame = &r2d->frame, .glyphs = &r2d->glyphs, .index = index,
                                               .x = input->x, .y = input->y, .mods = input->mods, .clicks = 1u);
        r2d->held = (answer != WORK_PASSED) ? R2D_HELD_MIDDLE : R2D_HELD_NONE;
        return;
    }
    if ((input->button != BUTTON_LEFT) || (index == WORK_OUTSIDE))
    {
        return;
    }
    r2d_clicks_counted(r2d, input);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                     .index = index, .x = input->x, .y = input->y, .mods = input->mods, .clicks = r2d->clicks);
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
    EMBED_CALL(window_work.released, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
               .x = input->x, .y = input->y);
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
    const int asks = (input->type == INPUT_KEY) && (r2d->tip.label != NULL) &&
                     EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = input->name, .other = "F1", .cap = 8ULL);
    if (asks)
    {
        r2d->tip.due_ms = 0ULL;
        (void)EMBED_CALL(tip_time.tick, TipTimeCfg, .tip = &r2d->tip, .time_ms = clock_milliseconds());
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
            (void)EMBED_CALL(window_work.moved, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                             .glyphs = &r2d->glyphs, .x = input->x, .y = input->y, .mods = input->mods);
        }
        else
        {
            EMBED_CALL(r2d_menus_moved, R2dCfg, .r2d = r2d, .input = input);
            EMBED_CALL(window_work.pointed, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                       .x = input->x, .y = input->y, .mods = input->mods);
        }
    }
    else if (input->type == INPUT_LEFT)
    {
        EMBED_CALL(r2d_chrome_moved, R2dCfg, .r2d = r2d, .input = NULL);
        // a place off the window is on no part of the view
        EMBED_CALL(window_work.pointed, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                   .x = -1, .y = -1);
    }
    else if (input->type == INPUT_WHEEL)
    {
        if (!EMBED_CALL(r2d_menus_wheeled, R2dCfg, .r2d = r2d, .input = input))
        {
            (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                             .glyphs = &r2d->glyphs, .x = input->x, .y = input->y, .rows = input->rows,
                             .mods = input->mods);
        }
    }
    else if (input->type == INPUT_KEY)
    {
        const int answer = EMBED_CALL(r2d_menus_keyed, R2dCfg, .r2d = r2d, .text = input->name) ||
                           EMBED_CALL(window_work.key, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                                      .glyphs = &r2d->glyphs, .name = input->name);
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
            (void)EMBED_CALL(window_work.text, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                             .glyphs = &r2d->glyphs, .text = input->text, .length = input->size);
        }
    }
    else if (input->type == INPUT_FOCUS)
    {
        // the focus is on the main window, and not on Preferences
        r2d->preferences_view.preferences.focused = 0;
        // another program can change the files, and so the Project lists its folders again, as the Unity editor does
        cli_files_explorer_refresh();
        r2d->preferences_view.pending = 1;
    }
    else if (!r2d->game || (menus_levels() != 0u) || !EMBED_CALL(gameview_play.given, GameviewPlayCfg, .input = input))
    {
        // the next press in the viewport reads the keys that are down, and no frame changes before it
        r2d_skeletonview_camera_given(input);
        return;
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
    EMBED_CALL(gui_chrome.shown, GuiChromeCfg, .chrome = &r2d->chrome, .on = args->displayed,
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
    EMBED_CALL(gui_chrome.motion, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame, .palette = r2d->palette,
               .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .time_ms = clock_milliseconds());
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

// The chrome of r2d, on the thread of the window. R2d holds one GuiChrome, as tab does, and makes the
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

static const GuiStatusItem s_r2d_items[R2D_ITEMS] = {
    {"r2d.frame", GUI_STATUS_ITEM_HOST},
    {"r2d.animation", GUI_STATUS_ITEM_HOST},
};

// The end of a paint of the lattice wakes the window, until r2d ends. The grounds' thread calls it
static void r2d_ground_painted(void)
{
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_r2d.paced) != R2D_PACER_ENDED)
    {
        EMBED_CALL(system_table.wake, SystemCfg, .system = s_r2d.system);
    }
}

// The text of the item `item`: the active animation's name, or its frame on show and its count of frames. An item is
// empty in setup mode and where no animation is active
static void r2d_item_text(const GuiStatusbarCfg *args)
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
    const R2dToolSet *const set = r2d_tool_set(args);
    // the lights placed over the largest monitor, once: a size of the window moves no light
    EMBED_CALL(lights_table.display, LightsCfg, .width = r2d->monitor_width, .height = r2d->monitor_height);
    r2d->raster = &r2d->framebuffer.raster[0];
    if (!EMBED_CALL(gui_chrome.begin, GuiChromeCfg, .chrome = &r2d->chrome, .tools = set->tools,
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
    EMBED_CALL(wordmark_still_table.land, WordmarkStillCfg, .wordmark = &r2d->chrome.wordmark);
    r2d->frame.single_view = 1;
    // the row of the toolbar stands under the titles from the first size on
    r2d->frame.reader_bar_shown = 1;
    EMBED_CALL(r2d_toolbar_moved, R2dCfg, .r2d = r2d);
    r2d->frame.top_menu_tools_count = 0u;
    EMBED_CALL(gui_menubar.init, GuiMenubarCfg, .menubar = &r2d->menubar);
    EMBED_CALL(window_tip.init, TipCfg, .tip = &r2d->tip);
    EMBED_CALL(window_pointer.init, PointerCfg, .pointer = &r2d->pointer);
    // no shape is POINTER_SHAPES. Thus the first send carries the picture
    r2d->pointer_shape_sent = POINTER_SHAPES;
    r2d->pointer_shown_sent = 0;
    r2d->pointer_sent = NULL;
    gui_ground_waking(r2d_ground_painted);
    menus_answers(&(MenusOpenCfg){.disabled = r2d_item_disabled});
    return r2d_preferences_begun(args);
}

static void r2d_chrome_ended(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // no paint wakes the window as the chrome lets its rasters go
    gui_ground_waking(NULL);
    r2d_preferences_ended(args);
    EMBED_CALL(gui_chrome.end, GuiChromeCfg, .chrome = &r2d->chrome, .time_ms = clock_milliseconds());
    EMBED_CALL(framebuffer_rings.free, FramebufferRingsCfg, .framebuffer = &r2d->framebuffer);
    r2d->raster = NULL;
}

static int r2d_chrome_sized(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const int system_scale = (args->scale > 0) ? args->scale : SCALE_ONE;
    // the frame takes the scale of the system times the zoom of Preferences
    const int scale = EMBED_CALL(gui_preferences_view.scale, GuiPreferencesViewCfg, .view_read = &r2d->preferences_view,
                                 .system_scale = system_scale);
    // Every take of the size comes first, and nothing of the window changes before them. A size past the capacity of
    // the rasters, or a take that the block refuses, keeps the size that the window has
    if ((r2d->framebuffer.pages == NULL) &&
        !EMBED_CALL(block_framebuffer.init, BlockFramebufferCfg, .framebuffer = &r2d->framebuffer, .width = args->width,
                    .height = args->height))
    {
        return 0;
    }
    if (!EMBED_CALL(frame_buffer_framebuffer.fits, FramebufferCfg, .framebuffer_read = &r2d->framebuffer,
                    .width = args->width, .height = args->height))
    {
        return 0;
    }
    if (!EMBED_CALL(gui_chrome.taken, GuiChromeCfg, .chrome = &r2d->chrome, .width = args->width,
                    .height = args->height))
    {
        return 0;
    }
    EMBED_CALL(r2d_menus_closed, R2dCfg, .r2d = r2d);
    r2d->system_scale = system_scale;
    (void)EMBED_CALL(block_framebuffer.fit, BlockFramebufferCfg, .framebuffer = &r2d->framebuffer, .width = args->width,
                     .height = args->height);
    (void)EMBED_CALL(gui_chrome.resized, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                     .ground = &r2d->framebuffer.raster[FRAMEBUFFER_BACKGROUND],
                     .ground_next = &r2d->framebuffer.raster[FRAMEBUFFER_BACKGROUND_NEXT], .palette = r2d->palette,
                     .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .width = args->width, .height = args->height,
                     .scale = scale, .time_ms = clock_milliseconds());
    // the claim follows its switch, which is off
    (void)EMBED_CALL(gui_chrome.claim, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                     .palette = r2d->palette, .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .on = 1,
                     .time_ms = clock_milliseconds());
    EMBED_CALL(r2d_menus_laid, R2dCfg, .r2d = r2d);
    r2d->owed = 1;
    return 1;
}

static unsigned int r2d_chrome_hit(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    Rect client[R2D_HIT_CLIENTS];
    ViewHits hits = {.client = client,
                     .clients = EMBED_CALL(r2d_menus_clients, R2dCfg, .r2d = args->r2d, .rects_out = client)};
    // the row of the toolbar is the client's too, as in tab
    client[hits.clients] = r2d->frame.reader_bar;
    hits.clients += 1u;
    EMBED_CALL(gui_chrome.hits, GuiChromeCfg, .chrome_read = &r2d->chrome, .frame_read = &r2d->frame, .hits = &hits,
               .time_ms = clock_milliseconds());
    return EMBED_CALL(gui_chrome.hit_of, GuiChromeCfg, .hits_read = &hits, .x = args->input->x, .y = args->input->y);
}

// What the status bar shows: the name of the file, the last row of the Console and the items of r2d
static GuiStatus r2d_status(const R2d *r2d)
{
    const R2dConsoleRow *row = NULL;
    const unsigned int last = EMBED_CALL(r2d_console.last, R2dConsoleCfg, .at = 0u);
    const int filled = EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = last, .row_out = &row);
    return (GuiStatus){.path = r2d->relative,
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
    const GuiStatus status = r2d_status(r2d);
    return EMBED_CALL(gui_statusbar_x.hit, GuiStatusbarXCfg, .status = &status, .glyphs = &r2d->glyphs,
                      .icons = &r2d->icons, .frame = &r2d->frame, .x = input->x,
                      .y = input->y) == CLI_HIT_STATUS_NOTICE;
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
                                          .glyphs = &r2d->glyphs, .x = input->x, .y = input->y);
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
    if (EMBED_CALL(r2d_menus_holds, R2dCfg, .r2d = r2d, .input = input))
    {
        return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &r2d->pointer, .x = input->x,
                          .y = input->y, .shape = POINTER_ARROW, .shown = 1);
    }
    if (r2d_toolbar_holds(args))
    {
        return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &r2d->pointer, .x = input->x,
                          .y = input->y, .shape = POINTER_HAND, .shown = 1);
    }
    unsigned int shape = EMBED_CALL(gui_chrome.pointer_shape, GuiChromeCfg, .hit = r2d_chrome_hit(args));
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
    if (EMBED_CALL(gui_chrome.top_band, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                   .palette = r2d->palette, .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .x = input->x,
                   .y = input->y, .time_ms = clock_milliseconds()))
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
    (void)EMBED_CALL(gui_chrome.press, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame, .hit = hit,
                     .x = input->x, .y = input->y, .time_ms = clock_milliseconds());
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
    EMBED_CALL(gui_chrome.tool_press, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame, .at = (int)at,
               .time_ms = clock_milliseconds());
    const R2dToolSet *const set = r2d_tool_set(args);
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

// The view written to its file, as tab saves a tab (window.c). 1, or 0 with the reason said
static int r2d_view_saved(R2d *r2d)
{
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    if (!EMBED_CALL(view_save_table.save, ViewSaveCfg, .key = r2d->view_key, .full = r2d->path, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    return 1;
}

// a command that puts a panel on show: its command, whether the panel is one of the middle, and the place of the panel
typedef struct
{
    const char *command;
    int middle;
    unsigned int at;
} ChromePanel;

static const ChromePanel s_panels[] = {
    {R2D_COMMAND_CONSOLE, 0, R2D_FOOT_CONSOLE},
    {R2D_COMMAND_PROJECT, 0, R2D_FOOT_PROJECT},
    {R2D_COMMAND_SCENE, 1, R2D_MIDDLE_SCENE},
    {R2D_COMMAND_GAME, 1, R2D_MIDDLE_GAME},
};
#define CHROME_PANELS ((unsigned int)(sizeof(s_panels) / sizeof(s_panels[0])))

// the panel of the command `name` put on show. 1, or 0 where `name` is no such command
static int chrome_panel_run(const char *name)
{
    unsigned int at = 0u;
    while ((at < CHROME_PANELS) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = s_panels[at].command, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    if (at == CHROME_PANELS)
    {
        return 0;
    }
    if (s_panels[at].middle)
    {
        EMBED_CALL(r2d_view_panels.middled, R2dViewPanelsCfg, .at = s_panels[at].at);
        EMBED_CALL(gameview_play.focused, GameviewPlayCfg, .on = s_panels[at].at == R2D_MIDDLE_GAME);
    }
    else
    {
        EMBED_CALL(r2d_view_panels.footed, R2dViewPanelsCfg, .at = s_panels[at].at);
    }
    return 1;
}

// the command of each floating pane in the menu Window, in the order of R2D_SKELETON_PANE_*
static const char *const s_pane_commands[R2D_SKELETON_PANES] = {
    "r2d-preview",    "r2d-weights",  "r2d-mesh-tools", "r2d-animations", "r2d-skins",   "r2d-playback",
    "r2d-slot-color", "r2d-ghosting", "r2d-metrics",    "r2d-outline",    "r2d-timeline"};

// the pane whose command is `text`, R2D_SKELETON_PANES where no pane has it
static unsigned int panes_place(const char *text)
{
    unsigned int at = 0u;
    while ((at < R2D_SKELETON_PANES) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_pane_commands[at], .other = text, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

static int r2d_command_run(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const char *const name = args->text;
    if (!EMBED_CALL(r2d_command_named, R2dCfg, .text = name))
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
    // the skeleton view frames its selection with its key F (ui/r2d/view/skeletonview_keys.c)
    if ((r2d->work.open == r2d_skeletonview_work_table()) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = GAME_CAMERA_FRAME, .cap = LABEL_MAX_LEN))
    {
        return EMBED_CALL(window_work.key, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                          .name = "F") != (int)WORK_PASSED;
    }
    if (chrome_panel_run(name) || r2d_toolbar_run(args) ||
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
    const unsigned int pane = panes_place(name);
    if ((pane < R2D_SKELETON_PANES) && !r2d->game)
    {
        EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = pane);
        return 1;
    }
    const unsigned int at = r2d_tool_of(args);
    if (at == r2d_tool_set(args)->count)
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
    EMBED_CALL(gui_chrome.release, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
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
    r2d->owed =
        EMBED_CALL(tip_pointer.point, TipPointCfg, .tip = &r2d->tip, .label = NULL, .time_ms = clock_milliseconds()) ||
        r2d->owed;
}

// The tip for the pointer at x, y, as the tips of tab are (ui/gui/src/window.c). A tool of the strip shows the
// label and the keys of its command at the right of its button. A control shows its name over it, and the eye in the
// bar shows the name of the program over it. No tip shows elsewhere
static void r2d_tip_pointed(R2d *r2d, int x, int y)
{
    static const char *const s_control_labels[WINDOW_CONTROLS] = {"window.minimize", "window.maximize", "window.close"};
    const R2dToolSet *const set = EMBED_CALL(r2d_tool_set, R2dCfg, .r2d = r2d);
    const char *label = NULL;
    const char *keys = NULL;
    Rect anchor = {x, y, 1, 1};
    int beside = 0;
    unsigned int at = 0u;
    const unsigned int control = EMBED_CALL(window_controls.hit, ControlsCfg, .frame = &r2d->frame, .x = x, .y = y);
    const unsigned long long now_ms = clock_milliseconds();
    if (EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &r2d->chrome.side_menu,
                   .frame = &r2d->frame, .x = x, .y = y, .at_pointer = &at) &&
        (at < set->count))
    {
        CommandLineItem item;
        label = command_line_message(set->tools[at].label);
        keys = menus_named(&(MenusCfg){.name = set->tools[at].command, .item = &item}) ? item.keys : "";
        anchor = EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &r2d->chrome.side_menu,
                            .frame = &r2d->frame, .at = at);
        beside = 1;
    }
    else if (control < WINDOW_CONTROLS)
    {
        label = command_line_message(s_control_labels[control]);
        anchor = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = &r2d->frame, .which = control);
    }
    else if (EMBED_CALL(wordmark_frame.holds, WordmarkFrameCfg, .wordmark_read = &r2d->chrome.wordmark,
                        .frame = &r2d->frame, .x = x, .y = y, .now_ms = now_ms))
    {
        label = "orior";
        anchor = EMBED_CALL(wordmark_frame.logo_square, WordmarkFrameCfg, .frame = &r2d->frame, .now_ms = now_ms);
    }
    else
    {
        const char *command = NULL;
        const Input place = {.type = INPUT_MOVED, .x = x, .y = y};
        CommandLineItem item;
        label = EMBED_CALL(r2d_toolbar_tip, R2dCfg, .r2d = r2d, .input = &place, .rects_out = &anchor,
                           .command_out = &command);
        keys = ((command != NULL) && menus_named(&(MenusCfg){.name = command, .item = &item})) ? item.keys : NULL;
    }
    r2d->owed = EMBED_CALL(tip_pointer.point, TipPointCfg, .tip = &r2d->tip, .label = label, .keys = keys,
                           .anchor = anchor, .beside = beside, .time_ms = now_ms) ||
                r2d->owed;
}

static void r2d_chrome_moved(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    r2d_toolbar_moved(args);
    if (args->input == NULL)
    {
        EMBED_CALL(r2d_chrome_tip_cleared, R2dCfg, .r2d = r2d);
        EMBED_CALL(gui_chrome.leave, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
                   .time_ms = clock_milliseconds());
        r2d->owed = 1;
        return;
    }
    const unsigned int bits =
        EMBED_CALL(gui_chrome.move, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame, .palette = r2d->palette,
                   .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .menu_open = menus_levels() > 0u,
                   .x = args->input->x, .y = args->input->y, .time_ms = clock_milliseconds());
    r2d->owed = ((bits & GUI_CHROME_OWED) != 0u) || r2d->owed;
    // a menu that is open, or a title, has no tip
    if ((menus_levels() != 0u) || EMBED_CALL(r2d_menus_holds, R2dCfg, .r2d = r2d, .input = args->input))
    {
        EMBED_CALL(r2d_chrome_tip_cleared, R2dCfg, .r2d = r2d);
        return;
    }
    r2d_tip_pointed(r2d, args->input->x, args->input->y);
}

// 1 where a rest of the pointer shows a tip: Tooltips of the settings of Spine is on
static int r2d_tips_rest(void)
{
    return EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TOOLTIPS);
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
    r2d->owed = EMBED_CALL(gui_ground.shown, GuiGroundCfg, .ground = &r2d->chrome.background_fill) || r2d->owed;
    const unsigned int bits =
        EMBED_CALL(gui_chrome.tick, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                   .icons = &r2d->icons, .palette = r2d->palette, .menubar = &r2d->menubar, .buttons_more_read = NULL,
                   .menu_open = menus_levels() > 0u, .time_ms = clock_milliseconds());
    r2d->owed = ((bits & GUI_CHROME_OWED) != 0u) || r2d->owed;
    // with Tooltips off, F1 alone shows the tip
    r2d->owed =
        (r2d_tips_rest() && EMBED_CALL(tip_time.tick, TipTimeCfg, .tip = &r2d->tip, .time_ms = clock_milliseconds())) ||
        r2d->owed;
}

static void r2d_chrome_ground(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const unsigned long long now_ms = clock_milliseconds();
    (void)EMBED_CALL(gui_chrome.ground, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
                     .palette = r2d->palette, .raster = r2d->raster, .time_ms = now_ms);
    EMBED_CALL(gui_chrome.panes, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .palette = r2d->palette, .raster = r2d->raster, .time_ms = now_ms);
}

static void r2d_chrome_parts(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    r2d_tools_lit(args);
    const GuiStatus status = r2d_status(r2d);
    const unsigned long long now_ms = clock_milliseconds();
    EMBED_CALL(gui_chrome.parts, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .palette = r2d->palette, .raster = r2d->raster, .glyphs = &r2d->glyphs, .icons = &r2d->icons,
               .title = r2d->title, .top_tools = NULL, .marked = TOP_MENU_TOOL_NONE,
               .focused = !(r2d->preferences_view.preferences.displayed && r2d->preferences_view.preferences.focused),
               .status = &status, .time_ms = now_ms);
    EMBED_CALL(gui_menubar_glyphs_frame.titles_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &r2d->menubar,
               .raster = r2d->raster, .glyphs = &r2d->glyphs, .palette = r2d->palette, .frame = &r2d->frame);
    r2d_toolbar_drawn(args);
    EMBED_CALL(gui_chrome.wordmark, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .palette = r2d->palette, .raster = r2d->raster, .glyphs = &r2d->glyphs, .icons = &r2d->icons,
               .time_ms = now_ms);
    // the open menus go over every part, and the tip over them
    EMBED_CALL(gui_menubar_glyphs_frame.menus_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &r2d->menubar,
               .raster = r2d->raster, .glyphs = &r2d->glyphs, .palette = r2d->palette, .frame = &r2d->frame);
    // the frame's size is pixels, well inside an int
    EMBED_CALL(tip_raster.draw, TipRasterCfg, .tip = &r2d->tip, .raster = r2d->raster, .glyphs = &r2d->glyphs,
               .palette = r2d->palette, .bounds = (Rect){0, 0, (int)r2d->frame.width, (int)r2d->frame.height},
               .scale = r2d->frame.scale);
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
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = &r2d->menubar, .glyphs = &r2d->glyphs,
               .frame = &r2d->frame);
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

// What the place x, y is on, one of CLI_HIT_*. The level of the menu goes into `level`, and the place of the title or
// of the row into `index`
static unsigned int menus_hit(const R2d *r2d, const Input *input, unsigned int *level, unsigned int *index)
{
    return EMBED_CALL(gui_menubar_x.hit, GuiMenubarXCfg, .menubar_read = &r2d->menubar, .scale = r2d->frame.scale,
                      .x = input->x, .y = input->y, .level = level, .index = index);
}

static int r2d_command_named(const R2dCfg *args)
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

static int r2d_item_disabled(const CommandLineItem *item)
{
    // a skeleton takes Frame Selected too
    if ((s_r2d.work.open == r2d_skeletonview_work_table()) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = item->command, .other = GAME_CAMERA_FRAME, .cap = LABEL_MAX_LEN))
    {
        return 0;
    }
    return !EMBED_CALL(r2d_command_named, R2dCfg, .text = item->command) ||
           EMBED_CALL(r2d_toolbar_off, R2dCfg, .r2d = &s_r2d, .text = item->command) ||
           EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = item->command);
}

static void r2d_menus_laid(const R2dCfg *args)
{
    const GuiMenubar *const menubar = &args->r2d->menubar;
    const unsigned int titles = menu_titles();
    const int folded = menubar->folded_from < titles;
    menus_bar(&(MenusCfg){.displayed = folded ? menubar->folded_from : titles, .folded = folded});
}

static void r2d_menus_closed(const R2dCfg *args)
{
    menus_shut(args->r2d);
}

static unsigned int r2d_menus_clients(const R2dCfg *args)
{
    const GuiMenubar *const menubar = &args->r2d->menubar;
    unsigned int clients = 0u;
    for (unsigned int at = 0u; at < menubar->titles; at += 1u)
    {
        args->rects_out[clients] = menubar->title[at].rect;
        clients += 1u;
    }
    const unsigned int levels = menus_levels();
    for (unsigned int level = 0u; (level < levels) && (level < MENUBAR_MENU_LEVELS); level += 1u)
    {
        args->rects_out[clients] = menubar->menu_rect[level];
        clients += 1u;
    }
    return clients;
}

static int r2d_menus_holds(const R2dCfg *args)
{
    unsigned int level = 0u;
    unsigned int index = 0u;
    return menus_hit(args->r2d, args->input, &level, &index) != CLI_HIT_NONE;
}

static int r2d_menus_pressed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    unsigned int level = 0u;
    unsigned int index = 0u;
    const unsigned int hit = menus_hit(r2d, args->input, &level, &index);
    if (hit == CLI_HIT_NONE)
    {
        menus_shut(r2d);
        return 0;
    }
    if (args->input->button != BUTTON_LEFT)
    {
        return 1;
    }
    if (hit == CLI_HIT_MENU_TITLE)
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
                                          .glyphs = &r2d->glyphs, .x = input->x, .y = input->y);
    if (EMBED_CALL(window_work.menu, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                   .index = index, .x = input->x, .y = input->y))
    {
        menus_own_open(&(MenusCfg){
            .rows = NULL, .count = menus_own_count(), .place = MENU_PLACE_POINT, .x = input->x, .y = input->y});
        menus_placed(r2d);
    }
}

static void r2d_menus_moved(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    r2d->owed = EMBED_CALL(gui_menubar_glyphs_frame_x.move, GuiMenubarGlyphsFrameXCfg, .menubar = &r2d->menubar,
                           .glyphs = &r2d->glyphs, .frame = &r2d->frame, .x = args->input->x, .y = args->input->y) ||
                r2d->owed;
    unsigned int level = 0u;
    unsigned int index = 0u;
    const unsigned int hit = menus_hit(r2d, args->input, &level, &index);
    if (hit == CLI_HIT_MENU_TITLE)
    {
        menus_title_move(&(MenusCfg){.at = index});
        menus_placed(r2d);
    }
    else if (hit == CLI_HIT_MENU_ROW)
    {
        menus_row_move(&(MenusCfg){.level = level, .at = index});
        menus_placed(r2d);
    }
}

static int r2d_menus_wheeled(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    if (EMBED_CALL(gui_menubar_glyphs_frame_x.wheel, GuiMenubarGlyphsFrameXCfg, .menubar = &r2d->menubar,
                   .glyphs = &r2d->glyphs, .frame = &r2d->frame, .x = input->x, .y = input->y, .rows = input->rows))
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

// the buttons, from the left
#define TOOLBAR_PLAY 0u
#define TOOLBAR_PAUSE 1u
#define TOOLBAR_STEP 2u
#define TOOLBAR_BUTTONS 3u

// a button: its command, the message of its label, and its icon
typedef struct
{
    const char *command;
    const char *label;
    const char *icon;
} ToolbarButton;

static const ToolbarButton s_buttons[TOOLBAR_BUTTONS] = {
    {"r2d-play", "menu.edit.r2d-play", "play"},
    {"r2d-pause", "menu.edit.r2d-pause", "pause"},
    {"r2d-step", "menu.edit.r2d-step", "last"},
};

// the place of the button whose command is `command`, TOOLBAR_BUTTONS where none has it
static unsigned int toolbar_place(const char *command)
{
    unsigned int at = 0u;
    while ((at < TOOLBAR_BUTTONS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_buttons[at].command,
                                                 .other = command, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

// the rectangle of the button `at`. The three stand side by side at the middle of the window
static Rect toolbar_button(const WindowFrame *frame, unsigned int at)
{
    const int side =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_READER_BAR_BUTTON, .scale = frame->scale);
    const int gap =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_READER_BAR_GAP, .scale = frame->scale);
    const int buttons = (int)TOOLBAR_BUTTONS;
    const int start = ((int)frame->width - (buttons * side) - ((buttons - 1) * gap)) / 2;
    // a place among the buttons is far inside what an int represents
    return (Rect){start + ((int)at * (side + gap)), frame->reader_bar.y + ((frame->reader_bar.height - side) / 2), side,
                  side};
}

// 1 where the button `at` is on: the play, or the pause
static int toolbar_lit(const R2d *r2d, unsigned int at)
{
    if (r2d->game)
    {
        return ((at == TOOLBAR_PLAY) && EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL)) ||
               ((at == TOOLBAR_PAUSE) && EMBED_CALL(r2d_game_play.pausing, R2dGameEditorCfg, .key = NULL));
    }
    const int paused = r2d->paused_way != 0;
    return ((at == TOOLBAR_PLAY) && (paused || (r2d->shown.playing != 0))) || ((at == TOOLBAR_PAUSE) && paused);
}

static int r2d_toolbar_off(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    const unsigned int at = toolbar_place(args->text);
    if (at == TOOLBAR_BUTTONS)
    {
        const int gamed =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->text, .other = R2D_COMMAND_GAME, .cap = LABEL_MAX_LEN);
        return (gamed && !r2d->game) || r2d_tool_foreign(args) ||
               (r2d->game && (panes_place(args->text) < R2D_SKELETON_PANES));
    }
    if (r2d->game)
    {
        // the pause of a game goes on before its play too, and the play then begins with the pause
        return (at == TOOLBAR_STEP) && !toolbar_lit(r2d, TOOLBAR_PLAY);
    }
    const int animate = r2d->shown.mode == R2D_SKELETON_EDITOR_ANIMATE;
    return ((at == TOOLBAR_PAUSE) && !toolbar_lit(r2d, TOOLBAR_PLAY)) || ((at == TOOLBAR_STEP) && !animate);
}

// the button at the place of `input`, TOOLBAR_BUTTONS where none is
static unsigned int toolbar_hit(const R2d *r2d, const Input *input)
{
    unsigned int at = 0u;
    while ((at < TOOLBAR_BUTTONS) && !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                                 .rect = toolbar_button(&r2d->frame, at), .x = input->x, .y = input->y))
    {
        at += 1u;
    }
    return at;
}

static int r2d_toolbar_holds(const R2dCfg *args)
{
    return toolbar_hit(args->r2d, args->input) < TOOLBAR_BUTTONS;
}

static int r2d_toolbar_pressed(const R2dCfg *args)
{
    const unsigned int at = toolbar_hit(args->r2d, args->input);
    if ((at == TOOLBAR_BUTTONS) || (args->input->button != BUTTON_LEFT))
    {
        return at < TOOLBAR_BUTTONS;
    }
    if (!EMBED_CALL(r2d_toolbar_off, R2dCfg, .r2d = args->r2d, .text = s_buttons[at].command))
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = args->r2d, .text = s_buttons[at].command, .asking = 1);
    }
    return 1;
}

static void r2d_toolbar_moved(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const unsigned int at = (args->input != NULL) ? toolbar_hit(r2d, args->input) : TOOLBAR_BUTTONS;
    r2d->owed = (at != r2d->toolbar_pointed) || r2d->owed;
    r2d->toolbar_pointed = at;
}

static const char *r2d_toolbar_tip(const R2dCfg *args)
{
    const unsigned int at = toolbar_hit(args->r2d, args->input);
    if (at == TOOLBAR_BUTTONS)
    {
        return NULL;
    }
    *args->rects_out = toolbar_button(&args->r2d->frame, at);
    *args->command_out = s_buttons[at].command;
    return command_line_message(s_buttons[at].label);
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
    const unsigned int at = toolbar_place(args->text);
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
                                                            .pixels = GUI_READER_BAR_ICON, .scale = frame->scale);
    for (unsigned int at = 0u; at < TOOLBAR_BUTTONS; at += 1u)
    {
        const Rect button = toolbar_button(frame, at);
        const int off = EMBED_CALL(r2d_toolbar_off, R2dCfg, .r2d = r2d, .text = s_buttons[at].command);
        const int lit = toolbar_lit(r2d, at);
        const int pointed = !off && (r2d->toolbar_pointed == at);
        if (lit || pointed)
        {
            // no corner's bit rounds all four
            EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = r2d->raster, .rect = button,
                       .radius = radius, .color = lit ? palette->signal : palette->top_menu_title_hover, .corners = 0u);
        }
        const RasterMask *const mask_bits =
            EMBED_CALL(window_icons.icon, IconsCfg, .icons = &r2d->icons, .name = s_buttons[at].icon, .size = icon_side,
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

// The tools of the strip at their places. Each opens no menu and has no side pane. The label of a tool is the label of
// its command in the menus, and a press runs that command
static const Tool s_skeleton_tools[R2D_TOOLS] = {
    {"r2d.setup", "structure", "menu.window.r2d-setup", "r2d-setup", TOOL_TOP, 0, 0},
    {"r2d.animate", "sim", "menu.window.r2d-animate", "r2d-animate", TOOL_TOP, 0, 0},
    {"r2d.dopesheet", "pipeline", "menu.window.r2d-dopesheet", "r2d-dopesheet", TOOL_TOP, 0, 0},
    {"r2d.graph", "profile", "menu.window.r2d-graph", "r2d-graph", TOOL_TOP, 0, 0},
    {"r2d.play", "play", "menu.edit.r2d-play", "r2d-play", TOOL_TOP, 0, 0},
    {"r2d.preview", "view", "menu.window.r2d-preview", "r2d-preview", TOOL_TOP, 0, 0},
    {"r2d.weights", "transform", "menu.window.r2d-weights", "r2d-weights", TOOL_TOP, 0, 0},
    {"r2d.preferences", "gear", "menu.edit.r2d-preferences", R2D_COMMAND_PREFERENCES, TOOL_FOOTER, 0, 0},
};
static const Tool s_game_tools[R2D_GAME_TOOLS] = {
    {"r2d.batching", "stage", "menu.window.r2d-batching", "r2d-batching", TOOL_TOP, 0, 0},
    {"r2d.profiler", "profile", "menu.window.r2d-profiler", "r2d-profiler", TOOL_TOP, 0, 0},
    {"r2d.preferences", "gear", "menu.edit.r2d-preferences", R2D_COMMAND_PREFERENCES, TOOL_FOOTER, 0, 0},
};
static const R2dToolSet s_skeleton_set = {s_skeleton_tools, R2D_TOOLS};
static const R2dToolSet s_game_set = {s_game_tools, R2D_GAME_TOOLS};

static const R2dToolSet *r2d_tool_set(const R2dCfg *args)
{
    return args->r2d->game ? &s_game_set : &s_skeleton_set;
}

// the place in `set` of the tool whose command is `text`, the count of `set` where no tool has it
static unsigned int tools_place(const R2dToolSet *set, const char *text)
{
    unsigned int at = 0u;
    while ((at < set->count) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = set->tools[at].command, .other = text, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

static unsigned int r2d_tool_of(const R2dCfg *args)
{
    return tools_place(r2d_tool_set(args), args->text);
}

static int r2d_tool_foreign(const R2dCfg *args)
{
    const R2dToolSet *const own = r2d_tool_set(args);
    const R2dToolSet *const other = (own == &s_game_set) ? &s_skeleton_set : &s_game_set;
    return (tools_place(own, args->text) == own->count) && (tools_place(other, args->text) != other->count);
}

// the tool `at` of the strip of a skeleton used. The editor works on the view that it shows
static void tools_skeleton_used(unsigned int at)
{
    if ((at == R2D_TOOL_SETUP) || (at == R2D_TOOL_ANIMATE))
    {
        EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg,
                   .mode = (at == R2D_TOOL_SETUP) ? R2D_SKELETON_EDITOR_SETUP : R2D_SKELETON_EDITOR_ANIMATE);
    }
    else if ((at == R2D_TOOL_DOPESHEET) || (at == R2D_TOOL_GRAPH))
    {
        // the Animation panel shows in animate mode alone
        EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
        EMBED_CALL(r2d_view_panels.footed, R2dViewPanelsCfg, .at = R2D_FOOT_ANIMATION);
        EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg,
                   .at = (at == R2D_TOOL_DOPESHEET) ? R2D_SKELETON_EDITOR_DOPESHEET : R2D_SKELETON_EDITOR_GRAPH);
    }
}

static void r2d_tool_used(const R2dCfg *args)
{
    if (args->at == (args->r2d->game ? R2D_GAME_TOOL_PREFERENCES : R2D_TOOL_PREFERENCES))
    {
        r2d_preferences_toggled(args);
    }
    else if (!args->r2d->game)
    {
        tools_skeleton_used(args->at);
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
    const R2dSkeletonEditorShown *const shown = &args->r2d->shown;
    SideMenu *const strip = &args->r2d->chrome.side_menu;
    const int preferring = args->r2d->preferences_view.preferences.displayed;
    strip->panes->collapsed = 0;
    if (args->r2d->game)
    {
        const int batching = EMBED_CALL(r2d_game_editor.batching, R2dGameEditorCfg, .key = NULL);
        const int profiling = EMBED_CALL(r2d_game_editor.profiling, R2dGameEditorCfg, .key = NULL);
        strip->panes->displayed = SIDE_MENU_NONE;
        strip->panes->foot = SIDE_MENU_NONE;
        strip->panes->right = SIDE_MENU_NONE;
        strip->window_lit = (batching ? (1u << R2D_GAME_TOOL_BATCHING) : 0u) |
                            (profiling ? (1u << R2D_GAME_TOOL_PROFILER) : 0u) |
                            (preferring ? (1u << R2D_GAME_TOOL_PREFERENCES) : 0u);
        return;
    }
    strip->panes->displayed = (shown->mode == R2D_SKELETON_EDITOR_SETUP) ? (int)R2D_TOOL_SETUP : (int)R2D_TOOL_ANIMATE;
    strip->panes->foot = (shown->mode != R2D_SKELETON_EDITOR_ANIMATE) ? SIDE_MENU_NONE
                         : (shown->tab == R2D_SKELETON_EDITOR_GRAPH)  ? (int)R2D_TOOL_GRAPH
                                                                      : (int)R2D_TOOL_DOPESHEET;
    strip->panes->right = (shown->playing != 0) ? (int)R2D_TOOL_PLAY : SIDE_MENU_NONE;
    const R2dSkeletonPane *const panes = shown->panes.pane;
    strip->window_lit = ((panes[R2D_SKELETON_PANE_PREVIEW].open != 0) ? (1u << R2D_TOOL_PREVIEW) : 0u) |
                        ((panes[R2D_SKELETON_PANE_WEIGHTS].open != 0) ? (1u << R2D_TOOL_WEIGHTS) : 0u) |
                        (preferring ? (1u << R2D_TOOL_PREFERENCES) : 0u);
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
// A person who chooses the command with no path chooses the file in the picker of the system. The picker is on a thread
// of its own, as the picker of tab is (ui/gui/src/window.c), and the window answers while it is open.
//
// Here too is the open of a file from the tree, in an r2d of its own or in the window of tab

// the command of Import Spine Skeleton in the menus
#define R2D_COMMAND_IMPORT "import-spine"

// The state of the picker of the system. It is not open, or it is open. Or the person ended it, and the window did not
// take the end yet
#define R2D_PICK_IDLE 0u
#define R2D_PICK_OPEN 1u
#define R2D_PICK_ENDED 2u

// The one picker of the program: the path that the person chose, whether the person chose one, its thread, and its
// state, one of R2D_PICK_*. The thread writes the path and the choice before the state, and the window reads them after
typedef struct
{
    char path[PATH_MAX_LEN];
    int chosen;
    Thread thread;
    embed_atomic_word state;
} R2dPick;

static R2dPick s_pick;

// 1 where the path `path` ends in `end`, after a name of its own
static int r2d_path_ends(const char *path, const char *end)
{
    const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN);
    const unsigned long long tail = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = LABEL_MAX_LEN);
    return (length > tail) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path + (length - tail), .other = end, .cap = LABEL_MAX_LEN);
}

// R2d started on the file `relative` of the tree `root`, beside this r2d, and let go. 1, or 0 where it does not
// start
static int r2d_import_started(const char *root, const char *relative)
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
static int r2d_tab_started(const char *root, const char *command, const char *path)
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

// The picker on its own thread, which wakes the window at its end. No wake comes where r2d ends first
static void r2d_import_picked(void *context)
{
    // Explicit cast reads the context as the picker that the start gave
    R2dPick *const pick = (R2dPick *)context;
    pick->chosen = EMBED_CALL(path_capacity_internal.file_pick, PathCapacityCtx, .path_out = pick->path,
                              .capacity_bytes = sizeof(pick->path), .type = PICK_FILE);
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &pick->state, .value = R2D_PICK_ENDED);
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_r2d.paced) != R2D_PACER_ENDED)
    {
        EMBED_CALL(system_table.wake, SystemCfg, .system = s_r2d.system);
    }
}

// the picker of the system opened: 1, or 0 with the reason shown where one is open or none starts
static int r2d_import_asked(R2d *r2d)
{
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_pick.state) != R2D_PICK_IDLE)
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d,
                          .text = command_line_message("window-runs.system-s-picker-open")) == 0;
    }
    s_pick.thread = (Thread){r2d_import_picked, &s_pick};
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_pick.state, .value = R2D_PICK_OPEN);
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_pick.thread))
    {
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_pick.state,
                   .value = R2D_PICK_IDLE);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = command_line_message("dialog.picker-failed")) == 0;
    }
    return 1;
}

static void r2d_import_ticked(const R2dCfg *args)
{
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_pick.state) != R2D_PICK_ENDED)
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
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_pick.state, .value = R2D_PICK_IDLE);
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

// the place of a window whose side is `size`, in the middle of the side `over` that starts at `from`
EMBED_INLINE int r2d_middle_of(int from, unsigned int over, unsigned int size)
{
    // a window's sides are far inside what an int represents
    return from + (((int)over - (int)size) / 2);
}

// The keys of the view settings of the skeleton editor in orior's folder, in the order of R2D_SKELETON_SETTING_*
static const char *const s_spine_keys[R2D_SKELETON_SETTINGS] = {"spine.toolbar",
                                                                "spine.rows",
                                                                "spine.sync",
                                                                "spine.show-all-skin-attachments",
                                                                "spine.hide-skin-names",
                                                                "spine.hide-skin-bones",
                                                                "spine.hide-viewport-skin-bones",
                                                                "spine.hide-skeleton-names",
                                                                "spine.delete-confirmation",
                                                                "spine.double-click-shortcuts",
                                                                "spine.auto-scroll",
                                                                "spine.tooltips"};
// the view settings that orior's folder has, a bit for each that is on
static unsigned int s_spine_on = R2D_SKELETON_SETTINGS_FIRST;

// the view settings that are on now, a bit for each
static unsigned int r2d_spine_states(void)
{
    unsigned int on = 0u;
    for (unsigned int at = 0u; at < R2D_SKELETON_SETTINGS; at += 1u)
    {
        // a setting is on or off, and so it gives the bit 1 or 0
        on |= (unsigned int)(EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = at) != 0) << at;
    }
    return on;
}

// the view setting whose key is `key`, and R2D_SKELETON_SETTINGS where none is
static unsigned int r2d_spine_setting(const char *key)
{
    unsigned int at = 0u;
    while ((at < R2D_SKELETON_SETTINGS) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = s_spine_keys[at], .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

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
        EMBED_CALL(gui_preferences_view.setting_save, GuiPreferencesViewCfg, .key = s_panel_keys[at], .value = text);
    }
}

// The states of the play in orior's folder: the key of each and its values, in the order of the numbers of the state.
// Then the number of each that the folder has. The shape copies the sizes of the panels above
#define R2D_PLAY_MODE 0u
#define R2D_PLAY_MUTE 1u
#define R2D_PLAY_SHORTCUTS 2u
#define R2D_PLAY_STATES 3u
static const char *const s_play_keys[R2D_PLAY_STATES] = {"r2d.play-mode", "r2d.mute-audio", "r2d.unity-shortcuts"};
static const char *const s_play_values[R2D_PLAY_STATES][R2D_GAMEVIEW_PLAYS] = {
    {"focused", "maximized", "unfocused"}, {"false", "true", NULL}, {"false", "true", NULL}};
static unsigned int s_play_states[R2D_PLAY_STATES];

// the number of the state `at` of the play now
static unsigned int r2d_play_state(unsigned int at)
{
    if (at == R2D_PLAY_MODE)
    {
        return EMBED_CALL(gameview_play.mode, GameviewPlayCfg, .name = NULL);
    }
    const int on = (at == R2D_PLAY_MUTE) ? EMBED_CALL(r2d_game_play.muting, R2dGameEditorCfg, .key = NULL)
                                         : EMBED_CALL(gameview_play.shortcut, GameviewPlayCfg, .name = NULL);
    return on ? 1u : 0u;
}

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

static void r2d_preferences_play_saved(void)
{
    for (unsigned int at = 0u; at < R2D_PLAY_STATES; at += 1u)
    {
        const unsigned int number = r2d_play_state(at);
        if (number != s_play_states[at])
        {
            s_play_states[at] = number;
            EMBED_CALL(gui_preferences_view.setting_save, GuiPreferencesViewCfg, .key = s_play_keys[at],
                       .value = s_play_values[at][number]);
        }
    }
    // a button of the skeleton editor can turn a view setting too, as Auto scroll does
    const unsigned int on = r2d_spine_states();
    for (unsigned int at = 0u; at < R2D_SKELETON_SETTINGS; at += 1u)
    {
        if ((((on ^ s_spine_on) >> at) & 1u) != 0u)
        {
            EMBED_CALL(gui_preferences_view.setting_save, GuiPreferencesViewCfg, .key = s_spine_keys[at],
                       .value = (((on >> at) & 1u) != 0u) ? "true" : "false");
        }
    }
    s_spine_on = on;
}

// the r2d of a call of Preferences
EMBED_INLINE R2d *r2d_of_preferences(const GuiPreferencesViewCfg *args)
{
    // Explicit cast reads the context as the state that r2d_preferences_begun gave
    return (R2d *)args->view->context;
}

// The opacities, less motion and the lattice taken from the settings. Where `on` is 1, a zoom or a color changed, and
// the frame lays out again. The shape copies window_settings_layout of tab (ui/gui/src/window.c)
static void r2d_preferences_layout(const GuiPreferencesViewCfg *args)
{
    R2d *const r2d = r2d_of_preferences(args);
    GuiPreferencesView *const view = args->view;
    EMBED_CALL(palette_own_bar_percent.opacity_layout, PaletteOwnBarPercentCfg, .own = &r2d->palette_own,
               .bar_percent = view->values.bar_percent, .editor_percent = view->values.editor_percent);
    EMBED_CALL(gui_chrome.motion, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame, .palette = r2d->palette,
               .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .time_ms = clock_milliseconds());
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &view->ground,
               .paused = !view->preferences.displayed || r2d->chrome.lattice_frozen, .now_ms = clock_milliseconds());
    view->pending = 1;
    if ((r2d->frame.width != 0u) && args->on)
    {
        (void)EMBED_CALL(r2d_chrome_sized, R2dCfg, .r2d = r2d, .width = r2d->frame.width, .height = r2d->frame.height,
                         .scale = r2d->system_scale);
        EMBED_CALL(gui_preferences_view.layout, GuiPreferencesViewCfg, .view = view);
    }
    r2d->owed = 1;
}

// The setting `key` taken: one that each program takes, or a view setting of the skeleton editor. A game shows no
// skeleton, and the setting then waits in orior's folder for the next skeleton
static void r2d_preferences_applied(const GuiPreferencesViewCfg *args)
{
    R2d *const r2d = r2d_of_preferences(args);
    if (EMBED_CALL(gui_preferences_view.setting_apply, GuiPreferencesViewCfg, .view = args->view, .key = args->key,
                   .value = args->value))
    {
        EMBED_CALL(r2d_preferences_layout, GuiPreferencesViewCfg, .view = args->view, .on = 0);
        return;
    }
    if (r2d_panel_applied(args->key, args->value) || r2d_play_applied(args->key, args->value))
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

// whether the switch `key` is on where orior's folder keeps no value of it: a view setting that the editor starts on
static int r2d_preferences_switched(const GuiPreferencesViewCfg *args)
{
    const unsigned int at = r2d_spine_setting(args->key);
    return (at < R2D_SKELETON_SETTINGS) && (((R2D_SKELETON_SETTINGS_FIRST >> at) & 1u) != 0u);
}

static int r2d_preferences_run(const GuiPreferencesViewCfg *args)
{
    return EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d_of_preferences(args), .text = args->name,
                      .words = args->words, .count = args->count) == 1;
}

static const GuiPreferencesProgram s_r2d_program = {
    .applied = r2d_preferences_applied,
    .run = r2d_preferences_run,
    .layout = r2d_preferences_layout,
    .switched = r2d_preferences_switched,
    .command = R2D_COMMAND_PREFERENCES,
};

static int r2d_preferences_begun(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    GuiPreferencesView *const view = &r2d->preferences_view;
    view->glyphs = &r2d->glyphs;
    view->palette_own = &r2d->palette_own;
    view->chrome = &r2d->chrome;
    view->program = &s_r2d_program;
    view->context = r2d;
    return EMBED_CALL(gui_preferences_view.begin, GuiPreferencesViewCfg, .view = view);
}

static void r2d_preferences_read(const R2dCfg *args)
{
    GuiPreferencesView *const view = &args->r2d->preferences_view;
    char folder[PATH_MAX_LEN];
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
        EMBED_CALL(gui_preferences_view.settings_read, GuiPreferencesViewCfg, .view = view, .entries = &entries);
        state_entries_release(&(StateEntriesCfg){.entries = &entries});
    }
    else
    {
        EMBED_CALL(gui_preferences_view.settings_read, GuiPreferencesViewCfg, .view = view);
    }
    EMBED_CALL(r2d_preferences_layout, GuiPreferencesViewCfg, .view = view, .on = 1);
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
    EMBED_CALL(gui_preferences_view.resize, GuiPreferencesViewCfg, .view = &r2d->preferences_view, .width = args->width,
               .height = args->height, .system_scale = args->scale);
    r2d_preferences_told(r2d);
}

static void r2d_preferences_input(const EachInputCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    EMBED_CALL(gui_preferences_view.input, GuiPreferencesViewCfg, .view = &r2d->preferences_view, .input = args->input);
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
        EMBED_CALL(gui_preferences_view.toggle, GuiPreferencesViewCfg, .view = &r2d->preferences_view);
    }
    r2d_preferences_told(r2d);
}

static unsigned int r2d_preferences_hit(const EachInputCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    return EMBED_CALL(gui_preferences_view.hit, GuiPreferencesViewCfg, .view = &r2d->preferences_view,
                      .input = args->input);
}

static void r2d_preferences_displayed(const CallbackCfgEachDisplayedCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    r2d->preferences_view.pending = 1;
    r2d_preferences_told(r2d);
}

// a wake and a change of the wish for less motion go to the main window
static void r2d_preferences_nothing(void *context)
{
    (void)context;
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
    GuiPreferencesView *const view = &r2d->preferences_view;
    WindowPosition over;
    EMBED_CALL(window_system_position.place, SystemPositionCfg, .system_read = r2d->system, .position_out = &over);
    unsigned int width = 0u;
    unsigned int wanted = 0u;
    EMBED_CALL(gui_preferences_view.want, GuiPreferencesViewCfg, .view = view, .system_scale = r2d->system_scale,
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
        EMBED_CALL(gui_preferences_view.toggle, GuiPreferencesViewCfg, .view = view);
        return;
    }
    EMBED_CALL(gui_preferences_view.resize, GuiPreferencesViewCfg, .view = view, .width = width, .height = height,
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
        EMBED_CALL(gui_preferences_view.given, GuiPreferencesViewCfg, .view = &r2d->preferences_view);
        // the main window has the focus again, and its outline is lit
        r2d->owed = 1;
    }
}

static void r2d_preferences_toggled(const R2dCfg *args)
{
    GuiPreferencesView *const view = &args->r2d->preferences_view;
    EMBED_CALL(gui_preferences_view.toggle, GuiPreferencesViewCfg, .view = view);
    // Preferences opened lists its rows from the settings as they are, which another program can write
    char folder[PATH_MAX_LEN];
    if (view->preferences.displayed && EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        StateEntries fresh = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
        EMBED_CALL(gui_preferences_view.rows_read, GuiPreferencesViewCfg, .view = view, .entries = &fresh);
        state_entries_release(&(StateEntriesCfg){.entries = &fresh});
    }
    args->r2d->owed = 1;
}

static void r2d_preferences_framed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    GuiPreferencesView *const view = &r2d->preferences_view;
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
    view->pending = EMBED_CALL(gui_ground.shown, GuiGroundCfg, .ground = &view->ground) || view->pending;
    EMBED_CALL(gui_preferences_view.tick, GuiPreferencesViewCfg, .view = view);
    if (view->pending && (view->raster.pixels != NULL))
    {
        EMBED_CALL(gui_preferences_view.draw, GuiPreferencesViewCfg, .view = view);
        EMBED_CALL(system_raster.present, SystemRasterCfg, .system = r2d->preferences_system, .raster = &view->raster,
                   .border_active = r2d->palette->signal, .border_inactive = r2d->palette->line);
    }
}

static unsigned long long r2d_preferences_deadline_ms(const R2dCfg *args)
{
    const GuiPreferencesView *const view = &args->r2d->preferences_view;
    if (!view->preferences.displayed)
    {
        return 0ULL;
    }
    const unsigned long long now_ms = clock_milliseconds();
    return (view->preferences.buttons_moving || view->pending)
               ? (now_ms + 1ULL)
               : EMBED_CALL(background_clock.next_deadline_ms, BackgroundClockCfg, .background_fill = &view->ground,
                            .now_ms = now_ms);
}

static void r2d_preferences_ended(const R2dCfg *args)
{
    r2d_preferences_closed(args->r2d);
    EMBED_CALL(gui_preferences_view.end, GuiPreferencesViewCfg, .view = &args->r2d->preferences_view);
}

// The state of the Scene of each game in orior's folder (game/game_state.h). It has a key for each file of
// a game, as the bookmarks have one for each tree (ui/cli/src/editor/bookmarks.c). The first frame that shows the game
// puts the state back, and the end of r2d saves it

// the key of the state of a game in orior's folder, with the path of the game after it
#define SCENE_KEY "r2d.scene:"

// The key of the game of `r2d` into the `capacity` bytes of `key`, and orior's folder into `folder`. 1, or 0 where the
// path does not fit or there is no folder
static int scene_keyed(const R2d *r2d, char *key, size_t capacity, char *folder)
{
    VerbaLinea line = mmgr_line_over(key, capacity);
    mmgr_line_put(&line, SCENE_KEY);
    const size_t size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = r2d->path, .cap = PATH_MAX_LEN);
    for (size_t at = 0u; at < size;)
    {
        // the folders of the path have one separator between them, whichever of those of the system the root came with
        const size_t part = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = r2d->path + at, .cap = size - at,
                                       .other = system_facts()->path_separators);
        mmgr_line_put_n(&line, r2d->path + at, part);
        at += part;
        if (at < size)
        {
            mmgr_line_put(&line, "/");
            at += 1u;
        }
    }
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder);
}

// the state of the key `key` in `folder` put into the open editor
static void scene_put(const char *folder, const char *key)
{
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    const unsigned long long size = state_entry_size(&(StateEntryCfg){.entries = &entries, .key = key});
    char *const text = ((size != STATE_NONE) && (size != 0ULL))
                           ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_view_owner)
                           : NULL;
    const char *const saved =
        (text != NULL)
            ? state_entry_value(&(StateEntryCfg){.entries = &entries, .key = key, .out = text, .capacity = size + 1ULL})
            : NULL;
    if (saved != NULL)
    {
        // a state has a line for each row of a tree, far inside 32 bits
        (void)EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = saved, .length = (unsigned int)size);
    }
    if (text != NULL)
    {
        g_platform_guard->buf_release(text, g_view_owner);
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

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
    if (scene_keyed(r2d, key, sizeof(key), folder))
    {
        scene_put(folder, key);
        r2d->owed = 1;
    }
}

static void r2d_scene_ended(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    char folder[PATH_MAX_LEN];
    char key[PATH_MAX_LEN + sizeof(SCENE_KEY)];
    // a state that never came back stays as orior's folder has it
    if (!r2d->game || !r2d->scene_begun || !scene_keyed(r2d, key, sizeof(key), folder))
    {
        return;
    }
    const unsigned long long room = EMBED_CALL(r2d_scene_state.room, R2dSceneStateCfg, .length = 0u);
    char *const text = g_platform_guard->temporary_buf_alloc(room, g_view_owner);
    if (text == NULL)
    {
        return;
    }
    VerbaLinea line = mmgr_line_over(text, room);
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    if (EMBED_CALL(r2d_scene_state.written, R2dSceneStateCfg, .out = &line) && (mmgr_line_finish(&line) != 0ULL) &&
        !state_value_save(&(StateValueCfg){.folder = folder, .key = key, .value = text, .err_msg = &why}))
    {
        (void)mmgr_line_finish(&why);
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason);
    }
    g_platform_guard->buf_release(text, g_view_owner);
}

// The pacer of r2d, on a thread of its own. It wakes the window at each refresh while a part moves, an
// animation plays or a game plays. Else it wakes the window at the next deadline of the chrome. The window gives it the
// next wake in one word at the end of each frame

// The word of the pacer for a wake at each refresh: the chrome moves or an animation plays. A word past it is a wait
// of its value less R2D_PACER_DELAYED milliseconds. The longest wait is R2D_PACER_LONGEST_MS, and the window then
// reads its deadlines again
#define R2D_PACER_REFRESH 1u
#define R2D_PACER_DELAYED 2u
#define R2D_PACER_LONGEST_MS 1000ULL
// the pause of the pacer where the system has no refresh to wait for
#define R2D_PAUSE_MS 16ULL

static embed_atomic_word_value r2d_chrome_paced(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    const unsigned long long playing = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = NULL);
    const int moving = r2d->game && EMBED_CALL(r2d_game_editor.moving, R2dGameEditorCfg, .key = NULL);
    if (r2d->chrome.autohide_moving || r2d->chrome.buttons_moving || (playing != 0ULL) || moving ||
        r2d_skeletonview_drag_waits())
    {
        return R2D_PACER_REFRESH;
    }
    const unsigned long long now_ms = clock_milliseconds();
    unsigned long long deadlines[GUI_CHROME_WAKES];
    EMBED_CALL(gui_chrome.deadlines, GuiChromeCfg, .chrome_read = &r2d->chrome, .buttons_more_read = NULL,
               .deadlines_out = deadlines, .time_ms = now_ms);
    // the end of the rest of a tip is a deadline beside those of the chrome
    unsigned long long next_ms =
        r2d_tips_rest() ? EMBED_CALL(window_tip_read.deadline_ms, TipReadCfg, .tip_read = &r2d->tip) : 0ULL;
    // the next frame of Preferences, while its window is open
    const unsigned long long preferences_ms = r2d_preferences_deadline_ms(args);
    next_ms =
        ((preferences_ms != 0ULL) && ((next_ms == 0ULL) || (preferences_ms < next_ms))) ? preferences_ms : next_ms;
    // the end of the rest on a row of a menu
    const unsigned long long rest_ms = menus_rest_due();
    next_ms = ((rest_ms != 0ULL) && ((next_ms == 0ULL) || (rest_ms < next_ms))) ? rest_ms : next_ms;
    for (unsigned int at = 0u; at < GUI_CHROME_WAKES; at += 1u)
    {
        if ((deadlines[at] != 0ULL) && ((next_ms == 0ULL) || (deadlines[at] < next_ms)))
        {
            next_ms = deadlines[at];
        }
    }
    if (next_ms == 0ULL)
    {
        return R2D_PACER_STILL;
    }
    // a deadline that passed waits the least, 1 millisecond
    const unsigned long long wait_ms = (next_ms > now_ms) ? (next_ms - now_ms) : 1ULL;
    return (embed_atomic_word_value)(((wait_ms < R2D_PACER_LONGEST_MS) ? wait_ms : R2D_PACER_LONGEST_MS) +
                                     R2D_PACER_DELAYED);
}

static void r2d_paced(void *context)
{
    // Explicit cast reads the context as the state that the start gave
    R2d *const r2d = (R2d *)context;
    for (;;)
    {
        const embed_atomic_word_value paced =
            EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->paced);
        if (paced == R2D_PACER_ENDED)
        {
            return;
        }
        if (paced == R2D_PACER_STILL)
        {
            (void)embed_word_wait(
                &(EmbedWordWaitCfg){.word = &r2d->paced, .old_value = paced, .nanoseconds = EMBED_WAIT_INFINITE});
            continue;
        }
        if (paced == R2D_PACER_REFRESH)
        {
            if (system_refresh_wait() == 0)
            {
                platform_paused(R2D_PAUSE_MS);
            }
            EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
            continue;
        }
        // A wait for the deadline, which a new word ends first. Where the word is the same at the end, the deadline
        // came: the word goes still and the window wakes. The wait is no longer than R2D_PACER_LONGEST_MS, far inside
        // the nanoseconds of a word
        (void)embed_word_wait(
            &(EmbedWordWaitCfg){.word = &r2d->paced,
                                .old_value = paced,
                                .nanoseconds = (embed_word)(paced - R2D_PACER_DELAYED) * (embed_word)1000000u});
        embed_atomic_word_value expected = paced;
        if (EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = &r2d->paced,
                       .expected = &expected, .value = R2D_PACER_STILL))
        {
            EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
        }
    }
}

static void r2d_pace_told(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const embed_atomic_word_value next = r2d_chrome_paced(args);
    const embed_atomic_word_value was =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->paced);
    if ((was != R2D_PACER_ENDED) && (was != next))
    {
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->paced, .value = next);
        embed_word_wake(&(EmbedWordWakeCfg){.word = &r2d->paced});
    }
}
