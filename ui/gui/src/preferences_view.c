// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preferences_view.c: the window of Preferences of a program. The code opens and closes it, sizes it, and takes its
// input. It draws the window over its lattice, and gives the rasters back
#include "../../../includes/system_calls/system_calls.h"
#include "../../../includes/window/block.h"
#include "../../../includes/window/window_calls.h"
#include "../../../includes/window/window_ground.h"
#include "preferences_view_internal.h"

// The raster that the window of Preferences draws into, its lattice, and the two rasters that the lattice paints. The
// lattice keeps the places of its two rasters. Thus the four stay together. Each call of this file reads and writes
// them
typedef struct
{
    Raster raster;
    Background ground;
    Raster ground_raster;
    Raster ground_next;
} PreferencesWindow;

static PreferencesWindow s_preferences_window;

int gui_preferences_view_begin(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    s_preferences_window = (PreferencesWindow){0};
    EMBED_CALL(gui_preferences_size.init, GuiPreferencesSizeCfg, .preferences = &view->preferences);
    view->values.zoom_step = GUI_PREFERENCE_ZOOM_DEFAULT_STEP;
    EMBED_CALL(window_pointer.init, PointerCfg, .pointer = &view->pointer);
    if (!EMBED_CALL(window_background.init, BackgroundCfg, .background_fill = &s_preferences_window.ground,
                    .now_ms = clock_milliseconds()))
    {
        return 0;
    }
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &s_preferences_window.ground, .paused = 1,
               .now_ms = clock_milliseconds());
    return 1;
}

void gui_preferences_view_end(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    // no paint draws into the ground as the program lets its rasters go
    EMBED_CALL(window_ground.settled, WindowGroundCfg, .ground = &s_preferences_window.ground);
    s_preferences_window.raster = (Raster){0};
    EMBED_CALL(window_background.free, BackgroundCfg, .background_fill = &s_preferences_window.ground,
               .now_ms = clock_milliseconds());
    s_preferences_window.ground_raster = (Raster){0};
    s_preferences_window.ground_next = (Raster){0};
}

const Palette *gui_preferences_view_palette(const GuiPreferencesViewCfg *args)
{
    return (args->view->preferences.palette_chosen == 0u) ? &args->view->palette_own->colors
                                                          : &args->view->palette_choice_own.colors;
}

// each plugin with a palette listed in Preferences by its id, without one the list holds already
static void preferences_palette_id_each(const PluginIdCfg *args)
{
    // Explicit cast reads the context as the Preferences that the call gave
    GuiPreferences *const preferences = (GuiPreferences *)args->context;
    for (unsigned int at = 0u; at < preferences->palettes; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = preferences->palette_name[at], .other = args->id, .cap = GUI_PREFERENCES_TEXT}))
        {
            return;
        }
    }
    EMBED_CALL(gui_preferences_size.palette_add, GuiPreferencesSizeCfg, .preferences = preferences, .text = args->id);
}

void gui_preferences_view_toggle(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    view->preferences.displayed = !view->preferences.displayed;
    view->preferences.entering = 0;
    view->pending = 1;
    // Preferences opened lists the palettes anew: the window's, then each language plugin's that carries one
    if (view->preferences.displayed)
    {
        EMBED_CALL(gui_preferences_size.palettes_clear, GuiPreferencesSizeCfg, .preferences = &view->preferences);
        EMBED_CALL(gui_preferences_size.palette_add, GuiPreferencesSizeCfg, .preferences = &view->preferences,
                   .text = command_line_message("window-preferences.window-palette"));
        EMBED_CALL(plugins_each_id.palettes_each, PluginsEachIdCfg, .each = preferences_palette_id_each,
                   .context = &view->preferences);
        // the rights' answers can change in a dialog while Preferences does not show
        gui_preferences_view_rights_read(args);
    }
    // Preferences' window closed sends no leave: its pointer goes off with the window, and the main window's pointer
    // follows the next move
    if (!view->preferences.displayed)
    {
        Pointer *const pointer = &view->pointer;
        (void)EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = pointer->x,
                         .y = pointer->y, .shape = pointer->shape, .shown = 0);
    }
    // Preferences' own lattice runs while its window shows, and its clock stays still while the window does not show
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &s_preferences_window.ground,
               .paused = !view->preferences.displayed || view->chrome->lattice_frozen, .now_ms = clock_milliseconds());
}

void gui_preferences_view_want(const GuiPreferencesViewCfg *args)
{
    EMBED_CALL(gui_preferences_scale.want, GuiPreferencesScaleCfg, .palette = &args->view->palette_own->colors,
               .scale = EMBED_CALL(gui_preferences_view_scale, GuiPreferencesViewCfg, .view_read = args->view,
                                   .system_scale = args->system_scale),
               .width_pointer = args->width_out, .height_pointer = args->height_out);
}

void gui_preferences_view_resize(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    const unsigned int width = args->width;
    const unsigned int height = args->height;
    view->system_scale = args->system_scale;
    const int scale = EMBED_CALL(gui_preferences_view_scale, GuiPreferencesViewCfg, .view_read = view,
                                 .system_scale = args->system_scale);
    EMBED_CALL(gui_preferences_width.resize, GuiPreferencesWidthCfg, .preferences = &view->preferences, .width = width,
               .height = height, .scale = scale);
    view->pending = 1;
    // The raster Preferences draws into, and the one its lattice draws into, each at the window's size. The block
    // commits their pages as far as that size reaches. A size past a segment of the block keeps the rasters as they
    // are. The pages go back as the window closes. No paint draws into the ground's rasters while the block makes them
    // again
    EMBED_CALL(window_ground.settled, WindowGroundCfg, .ground = &s_preferences_window.ground);
    Raster drawn = s_preferences_window.raster;
    Raster ground = s_preferences_window.ground_raster;
    Raster ground_next = s_preferences_window.ground_next;
    if (!EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &drawn, .width = width, .height = height,
                    .part = BLOCK_PREFERENCES) ||
        !EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &ground, .width = width, .height = height,
                    .part = BLOCK_PREFERENCES_GROUND) ||
        !EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &ground_next, .width = width, .height = height,
                    .part = BLOCK_PREFERENCES_GROUND, .segment = 1u))
    {
        return;
    }
    s_preferences_window.raster = drawn;
    // Preferences' own lattice positioned over its window at its scale, as the main window's is over the main window
    s_preferences_window.ground_raster = ground;
    s_preferences_window.ground_next = ground_next;
    (void)EMBED_CALL(window_background_raster.layout, BackgroundRasterCfg, .now_ms = clock_milliseconds(),
                     .background_fill = &s_preferences_window.ground, .raster = &s_preferences_window.ground_raster,
                     .raster_next = &s_preferences_window.ground_next, .width = width, .height = height, .scale = scale,
                     .palette = &view->palette_own->colors);
}

void gui_preferences_view_layout(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    if (s_preferences_window.raster.pixels != NULL)
    {
        EMBED_CALL(gui_preferences_view_resize, GuiPreferencesViewCfg, .view = view, .width = view->preferences.width,
                   .height = view->preferences.height, .system_scale = view->system_scale);
    }
}

static void preferences_press(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    if (args->input->button != BUTTON_LEFT)
    {
        return;
    }
    GuiPreferenceChange change;
    (void)EMBED_CALL(gui_preferences_palette_change.press, GuiPreferencesPaletteChangeCfg,
                     .preferences = &view->preferences, .palette = gui_preferences_view_palette(args),
                     .x = args->input->x, .y = args->input->y, .change = &change, .time_ms = clock_milliseconds());
    view->pending = 1;
    EMBED_CALL(gui_preferences_view_change, GuiPreferencesViewCfg, .view = view, .change = &change);
}

static void preferences_move(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    if (view->preferences.sliding || view->preferences.scrolling)
    {
        // a slider or the scrollbar's thumb pressed: the pointer drags it
        GuiPreferenceChange change = {GUI_PREFERENCE_NOTHING, 0u, 0, 0, 0u, 0u};
        if (EMBED_CALL(gui_preferences_palette_change.slide, GuiPreferencesPaletteChangeCfg,
                       .preferences = &view->preferences, .palette = gui_preferences_view_palette(args),
                       .x = args->input->x, .y = args->input->y, .change = &change))
        {
            EMBED_CALL(gui_preferences_view_change, GuiPreferencesViewCfg, .view = view, .change = &change);
        }
        return;
    }
    view->pending = EMBED_CALL(gui_preferences_palette_change.move, GuiPreferencesPaletteChangeCfg,
                               .preferences = &view->preferences, .palette = gui_preferences_view_palette(args),
                               .x = args->input->x, .y = args->input->y) ||
                    view->pending;
}

// the left button let go: the press on a slider or the scrollbar's thumb ends
static void preferences_release(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    if (args->input->button != BUTTON_LEFT)
    {
        return;
    }
    GuiPreferenceChange change = {GUI_PREFERENCE_NOTHING, 0u, 0, 0, 0u, 0u};
    view->pending =
        EMBED_CALL(gui_preferences_palette_change.release, GuiPreferencesPaletteChangeCfg,
                   .preferences = &view->preferences, .palette = gui_preferences_view_palette(args),
                   .x = args->input->x, .y = args->input->y, .change = &change, .time_ms = clock_milliseconds()) ||
        view->pending;
}

static void preferences_key(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    // the command's own keys close it from its own window as they open it from the main one
    CommandLineItem item;
    if (menus_keyed(&(MenusCfg){.name = args->input->name, .item = &item}) &&
        cellul.eq(&(CatenaFinitaCfg){.src = item.command, .other = view->program->command, .cap = LABEL_MAX_LEN}))
    {
        gui_preferences_view_toggle(args);
        return;
    }
    GuiPreferenceChange change;
    EMBED_CALL(gui_preferences_palette_name.key, GuiPreferencesPaletteNameCfg, .preferences = &view->preferences,
               .palette = gui_preferences_view_palette(args), .name = args->input->name, .change = &change);
    EMBED_CALL(gui_preferences_view_change, GuiPreferencesViewCfg, .view = view, .change = &change);
}

// The pointer over the window: the arrow, or the shape of the border that it is on. It goes off as it leaves
static void preferences_pointed(const GuiPreferencesViewCfg *args)
{
    Pointer *const pointer = &args->view->pointer;
    const Input *const input = args->input;
    if (input->type == INPUT_LEFT)
    {
        (void)EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = pointer->x,
                         .y = pointer->y, .shape = pointer->shape, .shown = 0);
        return;
    }
    const unsigned int border =
        EMBED_CALL(window_chrome.pointer_shape, WindowChromeCfg, .hit = gui_preferences_view_hit(args));
    (void)EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = input->x, .y = input->y,
                     .shape = (border != POINTER_SHAPES) ? border : POINTER_ARROW, .shown = 1);
}

void gui_preferences_view_input(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    const Input *const input = args->input;
    if (input->type == INPUT_DOWN)
    {
        preferences_press(args);
    }
    else if (input->type == INPUT_MOVED)
    {
        preferences_move(args);
    }
    else if (input->type == INPUT_UP)
    {
        preferences_release(args);
    }
    else if (input->type == INPUT_LEFT)
    {
        // the pointer gone from its window: nothing is under it
        const Input away = {.type = INPUT_MOVED, .x = -1, .y = -1};
        EMBED_CALL(preferences_move, GuiPreferencesViewCfg, .view = view, .input = &away);
    }
    else if (input->type == INPUT_WHEEL)
    {
        view->pending =
            EMBED_CALL(gui_preferences_palette.wheel, GuiPreferencesPaletteCfg, .preferences = &view->preferences,
                       .palette = gui_preferences_view_palette(args), .rows = input->rows) ||
            view->pending;
    }
    else if (input->type == INPUT_KEY)
    {
        preferences_key(args);
    }
    else if (input->type == INPUT_FOCUS)
    {
        view->preferences.focused = 1;
        view->pending = 1;
    }
    else if (input->type == INPUT_TEXT)
    {
        view->pending = EMBED_CALL(gui_preferences_size.type, GuiPreferencesSizeCfg, .preferences = &view->preferences,
                                   .text = input->text, .size = input->size) ||
                        view->pending;
    }
    if ((input->type == INPUT_MOVED) || (input->type == INPUT_DOWN) || (input->type == INPUT_UP) ||
        (input->type == INPUT_WHEEL) || (input->type == INPUT_LEFT))
    {
        preferences_pointed(args);
    }
}

void gui_preferences_view_hits(const GuiPreferencesViewCfg *args)
{
    const GuiPreferences *const preferences = &args->view_read->preferences;
    ViewHits *const hits = args->hits;
    hits->width = preferences->width;
    hits->height = preferences->height;
    hits->border = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BORDER, .scale = preferences->scale);
    hits->minimize = (Rect){0, 0, 0, 0};
    hits->maximize = (Rect){0, 0, 0, 0};
    hits->close = (Rect){0, 0, 0, 0};
    // The close mark and each section's tab take their presses; the rest of the head moves the window. The head runs
    // from the window's top to the foot of the tabs' row
    hits->client[0] = EMBED_CALL(gui_preferences_row.close_rect, GuiPreferencesRowCfg, .preferences_read = preferences);
    hits->clients = 1u;
    Rect tab = {0, 0, 0, 0};
    for (unsigned int section = 0u; (section < GUI_PREFERENCES_SECTIONS) && (hits->clients < WINDOW_HIT_CLIENTS);
         section += 1u)
    {
        tab = EMBED_CALL(gui_preferences_palette_values.section_rect, GuiPreferencesPaletteValuesCfg,
                         .preferences_read = preferences, .at = section);
        hits->client[hits->clients] = tab;
        hits->clients += 1u;
    }
    // a client's sides are far inside what an int represents
    hits->caption = (Rect){0, 0, (int)preferences->width, tab.y + tab.height};
}

unsigned int gui_preferences_view_hit(const GuiPreferencesViewCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_preferences_view_hits, GuiPreferencesViewCfg, .view_read = args->view, .hits = &hits);
    return EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = args->input->x,
                      .y = args->input->y);
}

void gui_preferences_view_tick(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    // the tabs' beads draw every frame while a press or a release runs, and once more as they come to rest
    const int tab_beads_moving =
        EMBED_CALL(window_buttons.end_ms, ButtonsCfg,
                   .buttons_read = EMBED_CALL(gui_preferences_beads.read, GuiPreferencesPaletteValuesCfg),
                   .time_ms = clock_milliseconds()) != 0ULL;
    const int painted = EMBED_CALL(window_ground.tick, WindowGroundCfg, .palette = &view->palette_own->colors,
                                   .ground = &s_preferences_window.ground);
    view->pending = painted || tab_beads_moving || view->preferences.buttons_moving || view->pending;
    view->preferences.buttons_moving = tab_beads_moving;
}

void gui_preferences_view_draw(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    view->pending = 0;
    if (s_preferences_window.raster.pixels == NULL)
    {
        return;
    }
    view->values.reduced = view->chrome->motion_still;
    // the lattice under the panes where its last layout was at the window's size, else none, with the deep color for
    // it
    const Raster *const ground = &s_preferences_window.ground.raster;
    const int positioned = s_preferences_window.ground.positioned && (ground->pixels != NULL) &&
                           (ground->width == s_preferences_window.raster.width) &&
                           (ground->height == s_preferences_window.raster.height);
    EMBED_CALL(gui_preferences_palette_values.draw, GuiPreferencesPaletteValuesCfg,
               .preferences_read = &view->preferences, .raster = &s_preferences_window.raster,
               .palette = gui_preferences_view_palette(args), .values = &view->values,
               .ground = positioned ? ground : NULL, .time_ms = clock_milliseconds());
}

// The rasters point at nothing, and no draw or paint reads them. The pages of their parts go back. The lattice keeps
// its instance and gives back its pages. A draw then waits for the next size of the window
void gui_preferences_view_given(const GuiPreferencesViewCfg *args)
{
    GuiPreferencesView *const view = args->view;
    EMBED_CALL(window_ground.settled, WindowGroundCfg, .ground = &s_preferences_window.ground);
    s_preferences_window.raster = (Raster){0};
    s_preferences_window.ground_raster = (Raster){0};
    s_preferences_window.ground_next = (Raster){0};
    EMBED_CALL(block_part.given, BlockPartCfg, .part = BLOCK_PREFERENCES, .segment = 0u);
    EMBED_CALL(block_part.given, BlockPartCfg, .part = BLOCK_PREFERENCES_GROUND, .segment = 0u);
    EMBED_CALL(block_part.given, BlockPartCfg, .part = BLOCK_PREFERENCES_GROUND, .segment = 1u);
    EMBED_CALL(window_background.given, BackgroundCfg, .background_fill = &s_preferences_window.ground,
               .now_ms = clock_milliseconds());
}

void gui_preferences_view_paused(const GuiPreferencesViewCfg *args)
{
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &s_preferences_window.ground,
               .paused = args->on, .now_ms = clock_milliseconds());
}

void gui_preferences_view_shown(const GuiPreferencesViewCfg *args)
{
    args->view->pending =
        EMBED_CALL(window_ground.shown, WindowGroundCfg, .ground = &s_preferences_window.ground) || args->view->pending;
}

unsigned long long gui_preferences_view_deadline_ms(const GuiPreferencesViewCfg *args)
{
    (void)args;
    return EMBED_CALL(background_clock.next_deadline_ms, BackgroundClockCfg,
                      .background_fill = &s_preferences_window.ground, .now_ms = clock_milliseconds());
}

const Raster *gui_preferences_view_raster(const GuiPreferencesViewCfg *args)
{
    (void)args;
    return &s_preferences_window.raster;
}
