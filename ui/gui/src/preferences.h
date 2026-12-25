// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preferences.h: File, Preferences, in a system window of its own, drawn in the window's own terms. It shows one
// section at a time, beside a quiet list of the sections. Each row of a section is a sentence that tells its value.
// Only how bright each thing is tells them apart, with no line or ground about any of them.
//
// Colors differs: it is a grid of the palette's colors, each with its swatch, its name and its value. The reader types
// a value in as hex. The grid marks a color of text under the least contrast with its ratio. A row over the grid tells
// what the window draws each color on. The window holds what each row sets, and acts on each change here
// (preferences.c).
#ifndef GUI_WINDOW_PREFERENCES_H
#define GUI_WINDOW_PREFERENCES_H
#include "../../../includes/glass/glass.h"
#include "../../../includes/window/button.h"
#include "../../../includes/window/frame.h"
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/palette.h"
#include "../../../includes/window/scrollbar.h"
#include "embed_dispatch_layout.h"

typedef struct GuiPreferencesPaletteValuesCfg GuiPreferencesPaletteValuesCfg;
typedef struct GuiPreferencesValuesCfg GuiPreferencesValuesCfg;
typedef struct GuiPreferencesPaletteChangeCfg GuiPreferencesPaletteChangeCfg;
typedef struct GuiPreferencesPaletteNameCfg GuiPreferencesPaletteNameCfg;
typedef struct GuiPreferencesWidthCfg GuiPreferencesWidthCfg;
typedef struct GuiPreferencesScaleCfg GuiPreferencesScaleCfg;
typedef struct GuiPreferencesPercentCfg GuiPreferencesPercentCfg;
typedef struct GuiPreferencesStepCfg GuiPreferencesStepCfg;
typedef struct GuiPreferencesSizeCfg GuiPreferencesSizeCfg;
typedef struct GuiPreferencesPaletteCfg GuiPreferencesPaletteCfg;
typedef struct GuiPreferencesCfg GuiPreferencesCfg;
typedef struct GuiPreferencesRowCfg GuiPreferencesRowCfg;

// the sections, the rows of Settings, the zoom's steps, and the opacities' step and max. Also the sizes in unscaled
// pixels: how far everything is from the edges of what it is in, a row's height, and the text's size. Also a cell of
// the grid's width and height, the swatch's side, the code's size, and the displayed tab's underline. Last, the max
// bytes of a value's text and of a color's name
#define GUI_PREFERENCES_SETTINGS 0u
#define GUI_PREFERENCES_SHORTCUTS 1u
#define GUI_PREFERENCES_FONTS 2u
#define GUI_PREFERENCES_FILES 3u
#define GUI_PREFERENCES_MODIFIED 4u
#define GUI_PREFERENCES_NOTIFICATIONS 5u
#define GUI_PREFERENCES_SYNC 6u
#define GUI_PREFERENCES_THEME 7u
#define GUI_PREFERENCES_COLORS 8u
#define GUI_PREFERENCES_PLUGINS 9u
#define GUI_PREFERENCES_SECTIONS 10u
// The types of a row: a row from a catalog item takes its type from the item's arguments. It is the zoom's steps, a
// percent on a slider, a switch, a count, or text typed in place. Or it is one of a list of choices that `note` holds,
// each choice with '|' at its end. A row of a command is a button that runs the command. A row of a command's keys
// holds the keys, and a press or Enter takes the next keys pressed as its keys. A line tells a setting in force, its
// value and its file.
//
// A range is a count between two ends, on a slider
#define GUI_PREFERENCE_TYPE_ZOOM 0u
#define GUI_PREFERENCE_TYPE_PERCENT 1u
#define GUI_PREFERENCE_TYPE_SWITCH 2u
#define GUI_PREFERENCE_TYPE_COUNT 3u
#define GUI_PREFERENCE_TYPE_TEXT 4u
#define GUI_PREFERENCE_TYPE_CHOICE 5u
#define GUI_PREFERENCE_TYPE_ACTION 6u
#define GUI_PREFERENCE_TYPE_KEY 7u
#define GUI_PREFERENCE_TYPE_LINE 8u
#define GUI_PREFERENCE_TYPE_RANGE 9u
// the max rows every section holds together
#define GUI_PREFERENCE_ROWS_MAX 1024u
#define GUI_PREFERENCE_ZOOM_STEPS 13u
#define GUI_PREFERENCE_ZOOM_DEFAULT_STEP 5u
#define GUI_PREFERENCE_OPACITY_STEP 10u
#define GUI_PREFERENCE_OPACITY_MAX 100u
#define GUI_PREFERENCES_EDGE 24
#define GUI_PREFERENCES_TAB_LINE 2
#define GUI_PREFERENCES_ROW 30
#define GUI_PREFERENCES_SIZE 13u
#define GUI_PREFERENCES_CELL_WIDTH 320
#define GUI_PREFERENCES_CELL 24
#define GUI_PREFERENCES_SWATCH 14
#define GUI_PREFERENCES_NAME_WIDTH 175
#define GUI_PREFERENCES_VALUE_WIDTH 66
#define GUI_PREFERENCES_CODE 12u
#define GUI_PREFERENCES_TEXT 64u
#define GUI_PREFERENCES_CONTRASTS 1024u
#define GUI_PREFERENCES_CLOSE_WIDTH 32
#define GUI_PREFERENCES_CLOSE_SIDE 9
// the palettes' list at the grid's left: the max listed, the window's and the language plugins', and its width
#define GUI_PREFERENCES_PALETTES 64u
#define GUI_PREFERENCES_LIST_WIDTH 150
// the most script plugins that the plugins' list at the left of Plugins holds
#define GUI_PREFERENCES_SCRIPTS 64u
// a row's label column, a control's width, a slider's track and thumb, a switch's box, a field's inset and a button's
// inset, unscaled
#define GUI_PREFERENCES_LABEL_WIDTH 200
#define GUI_PREFERENCES_CONTROL_WIDTH 260
#define GUI_PREFERENCES_TRACK 4
#define GUI_PREFERENCES_THUMB 13
#define GUI_PREFERENCES_BOX 14
#define GUI_PREFERENCES_FIELD_INSET 4
#define GUI_PREFERENCES_BUTTON_INSET 10
// the gap the line of a slider leaves each side of its thumb, unscaled
#define GUI_PREFERENCES_THUMB_RING 2
// The max pixels that a corner's rounding takes at any scale. The corners come in pairs, the outer edge and the inner
// edge one pixel in. The pairs are at the rounding, at half of it, and at half the track's thickness. The last pair is
// the window's rounding and the ring between its outer edge and its inner edge. Each pair holds the top left, the top
// right, the bottom left and the bottom right
#define GUI_PREFERENCES_CORNER_MAX 32u
#define GUI_PREFERENCES_CORNER_OUTER 0u
#define GUI_PREFERENCES_CORNER_INNER 1u
#define GUI_PREFERENCES_CORNER_SMALL_OUTER 2u
#define GUI_PREFERENCES_CORNER_SMALL_INNER 3u
#define GUI_PREFERENCES_CORNER_TRACK_OUTER 4u
#define GUI_PREFERENCES_CORNER_TRACK_INNER 5u
#define GUI_PREFERENCES_CORNER_EDGES 6u
#define GUI_PREFERENCES_TOP_LEFT 0u
#define GUI_PREFERENCES_TOP_RIGHT 1u
#define GUI_PREFERENCES_BOTTOM_LEFT 2u
#define GUI_PREFERENCES_BOTTOM_RIGHT 3u

// One row of a section: its label, and the setting's key in settings.json, or the command that a button runs. Also its
// type, and the section that shows it. Then its value as the row tells it, an empty value where nothing sets it. Last,
// what more it tells: the choices of a choice, the text that a button carries, or the file that a line's setting comes
// from. `least` and `most` are the ends of a range
typedef struct
{
    char label[GUI_PREFERENCES_TEXT];
    char key[GUI_PREFERENCES_TEXT];
    unsigned int type;
    unsigned int section;
    char value[GUI_PREFERENCES_TEXT];
    char note[GUI_PREFERENCES_TEXT * 2u];
    unsigned int least;
    unsigned int most;
} GuiPreferenceRow;

// What the rows of Settings are at: the zoom's step, and the bar's and the editor's opacity in percent. Also whether
// the window shows less motion, and the rows themselves, as the window reads them from the catalog and the settings
typedef struct
{
    unsigned int zoom_step;
    unsigned int bar_percent;
    unsigned int editor_percent;
    int reduced;
    GuiPreferenceRow row[GUI_PREFERENCE_ROWS_MAX];
    unsigned int rows;
} GuiPreferenceValues;

// What a key or a press changed, for the window to act on:
//
// - nothing.
// - Preferences closed.
// - the row `at` moved `by` steps. Where `round` is on, a move past its end goes back round to its start.
// - the color `at` of the palette's named colors made `color`.
// - the row `at` given the text typed in Preferences' `entered`.
// - the row `at` set to the share `share` of its slider, in thousandths.
// - the button of the row `at` pressed.
// - the keys of the row `at` set to the keys named in `entered`, or those keys taken off.
// - the palette `at` of the list chosen, for the window to hand in its colors.
//
// A row's `at` counts every section's rows. A color's `at` counts the palette's colors from its first. Thus a plugin's
// token has its name among them, past the window's named colors
#define GUI_PREFERENCE_NOTHING 0u
#define GUI_PREFERENCE_CLOSED 1u
#define GUI_PREFERENCE_STEPPED 2u
#define GUI_PREFERENCE_COLORED 3u
#define GUI_PREFERENCE_TYPED 4u
#define GUI_PREFERENCE_SLID 5u
#define GUI_PREFERENCE_ACTED 6u
#define GUI_PREFERENCE_KEYED 7u
#define GUI_PREFERENCE_UNKEYED 8u
#define GUI_PREFERENCE_PALETTE 9u
typedef struct
{
    unsigned int type;
    unsigned int at;
    int by;
    int round;
    Color color;
    unsigned int share;
} GuiPreferenceChange;

// Preferences' layout pixels in pixels at its scale, scaled as its window takes its size. They are an edge, a row's
// height, the label's column, a control's width, a field's inset and a button's inset. Also a slider's track and thumb,
// a switch's box, the rounding of a field and a button, and the text's size
typedef struct
{
    int edge;
    int row;
    int label;
    int control;
    int inset;
    int button;
    int track;
    int thumb;
    int box;
    unsigned int radius;
    unsigned int text;
} GuiPreferencesPixels;

// Preferences: whether it shows, the displayed section, the marked row or color, and the grid's first row in view. Also
// whether the reader types a value, what the reader typed, and how much. Then its window's client size and its scale, a
// percent. Then whether the pointer is on its close mark, and whether its window holds the focus. Its edge shows that
// focus in the signal, and the main window's work then does not. Then where the pointer last was, -1 before it first
// comes into the window.
//
// Then each section's first row among all rows, its count of rows, and the displayed section's first row and count.
// Then each row's type, as the window sets it, and whether the next keys pressed are a row's keys. Then whether the
// pointer drags the marked row's slider, and its sizes at its scale. Then the scrollbar beside a section's rows, and
// whether the pointer drags its thumb. Then a slider's thumb, a disc that the window makes as a mask as it takes its
// size.
//
// Then the palettes' list at the colors' grid's left. It holds each palette's name: the window's first, then each
// language plugin's id. With them go how many, the chosen one, and the list's first row in view. Then the first of the
// palette's colors that the grid shows. It is 0 for the window's palette. For a plugin's, it is the count of the
// window's named colors, since the plugin's tokens are after them.
//
// Then the plugins' list at the left of Plugins. It holds the id of each plugin that declares a right. With them go how
// many, the chosen one, and the list's first row in view. Each plugin's rows are together in the section. The first of
// each is from the section's first row, and its count follows.
//
// Last, the tabs' beads of water, one a section, which a press on a tab sinks. With them goes whether they moved in the
// last frame. Thus the window draws the frame after they rest.
typedef struct
{
    unsigned int section_first[GUI_PREFERENCES_SECTIONS];
    unsigned int section_rows[GUI_PREFERENCES_SECTIONS];
    unsigned int first;
    unsigned int rows;
    char palette_name[GUI_PREFERENCES_PALETTES][GUI_PREFERENCES_TEXT];
    unsigned int palettes;
    unsigned int palette_chosen;
    unsigned int palette_top;
    unsigned int color_first;
    char plugin_name[GUI_PREFERENCES_SCRIPTS][GUI_PREFERENCES_TEXT];
    unsigned int plugins;
    unsigned int plugin_chosen;
    unsigned int plugin_top;
    unsigned int plugin_first[GUI_PREFERENCES_SCRIPTS];
    unsigned int plugin_rows[GUI_PREFERENCES_SCRIPTS];
    unsigned int type[GUI_PREFERENCE_ROWS_MAX];
    int capturing;
    int sliding;
    int pointer_x;
    int pointer_y;
    int displayed;
    unsigned int section;
    unsigned int marked;
    unsigned int top;
    int entering;
    char entered[GUI_PREFERENCES_TEXT];
    unsigned int entered_length;
    unsigned int width;
    unsigned int height;
    int scale;
    int close_pointed;
    int focused;
    GuiPreferencesPixels pixels;
    // each section's tab's width in pixels: its name, the editor's tab's padding each side and the space after it
    int tab_width[GUI_PREFERENCES_SECTIONS];
    Scrollbar scrollbar;
    int scrolling;
    RasterMask thumb;
    unsigned char thumb_cover[SCROLLBAR_SIDE_MAX * SCROLLBAR_SIDE_MAX];
    RasterMask thumb_ring;
    unsigned char thumb_ring_cover[SCROLLBAR_SIDE_MAX * SCROLLBAR_SIDE_MAX];
    RasterMask corner[GUI_PREFERENCES_CORNER_EDGES][4];
    unsigned char corner_cover[GUI_PREFERENCES_CORNER_EDGES][4]
                              [GUI_PREFERENCES_CORNER_MAX * GUI_PREFERENCES_CORNER_MAX];
    int buttons_moving;
} GuiPreferences;

// a Preferences that does not show, at its first section
void gui_preferences_init(const GuiPreferencesSizeCfg *args);
// its palettes' list emptied, with the window's palette chosen
void gui_preferences_palettes_clear(const GuiPreferencesSizeCfg *args);
// the palette named `text` listed after those listed. One past the max stays out
void gui_preferences_palette_add(const GuiPreferencesSizeCfg *args);
// The plugins' list of Plugins emptied, and the chosen one kept. Then the plugin `text` listed after those listed, its
// rows none. One past the max stays out
void gui_preferences_plugins_clear(const GuiPreferencesSizeCfg *args);
void gui_preferences_plugin_add(const GuiPreferencesSizeCfg *args);
// the first row and the count of rows of the displayed section. In Plugins, they are the chosen plugin's, and a chosen
// plugin past the list's end is the first
void gui_preferences_shown(const GuiPreferencesSizeCfg *args);
// its window's client `width` by `height` at `scale`, and the grid's rows in view go with it
void gui_preferences_resize(const GuiPreferencesWidthCfg *args);
// The size at `scale` that shows every color of `palette` in two columns. Where `glyphs` is not NULL, the width also
// holds every tab and the close mark
void gui_preferences_want(const GuiPreferencesScaleCfg *args);
// the percent of a step of the zoom, and the step of a percent: 1, or 0 where no step has that percent
unsigned int gui_preference_zoom_percent(const GuiPreferencesStepCfg *args);
int gui_preference_zoom_step(const GuiPreferencesCfg *args);
// a value `step` of the zoom, or a percent, moved `by`, no further than its ends. Where `round` is on, a move past its
// end goes back round to its start
unsigned int gui_preference_zoom_move(const GuiPreferencesStepCfg *args);
unsigned int gui_preference_opacity_move(const GuiPreferencesPercentCfg *args);
// the row `row` of Settings as its sentence: what comes before its value, ending in `is `, and its value, each into
// `size` bytes
void gui_preference_sentence(const GuiPreferencesValuesCfg *args);
// where it all is in its window: what it covers, the client whole
Rect gui_preferences_rect(const GuiPreferencesPaletteValuesCfg *args);
// the close mark at the head's right end
Rect gui_preferences_close_rect(const GuiPreferencesRowCfg *args);
// a section's name in the list
Rect gui_preferences_section_rect(const GuiPreferencesPaletteValuesCfg *args);
// a row of Settings
Rect gui_preferences_row_rect(const GuiPreferencesRowCfg *args);
// the colors' grid's cells across and in view
unsigned int gui_preferences_cells_across(const GuiPreferencesPaletteValuesCfg *args);
// a color's cell, empty where it is out of view
Rect gui_preferences_cell_rect(const GuiPreferencesPaletteValuesCfg *args);
// the palette `at` of the list's row, empty where it is out of view or the list holds none
Rect gui_preferences_list_rect(const GuiPreferencesPaletteValuesCfg *args);
// the plugin `at` of the plugins' list's row, empty where it is out of view or Plugins does not show
Rect gui_preferences_plugin_rect(const GuiPreferencesPaletteValuesCfg *args);
// the keys of its window, with `name` as the editor names a key. Up and Down mark a row or a color. Left and Right move
// a row's value, or mark a color beside. PageUp and PageDown show a section. Enter starts the entry of a color's value
// and takes it, and Escape leaves the entry or closes it. The change goes into `change`
void gui_preferences_key(const GuiPreferencesPaletteNameCfg *args);
// typed text: the hex of a color's value in its entry, with the rest passed over. 1 where the call took it
int gui_preferences_type(const GuiPreferencesSizeCfg *args);
// a press at x, y of its window at `time_ms`. The close mark closes it. A tab shows a section and sinks its bead. A row
// moves a step on and round. A color gets the mark, and the entry of its value starts. 1 where it landed on one, with
// the change into `change`
int gui_preferences_press(const GuiPreferencesPaletteChangeCfg *args);
// the pointer moved to x, y, which marks the row or color under it and the close mark. 1 where a mark moved
int gui_preferences_move(const GuiPreferencesPaletteChangeCfg *args);
// the pointer at x while it drags a slider. The slider's share there goes into `change`. 1 where the pointer drags a
// slider
int gui_preferences_slide(const GuiPreferencesPaletteChangeCfg *args);
// the press let go at `time_ms`. The slider goes with it, and a tab's bead springs back
int gui_preferences_release(const GuiPreferencesPaletteChangeCfg *args);
// where the row `row` draws its control: its slider, switch, field, button or keys
Rect gui_preferences_control_rect(const GuiPreferencesRowCfg *args);
// the wheel moves the grid `rows`. 1 where it moved
int gui_preferences_wheel(const GuiPreferencesPaletteCfg *args);
// The beads of the tabs, to read. preferences.c keeps them
const Buttons *gui_preferences_buttons(const GuiPreferencesPaletteValuesCfg *args);
// Its window's whole client on the ground of the widget at `time_ms`, with each bead of a tab as its press is
void gui_preferences_draw(const GuiPreferencesPaletteValuesCfg *args);
struct GuiPreferencesPaletteValuesCfg
{
    const Palette *palette;
    const GuiPreferenceValues *values;
    const GuiPreferences *preferences_read;
    unsigned int at;
    Raster *raster;
    const Raster *ground;
    unsigned long long time_ms;
};

struct GuiPreferencesValuesCfg
{
    const GuiPreferenceValues *values;
    unsigned int row;
    char *output;
    char *value;
    unsigned long long size;
};

struct GuiPreferencesPaletteChangeCfg
{
    GuiPreferences *preferences;
    const Palette *palette;
    GuiPreferenceChange *change;
    int x;
    int y;
    unsigned long long time_ms;
};

struct GuiPreferencesPaletteNameCfg
{
    GuiPreferences *preferences;
    const Palette *palette;
    const char *name;
    GuiPreferenceChange *change;
};

struct GuiPreferencesWidthCfg
{
    GuiPreferences *preferences;
    unsigned int width;
    unsigned int height;
    int scale;
};

struct GuiPreferencesScaleCfg
{
    int scale;
    const Palette *palette;
    unsigned int *width_pointer;
    unsigned int *height_pointer;
};

struct GuiPreferencesPercentCfg
{
    unsigned int percent;
    int by;
    int round;
};

struct GuiPreferencesStepCfg
{
    unsigned int step;
    int by;
    int round;
};

struct GuiPreferencesSizeCfg
{
    GuiPreferences *preferences;
    unsigned long long size;
    const char *text;
};

struct GuiPreferencesPaletteCfg
{
    GuiPreferences *preferences;
    const Palette *palette;
    int rows;
};

struct GuiPreferencesCfg
{
    unsigned int percent;
    unsigned int *step_pointer;
};

struct GuiPreferencesRowCfg
{
    unsigned int row;
    const GuiPreferences *preferences_read;
};

typedef struct
{
    void (*init)(const GuiPreferencesSizeCfg *args);
    int (*type)(const GuiPreferencesSizeCfg *args);
    void (*palettes_clear)(const GuiPreferencesSizeCfg *args);
    void (*palette_add)(const GuiPreferencesSizeCfg *args);
    void (*plugins_clear)(const GuiPreferencesSizeCfg *args);
    void (*plugin_add)(const GuiPreferencesSizeCfg *args);
    void (*shown)(const GuiPreferencesSizeCfg *args);
} GuiPreferencesSizeNs;
EMBED_TABLE_LAYOUT(GuiPreferencesSizeNs, init, type, palettes_clear, palette_add, plugins_clear, plugin_add, shown);
EMBED_TABLE_STORAGE GuiPreferencesSizeNs gui_preferences_size EMBED_UNUSED = {
    .init = gui_preferences_init,
    .type = gui_preferences_type,
    .palettes_clear = gui_preferences_palettes_clear,
    .palette_add = gui_preferences_palette_add,
    .plugins_clear = gui_preferences_plugins_clear,
    .plugin_add = gui_preferences_plugin_add,
    .shown = gui_preferences_shown,
};

typedef struct
{
    const Buttons *(*read)(const GuiPreferencesPaletteValuesCfg *args);
} GuiPreferencesButtonsNs;
EMBED_TABLE_LAYOUT(GuiPreferencesButtonsNs, read);
EMBED_TABLE_STORAGE GuiPreferencesButtonsNs gui_preferences_beads EMBED_UNUSED = {
    .read = gui_preferences_buttons,
};

typedef struct
{
    void (*resize)(const GuiPreferencesWidthCfg *args);
} GuiPreferencesWidthNs;
EMBED_TABLE_LAYOUT(GuiPreferencesWidthNs, resize);
EMBED_TABLE_STORAGE GuiPreferencesWidthNs gui_preferences_width EMBED_UNUSED = {
    .resize = gui_preferences_resize,
};

typedef struct
{
    void (*want)(const GuiPreferencesScaleCfg *args);
} GuiPreferencesScaleNs;
EMBED_TABLE_LAYOUT(GuiPreferencesScaleNs, want);
EMBED_TABLE_STORAGE GuiPreferencesScaleNs gui_preferences_scale EMBED_UNUSED = {
    .want = gui_preferences_want,
};

typedef struct
{
    unsigned int (*preference_zoom_percent)(const GuiPreferencesStepCfg *args);
    unsigned int (*preference_zoom_move)(const GuiPreferencesStepCfg *args);
} GuiPreferencesStepNs;
EMBED_TABLE_LAYOUT(GuiPreferencesStepNs, preference_zoom_percent, preference_zoom_move);
EMBED_TABLE_STORAGE GuiPreferencesStepNs gui_preferences_step EMBED_UNUSED = {
    .preference_zoom_percent = gui_preference_zoom_percent,
    .preference_zoom_move = gui_preference_zoom_move,
};

typedef struct
{
    int (*preference_zoom_step)(const GuiPreferencesCfg *args);
} GuiPreferencesNs;
EMBED_TABLE_LAYOUT(GuiPreferencesNs, preference_zoom_step);
EMBED_TABLE_STORAGE GuiPreferencesNs gui_preferences EMBED_UNUSED = {
    .preference_zoom_step = gui_preference_zoom_step,
};

typedef struct
{
    unsigned int (*preference_opacity_move)(const GuiPreferencesPercentCfg *args);
} GuiPreferencesPercentNs;
EMBED_TABLE_LAYOUT(GuiPreferencesPercentNs, preference_opacity_move);
EMBED_TABLE_STORAGE GuiPreferencesPercentNs gui_preferences_percent EMBED_UNUSED = {
    .preference_opacity_move = gui_preference_opacity_move,
};

typedef struct
{
    void (*preference_sentence)(const GuiPreferencesValuesCfg *args);
} GuiPreferencesValuesNs;
EMBED_TABLE_LAYOUT(GuiPreferencesValuesNs, preference_sentence);
EMBED_TABLE_STORAGE GuiPreferencesValuesNs gui_preferences_values EMBED_UNUSED = {
    .preference_sentence = gui_preference_sentence,
};

typedef struct
{
    Rect (*rect)(const GuiPreferencesPaletteValuesCfg *args);
    Rect (*section_rect)(const GuiPreferencesPaletteValuesCfg *args);
    unsigned int (*cells_across)(const GuiPreferencesPaletteValuesCfg *args);
    Rect (*cell_rect)(const GuiPreferencesPaletteValuesCfg *args);
    Rect (*list_rect)(const GuiPreferencesPaletteValuesCfg *args);
    Rect (*plugin_rect)(const GuiPreferencesPaletteValuesCfg *args);
    void (*draw)(const GuiPreferencesPaletteValuesCfg *args);
} GuiPreferencesPaletteValuesNs;
EMBED_TABLE_LAYOUT(GuiPreferencesPaletteValuesNs, rect, section_rect, cells_across, cell_rect, list_rect, plugin_rect,
                   draw);
EMBED_TABLE_STORAGE GuiPreferencesPaletteValuesNs gui_preferences_palette_values EMBED_UNUSED = {
    .rect = gui_preferences_rect,
    .section_rect = gui_preferences_section_rect,
    .cells_across = gui_preferences_cells_across,
    .cell_rect = gui_preferences_cell_rect,
    .list_rect = gui_preferences_list_rect,
    .plugin_rect = gui_preferences_plugin_rect,
    .draw = gui_preferences_draw,
};

typedef struct
{
    Rect (*close_rect)(const GuiPreferencesRowCfg *args);
    Rect (*row_rect)(const GuiPreferencesRowCfg *args);
    Rect (*control_rect)(const GuiPreferencesRowCfg *args);
} GuiPreferencesRowNs;
EMBED_TABLE_LAYOUT(GuiPreferencesRowNs, close_rect, row_rect, control_rect);
EMBED_TABLE_STORAGE GuiPreferencesRowNs gui_preferences_row EMBED_UNUSED = {
    .close_rect = gui_preferences_close_rect,
    .row_rect = gui_preferences_row_rect,
    .control_rect = gui_preferences_control_rect,
};

typedef struct
{
    void (*key)(const GuiPreferencesPaletteNameCfg *args);
} GuiPreferencesPaletteNameNs;
EMBED_TABLE_LAYOUT(GuiPreferencesPaletteNameNs, key);
EMBED_TABLE_STORAGE GuiPreferencesPaletteNameNs gui_preferences_palette_name EMBED_UNUSED = {
    .key = gui_preferences_key,
};

typedef struct
{
    int (*press)(const GuiPreferencesPaletteChangeCfg *args);
    int (*move)(const GuiPreferencesPaletteChangeCfg *args);
    int (*slide)(const GuiPreferencesPaletteChangeCfg *args);
    int (*release)(const GuiPreferencesPaletteChangeCfg *args);
} GuiPreferencesPaletteChangeNs;
EMBED_TABLE_LAYOUT(GuiPreferencesPaletteChangeNs, press, move, slide, release);
EMBED_TABLE_STORAGE GuiPreferencesPaletteChangeNs gui_preferences_palette_change EMBED_UNUSED = {
    .press = gui_preferences_press,
    .move = gui_preferences_move,
    .slide = gui_preferences_slide,
    .release = gui_preferences_release,
};

typedef struct
{
    int (*wheel)(const GuiPreferencesPaletteCfg *args);
} GuiPreferencesPaletteNs;
EMBED_TABLE_LAYOUT(GuiPreferencesPaletteNs, wheel);
EMBED_TABLE_STORAGE GuiPreferencesPaletteNs gui_preferences_palette EMBED_UNUSED = {
    .wheel = gui_preferences_wheel,
};

#endif
