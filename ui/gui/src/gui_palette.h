// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_palette.h: the palette of the program. Its colors come from the scheme, the tokens of a language, the settings,
// the theme and the accent of a plugin, in that order. It is static state of gui_palette.c, one for each program. The
// caller lays the window out for the new colors, and draws (gui_palette.c)
#ifndef GUI_PALETTE_H
#define GUI_PALETTE_H
#include "../../../includes/window/palette.h"
#include "embed_dispatch_layout.h"

typedef struct GuiPaletteCfg GuiPaletteCfg;

// The key of the view whose language gives the tokens. Then the id of a language plugin with the name of one of its
// tokens. Then a color and its place among the names of the palette, and the text of an accent. Last, the opacity of
// the bar and of the editor in percent, and the size of the largest image of a theme
struct GuiPaletteCfg
{
    const char *key;
    const char *id;
    const char *name;
    unsigned int at;
    Color color;
    const char *accent;
    unsigned int bar_percent;
    unsigned int editor_percent;
    unsigned int width_max;
    unsigned int height_max;
};

// the palette begun at the dark scheme: its colors, which stay at one address
const Palette *gui_palette_begin(void);
// the palette's own record, for Preferences to change
PaletteOwn *gui_palette_own(void);
// The tokens of the language of the view `key` loaded, where the palette holds another view's. A view with no path and
// a language with no plugin take the tokens of the scheme
void gui_palette_tokens_load(const GuiPaletteCfg *args);
// The palette made again from the scheme. The tokens, the settings, the theme and the accent go over it. The image of
// the theme then loads at most `width_max` wide and `height_max` high
void gui_palette_rebuild(const GuiPaletteCfg *args);
// the color at the place `at` of the names of the palette set to `color`
void gui_palette_color_set(const GuiPaletteCfg *args);
// The color of the token `name` set where the palette holds the tokens of the plugin `id`. 1 where it does
int gui_palette_token_set(const GuiPaletteCfg *args);
// the accent of the last plugin that set one, empty for none. 1 where it changed
int gui_palette_accent_set(const GuiPaletteCfg *args);
// the opacity of the bar and of the editor put in the colors
void gui_palette_opacity(const GuiPaletteCfg *args);

typedef struct
{
    const Palette *(*begin)(void);
    PaletteOwn *(*own)(void);
    void (*tokens_load)(const GuiPaletteCfg *args);
    void (*rebuild)(const GuiPaletteCfg *args);
    void (*color_set)(const GuiPaletteCfg *args);
    int (*token_set)(const GuiPaletteCfg *args);
    int (*accent_set)(const GuiPaletteCfg *args);
    void (*opacity)(const GuiPaletteCfg *args);
} GuiPaletteNs;
EMBED_TABLE_LAYOUT(GuiPaletteNs, begin, own, tokens_load, rebuild, color_set, token_set, accent_set, opacity);
EMBED_TABLE_STORAGE GuiPaletteNs gui_palette EMBED_UNUSED = {
    .begin = gui_palette_begin,
    .own = gui_palette_own,
    .tokens_load = gui_palette_tokens_load,
    .rebuild = gui_palette_rebuild,
    .color_set = gui_palette_color_set,
    .token_set = gui_palette_token_set,
    .accent_set = gui_palette_accent_set,
    .opacity = gui_palette_opacity,
};

#endif
