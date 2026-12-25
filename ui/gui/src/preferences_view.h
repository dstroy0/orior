// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preferences_view.h: the window of Preferences of a program, over one record. The rows come from the catalog of the
// program, its settings and its plugins (preferences_rows.c). A change saves in orior's folder (preferences_changes.c).
// The input, the draw and the rasters are in preferences_view.c. preferences.h draws the rows.
//
// Tabvla and r2d each hold one record. What differs between them goes through the calls of the record.
#ifndef GUI_PREFERENCES_VIEW_H
#define GUI_PREFERENCES_VIEW_H
#include "../../../includes/callback_cfg/callback_cfg.h"
#include "../../../includes/command_line/command_line.h"
#include "../../../includes/machine/state.h"
#include "../../../includes/plugins/plugins.h"
#include "../../../includes/window/chrome.h"
#include "../../../includes/window/input_event.h"
#include "../../../includes/window/pointer.h"
#include "preferences.h"

// The keys in orior's folder of the settings that each program takes. First come the switch of less motion and the
// still lattice, the zoom, and the locale of the messages. That is a BCP 47 tag such as de or pt-BR, or system. Then
// come the opacities of the bar and the editor. Last come the starts of the key of a color and of the keys of a command
#define GUI_PREFERENCES_REDUCE_KEY "reduce-motion"
#define GUI_PREFERENCES_LATTICE_KEY "freeze-lattice"
#define GUI_PREFERENCES_ZOOM_KEY "zoom"
#define GUI_PREFERENCES_LANGUAGE_KEY "language"
#define GUI_PREFERENCES_BAR_KEY "opacity.bar"
#define GUI_PREFERENCES_EDITOR_KEY "opacity.editor"
#define GUI_PREFERENCES_COLOR_KEY "color."
#define GUI_PREFERENCES_KEYS_KEY "keys."
// the opacities of the bar and the editor of the scheme, in percent, where the settings keep none
#define GUI_PREFERENCES_BAR_PERCENT 30u
#define GUI_PREFERENCES_EDITOR_PERCENT 80u

typedef struct GuiPreferencesViewCfg GuiPreferencesViewCfg;

// What differs between the programs. `applied` takes the setting `key` at the text `value` into what the program draws
// with. `run` runs the command `name` with its `words`, and gives 1 where the program has it. `layout` takes the
// opacities and less motion, and lays the frame out again where `on` is 1.
//
// `colored` takes the color of `change` where the program keeps the colors of its own theme, and gives 1. `tokened`
// takes the color `color` of the token `name` of the plugin `key`. `switched` gives 1 where the switch `key` is on with
// no saved value.
//
// `ranged` gives 1 where the count `key` has a range. It puts the ends of the range into the row
// `row_out`, and into `percent_out` the value that the count starts with. Each of the four is NULL where the program
// has no use for it. Last comes the command that opens Preferences
typedef struct
{
    void (*applied)(const GuiPreferencesViewCfg *args);
    int (*run)(const GuiPreferencesViewCfg *args);
    void (*layout)(const GuiPreferencesViewCfg *args);
    int (*colored)(const GuiPreferencesViewCfg *args);
    void (*tokened)(const GuiPreferencesViewCfg *args);
    int (*switched)(const GuiPreferencesViewCfg *args);
    int (*ranged)(const GuiPreferencesViewCfg *args);
    const char *command;
} GuiPreferencesProgram;

// Preferences of a program: its layout, and the values of its rows. Then the pointer over the window, whether the
// window owes a frame, and the scale of the system there. Then the colors of the chosen plugin. preferences_view.c
// holds the raster of the window and its lattice.
//
// The program gives the rest: its glyphs, its own palette, its chrome and its calls, with a context for the calls
typedef struct
{
    GuiPreferences preferences;
    GuiPreferenceValues values;
    Pointer pointer;
    int pending;
    int system_scale;
    PaletteOwn palette_choice_own;
    PaletteOwn *palette_own;
    WindowChrome *chrome;
    const GuiPreferencesProgram *program;
    void *context;
} GuiPreferencesView;

// The view of a call, and each other thing that a call of Preferences takes
struct GuiPreferencesViewCfg
{
    int by;
    GuiPreferencesView *view;
    const GuiPreferencesView *view_read;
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
    GuiPreferenceRow *row_out;
    int on;
    Color color;
    const CommandLineItem *item;
    const StateEntries *entries;
    const GuiPreferenceChange *change;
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
int gui_preferences_view_begin(const GuiPreferencesViewCfg *args);
// the lattice let go and the rasters emptied, as the program ends
void gui_preferences_view_end(const GuiPreferencesViewCfg *args);
// The settings `entries` of orior's folder taken over the defaults. Each goes through the call `applied` of the
// program. Then the rows read again
void gui_preferences_view_settings_read(const GuiPreferencesViewCfg *args);
// The setting `key` at the text `value` taken, where it is one that each program takes. 1 where it is
int gui_preferences_view_setting_apply(const GuiPreferencesViewCfg *args);
// the setting `key` saved as `value` in orior's folder, or taken out where `value` is NULL
void gui_preferences_view_setting_save(const GuiPreferencesViewCfg *args);
// the zoom in percent times the scale `system_scale` of the system, as a scale
int gui_preferences_view_scale(const GuiPreferencesViewCfg *args);
// the rows of each section read again from the catalog, the settings in `entries` and the plugins
void gui_preferences_view_rows_read(const GuiPreferencesViewCfg *args);
// the rows of Plugins read again in place, as an answer changes outside Preferences
void gui_preferences_view_rights_read(const GuiPreferencesViewCfg *args);
// a percent written into the text `value_out`, a row's value, as a row of Settings says it
void gui_preferences_view_percent_text(const GuiPreferencesViewCfg *args);
// the percent the text `value` writes into `percent_out`, digits alone, at most three, where it does
void gui_preferences_view_percent_read(const GuiPreferencesViewCfg *args);
// the zoom moved a step in where `by` is 1, a step out where it is -1, or to its default where it is 0
void gui_preferences_view_zoom_stepped(const GuiPreferencesViewCfg *args);
// the palette of `change` in the list of Preferences chosen
void gui_preferences_view_palette_choose(const GuiPreferencesViewCfg *args);
// what a key or a press changed in Preferences taken and saved in orior's folder
void gui_preferences_view_change(const GuiPreferencesViewCfg *args);
// one color of a plugin's palette taken as a token of the palette that is the context
void gui_preferences_view_token_each(const PluginColorCfg *args);
// the palette that Preferences shows: the window's, or the window's colors with the chosen plugin's tokens
const Palette *gui_preferences_view_palette(const GuiPreferencesViewCfg *args);
// Preferences opens where it is not open, and closes where it is open
void gui_preferences_view_toggle(const GuiPreferencesViewCfg *args);
// the size that the window of Preferences opens at, into `width_out` and `height_out`, for the scale `system_scale`
void gui_preferences_view_want(const GuiPreferencesViewCfg *args);
// the client of the window sized `width` by `height`, with the scale of the system there
void gui_preferences_view_resize(const GuiPreferencesViewCfg *args);
// the window laid out again at its size where it has a raster, as a zoom or a color changed
void gui_preferences_view_layout(const GuiPreferencesViewCfg *args);
// an input of the window: the rows take it, and the pointer over the window follows it
void gui_preferences_view_input(const GuiPreferencesViewCfg *args);
// the parts of the window that the system moves it and closes it by, into `hits`
void gui_preferences_view_hits(const GuiPreferencesViewCfg *args);
// where the place of `input` is on the window, one of HIT_*
unsigned int gui_preferences_view_hit(const GuiPreferencesViewCfg *args);
// the tick of the open window. The window owes a frame where the lattice painted or a bead moves
void gui_preferences_view_tick(const GuiPreferencesViewCfg *args);
// the window drawn into its raster, where it has one
void gui_preferences_view_draw(const GuiPreferencesViewCfg *args);
// the rasters of the closed window given back to the block
void gui_preferences_view_given(const GuiPreferencesViewCfg *args);
// the lattice of the window still where `on` is 1, and running where it is 0
void gui_preferences_view_paused(const GuiPreferencesViewCfg *args);
// The window of `view` owes a frame where its lattice painted while the window did not show
void gui_preferences_view_shown(const GuiPreferencesViewCfg *args);
// the next time in milliseconds that the lattice of the window paints
unsigned long long gui_preferences_view_deadline_ms(const GuiPreferencesViewCfg *args);
// The raster of the window, to present. Its pixels are NULL until the window has a size
const Raster *gui_preferences_view_raster(const GuiPreferencesViewCfg *args);

typedef struct
{
    int (*begin)(const GuiPreferencesViewCfg *args);
    void (*end)(const GuiPreferencesViewCfg *args);
    void (*settings_read)(const GuiPreferencesViewCfg *args);
    int (*setting_apply)(const GuiPreferencesViewCfg *args);
    void (*setting_save)(const GuiPreferencesViewCfg *args);
    int (*scale)(const GuiPreferencesViewCfg *args);
    void (*rows_read)(const GuiPreferencesViewCfg *args);
    void (*rights_read)(const GuiPreferencesViewCfg *args);
    void (*zoom_stepped)(const GuiPreferencesViewCfg *args);
    void (*palette_choose)(const GuiPreferencesViewCfg *args);
    void (*toggle)(const GuiPreferencesViewCfg *args);
    void (*want)(const GuiPreferencesViewCfg *args);
    void (*resize)(const GuiPreferencesViewCfg *args);
    void (*layout)(const GuiPreferencesViewCfg *args);
    void (*input)(const GuiPreferencesViewCfg *args);
    void (*hits)(const GuiPreferencesViewCfg *args);
    unsigned int (*hit)(const GuiPreferencesViewCfg *args);
    void (*tick)(const GuiPreferencesViewCfg *args);
    void (*draw)(const GuiPreferencesViewCfg *args);
    void (*given)(const GuiPreferencesViewCfg *args);
    void (*paused)(const GuiPreferencesViewCfg *args);
    void (*shown)(const GuiPreferencesViewCfg *args);
    unsigned long long (*deadline_ms)(const GuiPreferencesViewCfg *args);
    const Raster *(*raster)(const GuiPreferencesViewCfg *args);
} GuiPreferencesViewNs;
EMBED_TABLE_LAYOUT(GuiPreferencesViewNs, begin, end, settings_read, setting_apply, setting_save, scale, rows_read,
                   rights_read, zoom_stepped, palette_choose, toggle, want, resize, layout, input, hits, hit, tick,
                   draw, given, paused, shown, deadline_ms, raster);
EMBED_TABLE_STORAGE GuiPreferencesViewNs gui_preferences_view EMBED_UNUSED = {
    .begin = gui_preferences_view_begin,
    .end = gui_preferences_view_end,
    .settings_read = gui_preferences_view_settings_read,
    .setting_apply = gui_preferences_view_setting_apply,
    .setting_save = gui_preferences_view_setting_save,
    .scale = gui_preferences_view_scale,
    .rows_read = gui_preferences_view_rows_read,
    .rights_read = gui_preferences_view_rights_read,
    .zoom_stepped = gui_preferences_view_zoom_stepped,
    .palette_choose = gui_preferences_view_palette_choose,
    .toggle = gui_preferences_view_toggle,
    .want = gui_preferences_view_want,
    .resize = gui_preferences_view_resize,
    .layout = gui_preferences_view_layout,
    .input = gui_preferences_view_input,
    .hits = gui_preferences_view_hits,
    .hit = gui_preferences_view_hit,
    .tick = gui_preferences_view_tick,
    .draw = gui_preferences_view_draw,
    .given = gui_preferences_view_given,
    .paused = gui_preferences_view_paused,
    .shown = gui_preferences_view_shown,
    .deadline_ms = gui_preferences_view_deadline_ms,
    .raster = gui_preferences_view_raster,
};

#endif
