// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// palette.h: the colors that the window draws in, one palette a scheme. Each palette has the colors that style.css
// names for it. These are the grounds, the texts, the lines and signals, the bar's and the status bar's, and the
// editor's. A token's color comes by the name that its grammar gives it (palette.c)
#ifndef GUI_PALETTE_H
#define GUI_PALETTE_H
#include "../raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct GuiPaletteAtSizeCfg GuiPaletteAtSizeCfg;
typedef struct GuiPaletteAtCfg GuiPaletteAtCfg;
typedef struct GuiPaletteTextCfg GuiPaletteTextCfg;
typedef struct GuiPaletteForegroundCfg GuiPaletteForegroundCfg;
typedef struct GuiPaletteSizeCfg GuiPaletteSizeCfg;
typedef struct GuiPaletteOwnCfg GuiPaletteOwnCfg;
typedef struct GuiPaletteOwnNameCfg GuiPaletteOwnNameCfg;
typedef struct GuiPaletteOwnBarPercentCfg GuiPaletteOwnBarPercentCfg;
typedef struct GuiPaletteLengthCfg GuiPaletteLengthCfg;
typedef struct GuiPaletteSizeColorCfg GuiPaletteSizeColorCfg;
typedef struct GuiPaletteCfg GuiPaletteCfg;

// The schemes: the dark one, and the light one that the call computes from it. Then the colors of the mark of a file in
// the explorer, --t1 to --t8. The most bytes of a name or a title that the window reads
#define GUI_LABEL_MAX 4096u
#define GUI_SCHEME_DARK 0u
#define GUI_SCHEME_LIGHT 1u
#define GUI_SCHEMES 2u
#define GUI_MARKS 8u
// the terminal's colors a shell names by number, --t0 to --t15
#define GUI_TERMINAL_COLORS 16u

// A token's color: the name its grammar gives it, and the color
typedef struct
{
    const char *name;
    GuiColor color;
} GuiTokenColor;

// The colors of a scheme, named as style.css names them:
//   - the ground, surface, well and deep of the window.
//   - its text at three strengths, and its hairline.
//   - the signal, link, hover and fail colors.
//   - the ink that tints the bar, the side_menu and the status bar, and the tint itself, the ink at its opacity.
//   - the text of the bar and of its titles. The ground of a title that the pointer is on or that is open, and its
//     text then. The text of a path on the bars, and the text of the status bar.
//   - the ground of the editor at the opacity of the editor, its text, line numbers, current line and selection.
//   - the ground of the selection where the keys are elsewhere, the caret, and the indent guide.
//   - the grid lines of a table and the ground of its header row.
//   - the ground of a mark among the text, and that of a fold. The line of a widget over the text.
//   - the grounds of the matches of find, that of the current one stronger.
//   - the selection of the minimap, its match, its slider and the slider in a drag.
//   - the ground of the displayed tab, and the line along it.
//   - the ground of the tool of the side_menu whose window shows, the signal at a share.
//   - the ground of the side pane, the ink at half.
//   - the error, warning and note colors of a diagnostic.
//   - the color of the large name, and that of the eye in the bar.
//   - the shade under a raised thing, and the color of the cuts of TABVLA.
//   - the ash, burn and fire of a fuse, and the white of its hottest core.
//   - the line of the work down its right and along its foot, and the thin line down its left.
//   - the quiet text of the status bar.
//   - the grain over the glass, its alpha the strength of the grain.
//   - the glass and line of a button, and the glint, caustic, rim and shadow of the bead.
//   - the glass of the pointer, the two ends of its rim, its glint and its shadow.
//   - the three colors of the lattice. A point in place takes the first. A moved point goes through the second to the
//     third.
//   - the eight colors of the mark of a file.
//   - the sixteen colors of the terminal, --t0 to --t15.
//   - the tokens of the language of the displayed file, `token_count` of them. The palette of its grammar plugin
//     gives the colors of its token names, none in the scheme.
typedef struct
{
    GuiColor background_fill;
    GuiColor surface;
    GuiColor well;
    GuiColor deep;
    GuiColor text;
    GuiColor text_2;
    GuiColor text_3;
    GuiColor line;
    GuiColor signal;
    GuiColor link;
    GuiColor hover;
    GuiColor fail;
    GuiColor text_color;
    GuiColor glass;
    GuiColor top_menu_text;
    GuiColor top_menu_title;
    GuiColor top_menu_title_hover;
    GuiColor top_menu_bright;
    GuiColor top_menu_path;
    GuiColor status_text;
    GuiColor editor_background;
    GuiColor editor_text;
    GuiColor number;
    GuiColor current;
    GuiColor selection;
    GuiColor selection_idle;
    GuiColor caret;
    GuiColor guide;
    GuiColor table_line;
    GuiColor table_head;
    GuiColor same;
    GuiColor widget_line;
    GuiColor match;
    GuiColor match_on;
    GuiColor map_selection;
    GuiColor map_match;
    GuiColor map_slider;
    GuiColor map_slider_on;
    GuiColor tab_background;
    GuiColor tab_inactive;
    GuiColor tab_line;
    GuiColor side_menu_on;
    GuiColor side_background;
    GuiColor error;
    GuiColor warning;
    GuiColor note;
    GuiColor open_text;
    GuiColor top_menu_mark;
    GuiColor lifted;
    GuiColor incised;
    GuiColor fuse_ash;
    GuiColor fuse_burn;
    GuiColor fuse_fire;
    GuiColor fuse_core;
    GuiColor work_line;
    GuiColor work_left;
    GuiColor status_quiet;
    GuiColor grain;
    GuiColor button;
    GuiColor button_line;
    GuiColor bead_glint;
    GuiColor bead_caustic;
    GuiColor bead_rim;
    GuiColor bead_shadow;
    GuiColor pointer_fill;
    GuiColor pointer_line;
    GuiColor pointer_line_end;
    GuiColor pointer_glint;
    GuiColor pointer_shadow;
    GuiColor dot_up;
    GuiColor dot_stopping;
    GuiColor dot_failed;
    GuiColor lattice[3];
    GuiColor mark[GUI_MARKS];
    GuiColor terminal[GUI_TERMINAL_COLORS];
    const GuiTokenColor *token;
    unsigned int token_count;
} GuiPalette;

// A palette that the window can change: the colors, and the tokens of the displayed language with each token's color
// in the dark scheme. Then the most that the palette of a plugin holds, and the most bytes of the name of a token. Each
// name stays beside its color
#define GUI_PALETTE_TOKENS 96u
#define GUI_PALETTE_TOKEN_NAME 48u
typedef struct
{
    GuiPalette colors;
    GuiTokenColor token[GUI_PALETTE_TOKENS];
    GuiColor token_dark[GUI_PALETTE_TOKENS];
    char token_text[GUI_PALETTE_TOKENS][GUI_PALETTE_TOKEN_NAME];
    unsigned int scheme;
} GuiPaletteOwn;

// The dark palette, which each scheme starts from. A layout reads it, as each scheme has the same names. A color of a
// scheme comes from gui_palette_scheme_color or from an own palette
const GuiPalette *gui_palette(const GuiPaletteCfg *args);
// `own` made the palette of `scheme`, with no tokens; and the ink's tint and the editor's ground positioned at the
// bar's and the editor's opacity
void gui_palette_own_init(const GuiPaletteCfg *args);
// The named color `at` of `scheme`. The light scheme turns the lightness of each dark color over in OKLab. Its hue
// stays, and its chroma stays where sRGB holds it. The colors of light and shade stay as the dark scheme has them.
// These are the shade under a raised thing, the fuse, the grain, and the glint, rim and shadow of the bead and the
// pointer
GuiColor gui_palette_scheme_color(const GuiPaletteCfg *args);
// The color `color` of the dark scheme as the light scheme has it, for a color on no helix. It keeps its hue, its
// chroma where sRGB holds it, its alpha, and its contrast with the ground on the other side of the ground
GuiColor gui_palette_light(GuiColor color);
// The reach of the helix of a concern at the OKLab lightness `lightness` and the hue `hue` in radians. The ray of that
// lightness and hue goes out from gray, and sRGB holds one span of it. The reach is the OKLCH chroma at the end of that
// span. At blue, sRGB holds blue itself past the end of the span. A binary search finds the end, within 2^-20 of the
// bound of the search. Each channel at the reach is within 0.00001 of the largest channel of the edge of sRGB
float gui_palette_reach(float lightness, float hue);
// The tokens of `own` cleared, for the next language's. And the token `name` added with `color`, its color in the dark
// scheme, a name at max or longer than a token's name holds left out
void gui_palette_tokens_clear(const GuiPaletteOwnCfg *args);
void gui_palette_token_add(const GuiPaletteOwnNameCfg *args);
// The tokens of `own`, one concern, put in the colors of its scheme once each token is in. Each scheme puts them on the
// helix of the concern (theory/luminance_ceiling/LuminanceCeiling/Helix.lean). The dark scheme reads it from its far
// end
void gui_palette_tokens_place(const GuiPaletteOwnCfg *args);
void gui_palette_opacity_layout(const GuiPaletteOwnBarPercentCfg *args);
// the palette's colors by name, its tokens after them: how many. The name of the one `at`, into `size` bytes;
// its color; and it set in `own`, with what depends on it
unsigned int gui_palette_color_count(const GuiPaletteLengthCfg *args);
void gui_palette_color_name(const GuiPaletteAtCfg *args);
GuiColor gui_palette_color_get(const GuiPaletteAtCfg *args);
void gui_palette_color_set(const GuiPaletteOwnCfg *args);
// the value of a color in hex, `#rrggbb`, or `#rrggbbaa` where it is not opaque, into `size` bytes. Then such a value
// read, with or without its `#`, where six digits take the alpha of `current`. The result is 1, or 0 where it is no
// color
void gui_palette_value_text(const GuiPaletteSizeColorCfg *args);
int gui_palette_value_read(const GuiPaletteTextCfg *args);
// the least contrast that a color of text has with the color under it, in tenths of a ratio. Level AA of WCAG 2 asks
// this of text
#define GUI_PALETTE_CONTRAST_MIN 45u
// the contrast of `foreground_color` over `back`, in tenths of a ratio from 10 to 210 as WCAG 2 measures it, rounded
// down. Where they are translucent, `back` goes over `background_fill`, and `foreground_color` over that
unsigned int gui_palette_contrast(const GuiPaletteForegroundCfg *args);
// whether the named color `at` is text under the least contrast with a color that it sits on. The result is 1, with
// its contrast in `tenths` and the name of that color in `under`, `size` bytes. It is 0 for a color over the least,
// and for a color that is no text
int gui_palette_color_low(const GuiPaletteAtSizeCfg *args);
// a contrast in tenths as its ratio, `2.8:1`, into `size` bytes
void gui_palette_contrast_text(const GuiPaletteSizeCfg *args);
// the color of the token of `length` bytes at `name` among the tokens of the palette. A dotted token takes the color
// of the longest head of it that the tokens hold. Where neither keyword.foreground.1 nor keyword.foreground is among
// them, keyword.foreground.1 takes the color of a keyword. Where no head is, the result is the text color of the editor
GuiColor gui_palette_token(const GuiPaletteLengthCfg *args);
struct GuiPaletteAtSizeCfg
{
    const GuiPalette *palette;
    unsigned int at;
    unsigned long long size;
    unsigned int *tenths;
    char *under;
};

struct GuiPaletteAtCfg
{
    const GuiPalette *palette;
    unsigned int at;
    char *name;
    unsigned long long size;
};

struct GuiPaletteTextCfg
{
    const char *text_read;
    unsigned long long length;
    GuiColor current;
    GuiColor *color_pointer;
};

struct GuiPaletteForegroundCfg
{
    GuiColor foreground_color;
    GuiColor back;
    GuiColor background_fill;
};

struct GuiPaletteSizeCfg
{
    unsigned long long size;
    char *text;
    unsigned int tenths_value;
};

struct GuiPaletteOwnCfg
{
    GuiPaletteOwn *own;
    unsigned int at;
    GuiColor color;
};

struct GuiPaletteOwnNameCfg
{
    GuiPaletteOwn *own;
    const char *name;
    GuiColor color;
};

struct GuiPaletteOwnBarPercentCfg
{
    GuiPaletteOwn *own;
    unsigned int bar_percent;
    unsigned int editor_percent;
};

struct GuiPaletteLengthCfg
{
    const GuiPalette *palette;
    unsigned long long length;
    const char *name_read;
};

struct GuiPaletteSizeColorCfg
{
    unsigned long long size;
    GuiColor color;
    char *text;
    int alpha_always;
};

struct GuiPaletteCfg
{
    unsigned int scheme;
    GuiPaletteOwn *own;
    unsigned int at;
};

typedef struct
{
    const GuiPalette *(*palette)(const GuiPaletteCfg *args);
    void (*own_init)(const GuiPaletteCfg *args);
    GuiColor (*color)(const GuiPaletteCfg *args);
} GuiPaletteSchemeNs;
EMBED_TABLE_LAYOUT(GuiPaletteSchemeNs, palette, own_init, color);
EMBED_TABLE_STORAGE GuiPaletteSchemeNs gui_palette_scheme EMBED_UNUSED = {
    .palette = gui_palette,
    .own_init = gui_palette_own_init,
    .color = gui_palette_scheme_color,
};

typedef struct
{
    void (*opacity_layout)(const GuiPaletteOwnBarPercentCfg *args);
} GuiPaletteOwnBarPercentNs;
EMBED_TABLE_LAYOUT(GuiPaletteOwnBarPercentNs, opacity_layout);
EMBED_TABLE_STORAGE GuiPaletteOwnBarPercentNs gui_palette_own_bar_percent EMBED_UNUSED = {
    .opacity_layout = gui_palette_opacity_layout,
};

typedef struct
{
    unsigned int (*name_count)(const GuiPaletteLengthCfg *args);
    GuiColor (*token)(const GuiPaletteLengthCfg *args);
} GuiPaletteLengthNs;
EMBED_TABLE_LAYOUT(GuiPaletteLengthNs, name_count, token);
EMBED_TABLE_STORAGE GuiPaletteLengthNs gui_palette_length EMBED_UNUSED = {
    .name_count = gui_palette_color_count,
    .token = gui_palette_token,
};

typedef struct
{
    void (*name_name)(const GuiPaletteAtCfg *args);
    GuiColor (*name_color)(const GuiPaletteAtCfg *args);
} GuiPaletteAtNs;
EMBED_TABLE_LAYOUT(GuiPaletteAtNs, name_name, name_color);
EMBED_TABLE_STORAGE GuiPaletteAtNs gui_palette_at EMBED_UNUSED = {
    .name_name = gui_palette_color_name,
    .name_color = gui_palette_color_get,
};

typedef struct
{
    void (*name_set)(const GuiPaletteOwnCfg *args);
    void (*tokens_clear)(const GuiPaletteOwnCfg *args);
    void (*tokens_place)(const GuiPaletteOwnCfg *args);
} GuiPaletteOwnNs;
EMBED_TABLE_LAYOUT(GuiPaletteOwnNs, name_set, tokens_clear, tokens_place);
EMBED_TABLE_STORAGE GuiPaletteOwnNs gui_palette_own EMBED_UNUSED = {
    .name_set = gui_palette_color_set,
    .tokens_clear = gui_palette_tokens_clear,
    .tokens_place = gui_palette_tokens_place,
};

typedef struct
{
    void (*token_add)(const GuiPaletteOwnNameCfg *args);
} GuiPaletteOwnNameNs;
EMBED_TABLE_LAYOUT(GuiPaletteOwnNameNs, token_add);
EMBED_TABLE_STORAGE GuiPaletteOwnNameNs gui_palette_own_name EMBED_UNUSED = {
    .token_add = gui_palette_token_add,
};

typedef struct
{
    void (*value_text)(const GuiPaletteSizeColorCfg *args);
} GuiPaletteSizeColorNs;
EMBED_TABLE_LAYOUT(GuiPaletteSizeColorNs, value_text);
EMBED_TABLE_STORAGE GuiPaletteSizeColorNs gui_palette_size_color EMBED_UNUSED = {
    .value_text = gui_palette_value_text,
};

typedef struct
{
    int (*value_read)(const GuiPaletteTextCfg *args);
} GuiPaletteTextNs;
EMBED_TABLE_LAYOUT(GuiPaletteTextNs, value_read);
EMBED_TABLE_STORAGE GuiPaletteTextNs gui_palette_text EMBED_UNUSED = {
    .value_read = gui_palette_value_read,
};

typedef struct
{
    unsigned int (*contrast)(const GuiPaletteForegroundCfg *args);
} GuiPaletteForegroundNs;
EMBED_TABLE_LAYOUT(GuiPaletteForegroundNs, contrast);
EMBED_TABLE_STORAGE GuiPaletteForegroundNs gui_palette_foreground EMBED_UNUSED = {
    .contrast = gui_palette_contrast,
};

typedef struct
{
    int (*name_low)(const GuiPaletteAtSizeCfg *args);
} GuiPaletteAtSizeNs;
EMBED_TABLE_LAYOUT(GuiPaletteAtSizeNs, name_low);
EMBED_TABLE_STORAGE GuiPaletteAtSizeNs gui_palette_at_size EMBED_UNUSED = {
    .name_low = gui_palette_color_low,
};

typedef struct
{
    void (*contrast_text)(const GuiPaletteSizeCfg *args);
} GuiPaletteSizeNs;
EMBED_TABLE_LAYOUT(GuiPaletteSizeNs, contrast_text);
EMBED_TABLE_STORAGE GuiPaletteSizeNs gui_palette_size EMBED_UNUSED = {
    .contrast_text = gui_palette_contrast_text,
};

#endif
