// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// palette.h: the colors that the window draws in, one palette a scheme. Each palette has the colors that style.css
// names for it. These are the grounds, the texts, the lines and signals, the bar's and the status bar's, and the
// editor's. A token's color comes by the name that its grammar gives it (palette.c)
#ifndef PALETTE_H
#define PALETTE_H
#include "../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct PaletteAtSizeCfg PaletteAtSizeCfg;
typedef struct PaletteAtCfg PaletteAtCfg;
typedef struct PaletteTextCfg PaletteTextCfg;
typedef struct PaletteForegroundCfg PaletteForegroundCfg;
typedef struct PaletteSizeCfg PaletteSizeCfg;
typedef struct PaletteOwnCfg PaletteOwnCfg;
typedef struct PaletteOwnNameCfg PaletteOwnNameCfg;
typedef struct PaletteOwnBarPercentCfg PaletteOwnBarPercentCfg;
typedef struct PaletteLengthCfg PaletteLengthCfg;
typedef struct PaletteSizeColorCfg PaletteSizeColorCfg;
typedef struct PaletteCfg PaletteCfg;
typedef struct PaletteProgramCfg PaletteProgramCfg;

// The schemes: the dark one, and the light one that the call computes from it. Then the colors of the mark of a file,
// --t1 to --t8. The most bytes of a name or a title that the window reads
#define LABEL_MAX 4096u
#define SCHEME_DARK 0u
#define SCHEME_LIGHT 1u
#define SCHEMES 2u
#define WINDOW_MARKS 8u
// the terminal's colors a shell names by number, --t0 to --t15
#define TERMINAL_COLORS 16u
// the most colors that a program adds to the palette
#define PALETTE_PROGRAM_COLORS 8u

// A token's color: the name its grammar gives it, and the color
typedef struct
{
    const char *name;
    Color color;
} TokenColor;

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
//   - the shade under a raised thing.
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
//   - the colors that the program adds, in the order of its table.
//   - the tokens of the language of the displayed file, `token_count` of them. The palette of its grammar plugin
//     gives the colors of its token names, none in the scheme.
typedef struct
{
    Color background_fill;
    Color surface;
    Color well;
    Color deep;
    Color text;
    Color text_2;
    Color text_3;
    Color line;
    Color signal;
    Color link;
    Color hover;
    Color fail;
    Color text_color;
    Color glass;
    Color top_menu_text;
    Color top_menu_title;
    Color top_menu_title_hover;
    Color top_menu_bright;
    Color top_menu_path;
    Color status_text;
    Color editor_background;
    Color editor_text;
    Color number;
    Color current;
    Color selection;
    Color selection_idle;
    Color caret;
    Color guide;
    Color table_line;
    Color table_head;
    Color same;
    Color widget_line;
    Color match;
    Color match_on;
    Color map_selection;
    Color map_match;
    Color map_slider;
    Color map_slider_on;
    Color tab_background;
    Color tab_inactive;
    Color tab_line;
    Color side_menu_on;
    Color side_background;
    Color error;
    Color warning;
    Color note;
    Color lifted;
    Color fuse_ash;
    Color fuse_burn;
    Color fuse_fire;
    Color fuse_core;
    Color work_line;
    Color work_left;
    Color status_quiet;
    Color grain;
    Color button;
    Color button_line;
    Color bead_glint;
    Color bead_caustic;
    Color bead_rim;
    Color bead_shadow;
    Color pointer_fill;
    Color pointer_line;
    Color pointer_line_end;
    Color pointer_glint;
    Color pointer_shadow;
    Color dot_up;
    Color dot_stopping;
    Color dot_failed;
    Color lattice[3];
    Color mark[WINDOW_MARKS];
    Color terminal[TERMINAL_COLORS];
    Color program[PALETTE_PROGRAM_COLORS];
    const TokenColor *token;
    unsigned int token_count;
} Palette;

// A palette that the window can change: the colors, and the tokens of the displayed language with each token's color
// in the dark scheme. Then the most that the palette of a plugin holds, and the most bytes of the name of a token. Each
// name stays beside its color
#define PALETTE_TOKENS 96u
#define PALETTE_TOKEN_NAME 48u
typedef struct
{
    Palette colors;
    TokenColor token[PALETTE_TOKENS];
    Color token_dark[PALETTE_TOKENS];
    char token_text[PALETTE_TOKENS][PALETTE_TOKEN_NAME];
    unsigned int scheme;
} PaletteOwn;

// The colors that the program adds: `count` of `colors`, each with its name and its color in the dark scheme. The table
// lasts as long as the program. At most PALETTE_PROGRAM_COLORS go in. The call comes before the first palette, and each
// palette then has them after the colors of the window
void palette_program_colors(const PaletteProgramCfg *args);
// The dark palette, which each scheme starts from. A layout reads it, as each scheme has the same names. A color of a
// scheme comes from palette_scheme_color or from an own palette
const Palette *window_palette(const PaletteCfg *args);
// `own` made the palette of `scheme`, with no tokens; and the ink's tint and the editor's ground positioned at the
// bar's and the editor's opacity
void palette_own_init(const PaletteCfg *args);
// The named color `at` of `scheme`. The light scheme turns the lightness of each dark color over in OKLab. Its hue
// stays, and its chroma stays where sRGB holds it. The colors of light and shade stay as the dark scheme has them.
// These are the shade under a raised thing, the fuse, the grain, and the glint, rim and shadow of the bead and the
// pointer
Color palette_scheme_color(const PaletteCfg *args);
// The color `color` of the dark scheme as the light scheme has it, for a color on no helix. It keeps its hue, its
// chroma where sRGB holds it, its alpha, and its contrast with the ground on the other side of the ground
Color window_palette_light(Color color);
// The reach of the helix of a concern at the OKLab lightness `lightness` and the hue `hue` in radians. The ray of that
// lightness and hue goes out from gray, and sRGB holds one span of it. The reach is the OKLCH chroma at the end of that
// span. At blue, sRGB holds blue itself past the end of the span. A binary search finds the end, within 2^-20 of the
// bound of the search. Each channel at the reach is within 0.00001 of the largest channel of the edge of sRGB
float window_palette_reach(float lightness, float hue);
// The tokens of `own` cleared, for the next language's. And the token `name` added with `color`, its color in the dark
// scheme, a name at max or longer than a token's name holds left out
void palette_tokens_clear(const PaletteOwnCfg *args);
void palette_token_add(const PaletteOwnNameCfg *args);
// The tokens of `own`, one concern, put in the colors of its scheme once each token is in. Each scheme puts them on the
// helix of the concern (theory/luminance_ceiling/LuminanceCeiling/Helix.lean). The dark scheme reads it from its far
// end
void palette_tokens_place(const PaletteOwnCfg *args);
void palette_opacity_layout(const PaletteOwnBarPercentCfg *args);
// the palette's colors by name, its tokens after them: how many. The name of the one `at`, into `size` bytes;
// its color; and it set in `own`, with what depends on it
unsigned int palette_color_count(const PaletteLengthCfg *args);
void palette_color_name(const PaletteAtCfg *args);
Color palette_color_get(const PaletteAtCfg *args);
void palette_color_set(const PaletteOwnCfg *args);
// the value of a color in hex, `#rrggbb`, or `#rrggbbaa` where it is not opaque, into `size` bytes. Then such a value
// read, with or without its `#`, where six digits take the alpha of `current`. The result is 1, or 0 where it is no
// color
void palette_value_text(const PaletteSizeColorCfg *args);
int palette_value_read(const PaletteTextCfg *args);
// the least contrast that a color of text has with the color under it, in tenths of a ratio. Level AA of WCAG 2 asks
// this of text
#define PALETTE_CONTRAST_MIN 45u
// the contrast of `foreground_color` over `back`, in tenths of a ratio from 10 to 210 as WCAG 2 measures it, rounded
// down. Where they are translucent, `back` goes over `background_fill`, and `foreground_color` over that
unsigned int palette_contrast(const PaletteForegroundCfg *args);
// whether the named color `at` is text under the least contrast with a color that it sits on. The result is 1, with
// its contrast in `tenths` and the name of that color in `under`, `size` bytes. It is 0 for a color over the least,
// and for a color that is no text
int palette_color_low(const PaletteAtSizeCfg *args);
// a contrast in tenths as its ratio, `2.8:1`, into `size` bytes
void palette_contrast_text(const PaletteSizeCfg *args);
// the color of the token of `length` bytes at `name` among the tokens of the palette. A dotted token takes the color
// of the longest head of it that the tokens hold. Where neither keyword.foreground.1 nor keyword.foreground is among
// them, keyword.foreground.1 takes the color of a keyword. Where no head is, the result is the text color of the editor
Color palette_token(const PaletteLengthCfg *args);
struct PaletteAtSizeCfg
{
    const Palette *palette;
    unsigned int at;
    unsigned long long size;
    unsigned int *tenths;
    char *under;
};

struct PaletteAtCfg
{
    const Palette *palette;
    unsigned int at;
    char *name;
    unsigned long long size;
};

struct PaletteTextCfg
{
    const char *text_read;
    unsigned long long length;
    Color current;
    Color *color_pointer;
};

struct PaletteForegroundCfg
{
    Color foreground_color;
    Color back;
    Color background_fill;
};

struct PaletteSizeCfg
{
    unsigned long long size;
    char *text;
    unsigned int tenths_value;
};

struct PaletteOwnCfg
{
    PaletteOwn *own;
    unsigned int at;
    Color color;
};

struct PaletteOwnNameCfg
{
    PaletteOwn *own;
    const char *name;
    Color color;
};

struct PaletteOwnBarPercentCfg
{
    PaletteOwn *own;
    unsigned int bar_percent;
    unsigned int editor_percent;
};

struct PaletteLengthCfg
{
    const Palette *palette;
    unsigned long long length;
    const char *name_read;
};

struct PaletteSizeColorCfg
{
    unsigned long long size;
    Color color;
    char *text;
    int alpha_always;
};

struct PaletteCfg
{
    unsigned int scheme;
    PaletteOwn *own;
    unsigned int at;
};

struct PaletteProgramCfg
{
    const TokenColor *colors;
    unsigned int count;
};

typedef struct
{
    void (*colors)(const PaletteProgramCfg *args);
} PaletteProgramNs;
EMBED_TABLE_LAYOUT(PaletteProgramNs, colors);
EMBED_TABLE_STORAGE PaletteProgramNs palette_program EMBED_UNUSED = {
    .colors = palette_program_colors,
};

typedef struct
{
    const Palette *(*palette)(const PaletteCfg *args);
    void (*own_init)(const PaletteCfg *args);
    Color (*color)(const PaletteCfg *args);
} PaletteSchemeNs;
EMBED_TABLE_LAYOUT(PaletteSchemeNs, palette, own_init, color);
EMBED_TABLE_STORAGE PaletteSchemeNs palette_scheme EMBED_UNUSED = {
    .palette = window_palette,
    .own_init = palette_own_init,
    .color = palette_scheme_color,
};

typedef struct
{
    void (*opacity_layout)(const PaletteOwnBarPercentCfg *args);
} PaletteOwnBarPercentNs;
EMBED_TABLE_LAYOUT(PaletteOwnBarPercentNs, opacity_layout);
EMBED_TABLE_STORAGE PaletteOwnBarPercentNs palette_own_bar_percent EMBED_UNUSED = {
    .opacity_layout = palette_opacity_layout,
};

typedef struct
{
    unsigned int (*name_count)(const PaletteLengthCfg *args);
    Color (*token)(const PaletteLengthCfg *args);
} PaletteLengthNs;
EMBED_TABLE_LAYOUT(PaletteLengthNs, name_count, token);
EMBED_TABLE_STORAGE PaletteLengthNs palette_length EMBED_UNUSED = {
    .name_count = palette_color_count,
    .token = palette_token,
};

typedef struct
{
    void (*name_name)(const PaletteAtCfg *args);
    Color (*name_color)(const PaletteAtCfg *args);
} PaletteAtNs;
EMBED_TABLE_LAYOUT(PaletteAtNs, name_name, name_color);
EMBED_TABLE_STORAGE PaletteAtNs window_palette_at EMBED_UNUSED = {
    .name_name = palette_color_name,
    .name_color = palette_color_get,
};

typedef struct
{
    void (*name_set)(const PaletteOwnCfg *args);
    void (*tokens_clear)(const PaletteOwnCfg *args);
    void (*tokens_place)(const PaletteOwnCfg *args);
} PaletteOwnNs;
EMBED_TABLE_LAYOUT(PaletteOwnNs, name_set, tokens_clear, tokens_place);
EMBED_TABLE_STORAGE PaletteOwnNs window_palette_own EMBED_UNUSED = {
    .name_set = palette_color_set,
    .tokens_clear = palette_tokens_clear,
    .tokens_place = palette_tokens_place,
};

typedef struct
{
    void (*token_add)(const PaletteOwnNameCfg *args);
} PaletteOwnNameNs;
EMBED_TABLE_LAYOUT(PaletteOwnNameNs, token_add);
EMBED_TABLE_STORAGE PaletteOwnNameNs palette_own_name EMBED_UNUSED = {
    .token_add = palette_token_add,
};

typedef struct
{
    void (*value_text)(const PaletteSizeColorCfg *args);
} PaletteSizeColorNs;
EMBED_TABLE_LAYOUT(PaletteSizeColorNs, value_text);
EMBED_TABLE_STORAGE PaletteSizeColorNs palette_size_color EMBED_UNUSED = {
    .value_text = palette_value_text,
};

typedef struct
{
    int (*value_read)(const PaletteTextCfg *args);
} PaletteTextNs;
EMBED_TABLE_LAYOUT(PaletteTextNs, value_read);
EMBED_TABLE_STORAGE PaletteTextNs palette_text EMBED_UNUSED = {
    .value_read = palette_value_read,
};

typedef struct
{
    unsigned int (*contrast)(const PaletteForegroundCfg *args);
} PaletteForegroundNs;
EMBED_TABLE_LAYOUT(PaletteForegroundNs, contrast);
EMBED_TABLE_STORAGE PaletteForegroundNs palette_foreground EMBED_UNUSED = {
    .contrast = palette_contrast,
};

typedef struct
{
    int (*name_low)(const PaletteAtSizeCfg *args);
} PaletteAtSizeNs;
EMBED_TABLE_LAYOUT(PaletteAtSizeNs, name_low);
EMBED_TABLE_STORAGE PaletteAtSizeNs palette_at_size EMBED_UNUSED = {
    .name_low = palette_color_low,
};

typedef struct
{
    void (*contrast_text)(const PaletteSizeCfg *args);
} PaletteSizeNs;
EMBED_TABLE_LAYOUT(PaletteSizeNs, contrast_text);
EMBED_TABLE_STORAGE PaletteSizeNs palette_size EMBED_UNUSED = {
    .contrast_text = palette_contrast_text,
};

#endif
