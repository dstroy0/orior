// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_preferences.c: Preferences of r2d, the window that tab opens (ui/gui/src/preferences_view.c). Its rows come from
// the menu of settings in the catalog of r2d, and its settings are those of orior's folder. The settings under `spine`
// are the view settings of the skeleton editor.
//
// The window of Preferences is on the thread of the window of r2d. An event of that window changes the record and
// wakes the main window. The frame of the main window opens it, draws it and closes it. Thus no event of the window of
// Preferences closes that window.
//
// The system moves the focus while it opens or closes a window, and so it can call the main window inside that call.
// The frame of such a call leaves Preferences alone (preferences_turning)
#include "game/game_editor.h"
#include "r2d.h"
#include "view/gameview_play.h"
#include "view/viewpanels.h"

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
                                                                "spine.hide-viewport-skin-bones"};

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

void r2d_preferences_panels_saved(void)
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

void r2d_preferences_play_saved(void)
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
}

// the r2d of a call of Preferences
EMBED_INLINE R2d *r2d_of_preferences(const GuiPreferencesViewCfg *args)
{
    // Explicit cast reads the context as the state that r2d_preferences_begun gave
    return (R2d *)args->view->context;
}

// The opacities, less motion and the lattice taken from the settings. Where `on` is 1, a zoom or a color changed, and
// the frame lays out again. The shape copies window_settings_layout of tab (ui/gui/src/window_preferences.c)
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

int r2d_preferences_begun(const R2dCfg *args)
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

void r2d_preferences_read(const R2dCfg *args)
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

void r2d_preferences_toggled(const R2dCfg *args)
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

void r2d_preferences_framed(const R2dCfg *args)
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

unsigned long long r2d_preferences_deadline_ms(const R2dCfg *args)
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

void r2d_preferences_ended(const R2dCfg *args)
{
    r2d_preferences_closed(args->r2d);
    EMBED_CALL(gui_preferences_view.end, GuiPreferencesViewCfg, .view = &args->r2d->preferences_view);
}
