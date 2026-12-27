// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preferences_view.h: the window of Preferences of a program, over one record. The rows come from the catalog of the
// program, its settings and its plugins (preferences_rows.c). A change saves in orior's folder (preferences_changes.c).
// The input, the draw and the rasters are in preferences_view.c. preferences.h draws the rows.
//
// Each program holds one record. What differs between programs goes through the calls of the record.
#ifndef WINDOW_PREFERENCES_VIEW_H
#define WINDOW_PREFERENCES_VIEW_H
#include "../base/callback_cfg/callback_cfg.h"
#include "../program/command_line/command_line.h"
#include "../program/machine/state.h"
#include "../program/plugins/plugins.h"
#include "chrome.h"
#include "input_event.h"
#include "pointer.h"
#include "preferences.h"

// The keys in orior's folder of the settings that each program takes. First come the switch of less motion and the
// still lattice, the zoom, and the locale of the messages. That is a BCP 47 tag such as de or pt-BR, or system. Then
// come the opacities of the bar and the editor. Last come the starts of the key of a color and of the keys of a command
#define WINDOW_PREFERENCES_REDUCE_KEY "reduce-motion"
#define WINDOW_PREFERENCES_LATTICE_KEY "freeze-lattice"
#define WINDOW_PREFERENCES_ZOOM_KEY "zoom"
#define WINDOW_PREFERENCES_LANGUAGE_KEY "language"
#define WINDOW_PREFERENCES_BAR_KEY "opacity.bar"
#define WINDOW_PREFERENCES_EDITOR_KEY "opacity.editor"
#define WINDOW_PREFERENCES_COLOR_KEY "color."
#define WINDOW_PREFERENCES_KEYS_KEY "keys."
// the opacities of the bar and the editor of the scheme, in percent, where the settings keep none
#define WINDOW_PREFERENCES_BAR_PERCENT 30u
#define WINDOW_PREFERENCES_EDITOR_PERCENT 80u

typedef struct WindowPreferencesViewCfg WindowPreferencesViewCfg;

// The rights of a plugin and the answers of the reader for one right, as the program stores them
#define PREFERENCE_RIGHTS 5u
#define PREFERENCE_RIGHT_UNASKED 0u
#define PREFERENCE_RIGHT_REFUSED 1u
#define PREFERENCE_RIGHT_ALLOWED 2u

// the plugin `id`, its right `right`, the answer to store, and the room for the reason of a refusal
typedef struct
{
    const char *id;
    unsigned int right;
    unsigned int answer;
    VerbaLinea *err_msg;
} PreferenceRightsCfg;

// The rights of the plugins of a program. `plugins_each` gives each plugin that declares a right. `declared` has one
// bit for each right that the plugin declares, with the right 0 in the lowest bit. `right_name` gives the name of a
// right. `answer` reads the answer of the reader. `answer_set` stores it, and gives 0 with the reason where it cannot
typedef struct
{
    void (*plugins_each)(const PluginsEachIdCfg *args);
    unsigned int (*declared)(const PreferenceRightsCfg *args);
    const char *(*right_name)(const PreferenceRightsCfg *args);
    unsigned int (*answer)(const PreferenceRightsCfg *args);
    int (*answer_set)(const PreferenceRightsCfg *args);
} PreferenceRightsNs;
EMBED_TABLE_LAYOUT(PreferenceRightsNs, plugins_each, declared, right_name, answer, answer_set);

// The palettes of a program's plugins. `each` passes on the id of each plugin that has one. `colors` passes on each
// color of the palette of one plugin. `set` keeps the color of a name of it, and gives 1 where it did
typedef struct
{
    void (*each)(const PluginsEachIdCfg *args);
    int (*colors)(const PluginsIdEachCfg *args);
    int (*set)(const PluginsIdNameValueCfg *args);
} PreferencePalettesNs;
EMBED_TABLE_LAYOUT(PreferencePalettesNs, each, colors, set);

// What differs between the programs. `applied` takes the setting `key` at the text `value` into what the program draws
// with. `run` runs the command `name` with its `words`, and gives 1 where the program has it. `layout` takes the
// opacities and less motion, and lays the frame out again where `on` is 1.
//
// `colored` takes the color of `change` where the program keeps the colors of its own theme, and gives 1. `tokened`
// takes the color `color` of the token `name` of the plugin `key`. `switched` gives 1 where the switch `key` is on with
// no saved value.
//
// `ranged` gives 1 where the count `key` has a range. It puts the ends of the range into the row
// `row_out`, and into `percent_out` the value that the count starts with. Each of the four is EMBED_NULL where the
// program has no use for it.
//
// Then comes the command that opens Preferences. `rights` and `palettes` are EMBED_NULL where the program
// has no plugins. Last, `root` gives the tree that the program has open. It is EMBED_NULL where the program opens no
// tree, and it gives EMBED_NULL while none is open
typedef struct
{
    void (*applied)(const WindowPreferencesViewCfg *args);
    int (*run)(const WindowPreferencesViewCfg *args);
    void (*layout)(const WindowPreferencesViewCfg *args);
    int (*colored)(const WindowPreferencesViewCfg *args);
    void (*tokened)(const WindowPreferencesViewCfg *args);
    int (*switched)(const WindowPreferencesViewCfg *args);
    int (*ranged)(const WindowPreferencesViewCfg *args);
    const char *command;
    const PreferenceRightsNs *rights;
    const PreferencePalettesNs *palettes;
    const char *(*root)(void);
} WindowPreferencesProgram;

// Preferences of a program: its layout, and the values of its rows. Then the pointer over the window, whether the
// window owes a frame, and the scale of the system there. Then the colors of the chosen plugin. preferences_view.c
// holds the raster of the window and its lattice.
//
// The program gives the rest: its glyphs, its own palette, its chrome and its calls, with a context for the calls
typedef struct
{
    WindowPreferences preferences;
    WindowPreferenceValues values;
    Pointer pointer;
    int pending;
    int system_scale;
    PaletteOwn palette_choice_own;
    PaletteOwn *palette_own;
    WindowChrome *chrome;
    const WindowPreferencesProgram *program;
    void *context;
} WindowPreferencesView;

// The view of a call, and each other thing that a call of Preferences takes
struct WindowPreferencesViewCfg
{
    int by;
    WindowPreferencesView *view;
    const WindowPreferencesView *view_read;
    const char *key;
    const char *name;
    const char *value;
    char *value_out;
    const char *const *words;
    unsigned int count;
    unsigned int at;
    unsigned int row;
    unsigned int section;
    unsigned int step;
    unsigned int percent;
    unsigned int *percent_out;
    WindowPreferenceRow *row_out;
    int on;
    Color color;
    const CommandLineItem *item;
    const StateEntries *entries;
    const WindowPreferenceChange *change;
    const Input *input;
    unsigned int width;
    unsigned int height;
    int system_scale;
    unsigned int *width_out;
    unsigned int *height_out;
    ViewHits *hits;
};

// The record begun: its layout, its zoom, its pointer and its lattice, still until the window shows. The fields that
// the program gives stay as they are. 1, or 0 where the lattice has no place
int window_preferences_view_begin(const WindowPreferencesViewCfg *args);
// the lattice let go and the rasters emptied, as the program ends
void window_preferences_view_end(const WindowPreferencesViewCfg *args);
// The settings `entries` of orior's folder taken over the defaults. Each goes through the call `applied` of the
// program. Then the rows read again
void window_preferences_view_settings_read(const WindowPreferencesViewCfg *args);
// The setting `key` at the text `value` taken, where it is one that each program takes. 1 where it is
int window_preferences_view_setting_apply(const WindowPreferencesViewCfg *args);
// the setting `key` saved as `value` in orior's folder, or taken out where `value` is EMBED_NULL
void window_preferences_view_setting_save(const WindowPreferencesViewCfg *args);
// the zoom in percent times the scale `system_scale` of the system, as a scale
int window_preferences_view_scale(const WindowPreferencesViewCfg *args);
// the rows of each section read again from the catalog, the settings in `entries` and the plugins
void window_preferences_view_rows_read(const WindowPreferencesViewCfg *args);
// the rows of Plugins read again in place, as an answer changes outside Preferences
void window_preferences_view_rights_read(const WindowPreferencesViewCfg *args);
// a percent written into the text `value_out`, a row's value, as a row of Settings says it
void window_preferences_view_percent_text(const WindowPreferencesViewCfg *args);
// the percent the text `value` writes into `percent_out`, digits alone, at most three, where it does
void window_preferences_view_percent_read(const WindowPreferencesViewCfg *args);
// the zoom moved a step in where `by` is 1, a step out where it is -1, or to its default where it is 0
void window_preferences_view_zoom_stepped(const WindowPreferencesViewCfg *args);
// the palette of `change` in the list of Preferences chosen
void window_preferences_view_palette_choose(const WindowPreferencesViewCfg *args);
// what a key or a press changed in Preferences taken and saved in orior's folder
void window_preferences_view_change(const WindowPreferencesViewCfg *args);
// one color of a plugin's palette taken as a token of the palette that is the context
void window_preferences_view_token_each(const PluginColorCfg *args);
// the palette that Preferences shows: the window's, or the window's colors with the chosen plugin's tokens
const Palette *window_preferences_view_palette(const WindowPreferencesViewCfg *args);
// Preferences opens where it is not open, and closes where it is open
void window_preferences_view_toggle(const WindowPreferencesViewCfg *args);
// the size that the window of Preferences opens at, into `width_out` and `height_out`, for the scale `system_scale`
void window_preferences_view_want(const WindowPreferencesViewCfg *args);
// the client of the window sized `width` by `height`, with the scale of the system there
void window_preferences_view_resize(const WindowPreferencesViewCfg *args);
// the window laid out again at its size where it has a raster, as a zoom or a color changed
void window_preferences_view_layout(const WindowPreferencesViewCfg *args);
// an input of the window: the rows take it, and the pointer over the window follows it
void window_preferences_view_input(const WindowPreferencesViewCfg *args);
// the parts of the window that the system moves it and closes it by, into `hits`
void window_preferences_view_hits(const WindowPreferencesViewCfg *args);
// where the place of `input` is on the window, one of HIT_*
unsigned int window_preferences_view_hit(const WindowPreferencesViewCfg *args);
// the tick of the open window. The window owes a frame where the lattice painted or a bead moves
void window_preferences_view_tick(const WindowPreferencesViewCfg *args);
// the window drawn into its raster, where it has one
void window_preferences_view_draw(const WindowPreferencesViewCfg *args);
// the rasters of the closed window given back to the block
void window_preferences_view_given(const WindowPreferencesViewCfg *args);
// the lattice of the window still where `on` is 1, and running where it is 0
void window_preferences_view_paused(const WindowPreferencesViewCfg *args);
// The window of `view` owes a frame where its lattice painted while the window did not show
void window_preferences_view_shown(const WindowPreferencesViewCfg *args);
// the next time in milliseconds that the lattice of the window paints
unsigned long long window_preferences_view_deadline_ms(const WindowPreferencesViewCfg *args);
// The raster of the window, to present. Its pixels are EMBED_NULL until the window has a size
const Raster *window_preferences_view_raster(const WindowPreferencesViewCfg *args);

typedef struct
{
    int (*begin)(const WindowPreferencesViewCfg *args);
    void (*end)(const WindowPreferencesViewCfg *args);
    void (*settings_read)(const WindowPreferencesViewCfg *args);
    int (*setting_apply)(const WindowPreferencesViewCfg *args);
    void (*setting_save)(const WindowPreferencesViewCfg *args);
    int (*scale)(const WindowPreferencesViewCfg *args);
    void (*rows_read)(const WindowPreferencesViewCfg *args);
    void (*rights_read)(const WindowPreferencesViewCfg *args);
    void (*zoom_stepped)(const WindowPreferencesViewCfg *args);
    void (*palette_choose)(const WindowPreferencesViewCfg *args);
    void (*toggle)(const WindowPreferencesViewCfg *args);
    void (*want)(const WindowPreferencesViewCfg *args);
    void (*resize)(const WindowPreferencesViewCfg *args);
    void (*layout)(const WindowPreferencesViewCfg *args);
    void (*input)(const WindowPreferencesViewCfg *args);
    void (*hits)(const WindowPreferencesViewCfg *args);
    unsigned int (*hit)(const WindowPreferencesViewCfg *args);
    void (*tick)(const WindowPreferencesViewCfg *args);
    void (*draw)(const WindowPreferencesViewCfg *args);
    void (*given)(const WindowPreferencesViewCfg *args);
    void (*paused)(const WindowPreferencesViewCfg *args);
    void (*shown)(const WindowPreferencesViewCfg *args);
    unsigned long long (*deadline_ms)(const WindowPreferencesViewCfg *args);
    const Raster *(*raster)(const WindowPreferencesViewCfg *args);
} WindowPreferencesViewNs;
EMBED_TABLE_LAYOUT(WindowPreferencesViewNs, begin, end, settings_read, setting_apply, setting_save, scale, rows_read,
                   rights_read, zoom_stepped, palette_choose, toggle, want, resize, layout, input, hits, hit, tick,
                   draw, given, paused, shown, deadline_ms, raster);
EMBED_TABLE_STORAGE WindowPreferencesViewNs window_preferences_view EMBED_UNUSED = {
    .begin = window_preferences_view_begin,
    .end = window_preferences_view_end,
    .settings_read = window_preferences_view_settings_read,
    .setting_apply = window_preferences_view_setting_apply,
    .setting_save = window_preferences_view_setting_save,
    .scale = window_preferences_view_scale,
    .rows_read = window_preferences_view_rows_read,
    .rights_read = window_preferences_view_rights_read,
    .zoom_stepped = window_preferences_view_zoom_stepped,
    .palette_choose = window_preferences_view_palette_choose,
    .toggle = window_preferences_view_toggle,
    .want = window_preferences_view_want,
    .resize = window_preferences_view_resize,
    .layout = window_preferences_view_layout,
    .input = window_preferences_view_input,
    .hits = window_preferences_view_hits,
    .hit = window_preferences_view_hit,
    .tick = window_preferences_view_tick,
    .draw = window_preferences_view_draw,
    .given = window_preferences_view_given,
    .paused = window_preferences_view_paused,
    .shown = window_preferences_view_shown,
    .deadline_ms = window_preferences_view_deadline_ms,
    .raster = window_preferences_view_raster,
};

#endif
