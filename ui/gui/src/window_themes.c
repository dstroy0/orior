// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_themes.c: the palette of the window made for the scheme, for the theme on display and for the color that the
// reader edits (window_themes.h)
#include "window_themes.h"
#include "gui_chrome.h"
#include "gui_palette.h"
#include "window_own.h"
#include "window_setting_values.h"

// The palette made anew: the scheme's colors and the displayed file's tokens. The color settings go over them, and the
// chosen theme's colors over those. Then the frame lays out again, and Preferences' chosen palette comes again from it.
// Last, the chosen theme's icons go to the explorer, and its image to the raster behind the editor
void window_palette_rebuild(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    // the largest monitor, or the window where the system tells no monitor
    EMBED_CALL(gui_palette.rebuild, GuiPaletteCfg,
               .width_max = (window->display_width != 0u) ? window->display_width : window->raster->width,
               .height_max = (window->display_height != 0u) ? window->display_height : window->raster->height);
    // The palette is the same object with new colors. Thus each half of the split reads the colors of its names again
    EMBED_CALL(gui_editor_set.colors_stale, GuiEditorSetCfg);
    EMBED_CALL(window_own_settings_layout, GuiWindowCtx, .on = 1);
}

// the row of Preferences that names the theme of the scheme that shows
static void window_theme_row(const GuiWindowCtx *args)
{
    const CliTheme *const theme = cli_theme_commands_displayed();
    EMBED_CALL(window_preference_row_value, GuiWindowCtx, .window_read = window_own_read(),
               .key = cli_theme_commands_key(), .value = (theme != EMBED_NULL) ? theme->name : CLI_THEME_BASE_NAME);
}

void window_theme_wish_done(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const CliThemeWish wish = cli_theme_commands_wish_taken();
    if (!wish.palette && !wish.scheme)
    {
        return;
    }
    window_theme_row(args);
    EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window_read = window);
    // A color put back takes the one of the scheme here. Its setting goes with the next start
    const Palette *const scheme = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = cli_theme_commands_scheme());
    const unsigned int place = cli_theme_commands_place(wish.color);
    if ((wish.color[0] != '\0') && (place < EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = scheme)))
    {
        EMBED_CALL(
            gui_palette.color_set, GuiPaletteCfg, .at = place,
            .color = EMBED_CALL(palette_scheme.color, PaletteCfg, .scheme = cli_theme_commands_scheme(), .at = place));
        EMBED_CALL(window_own_settings_layout, GuiWindowCtx, .on = 1);
    }
    EMBED_CALL(gui_chrome_set.stages_stale, GuiChromeCfg, .on = wish.scheme || gui_chrome_record.state()->stages_stale);
    gui_redraw.owe();
}

// the themes read from the settings as the window starts, with the palette of the theme and of the scheme
void window_themes_read(const GuiWindowCtx *args)
{
    cli_theme_commands_read(args->entries);
    (void)cli_theme_commands_wish_taken();
    window_theme_row(args);
    // the window made the palette of the dark scheme with no theme as it began
    if ((cli_theme_commands_displayed() != EMBED_NULL) || (cli_theme_commands_scheme() != SCHEME_DARK))
    {
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window_read = args->window_read);
    }
}

// a color of Colors edited while a theme shows, which goes into the theme and into the palette
void window_theme_colored(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    char name[WINDOW_PREFERENCES_TEXT];
    EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = window->palette, .at = args->change->at,
               .name = name, .size = EMBED_SIZEOF(name));
    (void)cli_theme_commands_colored(name, args->change->color);
    // the one color goes into the palette here, and the palette needs no other change
    (void)cli_theme_commands_wish_taken();
    EMBED_CALL(gui_palette.color_set, GuiPaletteCfg, .at = args->change->at, .color = args->change->color);
    EMBED_CALL(window_own_settings_layout, GuiWindowCtx, .on = 1);
}
