// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_preferences.c: Preferences of r2d, its window and the settings that it applies
#include "r2d_parts.h"
#include "skeleton/skeleton_audio.h"
#include "skeleton/skeleton_editor_keys.h"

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
        VerbaLinea value = {text, EMBED_SIZEOF(text), 0ULL};
        // a size is at least the least side of a panel, and so not negative
        mmgr_line_decimal(&value, (unsigned long long)size, 1u);
        (void)mmgr_line_finish(&value);
        s_panel_sizes[at] = size;
        EMBED_CALL(window_preferences_view.setting_save, WindowPreferencesViewCfg, .key = s_panel_keys[at],
                   .value = text);
    }
}

#define R2D_PLAY_STATES 3u
static const char *const s_play_keys[R2D_PLAY_STATES] = {"r2d.play-mode", "r2d.mute-audio", "r2d.unity-shortcuts"};
static const char *const s_play_values[R2D_PLAY_STATES][R2D_GAMEVIEW_PLAYS] = {
    {"focused", "maximized", "unfocused"}, {"false", "true", EMBED_NULL}, {"false", "true", EMBED_NULL}};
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
    for (unsigned int number = 0u; (number < R2D_GAMEVIEW_PLAYS) && (s_play_values[at][number] != EMBED_NULL);
         number += 1u)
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

// The keys of the sound of the skeleton editor in orior's folder. They are the volume in percent, the mute and the id
// of the output, empty for the default one. Then what the folder has of each
#define AUDIO_KEY_VOLUME "r2d.audio-volume"
#define AUDIO_KEY_MUTE "r2d.audio-mute"
#define AUDIO_KEY_DEVICE "r2d.audio-device"
typedef struct
{
    unsigned int volume;
    unsigned int muted;
    char output[AUDIO_OUTPUT_BYTES];
} R2dAudioSaved;
static R2dAudioSaved s_audio_saved = {.volume = R2D_SKELETON_AUDIO_VOLUME_MOST};

// the sound of the skeleton editor as it is now
static R2dAudioSaved r2d_audio_now(void)
{
    R2dSkeletonAudioShown shown;
    EMBED_CALL(r2d_skeleton_audio.view, R2dSkeletonAudioCfg, .shown_out = &shown);
    R2dAudioSaved now = {.volume = shown.volume, .muted = shown.muted};
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = now.output, .src = shown.output, .cap = AUDIO_OUTPUT_BYTES);
    return now;
}

// The sound of the skeleton editor taken from the setting `key`. 1 where the key names a part of it, or 0
static int r2d_audio_applied(const char *key, const char *value)
{
    const R2dAudioSaved now = r2d_audio_now();
    const int device =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = AUDIO_KEY_DEVICE, .cap = LABEL_MAX_LEN);
    const int volume =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = AUDIO_KEY_VOLUME, .cap = LABEL_MAX_LEN);
    const int mute = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = AUDIO_KEY_MUTE, .cap = LABEL_MAX_LEN);
    if (device)
    {
        EMBED_CALL(r2d_skeleton_audio.named, R2dSkeletonAudioCfg, .output = value);
    }
    if (volume || mute)
    {
        unsigned int percent = now.volume;
        if (volume)
        {
            EMBED_CALL(window_preferences_view_percent_read, WindowPreferencesViewCfg, .value = value,
                       .percent_out = &percent);
        }
        const int muted = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = value, .other = "true", .cap = LABEL_MAX_LEN);
        EMBED_CALL(r2d_skeleton_audio.loudness, R2dSkeletonAudioCfg, .volume = percent,
                   .muted = mute ? (unsigned int)(muted != 0) : now.muted);
    }
    s_audio_saved = r2d_audio_now();
    return device || volume || mute;
}

// each part of the sound of the skeleton editor that changed saved in orior's folder
static void r2d_audio_kept(void)
{
    const R2dAudioSaved now = r2d_audio_now();
    if (now.volume != s_audio_saved.volume)
    {
        char number[16];
        VerbaLinea line = mmgr_line_over(number, EMBED_SIZEOF(number));
        mmgr_line_decimal(&line, now.volume, 1u);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(window_preferences_view.setting_save, WindowPreferencesViewCfg, .key = AUDIO_KEY_VOLUME,
                   .value = number);
    }
    if (now.muted != s_audio_saved.muted)
    {
        EMBED_CALL(window_preferences_view.setting_save, WindowPreferencesViewCfg, .key = AUDIO_KEY_MUTE,
                   .value = (now.muted != 0u) ? "true" : "false");
    }
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = now.output, .other = s_audio_saved.output,
                    .cap = AUDIO_OUTPUT_BYTES))
    {
        EMBED_CALL(window_preferences_view.setting_save, WindowPreferencesViewCfg, .key = AUDIO_KEY_DEVICE,
                   .value = now.output);
    }
    s_audio_saved = now;
}

// The number of the skeleton editor taken from the setting `key`. 1 where the key names one, or 0
static int r2d_number_applied(const char *key, const char *value)
{
    const unsigned int at = r2d_spine_number(key);
    if (at == R2D_SKELETON_SIZES)
    {
        return 0;
    }
    unsigned int word = 0u;
    if (r2d_spine_choice(at, value, &word))
    {
        EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = at, .value = word);
        return 1;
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

void r2d_preferences_play_saved(void)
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
    r2d_audio_kept();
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
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->key, .other = R2D_KEY_ANIMATIONS, .cap = LABEL_MAX_LEN))
    {
        r2d->chrome.motion_saved =
            !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->value, .other = "true", .cap = LABEL_MAX_LEN);
        EMBED_CALL(r2d_preferences_layout, WindowPreferencesViewCfg, .view = args->view, .on = 0);
        return;
    }
    if (r2d_audio_applied(args->key, args->value) || r2d_panel_applied(args->key, args->value) ||
        r2d_play_applied(args->key, args->value) || r2d_number_applied(args->key, args->value) ||
        r2d_ground_applied(args->key, args->value))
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

int r2d_preferences_begun(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    WindowPreferencesView *const view = &r2d->preferences_view;
    view->palette_own = &r2d->palette_own;
    view->chrome = &r2d->chrome;
    view->program = &s_r2d_program;
    view->context = r2d;
    return EMBED_CALL(window_preferences_view.begin, WindowPreferencesViewCfg, .view = view);
}

void r2d_preferences_read(const R2dCfg *args)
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
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    r2d->preferences_turning = 1;
    r2d->preferences_system = EMBED_CALL(system_position_title.owner_open, SystemPositionTitleCfg, .owner = r2d->system,
                                         .place = &place, .title = command_line_message("menu.preferences"),
                                         .events = &s_events, .context = r2d, .err_msg = &why);
    r2d->preferences_turning = 0;
    if (r2d->preferences_system == EMBED_NULL)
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
    if (r2d->preferences_system != EMBED_NULL)
    {
        r2d->preferences_turning = 1;
        EMBED_CALL(system_table.close, SystemCfg, .system = r2d->preferences_system);
        EMBED_CALL(system_table.free, SystemCfg, .system = r2d->preferences_system);
        r2d->preferences_system = EMBED_NULL;
        r2d->preferences_turning = 0;
        EMBED_CALL(window_preferences_view.given, WindowPreferencesViewCfg, .view = &r2d->preferences_view);
        // the main window has the focus again, and its outline is lit
        r2d->owed = 1;
    }
}

void r2d_preferences_toggled(const R2dCfg *args)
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

void r2d_preferences_framed(const R2dCfg *args)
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
    if (r2d->preferences_system == EMBED_NULL)
    {
        r2d_preferences_opened(r2d);
    }
    if (r2d->preferences_system == EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(window_preferences_view.shown, WindowPreferencesViewCfg, .view = view);
    EMBED_CALL(window_preferences_view.tick, WindowPreferencesViewCfg, .view = view);
    const Raster *const raster = EMBED_CALL(window_preferences_view.raster, WindowPreferencesViewCfg);
    if (view->pending && (raster->pixels != EMBED_NULL))
    {
        EMBED_CALL(window_preferences_view.draw, WindowPreferencesViewCfg, .view = view);
        EMBED_CALL(system_raster.present, SystemRasterCfg, .system = r2d->preferences_system, .raster = raster,
                   .border_active = r2d->palette->signal, .border_inactive = r2d->palette->line);
    }
}

void r2d_preferences_ended(const R2dCfg *args)
{
    r2d_preferences_closed(args->r2d);
    EMBED_CALL(window_preferences_view.end, WindowPreferencesViewCfg, .view = &args->r2d->preferences_view);
}
