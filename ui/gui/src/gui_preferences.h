// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_preferences.h: Preferences of the program, static state of gui_preferences.c. Each call here is the call of that
// name in preferences_view.h. It gives that call the program's own record, and the caller gives the other arguments
// (gui_preferences.c)
#ifndef GUI_PREFERENCES_H
#define GUI_PREFERENCES_H
#include "../../../includes/window/pointer.h"
#include "../../../includes/window/preferences_view.h"
#include "embed_dispatch_layout.h"

typedef struct GuiPreferencesCfg GuiPreferencesCfg;

// The palette that Preferences changes, the calls of the program and their context. Then a row's key and its value
struct GuiPreferencesCfg
{
    PaletteOwn *palette_own;
    const WindowPreferencesProgram *program;
    void *context;
    const char *key;
    const char *value;
};

// Preferences to read, and the pointer drawn on its window. Then Preferences with nothing in it, as the window begins.
// Then Preferences begun on the palette, the program and the chrome of the main window. 1, or 0 where the lattice has
// no place.
//
// Then a frame owed, the window of Preferences closed by the system, and the focus gone from it. Last, the row whose
// key is `key` given the value `value`, where one is, with a frame owed
const WindowPreferencesView *gui_preferences_state(void);
Pointer *gui_preferences_pointer(void);
void gui_preferences_clear(void);
int gui_preferences_begin(const GuiPreferencesCfg *args);
void gui_preferences_owed(void);
void gui_preferences_closed(void);
void gui_preferences_blurred(void);
void gui_preferences_row_value(const GuiPreferencesCfg *args);
// the calls of preferences_view.h on the program's Preferences
int gui_preferences_setting_apply(const WindowPreferencesViewCfg *args);
void gui_preferences_settings_read(const WindowPreferencesViewCfg *args);
void gui_preferences_rows_read(const WindowPreferencesViewCfg *args);
void gui_preferences_rights_read(const WindowPreferencesViewCfg *args);
void gui_preferences_zoom_stepped(const WindowPreferencesViewCfg *args);
void gui_preferences_palette_choose(const WindowPreferencesViewCfg *args);
void gui_preferences_toggle(const WindowPreferencesViewCfg *args);
void gui_preferences_want(const WindowPreferencesViewCfg *args);
void gui_preferences_layout(const WindowPreferencesViewCfg *args);
void gui_preferences_input(const WindowPreferencesViewCfg *args);
void gui_preferences_resize(const WindowPreferencesViewCfg *args);
void gui_preferences_draw(const WindowPreferencesViewCfg *args);
void gui_preferences_given(const WindowPreferencesViewCfg *args);
void gui_preferences_shown(const WindowPreferencesViewCfg *args);
void gui_preferences_tick(const WindowPreferencesViewCfg *args);
void gui_preferences_hits(const WindowPreferencesViewCfg *args);
void gui_preferences_end(const WindowPreferencesViewCfg *args);

typedef struct
{
    const WindowPreferencesView *(*state)(void);
    Pointer *(*pointer)(void);
    void (*clear)(void);
    int (*begin)(const GuiPreferencesCfg *args);
    void (*owed)(void);
    void (*closed)(void);
    void (*blurred)(void);
    void (*row_value)(const GuiPreferencesCfg *args);
} GuiPreferencesRecordNs;
EMBED_TABLE_LAYOUT(GuiPreferencesRecordNs, state, pointer, clear, begin, owed, closed, blurred, row_value);
EMBED_TABLE_STORAGE GuiPreferencesRecordNs gui_preferences_record EMBED_UNUSED = {
    .state = gui_preferences_state,
    .pointer = gui_preferences_pointer,
    .clear = gui_preferences_clear,
    .begin = gui_preferences_begin,
    .owed = gui_preferences_owed,
    .closed = gui_preferences_closed,
    .blurred = gui_preferences_blurred,
    .row_value = gui_preferences_row_value,
};

typedef struct
{
    int (*setting_apply)(const WindowPreferencesViewCfg *args);
    void (*settings_read)(const WindowPreferencesViewCfg *args);
    void (*rows_read)(const WindowPreferencesViewCfg *args);
    void (*rights_read)(const WindowPreferencesViewCfg *args);
    void (*zoom_stepped)(const WindowPreferencesViewCfg *args);
    void (*palette_choose)(const WindowPreferencesViewCfg *args);
    void (*toggle)(const WindowPreferencesViewCfg *args);
    void (*want)(const WindowPreferencesViewCfg *args);
    void (*layout)(const WindowPreferencesViewCfg *args);
    void (*input)(const WindowPreferencesViewCfg *args);
    void (*resize)(const WindowPreferencesViewCfg *args);
    void (*draw)(const WindowPreferencesViewCfg *args);
    void (*given)(const WindowPreferencesViewCfg *args);
    void (*shown)(const WindowPreferencesViewCfg *args);
    void (*tick)(const WindowPreferencesViewCfg *args);
    void (*hits)(const WindowPreferencesViewCfg *args);
    void (*end)(const WindowPreferencesViewCfg *args);
} GuiPreferencesNs;
EMBED_TABLE_LAYOUT(GuiPreferencesNs, setting_apply, settings_read, rows_read, rights_read, zoom_stepped, palette_choose,
                   toggle, want, layout, input, resize, draw, given, shown, tick, hits, end);
EMBED_TABLE_STORAGE GuiPreferencesNs gui_preferences EMBED_UNUSED = {
    .setting_apply = gui_preferences_setting_apply,
    .settings_read = gui_preferences_settings_read,
    .rows_read = gui_preferences_rows_read,
    .rights_read = gui_preferences_rights_read,
    .zoom_stepped = gui_preferences_zoom_stepped,
    .palette_choose = gui_preferences_palette_choose,
    .toggle = gui_preferences_toggle,
    .want = gui_preferences_want,
    .layout = gui_preferences_layout,
    .input = gui_preferences_input,
    .resize = gui_preferences_resize,
    .draw = gui_preferences_draw,
    .given = gui_preferences_given,
    .shown = gui_preferences_shown,
    .tick = gui_preferences_tick,
    .hits = gui_preferences_hits,
    .end = gui_preferences_end,
};

#endif
