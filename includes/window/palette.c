// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// palette.c: the colors that the window draws in. Each is the value that style.css gives its variable in the scheme.
// The bar's text at rest, the large name and what the pointer lights are not. They are on the luminance ladder under
// the rung of what they serve. A translucent color carries the stylesheet's alpha as a byte of 255
#include "palette.h"
#include "../base/exact_types/integers/exact_integer.h"
#include "embed_types.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// The dark scheme. The tokens of a language go on its helix under the glare cap, PALETTE_GLARE. The editor text and
// the chrome stay under the operators' rung, the top of the ladder, and thus under that cap too.
//
// `--fg` and `--bar-bright` are the top band of the ladder. Each keeps the hue and chroma of the
// stylesheet. Its CIE L* from 85.9 up to 91 maps on to 85.9 up to 89.2. The colors, in order:
//   - `--bg`, `--surface`, `--well` and `--deep`.
//   - `--fg`, `--fg-2`, `--fg-3` and `--line`.
//   - `--signal`, `--link`, `--hover` and `--fail`.
//   - `--ink`, and `--glass-tint`, the ink at `--bar-opacity`.
//   - `--bar-fg`, `--bar-title`, `--bar-title-hover`, `--bar-bright`, `--bar-path` and `--status-fg`.
//   - `--ed-bg` at `--editor-opacity`, `--ed-fg`, `--ed-num`, `--ed-current`, `--ed-sel`, `--ed-sel-idle`,
//     `--ed-caret` and `--ed-guide`.
//   - `--fg` at 18% for the grid lines of a table, and at 8% for the ground of its header row.
//   - `--ed-same`, `--ed-widget-line`, `--ed-match` and `--ed-match-on`.
//   - `--ed-mini-sel`, `--ed-mini-match`, `--ed-mini-slider` and `--ed-mini-slider-on`.
//   - `--plasma-dusk`, `--fuse-fire`, `--bar-signal` at 18%, and `--ink` at 50%.
//   - `--ed-error`, `--ed-warning`, `--ed-note` and `--lifted`.
//   - `--fuse-ash`, `--fuse-burn`, `--fuse-fire`, and the white that the plasma of the page lights its core with.
//   - `--link` at 65% of each channel for the right and foot lines of the work, and `--signal` at 35% for its left
//     line.
//   - `--status-fg` at 60% for Silence, and white for the grain.
//   - `--text` at 10% for the glass of a button, and at 30% for its line.
//   - the glint of the bead, white at 90%, and its caustic, a warm white at 70%. Its rim is black at 85%, and its
//     shadow black at 45%.
//   - the glass of the pointer, the violet of the selection at 35%. Its rim goes from `--link` to `--fuse-fire`. Its
//     glint is white at 70%, and its shadow black at 35%.
//   - `--lattice-1` to `--lattice-3`.
//   - `--t1` to `--t8`, and `--t0` to `--t15`.
static Palette s_dark = {
    FORMATS_RGB(0x13u, 0x13u, 0x31u),
    FORMATS_RGB(0x1cu, 0x19u, 0x40u),
    FORMATS_RGB(0x1bu, 0x1bu, 0x3du),
    FORMATS_RGB(0x0fu, 0x0du, 0x2eu),
    FORMATS_RGB(0xdfu, 0xdfu, 0xf0u),
    RGBA(0xdfu, 0xdfu, 0xf0u, 0xb3u),
    RGBA(0xdfu, 0xdfu, 0xf0u, 0x66u),
    RGBA(0xdfu, 0xdfu, 0xf0u, 0x1au),
    FORMATS_RGB(0x6fu, 0xdcu, 0xb4u),
    FORMATS_RGB(0x8au, 0xb8u, 0xffu),
    FORMATS_RGB(0xb4u, 0x9cu, 0xffu),
    FORMATS_RGB(0xffu, 0xa3u, 0xbdu),
    FORMATS_RGB(0x1du, 0x18u, 0x50u),
    RGBA(0x1du, 0x18u, 0x50u, 0x4du),
    FORMATS_RGB(0xd7u, 0xd6u, 0xdfu),
    RGBA(0xf3u, 0xf2u, 0xfbu, 0xc7u),
    RGBA(0xf3u, 0xf2u, 0xfbu, 0x1au),
    FORMATS_RGB(0xe0u, 0xdfu, 0xe8u),
    RGBA(0xf3u, 0xf2u, 0xfbu, 0x99u),
    RGBA(0xf3u, 0xf2u, 0xfbu, 0xd1u),
    RGBA(0x13u, 0x13u, 0x31u, 0xccu),
    FORMATS_RGB(0xdfu, 0xdfu, 0xf0u),
    FORMATS_RGB(0x5eu, 0x5bu, 0x8au),
    FORMATS_RGB(0x1cu, 0x19u, 0x40u),
    FORMATS_RGB(0x3au, 0x33u, 0x80u),
    FORMATS_RGB(0x2au, 0x25u, 0x60u),
    FORMATS_RGB(0x6fu, 0xdcu, 0xb4u),
    FORMATS_RGB(0x24u, 0x21u, 0x4fu),
    RGBA(0xdfu, 0xdfu, 0xf0u, 0x2eu),
    RGBA(0xdfu, 0xdfu, 0xf0u, 0x14u),
    RGBA(0xa4u, 0x8cu, 0xffu, 0x33u),
    FORMATS_RGB(0x2fu, 0x2au, 0x66u),
    RGBA(0x6fu, 0xdcu, 0xb4u, 0x38u),
    RGBA(0x6fu, 0xdcu, 0xb4u, 0x73u),
    RGBA(0x5au, 0x50u, 0xbeu, 0x8cu),
    RGBA(0x6fu, 0xdcu, 0xb4u, 0xb3u),
    RGBA(0xdfu, 0xdfu, 0xf0u, 0x14u),
    RGBA(0xdfu, 0xdfu, 0xf0u, 0x29u),
    RGBA(0x99u, 0x66u, 0xccu, 0x33u),
    RGBA(0x99u, 0x66u, 0xccu, 0x00u),
    FORMATS_RGB(0x94u, 0x5eu, 0xe8u),
    RGBA(0x6fu, 0xdcu, 0xb4u, 0x2eu),
    RGBA(0x1du, 0x18u, 0x50u, 0x80u),
    FORMATS_RGB(0xffu, 0x6bu, 0x81u),
    FORMATS_RGB(0xe8u, 0xc4u, 0x6au),
    FORMATS_RGB(0x7au, 0xa2u, 0xf7u),
    RGBA(0x08u, 0x06u, 0x1eu, 0x73u),
    FORMATS_RGB(50u, 18u, 98u),
    FORMATS_RGB(94u, 40u, 166u),
    FORMATS_RGB(148u, 94u, 232u),
    FORMATS_RGB(199u, 163u, 255u),
    FORMATS_RGB(0x5au, 0x78u, 0xa6u),
    RGBA(0x6fu, 0xdcu, 0xb4u, 0x59u),
    RGBA(0xf3u, 0xf2u, 0xfbu, 0x7du),
    FORMATS_RGB(0xffu, 0xffu, 0xffu),
    RGBA(0xf3u, 0xf2u, 0xfbu, 0x1au),
    RGBA(0xf3u, 0xf2u, 0xfbu, 0x4du),
    RGBA(0xffu, 0xffu, 0xffu, 0xe6u),
    RGBA(0xffu, 0xecu, 0xc8u, 0xb3u),
    RGBA(0x00u, 0x00u, 0x00u, 0xd9u),
    RGBA(0x00u, 0x00u, 0x00u, 0x73u),
    RGBA(0xa4u, 0x8cu, 0xffu, 0x59u),
    RGBA(0x8au, 0xb8u, 0xffu, 0xf2u),
    RGBA(0x94u, 0x5eu, 0xe8u, 0xf2u),
    RGBA(0xffu, 0xffu, 0xffu, 0xb3u),
    RGBA(0x00u, 0x00u, 0x00u, 0x59u),
    FORMATS_RGB(0x6fu, 0xdcu, 0xb4u),
    FORMATS_RGB(0xe8u, 0xc4u, 0x6au),
    FORMATS_RGB(0xffu, 0x6bu, 0x81u),
    {FORMATS_RGB(0x6fu, 0xdcu, 0xb4u), FORMATS_RGB(0x8au, 0xb8u, 0xffu), FORMATS_RGB(0xb4u, 0x9cu, 0xffu)},
    {FORMATS_RGB(0xffu, 0x8fu, 0xa3u), FORMATS_RGB(0x6fu, 0xdcu, 0xb4u), FORMATS_RGB(0xf2u, 0xd4u, 0x8au),
     FORMATS_RGB(0x8au, 0xb8u, 0xffu), FORMATS_RGB(0xb4u, 0x9cu, 0xffu), FORMATS_RGB(0x7fu, 0xd8u, 0xe8u),
     FORMATS_RGB(0xd6u, 0xd4u, 0xeeu), FORMATS_RGB(0x5eu, 0x5bu, 0x8au)},
    {FORMATS_RGB(0x2au, 0x27u, 0x58u), FORMATS_RGB(0xffu, 0x8fu, 0xa3u), FORMATS_RGB(0x6fu, 0xdcu, 0xb4u),
     FORMATS_RGB(0xf2u, 0xd4u, 0x8au), FORMATS_RGB(0x8au, 0xb8u, 0xffu), FORMATS_RGB(0xb4u, 0x9cu, 0xffu),
     FORMATS_RGB(0x7fu, 0xd8u, 0xe8u), FORMATS_RGB(0xd6u, 0xd4u, 0xeeu), FORMATS_RGB(0x5eu, 0x5bu, 0x8au),
     FORMATS_RGB(0xffu, 0xb3u, 0xc1u), FORMATS_RGB(0x9fu, 0xe3u, 0xc8u), FORMATS_RGB(0xffu, 0xe3u, 0xa8u),
     FORMATS_RGB(0xb5u, 0xd1u, 0xffu), FORMATS_RGB(0xd2u, 0xc4u, 0xffu), FORMATS_RGB(0xa8u, 0xecu, 0xf5u),
     FORMATS_RGB(0xffu, 0xffu, 0xffu)},
    {0u},
    EMBED_NULL,
    0u,
};

// the table of the colors that the program adds, and how many the palette takes
static const TokenColor *s_program;
static unsigned int s_program_count;

void palette_program_colors(const PaletteProgramCfg *args)
{
    s_program = args->colors;
    s_program_count = (args->count < PALETTE_PROGRAM_COLORS) ? args->count : PALETTE_PROGRAM_COLORS;
    for (unsigned int at = 0u; at < s_program_count; at += 1u)
    {
        s_dark.program[at] = s_program[at].color;
    }
}

const Palette *window_palette(const PaletteCfg *args)
{
    (void)args;
    return &s_dark;
}

// The colors of light and shade, which each scheme has as the dark one has them. A shade stays dark and a glint stays
// light on any ground. The fuse gives off light
static const unsigned long long s_palette_kept[] = {
    EMBED_OFFSETOF(Palette, lifted),         EMBED_OFFSETOF(Palette, fuse_ash),
    EMBED_OFFSETOF(Palette, fuse_burn),      EMBED_OFFSETOF(Palette, fuse_fire),
    EMBED_OFFSETOF(Palette, fuse_core),      EMBED_OFFSETOF(Palette, tab_line),
    EMBED_OFFSETOF(Palette, grain),          EMBED_OFFSETOF(Palette, bead_glint),
    EMBED_OFFSETOF(Palette, bead_caustic),   EMBED_OFFSETOF(Palette, bead_rim),
    EMBED_OFFSETOF(Palette, bead_shadow),    EMBED_OFFSETOF(Palette, pointer_glint),
    EMBED_OFFSETOF(Palette, pointer_shadow),
};
#define PALETTE_KEPT (EMBED_SIZEOF(s_palette_kept) / EMBED_SIZEOF(s_palette_kept[0]))

// whether the color at `offset` of a palette stays as the dark scheme has it
static int palette_kept(unsigned long long offset)
{
    for (unsigned int at = 0u; at < PALETTE_KEPT; at += 1u)
    {
        if (s_palette_kept[at] == offset)
        {
            return 1;
        }
    }
    return 0;
}

// the colors of a palette, which lie one after another before its tokens
#define PALETTE_COLORS (EMBED_OFFSETOF(Palette, token) / EMBED_SIZEOF(Color))
_Static_assert((EMBED_OFFSETOF(Palette, token) % EMBED_SIZEOF(Color)) == 0u, "Palette: the colors fill whole words");

void palette_own_init(const PaletteCfg *args)
{
    const Palette *const from = palette_scheme.palette(args);
    PaletteOwn *const own = args->own;
    own->colors = *from;
    own->colors.token = own->token;
    own->colors.token_count = 0u;
    own->scheme = (args->scheme == SCHEME_LIGHT) ? SCHEME_LIGHT : SCHEME_DARK;
    // Explicit cast reads the colors of the palette, which come before its tokens, as words
    Color *const colors = (Color *)(void *)&own->colors;
    for (unsigned int at = 0u; (own->scheme == SCHEME_LIGHT) && (at < PALETTE_COLORS); at += 1u)
    {
        const unsigned long long offset = (unsigned long long)at * EMBED_SIZEOF(Color);
        colors[at] = palette_kept(offset) ? colors[at] : window_palette_light(colors[at]);
    }
}

void palette_tokens_clear(const PaletteOwnCfg *args)
{
    args->own->colors.token_count = 0u;
}

void palette_token_add(const PaletteOwnNameCfg *args)
{
    PaletteOwn *const own = args->own;
    const unsigned int at = own->colors.token_count;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = LABEL_MAX});
    if ((at >= PALETTE_TOKENS) || (length == 0ULL) || (length >= PALETTE_TOKEN_NAME))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = own->token_text[at], .src = args->name, .bytes = length + 1ULL});
    own->token[at] = (TokenColor){own->token_text[at], args->color};
    own->token_dark[at] = args->color;
    own->colors.token_count = at + 1u;
}

void palette_opacity_layout(const PaletteOwnBarPercentCfg *args)
{
    // a percent of 255, rounded, is a byte
    args->own->colors.glass =
        (args->own->colors.text_color & 0x00ffffffu) | ((((args->bar_percent * 255u) + 50u) / 100u) << 24u);
    args->own->colors.editor_background =
        (args->own->colors.editor_background & 0x00ffffffu) | ((((args->editor_percent * 255u) + 50u) / 100u) << 24u);
}

// A color of the palette by name: its name and where it lies in the palette. Then where a second field of the same
// color lies, 0 for none. The ground lies first, and is never a second field
typedef struct
{
    const char *name;
    unsigned long long offset;
    unsigned long long also;
} PaletteNamed;

// each color named for what it colors, in the form that the theme of an editor names a color. The fire of the fuse also
// lines the displayed tab. The color of a file icon goes by its hue, as the color of a terminal does
#define PALETTE_NAMED(name_, field_) {name_, EMBED_OFFSETOF(Palette, field_), 0ULL}
#define PALETTE_NAMED_AT(name_, field_, at_)                                                                           \
    {name_, EMBED_OFFSETOF(Palette, field_) + ((at_) * EMBED_SIZEOF(Color)), 0ULL}
static const PaletteNamed s_named[] = {
    PALETTE_NAMED("window.background", background_fill),
    PALETTE_NAMED("widget.background", surface),
    PALETTE_NAMED("widget.border", widget_line),
    PALETTE_NAMED("widget.shadow", lifted),
    PALETTE_NAMED("input.background", well),
    PALETTE_NAMED("text.primary", text),
    PALETTE_NAMED("text.secondary", text_2),
    PALETTE_NAMED("text.tertiary", text_3),
    PALETTE_NAMED("divider", line),
    PALETTE_NAMED("accent", signal),
    PALETTE_NAMED("link.foreground", link),
    PALETTE_NAMED("hover.foreground", hover),
    PALETTE_NAMED("failure.foreground", fail),
    PALETTE_NAMED("glass.tint", text_color),
    PALETTE_NAMED("titleBar.foreground", top_menu_text),
    PALETTE_NAMED("menubar.foreground", top_menu_title),
    PALETTE_NAMED("toolbar.hoverBackground", top_menu_title_hover),
    PALETTE_NAMED("toolbar.hoverForeground", top_menu_bright),
    PALETTE_NAMED("statusBar.foreground", status_text),
    PALETTE_NAMED("breadcrumb.separator", top_menu_path),
    PALETTE_NAMED("tab.activeBackground", tab_background),
    PALETTE_NAMED("tab.inactiveBackground", tab_inactive),
    PALETTE_NAMED("editor.background", editor_background),
    PALETTE_NAMED("editor.foreground", editor_text),
    PALETTE_NAMED("editor.lineNumber", number),
    PALETTE_NAMED("editor.lineHighlight", current),
    PALETTE_NAMED("editor.selection", selection),
    PALETTE_NAMED("editor.inactiveSelection", selection_idle),
    PALETTE_NAMED("editor.cursor", caret),
    PALETTE_NAMED("editor.indentGuide", guide),
    PALETTE_NAMED("tree.tableColumnsBorder", table_line),
    PALETTE_NAMED("keybindingTable.headerBackground", table_head),
    PALETTE_NAMED("editor.foldBackground", same),
    PALETTE_NAMED("editor.findMatch", match_on),
    PALETTE_NAMED("editor.findMatchHighlight", match),
    PALETTE_NAMED("minimap.selection", map_selection),
    PALETTE_NAMED("minimap.findMatch", map_match),
    PALETTE_NAMED("minimap.slider", map_slider),
    PALETTE_NAMED("minimap.sliderActive", map_slider_on),
    PALETTE_NAMED("diagnostic.error", error),
    PALETTE_NAMED("diagnostic.warning", warning),
    PALETTE_NAMED("diagnostic.information", note),
    PALETTE_NAMED("fuse.ash", fuse_ash),
    PALETTE_NAMED("fuse.burn", fuse_burn),
    {"fuse.fire", EMBED_OFFSETOF(Palette, fuse_fire), EMBED_OFFSETOF(Palette, tab_line)},
    PALETTE_NAMED("lattice.background", deep),
    PALETTE_NAMED_AT("lattice.inPlace", lattice, 0ULL),
    PALETTE_NAMED_AT("lattice.moving", lattice, 1ULL),
    PALETTE_NAMED_AT("lattice.displaced", lattice, 2ULL),
    PALETTE_NAMED_AT("fileIcon.red", mark, 0ULL),
    PALETTE_NAMED_AT("fileIcon.green", mark, 1ULL),
    PALETTE_NAMED_AT("fileIcon.yellow", mark, 2ULL),
    PALETTE_NAMED_AT("fileIcon.blue", mark, 3ULL),
    PALETTE_NAMED_AT("fileIcon.violet", mark, 4ULL),
    PALETTE_NAMED_AT("fileIcon.cyan", mark, 5ULL),
    PALETTE_NAMED_AT("fileIcon.white", mark, 6ULL),
    PALETTE_NAMED_AT("fileIcon.gray", mark, 7ULL),
    PALETTE_NAMED("work.border", work_line),
    PALETTE_NAMED("work.borderLeft", work_left),
    PALETTE_NAMED("statusBar.quietForeground", status_quiet),
    PALETTE_NAMED("glass.grain", grain),
    PALETTE_NAMED("button.background", button),
    PALETTE_NAMED("button.border", button_line),
    PALETTE_NAMED("bead.glint", bead_glint),
    PALETTE_NAMED("bead.caustic", bead_caustic),
    PALETTE_NAMED("bead.rim", bead_rim),
    PALETTE_NAMED("bead.shadow", bead_shadow),
    PALETTE_NAMED("pointer.foreground", pointer_fill),
    PALETTE_NAMED("pointer.border", pointer_line),
    PALETTE_NAMED("pointer.borderEnd", pointer_line_end),
    PALETTE_NAMED("pointer.glint", pointer_glint),
    PALETTE_NAMED("pointer.shadow", pointer_shadow),
    PALETTE_NAMED("statusDot.up", dot_up),
    PALETTE_NAMED("statusDot.stopping", dot_stopping),
    PALETTE_NAMED("statusDot.failed", dot_failed),
    PALETTE_NAMED("side_menu.activeBackground", side_menu_on),
    PALETTE_NAMED("sideBar.background", side_background),
    PALETTE_NAMED("fuse.core", fuse_core),
    PALETTE_NAMED_AT("terminal.ansiBlack", terminal, 0ULL),
    PALETTE_NAMED_AT("terminal.ansiRed", terminal, 1ULL),
    PALETTE_NAMED_AT("terminal.ansiGreen", terminal, 2ULL),
    PALETTE_NAMED_AT("terminal.ansiYellow", terminal, 3ULL),
    PALETTE_NAMED_AT("terminal.ansiBlue", terminal, 4ULL),
    PALETTE_NAMED_AT("terminal.ansiMagenta", terminal, 5ULL),
    PALETTE_NAMED_AT("terminal.ansiCyan", terminal, 6ULL),
    PALETTE_NAMED_AT("terminal.ansiWhite", terminal, 7ULL),
    PALETTE_NAMED_AT("terminal.ansiBrightBlack", terminal, 8ULL),
    PALETTE_NAMED_AT("terminal.ansiBrightRed", terminal, 9ULL),
    PALETTE_NAMED_AT("terminal.ansiBrightGreen", terminal, 10ULL),
    PALETTE_NAMED_AT("terminal.ansiBrightYellow", terminal, 11ULL),
    PALETTE_NAMED_AT("terminal.ansiBrightBlue", terminal, 12ULL),
    PALETTE_NAMED_AT("terminal.ansiBrightMagenta", terminal, 13ULL),
    PALETTE_NAMED_AT("terminal.ansiBrightCyan", terminal, 14ULL),
    PALETTE_NAMED_AT("terminal.ansiBrightWhite", terminal, 15ULL),
};
#define PALETTE_NAMED_COUNT ((unsigned int)(EMBED_SIZEOF(s_named) / EMBED_SIZEOF(s_named[0])))

// the colors with a name before the tokens: those of the window, then those of the program
EMBED_INLINE unsigned int palette_fixed(void)
{
    return PALETTE_NAMED_COUNT + s_program_count;
}

// where the named color `at` lies in the palette, `at` under palette_fixed
EMBED_INLINE unsigned long long palette_offset(unsigned int at)
{
    return (at < PALETTE_NAMED_COUNT) ? s_named[at].offset
                                      : (EMBED_OFFSETOF(Palette, program) +
                                         ((unsigned long long)(at - PALETTE_NAMED_COUNT) * EMBED_SIZEOF(Color)));
}

unsigned int palette_color_count(const PaletteLengthCfg *args)
{
    return palette_fixed() + args->palette->token_count;
}

void palette_color_name(const PaletteAtCfg *args)
{
    VerbaLinea line = {args->name, args->size, 0ULL};
    if (args->at < PALETTE_NAMED_COUNT)
    {
        mmgr_line_put(&line, s_named[args->at].name);
    }
    else if (args->at < palette_fixed())
    {
        mmgr_line_put(&line, s_program[args->at - PALETTE_NAMED_COUNT].name);
    }
    else
    {
        mmgr_line_put(&line, "token.");
        mmgr_line_put(&line, args->palette->token[args->at - palette_fixed()].name);
    }
    (void)mmgr_line_finish(&line);
}

typedef struct
{
    const Palette *palette;
    unsigned long long offset;
    unsigned int value;
    Color color;
    Color foreground_color;
    unsigned long long back;
    unsigned int *tenths;
    char *under;
    unsigned long long size;
} PaletteCtx;
// the color at `offset` of the palette
EMBED_INLINE Color palette_at(const PaletteCtx *args)
{
    return *(const Color *)(const void *)((const unsigned char *)args->palette + args->offset);
}

Color palette_color_get(const PaletteAtCfg *args)
{
    if (args->at < palette_fixed())
    {
        return EMBED_CALL(palette_at, PaletteCtx, .palette = args->palette, .offset = palette_offset(args->at));
    }
    return args->palette->token[args->at - palette_fixed()].color;
}

void palette_color_set(const PaletteOwnCfg *args)
{
    Color color = args->color;
    if (args->at >= palette_fixed())
    {
        args->own->token[args->at - palette_fixed()].color = color;
        return;
    }
    if (args->at >= PALETTE_NAMED_COUNT)
    {
        args->own->colors.program[args->at - PALETTE_NAMED_COUNT] = color;
        return;
    }
    *(Color *)(void *)((unsigned char *)&args->own->colors + s_named[args->at].offset) = color;
    if (s_named[args->at].also != 0ULL)
    {
        *(Color *)(void *)((unsigned char *)&args->own->colors + s_named[args->at].also) = color;
    }
    // the ink's tint is the ink at the bar's opacity
    if (s_named[args->at].offset == EMBED_OFFSETOF(Palette, text_color))
    {
        args->own->colors.glass = (color & 0x00ffffffu) | (args->own->colors.glass & 0xff000000u);
    }
}

// the hex digit of a value from 0 to 15
EMBED_INLINE char palette_digit(const PaletteCtx *args)
{
    return "0123456789abcdef"[args->value & 0xfu];
}

void palette_value_text(const PaletteSizeColorCfg *args)
{
    VerbaLinea line = {args->text, args->size, 0ULL};
    mmgr_line_ch(&line, '#');
    const unsigned int opaque = (ALPHA_OF(args->color) == 0xffu) && !args->alpha_always;
    // red, green and blue, and the alpha where it is not opaque or where the caller always asks for it. The high digit
    // of each comes first
    const unsigned int shifts[4] = {16u, 8u, 0u, 24u};
    for (unsigned int part = 0u; part < (opaque ? 3u : 4u); part += 1u)
    {
        const unsigned int byte = (args->color >> shifts[part]) & 0xffu;
        mmgr_line_ch(&line, EMBED_CALL(palette_digit, PaletteCtx, .value = byte >> 4u));
        mmgr_line_ch(&line, EMBED_CALL(palette_digit, PaletteCtx, .value = byte));
    }
    (void)mmgr_line_finish(&line);
}

int palette_value_read(const PaletteTextCfg *args)
{
    Color *color = args->color_pointer;
    const unsigned long long skip = ((args->length != 0ULL) && (args->text_read[0] == '#')) ? 1ULL : 0ULL;
    const unsigned long long digits = args->length - skip;
    if ((digits != 6ULL) && (digits != 8ULL))
    {
        return 0;
    }
    unsigned int value = 0u;
    for (unsigned long long at = 0ULL; at < digits; at += 1ULL)
    {
        // Explicit casts read the byte as its code point, and the folded letter as a count from 'a'
        const embed_u8 digit = (embed_u8)args->text_read[skip + at];
        const unsigned int read = !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_HEX, .byte = digit) ? 16u
                                  : EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = digit)
                                      ? (unsigned int)(digit - '0')
                                      : 10u + (unsigned int)(EMBED_CALL(ascii.lower, AsciiCfg, .byte = digit) - 'a');
        if (read == 16u)
        {
            return 0;
        }
        value = (value << 4u) | read;
    }
    // six digits give red, green and blue under the current alpha. Eight end in their own alpha
    *color = (digits == 6ULL) ? (value | (args->current & 0xff000000u)) : ((value >> 8u) | (value << 24u));
    return 1;
}

// a channel of sRGB from 0 to 255 as its linear light from 0 to 65535, as WCAG 2 takes it
static const unsigned short s_linear[256] = {
    0u,     20u,    40u,    60u,    80u,    99u,    119u,   139u,   159u,   179u,   199u,   219u,   241u,   264u,
    288u,   313u,   340u,   367u,   396u,   427u,   458u,   491u,   526u,   562u,   599u,   637u,   677u,   718u,
    761u,   805u,   851u,   898u,   947u,   997u,   1048u,  1101u,  1156u,  1212u,  1270u,  1330u,  1391u,  1453u,
    1517u,  1583u,  1651u,  1720u,  1790u,  1863u,  1937u,  2013u,  2090u,  2170u,  2250u,  2333u,  2418u,  2504u,
    2592u,  2681u,  2773u,  2866u,  2961u,  3058u,  3157u,  3258u,  3360u,  3464u,  3570u,  3678u,  3788u,  3900u,
    4014u,  4129u,  4247u,  4366u,  4488u,  4611u,  4736u,  4864u,  4993u,  5124u,  5257u,  5392u,  5530u,  5669u,
    5810u,  5953u,  6099u,  6246u,  6395u,  6547u,  6700u,  6856u,  7014u,  7174u,  7335u,  7500u,  7666u,  7834u,
    8004u,  8177u,  8352u,  8528u,  8708u,  8889u,  9072u,  9258u,  9445u,  9635u,  9828u,  10022u, 10219u, 10417u,
    10619u, 10822u, 11028u, 11235u, 11446u, 11658u, 11873u, 12090u, 12309u, 12530u, 12754u, 12980u, 13209u, 13440u,
    13673u, 13909u, 14146u, 14387u, 14629u, 14874u, 15122u, 15371u, 15623u, 15878u, 16135u, 16394u, 16656u, 16920u,
    17187u, 17456u, 17727u, 18001u, 18277u, 18556u, 18837u, 19121u, 19407u, 19696u, 19987u, 20281u, 20577u, 20876u,
    21177u, 21481u, 21787u, 22096u, 22407u, 22721u, 23038u, 23357u, 23678u, 24002u, 24329u, 24658u, 24990u, 25325u,
    25662u, 26001u, 26344u, 26688u, 27036u, 27386u, 27739u, 28094u, 28452u, 28813u, 29176u, 29542u, 29911u, 30282u,
    30656u, 31033u, 31412u, 31794u, 32179u, 32567u, 32957u, 33350u, 33745u, 34143u, 34544u, 34948u, 35355u, 35764u,
    36176u, 36591u, 37008u, 37429u, 37852u, 38278u, 38706u, 39138u, 39572u, 40009u, 40449u, 40891u, 41337u, 41785u,
    42236u, 42690u, 43147u, 43606u, 44069u, 44534u, 45002u, 45473u, 45947u, 46423u, 46903u, 47385u, 47871u, 48359u,
    48850u, 49344u, 49841u, 50341u, 50844u, 51349u, 51858u, 52369u, 52884u, 53401u, 53921u, 54445u, 54971u, 55500u,
    56032u, 56567u, 57105u, 57646u, 58190u, 58737u, 59287u, 59840u, 60396u, 60955u, 61517u, 62082u, 62650u, 63221u,
    63795u, 64372u, 64952u, 65535u,
};

// The exact integers of the palette are at most PALETTE_EXACT_BITS long. A channel of a color on the shell is the
// longest, near 1340 bits. The width of the exact type holds it, and thus no call here gives ORIOR_EXACT_WILL_NOT_FIT
#define PALETTE_EXACT_BITS 2048u
_Static_assert(ORIOR_EXACT_BITS >= PALETTE_EXACT_BITS, "the exact type holds each value of the palette");

// An exact integer of a magnitude below 2^64 with its sign, as initialized data
#define PALETTE_EXACT(magnitude_, sign_)                                                                               \
    {{(embed_u32)((magnitude_) & 0xffffffffULL), (embed_u32)((magnitude_) >> 32u)}, (sign_)}

// The depth of the light ground in hundredths: the OKLab lightness that the dark ground's hue goes to in the light
// scheme
#define PALETTE_GROUND_LIGHT 97
// A unit of depth is 2^-16. A turn of hue is PALETTE_TURN, and PALETTE_GOLDEN is the golden angle, 65536 (1 - 1/phi)
// rounded
#define PALETTE_UNIT 65536u
#define PALETTE_TURN 65536u
#define PALETTE_GOLDEN 25033u
// The terms of a helix. Its start is one of PALETTE_STARTS starts round the turn. Its ink end has a contrast with the
// ground of PALETTE_INK_CONTRAST at the most. A rung's radius is PALETTE_SHARE_TENTHS tenths of the reach there,
// times the color's own part of the concern's chroma. That part is PALETTE_FLOOR_HUNDREDTHS hundredths at the least,
// and thus a gray keeps some hue
#define PALETTE_STARTS 256u
#define PALETTE_INK_CONTRAST 9u
#define PALETTE_SHARE_TENTHS 9u
#define PALETTE_FLOOR_HUNDREDTHS 35u
// A rung has a contrast of PALETTE_COMFORT with the ground at the least. In the light scheme this is the comfort
// threshold of the effective luminance. In the dark scheme it is the floor of the dimmest rung. The glare cap of the
// dark scheme is the comfort threshold there: no rung looks to have a contrast past PALETTE_GLARE with the ground
#define PALETTE_COMFORT 3u
#define PALETTE_GLARE 14u
// The luminance of a byte color is its weighed light over PALETTE_LIGHT_WHOLE, 10^4 times the top of the linear
// table. The flare of a twentieth is PALETTE_FLARE at that scale
#define PALETTE_LIGHT_WHOLE 655350000ULL
#define PALETTE_FLARE 32767500ULL
// The CORDIC of Cordic.lean: PALETTE_CORDIC_STEPS steps, and an angle in units of 2^-32 of a turn
#define PALETTE_CORDIC_STEPS 28u
// A lab on the shell is at the scale 2^PALETTE_SHELL_BITS. A step of the reach is a chroma of sqrt(G) 2^-400, near
// 0.82 2^-21, and the search takes PALETTE_HALVINGS halvings of 2^20 steps
#define PALETTE_SHELL_BITS 400u
#define PALETTE_HALVINGS 20u
// The chroma of one step of the reach as a float: sqrt(G) / 2^400, which is 1.6467602581211 2^-22
#define PALETTE_REACH_STEP (1.6467602581211 / 4194304.0)
// A byte lab has the scale 10^10 2^20. A lab of a byte color goes to the scale 10^12 2^61. There its lightness has a
// unit of 2^-25, and the share of its chroma a unit of 2^-16
#define PALETTE_BYTE_ROOT_BITS 20u
#define PALETTE_BYTE_SCALE_BITS 61u
#define PALETTE_LIGHT_HALVINGS 24u
#define PALETTE_SHARE_HALVINGS 16u

// The coefficients of Ottosson's matrices times 10^10, as theory/luminance_ceiling/LuminanceCeiling/Gamut.lean states
// them. A root of a cone takes the lightness times 10^10, then the two axes times these
static const OriorExactInteger s_palette_root[3][2] = {
    {PALETTE_EXACT(3963377774ULL, 1), PALETTE_EXACT(2158037573ULL, 1)},
    {PALETTE_EXACT(1055613458ULL, -1), PALETTE_EXACT(638541728ULL, -1)},
    {PALETTE_EXACT(894841775ULL, -1), PALETTE_EXACT(12914855480ULL, -1)},
};
// a linear channel from the three cones
static const OriorExactInteger s_palette_channel[3][3] = {
    {PALETTE_EXACT(40767416621ULL, 1), PALETTE_EXACT(33077115913ULL, -1), PALETTE_EXACT(2309699292ULL, 1)},
    {PALETTE_EXACT(12684380046ULL, -1), PALETTE_EXACT(26097574011ULL, 1), PALETTE_EXACT(3413193965ULL, -1)},
    {PALETTE_EXACT(41960863ULL, -1), PALETTE_EXACT(7034186147ULL, -1), PALETTE_EXACT(17076147010ULL, 1)},
};
// k = 10^10, the scale of the coefficients, and the weights of WCAG 2 in ten-thousandths
static const OriorExactInteger s_palette_scale = PALETTE_EXACT(10000000000ULL, 1);
static const OriorExactInteger s_palette_weight[3] = {PALETTE_EXACT(2126ULL, 1), PALETTE_EXACT(7152ULL, 1),
                                                      PALETTE_EXACT(722ULL, 1)};
static const OriorExactInteger s_palette_zero = PALETTE_EXACT(0ULL, 0);

// G, the gain of the exact CORDIC on the square of the magnitude: the product of 4^i + 1 for i from 0 to 27. From the
// start (1, 0), x^2 + y^2 of the direction is G exactly (Cordic.run_norm)
static const OriorExactInteger s_palette_gain = {
    {0xf58f1d2au, 0x44462240u, 0xfa1948c4u, 0x8521f05du, 0xc35a423au, 0x95526042u, 0xea4e55deu, 0xbf6add58u,
     0xe0acfb5bu, 0x5a024ad7u, 0xb9ed95c5u, 0x99187851u, 0xa5562832u, 0x6bb9e37eu, 0xfe1a5e2fu, 0x2ae5c5a8u,
     0x1834f277u, 0xe1f988bcu, 0xed476d60u, 0x5c26faffu, 0x1a9fd9c7u, 0xc47f06c6u, 0xaf325b80u, 0x002b639cu},
    1};

// The angle of atan 2^-i in units of 2^-32 of a turn, to the nearest unit. CordicAngle.entry_close proves each entry
// within half a unit
static const embed_u32 s_palette_atan[PALETTE_CORDIC_STEPS] = {
    536870912u, 316933406u, 167458907u, 85004756u, 42667331u, 21354465u, 10679838u, 5340245u, 2670163u, 1335087u,
    667544u,    333772u,    166886u,    83443u,    41722u,    20861u,    10430u,    5215u,    2608u,    1304u,
    652u,       326u,       163u,       81u,       41u,       20u,       10u,       5u};

// The cones of a byte color from its linear channels, and the OKLab of the roots of the cones, each coefficient of
// Ottosson's matrices times 10^10
static const embed_i64 s_palette_cone[3][3] = {{4122214708LL, 5363325363LL, 514459929LL},
                                               {2119034982LL, 6806995451LL, 1073969566LL},
                                               {883024619LL, 2817188376LL, 6299787005LL}};
static const embed_i64 s_palette_lab[3][3] = {{2104542553LL, 7936177850LL, -40720468LL},
                                              {19779984951LL, -24285922050LL, 4505937099LL},
                                              {259040371LL, 7827717662LL, -8086757660LL}};

// The product of `left` and `right` into `product`. PALETTE_EXACT_BITS bounds each value here, and thus the status is
// always ORIOR_EXACT_OK
static void palette_times(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *product)
{
    (void)orior_exact_multiply(left, right, product);
}

// the sum of `left` and `right` into `sum`, in the same bound
static void palette_plus(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *sum)
{
    (void)orior_exact_add(left, right, sum);
}

// `left` less `right` into `difference`, in the same bound
static void palette_minus(const OriorExactInteger *left, const OriorExactInteger *right, OriorExactInteger *difference)
{
    (void)orior_exact_subtract(left, right, difference);
}

// `value` times 2^`bits`, in the same bound
static void palette_shifted(OriorExactInteger *value, unsigned int bits)
{
    (void)orior_exact_shift_left(value, bits);
}

// One color in OKLab at a scale: its lightness, then its two axes, each times the scale
typedef struct
{
    OriorExactInteger lightness;
    OriorExactInteger green_red;
    OriorExactInteger blue_yellow;
} PaletteExactLab;

// The linear red, green and blue of `lab` into `channel`. For a lab at the scale q, each channel is at the scale
// q^3 k^4, as Gamut.red, Gamut.green and Gamut.blue state them
static void palette_channels(const PaletteExactLab *lab, OriorExactInteger *channel)
{
    OriorExactInteger cone[3];
    OriorExactInteger lit;
    OriorExactInteger term;
    palette_times(&lab->lightness, &s_palette_scale, &lit);
    for (unsigned int row = 0u; row < 3u; row += 1u)
    {
        OriorExactInteger root = lit;
        palette_times(&s_palette_root[row][0], &lab->green_red, &term);
        palette_plus(&root, &term, &root);
        palette_times(&s_palette_root[row][1], &lab->blue_yellow, &term);
        palette_plus(&root, &term, &root);
        palette_times(&root, &root, &cone[row]);
        palette_times(&cone[row], &root, &cone[row]);
    }
    for (unsigned int row = 0u; row < 3u; row += 1u)
    {
        orior_exact_zero(&channel[row]);
        for (unsigned int column = 0u; column < 3u; column += 1u)
        {
            palette_times(&s_palette_channel[row][column], &cone[column], &term);
            palette_plus(&channel[row], &term, &channel[row]);
        }
    }
}

// the channel of a full light for a lab at the scale `scale`: scale^3 k^4
static void palette_top(const OriorExactInteger *scale, OriorExactInteger *top)
{
    OriorExactInteger square;
    palette_times(&s_palette_scale, &s_palette_scale, &square);
    palette_times(&square, &square, top);
    for (unsigned int power = 0u; power < 3u; power += 1u)
    {
        palette_times(top, scale, top);
    }
}

// Whether sRGB holds the three channels, each from 0 to `top`, with no margin. This is Gamut.inGamut
static int palette_held(const OriorExactInteger *channel, const OriorExactInteger *top)
{
    int held = 1;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        held = held && (channel[at].sign >= 0) && (orior_exact_compare(&channel[at], top) <= 0);
    }
    return held;
}

// the channel `channel` cut to sRGB, from 0 to `top`
static const OriorExactInteger *palette_cut(const OriorExactInteger *channel, const OriorExactInteger *top)
{
    return (channel->sign < 0) ? &s_palette_zero : ((orior_exact_compare(channel, top) > 0) ? top : channel);
}

// the luminance of the channels as WCAG 2 weighs them, each cut to sRGB, at the scale 10^4 `top`
static void palette_weighed_light(const OriorExactInteger *channel, const OriorExactInteger *top,
                                  OriorExactInteger *weighed)
{
    OriorExactInteger term;
    orior_exact_zero(weighed);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        palette_times(&s_palette_weight[at], palette_cut(&channel[at], top), &term);
        palette_plus(weighed, &term, weighed);
    }
}

// The byte of sRGB whose linear light is nearest the channel, as a share of `top`. A search of the bits of the byte
// from the high bit down compares exact values of the linear table. Then the byte above is the answer where it is
// nearer
static unsigned int palette_encoded(const OriorExactInteger *channel, const OriorExactInteger *top)
{
    static const OriorExactInteger table_top = PALETTE_EXACT(65535ULL, 1);
    OriorExactInteger wanted;
    OriorExactInteger tried;
    palette_times(palette_cut(channel, top), &table_top, &wanted);
    unsigned int byte = 0u;
    for (unsigned int bit = 128u; bit != 0u; bit >>= 1u)
    {
        orior_exact_from_i64((embed_i64)s_linear[byte | bit], &tried);
        palette_times(&tried, top, &tried);
        byte = (orior_exact_compare(&tried, &wanted) <= 0) ? (byte | bit) : byte;
    }
    if (byte < 255u)
    {
        OriorExactInteger below;
        OriorExactInteger above;
        orior_exact_from_i64((embed_i64)s_linear[byte], &below);
        palette_times(&below, top, &below);
        palette_minus(&wanted, &below, &below);
        orior_exact_from_i64((embed_i64)s_linear[byte + 1u], &above);
        palette_times(&above, top, &above);
        palette_minus(&above, &wanted, &above);
        byte = (orior_exact_compare(&above, &below) < 0) ? (byte + 1u) : byte;
    }
    return byte;
}

// the color of the channels `channel` of full light `top`, with the alpha of `alpha_of`
static Color palette_encoded_color(const OriorExactInteger *channel, const OriorExactInteger *top, Color alpha_of)
{
    return (alpha_of & 0xff000000u) | (palette_encoded(&channel[0], top) << 16u) |
           (palette_encoded(&channel[1], top) << 8u) | palette_encoded(&channel[2], top);
}

// The direction of the angle `angle` in units of 2^-32 of a turn, by the exact CORDIC of Cordic.lean. The start is
// (1, 0), or (-1, 0) for the half turn. Where the rest of the angle is 0 or more, step i takes (x, y) to
// (2^i x - y, 2^i y + x). Where the rest is less than 0, the step takes (x, y) to (2^i x + y, 2^i y - x).
//
// No step shifts right. Thus x^2 + y^2 is G exactly (run_norm). The angle of the direction is within 39 pi / 2^32
// radians of `angle` (direction_angle)
static void palette_direction(embed_u32 angle, OriorExactInteger *across, OriorExactInteger *down)
{
    const embed_i64 quarter = 1073741824LL;
    embed_i64 rest = (embed_i64)angle;
    orior_exact_from_i64(1, across);
    orior_exact_zero(down);
    if ((rest >= quarter) && (rest < (3LL * quarter)))
    {
        orior_exact_from_i64(-1, across);
        rest -= 2LL * quarter;
    }
    else if (rest >= (3LL * quarter))
    {
        rest -= 4LL * quarter;
    }
    for (unsigned int step = 0u; step < PALETTE_CORDIC_STEPS; step += 1u)
    {
        OriorExactInteger wide_across = *across;
        OriorExactInteger wide_down = *down;
        palette_shifted(&wide_across, step);
        palette_shifted(&wide_down, step);
        if (rest >= 0)
        {
            palette_minus(&wide_across, down, &wide_across);
            palette_plus(&wide_down, across, &wide_down);
            rest -= (embed_i64)s_palette_atan[step];
        }
        else
        {
            palette_plus(&wide_across, down, &wide_across);
            palette_minus(&wide_down, across, &wide_down);
            rest += (embed_i64)s_palette_atan[step];
        }
        *across = wide_across;
        *down = wide_down;
    }
}

// The channels of step `step` of the ray from the gray `lightness` along (across, down) into `channel`: the color
// (lightness, step across, step down). This is the color of `Gamut.held`
static void palette_ray_channels(const OriorExactInteger *lightness, const OriorExactInteger *across,
                                 const OriorExactInteger *down, unsigned int step, OriorExactInteger *channel)
{
    PaletteExactLab lab;
    OriorExactInteger count;
    lab.lightness = *lightness;
    orior_exact_from_i64((embed_i64)step, &count);
    palette_times(&count, across, &lab.green_red);
    palette_times(&count, down, &lab.blue_yellow);
    palette_channels(&lab, channel);
}

// The most steps of the ray whose chroma is `room` at the most, in units of 2^-16. The chroma of step c is
// c sqrt(G) 2^-400. Thus the test is c^2 G <= room^2 2^768, one exact product with the constant G
static unsigned int palette_room_steps(unsigned int room)
{
    OriorExactInteger bound;
    OriorExactInteger square;
    orior_exact_from_i64((embed_i64)room * (embed_i64)room, &bound);
    palette_shifted(&bound, (2u * PALETTE_SHELL_BITS) - 32u);
    unsigned int low = 0u;
    for (unsigned int bit = 1u << (PALETTE_HALVINGS - 1u); bit != 0u; bit >>= 1u)
    {
        const embed_i64 tried = (embed_i64)(low + bit);
        orior_exact_from_i64(tried * tried, &square);
        palette_times(&square, &s_palette_gain, &square);
        low = (orior_exact_compare(&square, &bound) <= 0) ? (low + bit) : low;
    }
    return low;
}

// A near number: a signed integer of 128 bits that is an exact one cut to its high bits, for the tests of the search.
//
// A root of a cone is near at the scale 2^PALETTE_NEAR_BITS for a root of 2^PALETTE_NEAR_ROOT. Each root of the shell
// is under 2^PALETTE_NEAR_ROOT, and thus a product of two near roots is under 2^120. A slope, what a root gains in one
// step, has PALETTE_HALVINGS bits more. A channel is near at PALETTE_NEAR_CHANNEL bits cut
__extension__ typedef __int128 PaletteNear;
#define PALETTE_NEAR_BITS 60u
#define PALETTE_NEAR_ROOT 434u
#define PALETTE_NEAR_SLOPE (PALETTE_NEAR_ROOT - PALETTE_NEAR_BITS - PALETTE_HALVINGS)
#define PALETTE_NEAR_CHANNEL ((3u * PALETTE_NEAR_ROOT) - PALETTE_NEAR_BITS)

// The bounds of the error of a near channel and of a near weighed light:
//
// - A near slope is less than 1 from the slope. Thus a near root is less than 2 from the root, with its own cut.
// - The square is then less than 5 from the square, and the cube less than 8 from the cube.
// - The coefficients of a channel have a sum of magnitudes under 7.7 10^10. Eight times that is under 2^40.
// - The weights have the sum 10^4, and 10^4 times that error is under 2^54.
#define PALETTE_NEAR_ERROR ((PaletteNear)1 << 40u)
#define PALETTE_NEAR_LIGHT_ERROR ((PaletteNear)1 << 54u)

// The terms of a color on the shell. They are the direction of its hue and the top of its lab. They are also its share
// of the reach as share_top / share_bottom, and the most steps of its room. Then the near numbers of the tests: the
// slope of each root, the coefficients of the channels, and the top
typedef struct
{
    OriorExactInteger across;
    OriorExactInteger down;
    OriorExactInteger top;
    embed_u64 share_top;
    embed_u64 share_bottom;
    unsigned int room_steps;
    PaletteNear slope[3];
    PaletteNear coefficient[3][3];
    PaletteNear near_top;
} PaletteShell;

// `value` over 2^`cut`, its fraction left out, under 2^127 in magnitude
static PaletteNear palette_near(const OriorExactInteger *value, unsigned int cut)
{
    const unsigned int word = cut / 32u;
    const unsigned int bit = cut % 32u;
    PaletteNear near = 0;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const embed_u64 low = ((word + at) < ORIOR_EXACT_LIMBS) ? value->limb[word + at] : 0u;
        const embed_u64 high = ((word + at + 1u) < ORIOR_EXACT_LIMBS) ? value->limb[word + at + 1u] : 0u;
        // the low 32 bits of the two limbs from the bit on are one limb of the answer
        near |= (PaletteNear)(((low | (high << 32u)) >> bit) & 0xffffffffULL) << (32u * at);
    }
    return (value->sign < 0) ? -near : near;
}

// the direction and the top of the shell put in for the angle `angle` in units of 2^-32 of a turn, with its near
// numbers
static void palette_shell_begun(PaletteShell *shell, embed_u32 angle)
{
    OriorExactInteger scale;
    palette_direction(angle, &shell->across, &shell->down);
    orior_exact_from_i64(1, &scale);
    palette_shifted(&scale, PALETTE_SHELL_BITS);
    palette_top(&scale, &shell->top);
    shell->near_top = palette_near(&shell->top, PALETTE_NEAR_CHANNEL);
    for (unsigned int row = 0u; row < 3u; row += 1u)
    {
        OriorExactInteger gained;
        OriorExactInteger term;
        palette_times(&s_palette_root[row][0], &shell->across, &gained);
        palette_times(&s_palette_root[row][1], &shell->down, &term);
        palette_plus(&gained, &term, &gained);
        shell->slope[row] = palette_near(&gained, PALETTE_NEAR_SLOPE);
        for (unsigned int column = 0u; column < 3u; column += 1u)
        {
            shell->coefficient[row][column] = palette_near(&s_palette_channel[row][column], 0u);
        }
    }
}

// The exact channels of step `step` of the ray from the gray `lightness`, in units of 2^-20
static void palette_shell_channels(const PaletteShell *shell, unsigned int lightness, unsigned int step,
                                   OriorExactInteger *channel)
{
    OriorExactInteger exact_lightness;
    orior_exact_from_i64((embed_i64)lightness, &exact_lightness);
    palette_shifted(&exact_lightness, PALETTE_SHELL_BITS - PALETTE_HALVINGS);
    palette_ray_channels(&exact_lightness, &shell->across, &shell->down, step, channel);
}

// The near channels of the same color. The lightness times 10^10 is exact at the scale of a near root. The shifts of
// the negative numbers go to the lower integer
static void palette_shell_near(const PaletteShell *shell, unsigned int lightness, unsigned int step,
                               PaletteNear *channel)
{
    PaletteNear cone[3];
    const PaletteNear lit = ((PaletteNear)lightness * 10000000000LL)
                            << (PALETTE_NEAR_BITS + PALETTE_SHELL_BITS - PALETTE_HALVINGS - PALETTE_NEAR_ROOT);
    for (unsigned int row = 0u; row < 3u; row += 1u)
    {
        const PaletteNear root = lit + (((PaletteNear)step * shell->slope[row]) >> PALETTE_HALVINGS);
        cone[row] = (((root * root) >> PALETTE_NEAR_BITS) * root) >> PALETTE_NEAR_BITS;
    }
    for (unsigned int row = 0u; row < 3u; row += 1u)
    {
        channel[row] = (shell->coefficient[row][0] * cone[0]) + (shell->coefficient[row][1] * cone[1]) +
                       (shell->coefficient[row][2] * cone[2]);
    }
}

// Whether sRGB holds step `step` of the ray from the gray `lightness`, as palette_held tells it of the exact channels.
// A near channel that is farther than its error from 0 and from the top is on the side of the exact one. Where one is
// not, the exact channels decide
static int palette_shell_held(const PaletteShell *shell, unsigned int lightness, unsigned int step)
{
    PaletteNear near[3];
    palette_shell_near(shell, lightness, step, near);
    int held = 1;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if ((near[at] < -PALETTE_NEAR_ERROR) || (near[at] > (shell->near_top + PALETTE_NEAR_ERROR)))
        {
            return 0;
        }
        held = held && (near[at] > PALETTE_NEAR_ERROR) && (near[at] < (shell->near_top - PALETTE_NEAR_ERROR));
    }
    if (held)
    {
        return 1;
    }
    OriorExactInteger channel[3];
    palette_shell_channels(shell, lightness, step, channel);
    return palette_held(channel, &shell->top);
}

// Whether the weighed light of step `step` of the ray from the gray `lightness` is less than `wanted` 2^-48. Where the
// near light is not farther than its error from `near_wanted`, the exact light decides
static int palette_shell_dimmer(const PaletteShell *shell, unsigned int lightness, unsigned int step,
                                const OriorExactInteger *wanted, PaletteNear near_wanted)
{
    static const embed_i64 s_weight[3] = {2126LL, 7152LL, 722LL};
    PaletteNear near[3];
    palette_shell_near(shell, lightness, step, near);
    PaletteNear light = 0;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const PaletteNear cut = (near[at] < 0) ? 0 : ((near[at] > shell->near_top) ? shell->near_top : near[at]);
        light += s_weight[at] * cut;
    }
    if ((light < (near_wanted - PALETTE_NEAR_LIGHT_ERROR)) || (light > (near_wanted + PALETTE_NEAR_LIGHT_ERROR)))
    {
        return light < near_wanted;
    }
    OriorExactInteger channel[3];
    OriorExactInteger weighed;
    palette_shell_channels(shell, lightness, step, channel);
    palette_weighed_light(channel, &shell->top, &weighed);
    palette_shifted(&weighed, 48u);
    return orior_exact_compare(&weighed, wanted) < 0;
}

// The reach: of 2^PALETTE_HALVINGS steps out along the ray from the gray `lightness`, the step that Gamut.search ends
// on. Gamut.reach_valid proves that sRGB holds it, and that it holds no step past it or the step is the last
static unsigned int palette_reach(const PaletteShell *shell, unsigned int lightness)
{
    unsigned int low = 0u;
    for (unsigned int bit = 1u << (PALETTE_HALVINGS - 1u); bit != 0u; bit >>= 1u)
    {
        low = palette_shell_held(shell, lightness, low + bit) ? (low + bit) : low;
    }
    return low;
}

// The radius at the lightness `lightness`, in steps: the share of the reach, and the room at the most. The reach is
// under 2^20 and share_top under 2^44. Thus their product fits in 64 bits
static unsigned int palette_shell_radius(const PaletteShell *shell, unsigned int lightness)
{
    const embed_u64 reach = palette_reach(shell, lightness);
    const embed_u64 shared = (reach * shell->share_top) / shell->share_bottom;
    // the radius is at most the room, which is under 2^20
    return (shared < shell->room_steps) ? (unsigned int)shared : shell->room_steps;
}

// The color on the shell of sRGB at the depth `depth` and the hue `hue`, in units of 2^-16. Its radius is the share
// share_top / share_bottom of the reach there, and `room` at the most. A binary search of the OKLab lightness finds
// the luminance that the depth names, depth^3. Where sRGB does not hold the color there, a binary search of the steps
// finds the most chroma that it holds
static Color palette_shell(unsigned int depth, unsigned int hue, embed_u64 share_top, embed_u64 share_bottom,
                           unsigned int room, Color alpha_of)
{
    static const OriorExactInteger light_whole = PALETTE_EXACT(10000ULL, 1);
    PaletteShell shell;
    palette_shell_begun(&shell, (embed_u32)hue << 16u);
    shell.share_top = share_top;
    shell.share_bottom = share_bottom;
    shell.room_steps = palette_room_steps(room);
    // the luminance that the depth names, depth^3 2^-48, as 10^4 top depth^3 against the weighed light times 2^48
    OriorExactInteger wanted;
    orior_exact_from_i64((embed_i64)depth * (embed_i64)depth * (embed_i64)depth, &wanted);
    palette_times(&wanted, &light_whole, &wanted);
    palette_times(&wanted, &shell.top, &wanted);
    const PaletteNear near_wanted = palette_near(&wanted, PALETTE_NEAR_CHANNEL + 48u);
    unsigned int low = 0u;
    unsigned int high = 1u << PALETTE_HALVINGS;
    for (unsigned int step = 0u; step < PALETTE_HALVINGS; step += 1u)
    {
        const unsigned int middle = (low + high) / 2u;
        const unsigned int radius = palette_shell_radius(&shell, middle);
        const int dimmer = palette_shell_dimmer(&shell, middle, radius, &wanted, near_wanted);
        low = dimmer ? middle : low;
        high = dimmer ? high : middle;
    }
    unsigned int placed = palette_shell_radius(&shell, low);
    if (!palette_shell_held(&shell, low, placed))
    {
        // the gray at step 0 is in sRGB (Gamut.gray_inGamut), and step `most` is not
        unsigned int least = 0u;
        unsigned int most = placed;
        while ((most - least) > 1u)
        {
            const unsigned int middle = (least + most) / 2u;
            const int held = palette_shell_held(&shell, low, middle);
            least = held ? middle : least;
            most = held ? most : middle;
        }
        placed = least;
    }
    // the color itself comes from the exact channels
    OriorExactInteger channel[3];
    palette_shell_channels(&shell, low, placed, channel);
    return palette_encoded_color(channel, &shell.top, alpha_of);
}

// The scale of a bracket of a cube root, 2^20, as ColorCheck.S states it
#define PALETTE_BRACKET_BITS 20u
#define PALETTE_BRACKET_SCALE (1ULL << PALETTE_BRACKET_BITS)

// The brackets of the cube root of the ratio `numerator` / `denominator`, 1 at the most, at the scale 2^20. The low
// bracket is the most `low` with low^3 denominator <= numerator 2^60. The high bracket is `low` where that cube is
// equal, and low + 1 where it is not. Thus the two meet ColorCheck.Bracket
static void palette_bracket(embed_u64 numerator, embed_u64 denominator, embed_u64 *low, embed_u64 *high)
{
    OriorExactInteger bound;
    OriorExactInteger side;
    OriorExactInteger cube;
    OriorExactInteger scaled;
    orior_exact_from_i64((embed_i64)numerator, &bound);
    palette_shifted(&bound, 3u * PALETTE_BRACKET_BITS);
    orior_exact_from_i64((embed_i64)denominator, &scaled);
    embed_u64 found = 0u;
    for (embed_u64 bit = PALETTE_BRACKET_SCALE; bit != 0u; bit >>= 1u)
    {
        const embed_u64 tried = found + bit;
        orior_exact_from_i64((embed_i64)tried, &side);
        palette_times(&side, &side, &cube);
        palette_times(&cube, &side, &cube);
        palette_times(&cube, &scaled, &cube);
        found = ((tried <= PALETTE_BRACKET_SCALE) && (orior_exact_compare(&cube, &bound) <= 0)) ? tried : found;
    }
    orior_exact_from_i64((embed_i64)found, &side);
    palette_times(&side, &side, &cube);
    palette_times(&cube, &side, &cube);
    palette_times(&cube, &scaled, &cube);
    *low = found;
    *high = (orior_exact_compare(&cube, &bound) == 0) ? found : (found + 1u);
}

// the spread of two roots in their brackets, as ColorCheck.spread states it. It is 0 or more, as each bracket has its
// low at its high or under it
static embed_u64 palette_spread(embed_u64 one_low, embed_u64 one_high, embed_u64 two_low, embed_u64 two_high)
{
    // Explicit casts take each bracket, at most 2^20 + 1, as a signed word
    const embed_i64 across = (embed_i64)one_high - (embed_i64)two_low;
    const embed_i64 back = (embed_i64)two_high - (embed_i64)one_low;
    // the larger of the two is 0 or more, and thus the cast keeps its value
    return (embed_u64)((across > back) ? across : back);
}

// Whether the byte color `color` passes the check of ColorCheck.check under the ceiling `ceiling` in units of 2^-16.
// The XYZ of the color comes from the sRGB matrix to four decimals, and each white is the sum of a row. The theorem
// check_sound proves that a color that passes has an effective luminance at the ceiling or under it. That holds for
// each hue factor of 1 or less, and the theorem unit_bounds gives that bound for CIECAM97C
static int palette_lift_checked(Color color, unsigned int ceiling)
{
    const embed_u64 red = s_linear[RED_OF(color)];
    const embed_u64 green = s_linear[GREEN_OF(color)];
    const embed_u64 blue = s_linear[BLUE_OF(color)];
    embed_u64 x_low;
    embed_u64 x_high;
    embed_u64 y_low;
    embed_u64 y_high;
    embed_u64 z_low;
    embed_u64 z_high;
    palette_bracket((4124ULL * red) + (3576ULL * green) + (1805ULL * blue), 9505ULL * 65535ULL, &x_low, &x_high);
    palette_bracket((2126ULL * red) + (7152ULL * green) + (722ULL * blue), 10000ULL * 65535ULL, &y_low, &y_high);
    palette_bracket((193ULL * red) + (1192ULL * green) + (9505ULL * blue), 10890ULL * 65535ULL, &z_low, &z_high);
    // Each spread is at most 2^20 + 1. Thus each square is under 2^59, and the sum fits in 64 bits
    const embed_u64 green_red = 500u * palette_spread(x_low, x_high, y_low, y_high);
    const embed_u64 yellow_blue = 200u * palette_spread(z_low, z_high, y_low, y_high);
    const embed_u64 square = (green_red * green_red) + (yellow_blue * yellow_blue);
    // the high bracket of the chroma: the least `up` with up^2 >= square
    embed_u64 root = 0u;
    for (embed_u64 bit = 1ULL << 31u; bit != 0u; bit >>= 1u)
    {
        const embed_u64 tried = root + bit;
        root = ((tried * tried) <= square) ? tried : root;
    }
    const embed_u64 up = ((root * root) < square) ? (root + 1u) : root;
    // The luminance is 1 at the most, and thus y_low is at most 2^20. Each side is under 2^50
    const embed_u64 lifted = (y_high * 300u * PALETTE_BRACKET_SCALE) + ((PALETTE_BRACKET_SCALE - y_low) * up);
    return lifted <= ((embed_u64)ceiling * 16u * 300u * PALETTE_BRACKET_SCALE);
}

// The color on the shell at the depth `depth` and the hue `hue` that passes the check under `ceiling`. The color of
// palette_shell is the answer where it passes. Else a binary search of the room finds the most room that passes, from
// the gray at room 0. Where the gray fails too, a binary search of the depth finds the most depth whose gray passes,
// from black at depth 0. Black passes each ceiling. Thus the answer always passes the check
static Color palette_shell_checked(unsigned int depth, unsigned int hue, embed_u64 share_top, embed_u64 share_bottom,
                                   unsigned int ceiling, Color alpha_of)
{
    const unsigned int room = ceiling - depth;
    Color placed = palette_shell(depth, hue, share_top, share_bottom, room, alpha_of);
    if (palette_lift_checked(placed, ceiling))
    {
        return placed;
    }
    Color passed = palette_shell(depth, hue, share_top, share_bottom, 0u, alpha_of);
    if (palette_lift_checked(passed, ceiling))
    {
        unsigned int least = 0u;
        unsigned int most = room;
        while ((most - least) > 1u)
        {
            const unsigned int middle = (least + most) / 2u;
            placed = palette_shell(depth, hue, share_top, share_bottom, middle, alpha_of);
            const int passes = palette_lift_checked(placed, ceiling);
            passed = passes ? placed : passed;
            least = passes ? middle : least;
            most = passes ? most : middle;
        }
        return passed;
    }
    unsigned int least = 0u;
    unsigned int most = depth;
    passed = palette_shell(0u, hue, share_top, share_bottom, 0u, alpha_of);
    while ((most - least) > 1u)
    {
        const unsigned int middle = (least + most) / 2u;
        placed = palette_shell(middle, hue, share_top, share_bottom, 0u, alpha_of);
        const int passes = palette_lift_checked(placed, ceiling);
        passed = passes ? placed : passed;
        least = passes ? middle : least;
        most = passes ? most : middle;
    }
    return passed;
}

float window_palette_reach(float lightness, float hue)
{
    const double turns = (double)hue / 6.283185307179586;
    const double whole = turns - (double)(embed_i64)turns + ((turns < 0.0) ? 1.0 : 0.0);
    // a share of a turn from 0 to 1 is an angle of 32 bits
    const embed_u32 angle = (embed_u32)(embed_u64)(whole * 4294967296.0);
    const double scaled = ((double)lightness * 1048576.0) + 0.5;
    // a lightness from 0 to 1 is a whole number from 0 to 2^20 in its units
    const unsigned int units = (scaled <= 0.0) ? 0u : ((scaled >= 1048576.0) ? 1048576u : (unsigned int)scaled);
    PaletteShell shell;
    palette_shell_begun(&shell, angle);
    const unsigned int reach = palette_reach(&shell, units);
    // a chroma of sRGB is under 0.5, which a float holds
    return (float)((double)reach * PALETTE_REACH_STEP);
}

// The OKLab of a byte color, its alpha left out, as whole numbers at the scale 10^10 2^20. Each cone is exact at the
// scale 65535 10^10. Its root is the floor of the cube root at 2^20, by a binary search of exact cubes
typedef struct
{
    embed_i64 lightness;
    embed_i64 green_red;
    embed_i64 blue_yellow;
} PaletteByteLab;

// the floor of the cube root of `cone` / (65535 10^10) in units of 2^-20: the most r from 0 to 2^20 with
// r^3 65535 10^10 <= cone 2^60
static embed_i64 palette_cone_root(embed_i64 cone)
{
    static const OriorExactInteger cone_whole = PALETTE_EXACT(655350000000000ULL, 1);
    OriorExactInteger bound;
    OriorExactInteger side;
    OriorExactInteger cube;
    orior_exact_from_i64(cone, &bound);
    palette_shifted(&bound, 3u * PALETTE_BYTE_ROOT_BITS);
    const embed_i64 most = 1LL << PALETTE_BYTE_ROOT_BITS;
    embed_i64 low = 0;
    for (embed_i64 bit = most; bit != 0; bit >>= 1)
    {
        const embed_i64 tried = low + bit;
        orior_exact_from_i64(tried, &side);
        palette_times(&side, &side, &cube);
        palette_times(&cube, &side, &cube);
        palette_times(&cube, &cone_whole, &cube);
        low = ((tried <= most) && (orior_exact_compare(&cube, &bound) <= 0)) ? tried : low;
    }
    return low;
}

// The OKLab of `color` as a byte lab. Each cone is under 65535 10^10, each root at most 2^20, and each coefficient
// under 2^35. Thus each sum fits in 64 bits
static PaletteByteLab palette_byte_lab(Color color)
{
    const embed_i64 linear[3] = {(embed_i64)s_linear[RED_OF(color)], (embed_i64)s_linear[GREEN_OF(color)],
                                 (embed_i64)s_linear[BLUE_OF(color)]};
    embed_i64 root[3];
    for (unsigned int row = 0u; row < 3u; row += 1u)
    {
        const embed_i64 cone = (s_palette_cone[row][0] * linear[0]) + (s_palette_cone[row][1] * linear[1]) +
                               (s_palette_cone[row][2] * linear[2]);
        root[row] = palette_cone_root(cone);
    }
    embed_i64 lab[3];
    for (unsigned int row = 0u; row < 3u; row += 1u)
    {
        lab[row] =
            (s_palette_lab[row][0] * root[0]) + (s_palette_lab[row][1] * root[1]) + (s_palette_lab[row][2] * root[2]);
    }
    const PaletteByteLab byte_lab = {lab[0], lab[1], lab[2]};
    return byte_lab;
}

// `value` over 2^`bits`, toward zero. A shift of a negative number goes by its magnitude, as C defines no right shift
// of one
static embed_i64 palette_halved(embed_i64 value, unsigned int bits)
{
    // Explicit casts take the magnitude in an unsigned word, and the shifted magnitude back with its sign
    return (value < 0) ? -(embed_i64)(((embed_u64)0u - (embed_u64)value) >> bits)
                       : (embed_i64)((embed_u64)value >> bits);
}

// The hue of a byte lab in units of 2^-16 of a turn, by CORDIC in vector mode. Each step turns the vector toward the
// axis, and adds or takes the angle of the step from the table. Each axis is under 2^53, and the gain of the steps is
// under 2. Thus each value fits in 64 bits
static unsigned int palette_hue_of(const PaletteByteLab *lab)
{
    embed_i64 across = lab->green_red;
    embed_i64 down = lab->blue_yellow;
    embed_u32 angle = 0u;
    if (across < 0)
    {
        across = -across;
        down = -down;
        angle = 2147483648u;
    }
    for (unsigned int step = 0u; step < PALETTE_CORDIC_STEPS; step += 1u)
    {
        const embed_i64 turned_across =
            (down > 0) ? (across + palette_halved(down, step)) : (across - palette_halved(down, step));
        const embed_i64 turned_down =
            (down > 0) ? (down - palette_halved(across, step)) : (down + palette_halved(across, step));
        angle = (down > 0) ? (angle + s_palette_atan[step]) : (angle - s_palette_atan[step]);
        across = turned_across;
        down = turned_down;
    }
    return angle >> 16u;
}

// The chroma of a byte lab at the scale 10^10 2^-4: the floor of the root of the sum of squares, by a search of its
// bits. Each axis loses 24 bits first, and thus each square and their sum fit in 64 bits
static embed_u64 palette_chroma(const PaletteByteLab *lab)
{
    const embed_i64 across = palette_halved(lab->green_red, 24u);
    const embed_i64 down = palette_halved(lab->blue_yellow, 24u);
    // Explicit casts take each square, 0 or more, as an unsigned word
    const embed_u64 sum = (embed_u64)(across * across) + (embed_u64)(down * down);
    embed_u64 low = 0u;
    for (embed_u64 bit = 1ULL << 31u; bit != 0u; bit >>= 1u)
    {
        const embed_u64 tried = low + bit;
        low = ((tried * tried) <= sum) ? tried : low;
    }
    return low;
}

// The weighed light of a byte color: its luminance as WCAG 2 weighs it, times PALETTE_LIGHT_WHOLE. The weights are in
// ten-thousandths, and the sum is under 2^30
static embed_u64 palette_weighed(Color color)
{
    return (2126ULL * s_linear[RED_OF(color)]) + (7152ULL * s_linear[GREEN_OF(color)]) +
           (722ULL * s_linear[BLUE_OF(color)]);
}

// A ratio of two exact integers, its denominator above 0
typedef struct
{
    OriorExactInteger numerator;
    OriorExactInteger denominator;
} PaletteRatio;

// The depth in units of 2^-16 of the luminance `luminance`: its cube root, to the nearest unit and 2^16 at the most.
// The floor d is the most d with d^3 b <= a 2^48 for a luminance a / b. The unit above is nearer where
// (2d + 1)^3 b <= a 2^51
static unsigned int palette_depth_of(const PaletteRatio *luminance)
{
    OriorExactInteger bound;
    OriorExactInteger cube;
    bound = luminance->numerator;
    palette_shifted(&bound, 48u);
    unsigned int low = 0u;
    for (unsigned int bit = PALETTE_UNIT; bit != 0u; bit >>= 1u)
    {
        const unsigned int tried = low + bit;
        orior_exact_from_i64((embed_i64)tried * (embed_i64)tried * (embed_i64)tried, &cube);
        palette_times(&cube, &luminance->denominator, &cube);
        low = ((tried <= PALETTE_UNIT) && (orior_exact_compare(&cube, &bound) <= 0)) ? tried : low;
    }
    if (low < PALETTE_UNIT)
    {
        const embed_i64 side = (2LL * (embed_i64)low) + 1LL;
        orior_exact_from_i64(side * side * side, &cube);
        palette_times(&cube, &luminance->denominator, &cube);
        palette_shifted(&bound, 3u);
        low = (orior_exact_compare(&cube, &bound) <= 0) ? (low + 1u) : low;
    }
    return low;
}

// The channels of the byte lab `lab` at the lightness `lightness`, at the scale 10^12 2^61, with the share `share` of
// its chroma in units of 2^-16. An axis A of the byte lab is A 100 2^25 share there
static void palette_byte_channels(const PaletteByteLab *lab, const OriorExactInteger *lightness, unsigned int share,
                                  OriorExactInteger *channel)
{
    PaletteExactLab exact;
    OriorExactInteger part;
    exact.lightness = *lightness;
    orior_exact_from_i64(100LL * (embed_i64)share, &part);
    palette_shifted(&part, PALETTE_BYTE_SCALE_BITS - PALETTE_BYTE_ROOT_BITS - PALETTE_SHARE_HALVINGS);
    orior_exact_from_i64(lab->green_red, &exact.green_red);
    palette_times(&exact.green_red, &part, &exact.green_red);
    orior_exact_from_i64(lab->blue_yellow, &exact.blue_yellow);
    palette_times(&exact.blue_yellow, &part, &exact.blue_yellow);
    palette_channels(&exact, channel);
}

// The channels of the byte lab `lab` at the lightness `lightness`, with the most share of its chroma that sRGB holds.
// That is all of it, or the end of PALETTE_SHARE_HALVINGS halvings of the share from 0 to 1
static void palette_byte_held(const PaletteByteLab *lab, const OriorExactInteger *lightness,
                              const OriorExactInteger *top, OriorExactInteger *channel)
{
    palette_byte_channels(lab, lightness, 1u << PALETTE_SHARE_HALVINGS, channel);
    if (palette_held(channel, top))
    {
        return;
    }
    unsigned int least = 0u;
    unsigned int most = 1u << PALETTE_SHARE_HALVINGS;
    for (unsigned int step = 0u; step < PALETTE_SHARE_HALVINGS; step += 1u)
    {
        const unsigned int share = (least + most) / 2u;
        palette_byte_channels(lab, lightness, share, channel);
        least = palette_held(channel, top) ? share : least;
        most = palette_held(channel, top) ? most : share;
    }
    palette_byte_channels(lab, lightness, least, channel);
}

// the scale of a lab of a byte color, 10^12 2^61, and its top
static void palette_byte_top(OriorExactInteger *top)
{
    OriorExactInteger scale;
    orior_exact_from_i64(1000000000000LL, &scale);
    palette_shifted(&scale, PALETTE_BYTE_SCALE_BITS);
    palette_top(&scale, top);
}

// The light ground's luminance plus its flare of a twentieth, as a ratio. The light ground is the dark ground's hue at
// the depth PALETTE_GROUND_LIGHT, with the most of its chroma that sRGB holds. Its weighed light W at the scale
// 10^4 top gives (20 W + 10^4 top) / (20 10^4 top)
static void palette_ground_light(PaletteRatio *ground_light)
{
    static const OriorExactInteger light_whole = PALETTE_EXACT(10000ULL, 1);
    static const OriorExactInteger twenty = PALETTE_EXACT(20ULL, 1);
    const PaletteByteLab ground = palette_byte_lab(s_dark.background_fill);
    OriorExactInteger top;
    OriorExactInteger lightness;
    OriorExactInteger channel[3];
    OriorExactInteger weighed;
    OriorExactInteger whole;
    palette_byte_top(&top);
    orior_exact_from_i64(PALETTE_GROUND_LIGHT * 10000000000LL, &lightness);
    palette_shifted(&lightness, PALETTE_BYTE_SCALE_BITS);
    palette_byte_held(&ground, &lightness, &top, channel);
    palette_weighed_light(channel, &top, &weighed);
    palette_times(&top, &light_whole, &whole);
    palette_times(&weighed, &twenty, &ground_light->numerator);
    palette_plus(&ground_light->numerator, &whole, &ground_light->numerator);
    palette_times(&whole, &twenty, &ground_light->denominator);
}

// The luminance in the light scheme of a color whose luminance plus its flare is `flared` / PALETTE_LIGHT_WHOLE in the
// dark scheme. Its contrast with the light ground is its contrast with the dark ground, on the other side. Let g / h be
// the flared luminance of the light ground, and d / PALETTE_LIGHT_WHOLE that of the dark ground. Then the kept
// luminance is (20 g d - h flared) / (20 h flared), and 0 at the least
static void palette_luminance_kept(const PaletteRatio *ground_light, embed_u64 flared, PaletteRatio *kept)
{
    static const OriorExactInteger twenty = PALETTE_EXACT(20ULL, 1);
    OriorExactInteger dark;
    OriorExactInteger color;
    OriorExactInteger taken;
    orior_exact_from_i64((embed_i64)(palette_weighed(s_dark.background_fill) + PALETTE_FLARE), &dark);
    orior_exact_from_i64((embed_i64)flared, &color);
    palette_times(&ground_light->numerator, &dark, &kept->numerator);
    palette_times(&kept->numerator, &twenty, &kept->numerator);
    palette_times(&ground_light->denominator, &color, &taken);
    palette_minus(&kept->numerator, &taken, &kept->numerator);
    kept->numerator = (kept->numerator.sign < 0) ? s_palette_zero : kept->numerator;
    palette_times(&taken, &twenty, &kept->denominator);
}

// the luminance of a color whose luminance plus its flare is `flared` / PALETTE_LIGHT_WHOLE: (20 flared - W) / (20 W),
// with W = PALETTE_LIGHT_WHOLE
static void palette_luminance_flared(embed_u64 flared, PaletteRatio *luminance)
{
    // a flared light is at least the flare, and thus the numerator is 0 or more. Each value is under 2^40
    orior_exact_from_i64((embed_i64)((20ULL * flared) - PALETTE_LIGHT_WHOLE), &luminance->numerator);
    orior_exact_from_i64((embed_i64)(20ULL * PALETTE_LIGHT_WHOLE), &luminance->denominator);
}

Color window_palette_light(Color color)
{
    // The color keeps its hue and chroma where sRGB holds them, and its contrast with the ground. A binary search of
    // the lightness finds the luminance that keeps that contrast. The lightness has the unit 2^-25, and the search
    // halves it from 0 to 1 PALETTE_LIGHT_HALVINGS times
    static const OriorExactInteger light_whole = PALETTE_EXACT(10000ULL, 1);
    static const OriorExactInteger byte_whole = PALETTE_EXACT(1000000000000ULL, 1);
    const PaletteByteLab lab = palette_byte_lab(color);
    PaletteRatio ground_light;
    PaletteRatio wanted;
    OriorExactInteger top;
    OriorExactInteger goal;
    OriorExactInteger lightness;
    OriorExactInteger channel[3];
    OriorExactInteger weighed;
    palette_ground_light(&ground_light);
    palette_luminance_kept(&ground_light, palette_weighed(color) + PALETTE_FLARE, &wanted);
    palette_byte_top(&top);
    // the weighed light W of a lab at the scale 10^4 top has a luminance under a / b where W b < a 10^4 top
    palette_times(&wanted.numerator, &light_whole, &goal);
    palette_times(&goal, &top, &goal);
    unsigned int low = 0u;
    unsigned int high = 1u << PALETTE_LIGHT_HALVINGS;
    for (unsigned int step = 0u; step < PALETTE_LIGHT_HALVINGS; step += 1u)
    {
        const unsigned int middle = (low + high) / 2u;
        orior_exact_from_i64(2LL * (embed_i64)middle, &lightness);
        palette_times(&lightness, &byte_whole, &lightness);
        palette_shifted(&lightness, PALETTE_BYTE_SCALE_BITS - PALETTE_LIGHT_HALVINGS - 1u);
        palette_byte_held(&lab, &lightness, &top, channel);
        palette_weighed_light(channel, &top, &weighed);
        palette_times(&weighed, &wanted.denominator, &weighed);
        low = (orior_exact_compare(&weighed, &goal) < 0) ? middle : low;
        high = (orior_exact_compare(&weighed, &goal) < 0) ? high : middle;
    }
    orior_exact_from_i64((embed_i64)(low + high), &lightness);
    palette_times(&lightness, &byte_whole, &lightness);
    palette_shifted(&lightness, PALETTE_BYTE_SCALE_BITS - PALETTE_LIGHT_HALVINGS - 1u);
    palette_byte_held(&lab, &lightness, &top, channel);
    return palette_encoded_color(channel, &top, color);
}

// The helix of one concern, as theory/luminance_ceiling/LuminanceCeiling/Helix.lean models it. Rung `rung` of `count`
// rises to `ink + rung * span / (count - 1)` in units of 2^-16. Its depth is its rise, and `ceiling` at the most. A
// depth is the cube root of a luminance, and thus the ladder of the depths is the ladder of the luminance. The hue of a
// rung is
// `(start + rung * PALETTE_GOLDEN) % PALETTE_TURN`. The ceiling is the comfort threshold of the effective luminance
typedef struct
{
    unsigned int ink;
    unsigned int span;
    unsigned int count;
    unsigned int start;
    unsigned int ceiling;
} PaletteHelix;

// the rise of rung `rung`. A helix of one rung puts it at `ink`
static unsigned int palette_helix_rise(const PaletteHelix *helix, unsigned int rung)
{
    // the product is under 2^48, and the quotient is at most the span
    return helix->ink +
           ((helix->count > 1u) ? (unsigned int)(((unsigned long long)rung * helix->span) / (helix->count - 1u)) : 0u);
}

// the depth of rung `rung`: its rise, and the ceiling at the most
static unsigned int palette_helix_depth(const PaletteHelix *helix, unsigned int rung)
{
    const unsigned int rise = palette_helix_rise(helix, rung);
    return (rise < helix->ceiling) ? rise : helix->ceiling;
}

// the hue of rung `rung`, in units of a turn of PALETTE_TURN
static unsigned int palette_helix_hue(const PaletteHelix *helix, unsigned int rung)
{
    // the remainder is under the turn
    return (unsigned int)((helix->start + ((unsigned long long)rung * PALETTE_GOLDEN)) % PALETTE_TURN);
}

// The start of the helix: of PALETTE_STARTS starts round the turn, the one whose rungs fall nearest the hues of their
// own dark colors. Each gap counts by the chroma of its color, and thus a gray counts for nothing. A chroma is under
// 2^29 and a gap under 2^15, and thus the cost of PALETTE_TOKENS colors fits in 64 bits
static unsigned int palette_helix_start(const unsigned int *own_hue, const embed_u64 *chroma, const unsigned int *rung,
                                        const int *first, unsigned int placed)
{
    unsigned int best = 0u;
    embed_u64 least = ~0ULL;
    for (unsigned int tried = 0u; tried < PALETTE_STARTS; tried += 1u)
    {
        const PaletteHelix helix = {0u, 0u, 0u, tried * (PALETTE_TURN / PALETTE_STARTS)};
        embed_u64 cost = 0u;
        for (unsigned int at = 0u; at < placed; at += 1u)
        {
            const unsigned int on = palette_helix_hue(&helix, rung[at]);
            const unsigned int apart = (on > own_hue[at]) ? (on - own_hue[at]) : (own_hue[at] - on);
            const unsigned int gap = (apart > (PALETTE_TURN / 2u)) ? (PALETTE_TURN - apart) : apart;
            cost += first[at] ? (chroma[at] * gap) : 0u;
        }
        best = (cost < least) ? helix.start : best;
        least = (cost < least) ? cost : least;
    }
    return best;
}

// The ends of the helix of a scheme as depths in that scheme, and the order of its rungs. `first` is the end at the
// first rung of the Lean helix, and `last` the end at its last rung. `ceiling` is the most depth of a rung
typedef struct
{
    unsigned int first;
    unsigned int last;
    unsigned int ceiling;
    int turned;
} PaletteHelixEnds;

// the depth in the light scheme of the color whose flared light is `flared` in the dark scheme
static unsigned int palette_depth_kept(const PaletteRatio *ground_light, embed_u64 flared)
{
    PaletteRatio kept;
    palette_luminance_kept(ground_light, flared, &kept);
    return palette_depth_of(&kept);
}

// The ends of the helix of the light scheme from the flared light of the strongest and the dimmest color. The
// strongest color keeps its contrast with the ground up to PALETTE_INK_CONTRAST. The dimmest color keeps its own, and a
// contrast of PALETTE_COMFORT at the least. The ceiling is the comfort threshold, a contrast of PALETTE_COMFORT with
// the light ground. Thus the dimmest rung is under the ceiling, as the theorem place_ceiling asks. The first rung of
// the Lean helix is the strongest
static PaletteHelixEnds palette_helix_light(embed_u64 strongest, embed_u64 dimmest)
{
    const embed_u64 ground_dark = palette_weighed(s_dark.background_fill) + PALETTE_FLARE;
    const embed_u64 held = ground_dark * PALETTE_INK_CONTRAST;
    const embed_u64 comfort = ground_dark * PALETTE_COMFORT;
    PaletteRatio ground_light;
    palette_ground_light(&ground_light);
    const PaletteHelixEnds ends = {palette_depth_kept(&ground_light, (strongest < held) ? strongest : held),
                                   palette_depth_kept(&ground_light, (dimmest > comfort) ? dimmest : comfort),
                                   palette_depth_kept(&ground_light, comfort), 0};
    return ends;
}

// The ends of the helix of the dark scheme from the flared light of the strongest and the dimmest color. The strongest
// color is the glare cap at the most, a contrast of PALETTE_GLARE with the dark ground. The dimmest color is a contrast
// of PALETTE_COMFORT at the least. The ceiling is the glare cap. The first rung of the Lean helix is the dimmest, and
// thus the strongest is its last rung
static PaletteHelixEnds palette_helix_dark(embed_u64 strongest, embed_u64 dimmest)
{
    const embed_u64 ground_dark = palette_weighed(s_dark.background_fill) + PALETTE_FLARE;
    const embed_u64 glare = ground_dark * PALETTE_GLARE;
    const embed_u64 comfort = ground_dark * PALETTE_COMFORT;
    PaletteRatio first;
    PaletteRatio last;
    PaletteRatio ceiling;
    palette_luminance_flared((dimmest > comfort) ? dimmest : comfort, &first);
    palette_luminance_flared((strongest < glare) ? strongest : glare, &last);
    palette_luminance_flared(glare, &ceiling);
    const PaletteHelixEnds ends = {palette_depth_of(&first), palette_depth_of(&last), palette_depth_of(&ceiling), 1};
    return ends;
}

// The `count` colors of `dark`, one concern, each put on the helix of `scheme` into `placed_color`. The distinct colors
// rank by their luminance, the most first, and two of one luminance by their value. Two equal colors share a rung. The
// ends of the helix are those of palette_helix_light or palette_helix_dark.
//
// A rung's radius is a share of the reach at its depth and hue. The part of the color is its own chroma over the most
// chroma of the concern. The part is PALETTE_FLOOR_HUNDREDTHS hundredths at the least. The share is
// PALETTE_SHARE_TENTHS tenths of the part: 9 (35 most + 65 chroma) / (1000 most)
static void palette_helix_place(const Color *dark, Color *placed_color, unsigned int count, unsigned int scheme)
{
    embed_u64 weighed[PALETTE_TOKENS];
    embed_u64 chroma[PALETTE_TOKENS];
    unsigned int own_hue[PALETTE_TOKENS];
    unsigned int rank[PALETTE_TOKENS];
    unsigned int rung[PALETTE_TOKENS];
    int first[PALETTE_TOKENS];
    const unsigned int placed = (count < PALETTE_TOKENS) ? count : PALETTE_TOKENS;
    if (placed == 0u)
    {
        // no tokens: no helix ends to read, and nothing to place
        return;
    }
    embed_u64 most = 0u;
    for (unsigned int at = 0u; at < placed; at += 1u)
    {
        const PaletteByteLab lab = palette_byte_lab(dark[at]);
        weighed[at] = palette_weighed(dark[at]);
        chroma[at] = palette_chroma(&lab);
        own_hue[at] = palette_hue_of(&lab);
        most = (chroma[at] > most) ? chroma[at] : most;
        first[at] = 1;
        for (unsigned int before = 0u; first[at] && (before < at); before += 1u)
        {
            first[at] = (dark[before] & 0x00ffffffu) != (dark[at] & 0x00ffffffu);
        }
    }
    // each rank counts the distinct colors that rank before it
    unsigned int rungs = 0u;
    unsigned int top = 0u;
    unsigned int bottom = 0u;
    for (unsigned int at = 0u; at < placed; at += 1u)
    {
        rank[at] = 0u;
        for (unsigned int other = 0u; other < placed; other += 1u)
        {
            const int before =
                (weighed[other] > weighed[at]) ||
                ((weighed[other] == weighed[at]) && ((dark[other] & 0x00ffffffu) > (dark[at] & 0x00ffffffu)));
            rank[at] += (first[other] && before) ? 1u : 0u;
        }
        rungs += first[at] ? 1u : 0u;
        top = (rank[at] == 0u) ? at : top;
        bottom = (rank[at] > rank[bottom]) ? at : bottom;
    }
    const embed_u64 strongest = weighed[top] + PALETTE_FLARE;
    const embed_u64 dimmest = weighed[bottom] + PALETTE_FLARE;
    const PaletteHelixEnds ends =
        (scheme == SCHEME_LIGHT) ? palette_helix_light(strongest, dimmest) : palette_helix_dark(strongest, dimmest);
    for (unsigned int at = 0u; at < placed; at += 1u)
    {
        rung[at] = ends.turned ? (rungs - 1u - rank[at]) : rank[at];
    }
    const unsigned int ink = ends.first;
    const unsigned int quiet = ends.last;
    const unsigned int ceiling = ends.ceiling;
    // the span holds a unit for each step, as the theorem rise_strict asks, and the last rung stays at a depth of 1
    const unsigned int least = (rungs > 1u) ? (rungs - 1u) : 0u;
    const unsigned int wanted = (quiet > ink) ? (quiet - ink) : 0u;
    const unsigned int span = (wanted > least) ? wanted : least;
    const PaletteHelix helix = {(ink + span <= PALETTE_UNIT) ? ink : (PALETTE_UNIT - span), span, rungs,
                                palette_helix_start(own_hue, chroma, rung, first, placed), ceiling};
    // a concern of grays has no most chroma, and each of its colors then takes the floor of the share
    const embed_u64 whole = (most > 0u) ? most : 1u;
    for (unsigned int at = 0u; at < placed; at += 1u)
    {
        const embed_u64 share_top = PALETTE_SHARE_TENTHS * ((PALETTE_FLOOR_HUNDREDTHS * whole) +
                                                            ((100u - PALETTE_FLOOR_HUNDREDTHS) * chroma[at]));
        const embed_u64 share_bottom = 1000u * whole;
        const unsigned int depth = palette_helix_depth(&helix, rung[at]);
        const unsigned int hue = palette_helix_hue(&helix, rung[at]);
        // The room of the theorem luminance_ceiling: the chroma whose weighed lightness fills the depth to the ceiling.
        // The weight is a unit at each hue, and the theorem unit_bounds proves that a unit bounds the hue factor of
        // CIECAM97C. The exact check of each placed color holds its effective luminance to the ceiling
        // (check_sound)
        placed_color[at] = palette_shell_checked(depth, hue, share_top, share_bottom, ceiling, dark[at]);
    }
}

void palette_tokens_place(const PaletteOwnCfg *args)
{
    PaletteOwn *const own = args->own;
    Color placed_color[PALETTE_TOKENS];
    palette_helix_place(own->token_dark, placed_color, own->colors.token_count, own->scheme);
    for (unsigned int at = 0u; at < own->colors.token_count; at += 1u)
    {
        own->token[at].color = placed_color[at];
    }
}

Color palette_scheme_color(const PaletteCfg *args)
{
    const unsigned long long offset =
        (args->at < palette_fixed()) ? palette_offset(args->at) : EMBED_OFFSETOF(Palette, editor_text);
    const Color dark = EMBED_CALL(palette_at, PaletteCtx, .palette = &s_dark, .offset = offset);
    return ((args->scheme == SCHEME_LIGHT) && !palette_kept(offset)) ? window_palette_light(dark) : dark;
}

// the light of a color as WCAG 2 weighs it, plus its flare of a twentieth. The scale is twenty times that of the linear
// table. Red, green and blue go by their weights in ten-thousandths. The flare is whole at that scale, and the alpha
// does not count
EMBED_INLINE unsigned int palette_light(const PaletteCtx *args)
{
    const unsigned int weighed = (2126u * s_linear[RED_OF(args->color)]) + (7152u * s_linear[GREEN_OF(args->color)]) +
                                 (722u * s_linear[BLUE_OF(args->color)]);
    return ((weighed / 10000u) * 20u) + 65535u;
}

unsigned int palette_contrast(const PaletteForegroundCfg *args)
{
    const Color under =
        EMBED_CALL(raster_color.over, RasterCfg, .background_color = args->background_fill, .color = args->back);
    const unsigned int foreground_light = EMBED_CALL(
        palette_light, PaletteCtx,
        .color = EMBED_CALL(raster_color.over, RasterCfg, .background_color = under, .color = args->foreground_color));
    const unsigned int under_light = EMBED_CALL(palette_light, PaletteCtx, .color = under);
    return (foreground_light > under_light) ? ((foreground_light * 10u) / under_light)
                                            : ((under_light * 10u) / foreground_light);
}

// A color of text whose contrast the check reads, and a color that the text sits on, each where it lies in the palette.
// A token sits on the background of the editor
typedef struct
{
    unsigned long long foreground_color;
    unsigned long long back;
} PaletteContrast;

static const PaletteContrast s_contrasts[] = {
    {EMBED_OFFSETOF(Palette, editor_text), EMBED_OFFSETOF(Palette, editor_background)},
    {EMBED_OFFSETOF(Palette, number), EMBED_OFFSETOF(Palette, editor_background)},
    {EMBED_OFFSETOF(Palette, text), EMBED_OFFSETOF(Palette, background_fill)},
    {EMBED_OFFSETOF(Palette, text_2), EMBED_OFFSETOF(Palette, background_fill)},
    {EMBED_OFFSETOF(Palette, text), EMBED_OFFSETOF(Palette, surface)},
    {EMBED_OFFSETOF(Palette, link), EMBED_OFFSETOF(Palette, background_fill)},
};

// whether `foreground_color` is under the least contrast over the color at `back`. The result is 1, with its contrast
// and the name of that color
EMBED_INLINE int palette_low(const PaletteCtx *args)
{
    Color foreground_color = args->foreground_color;
    unsigned long long back = args->back;
    unsigned int *tenths = args->tenths;
    const unsigned int contrast =
        EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg, .foreground_color = foreground_color,
                   .back = EMBED_CALL(palette_at, PaletteCtx, .palette = args->palette, .offset = back),
                   .background_fill = args->palette->background_fill);
    if (contrast >= PALETTE_CONTRAST_MIN)
    {
        return 0;
    }
    *tenths = contrast;
    for (unsigned int at = 0u; at < PALETTE_NAMED_COUNT; at += 1u)
    {
        if (s_named[at].offset == back)
        {
            VerbaLinea line = {args->under, args->size, 0ULL};
            mmgr_line_put(&line, s_named[at].name);
            (void)mmgr_line_finish(&line);
        }
    }
    return 1;
}

int palette_color_low(const PaletteAtSizeCfg *args)
{
    if (args->at >= palette_fixed())
    {
        return EMBED_CALL(palette_low, PaletteCtx, .palette = args->palette,
                          .foreground_color = args->palette->token[args->at - palette_fixed()].color,
                          .back = EMBED_OFFSETOF(Palette, editor_background), .tenths = args->tenths,
                          .under = args->under, .size = args->size);
    }
    for (unsigned int pair = 0u; pair < (unsigned int)(EMBED_SIZEOF(s_contrasts) / EMBED_SIZEOF(s_contrasts[0]));
         pair += 1u)
    {
        if ((s_contrasts[pair].foreground_color == palette_offset(args->at)) &&
            EMBED_CALL(palette_low, PaletteCtx, .palette = args->palette,
                       .foreground_color = EMBED_CALL(palette_at, PaletteCtx, .palette = args->palette,
                                                      .offset = palette_offset(args->at)),
                       .back = s_contrasts[pair].back, .tenths = args->tenths, .under = args->under,
                       .size = args->size))
        {
            return 1;
        }
    }
    return 0;
}

void palette_contrast_text(const PaletteSizeCfg *args)
{
    VerbaLinea line = {args->text, args->size, 0ULL};
    mmgr_line_decimal(&line, args->tenths_value / 10u, 1u);
    mmgr_line_ch(&line, '.');
    mmgr_line_decimal(&line, args->tenths_value % 10u, 1u);
    mmgr_line_put(&line, ":1");
    (void)mmgr_line_finish(&line);
}

Color palette_token(const PaletteLengthCfg *args)
{
    // the whole name first, then each head of it cut at its last dot
    unsigned long long length = args->length;
    while (length != 0ULL)
    {
        for (unsigned int at = 0u; at < args->palette->token_count; at += 1u)
        {
            const char *const known = args->palette->token[at].name;
            if ((cellul.len(&(CatenaFinitaCfg){.src = known, .cap = LABEL_MAX}) == length) &&
                (memor.cmp(&(MemoriaCfg){.src = known, .other = args->name_read, .bytes = length}) == 0))
            {
                return args->palette->token[at].color;
            }
        }
        const unsigned long long dot = length - EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg,
                                                           .src = args->name_read, .cap = length, .other = ".");
        length = (dot != 0ULL) ? (dot - 1ULL) : 0ULL;
    }
    return args->palette->editor_text;
}
