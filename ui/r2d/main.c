// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// main.c: the entry of r2d. Its one word is the path of a .skeleton or a .game from the top of the tree. Its settings
// name the top of the tree and the width of the window of tab. It opens a view of the file, and the skeleton editor or
// the game editor on that view. The words `bake <skeleton|game> <folder>` bake the sheets and open no window
// (r2d_bake.c).
//
// It reads the catalog of the commands first. It takes the block and the glyphs at the size of the largest monitor, and
// begins the chrome. It opens the window at the width of tab on that monitor, opens its door on the tree, and runs
// the window until it closes. As the window closes, it closes the door and gives each part back. The shape copies the
// game compositor (includes/reddo/reddo2d/game_compositor/main.c)
#include "../../includes/reddo/reddo2d/reddo_icon.h"
#include "../gui/src/faces.h"
#include "../gui/src/pages.h"
#include "console.h"
#include "r2d.h"
#include "view/projectview.h"

// The pool of r2d, the regions of the temporary tier among them. The editor keeps each page of the bake of its
// skeleton, and a large skeleton of Spine gives 1 GiB of pages. A bake after an edit makes its pages before the store
// gives back the last ones. Thus two bakes have to fit. The system gives a page only where r2d writes it
#define R2D_POOL_BYTES (3ULL << 30u)

R2d g_r2d;

// the pool of r2d, which takes no size and no setting of another program
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return R2D_POOL_BYTES - (unsigned long long)MMGR_CARCER_REGION_AREA;
}

void r2d_said(const R2dCfg *args)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = ERR_MSG_MAX_LEN);
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = args->text, .length = length);
}

int r2d_refused(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    char text[PATH_MAX_LEN + ERR_MSG_MAX_LEN];
    VerbaLinea said = mmgr_line_over(text, sizeof(text));
    command_line_message_put(
        &(MessageCfg){.id = "r2d.refused",
                      .out = &said,
                      .names = (const char *const[]){"path", "reason"},
                      .values = (const char *const[]){(r2d->relative != NULL) ? r2d->relative : "", args->text},
                      .count = 2u});
    mmgr_line_ch(&said, '\n');
    const size_t length = mmgr_line_finish(&said);
    EMBED_CALL(r2d_said, R2dCfg, .text = text);
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = text, .length = length);
    args->r2d->owed = 1;
    return 1;
}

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
    EMBED_CALL(system_table.wake, SystemCfg, .system = g_r2d.system);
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
    if (!EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = &g_gui_pages, .width = r2d->monitor_width,
                    .height = r2d->monitor_height))
    {
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = command_line_message("r2d.block-not-there")) == 0;
    }
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &r2d->glyphs, .faces = &g_gui_faces, .err_msg = &why))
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
                             .events = &g_r2d_events, .context = r2d, .err_msg = &why);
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
               .table = r2d->game ? &r2d_gameview_table : &r2d_skeletonview_table, .frame = &r2d->frame);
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

int program_main(int word_count, char **words)
{
    R2d *const r2d = &g_r2d;
    r2d->view_place = -1;
    (void)pool_made(POOL_BYTES);
    if ((word_count >= 2) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .other = "bake", .cap = sizeof("bake")))
    {
        return EMBED_CALL(r2d_baked, R2dWordsCfg, .count = word_count, .words = words);
    }
    if (!r2d_words_read(r2d, word_count, words))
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
