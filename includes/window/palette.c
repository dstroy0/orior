// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// palette.c: the colors that the window draws in. Each is the value that style.css gives its variable in the scheme.
// The bar's text at rest, the large name and what the pointer lights are not. They are on the luminance ladder under
// the rung of what they serve. A translucent color carries the stylesheet's alpha as a byte of 255
#include "palette.h"
#include "../arith/arith.h"
#include "embed_types.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// The dark scheme. The tokens of a language go on its helix under the glare cap, PALETTE_GLARE. The editor text and
// the chrome stay under the operators' rung, the top of the ladder, and thus under that cap too.
//
// `--fg`, `--bar-bright` and `--bar-mark` are the top band of the ladder. Each keeps the hue and chroma of the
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
//   - `--ed-error`, `--ed-warning`, `--ed-note`, `--open-fg`, `--bar-mark` and `--lifted`.
//   - the color that the rule of `.wordmark-under` makes: `--deep` at 80% with black, and its OKLCH lightness by 1.15.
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
static const GuiPalette s_dark = {
    GUI_RGB(0x13u, 0x13u, 0x31u),
    GUI_RGB(0x1cu, 0x19u, 0x40u),
    GUI_RGB(0x1bu, 0x1bu, 0x3du),
    GUI_RGB(0x0fu, 0x0du, 0x2eu),
    GUI_RGB(0xdfu, 0xdfu, 0xf0u),
    GUI_RGBA(0xdfu, 0xdfu, 0xf0u, 0xb3u),
    GUI_RGBA(0xdfu, 0xdfu, 0xf0u, 0x66u),
    GUI_RGBA(0xdfu, 0xdfu, 0xf0u, 0x1au),
    GUI_RGB(0x6fu, 0xdcu, 0xb4u),
    GUI_RGB(0x8au, 0xb8u, 0xffu),
    GUI_RGB(0xb4u, 0x9cu, 0xffu),
    GUI_RGB(0xffu, 0xa3u, 0xbdu),
    GUI_RGB(0x1du, 0x18u, 0x50u),
    GUI_RGBA(0x1du, 0x18u, 0x50u, 0x4du),
    GUI_RGB(0xd7u, 0xd6u, 0xdfu),
    GUI_RGBA(0xf3u, 0xf2u, 0xfbu, 0xc7u),
    GUI_RGBA(0xf3u, 0xf2u, 0xfbu, 0x1au),
    GUI_RGB(0xe0u, 0xdfu, 0xe8u),
    GUI_RGBA(0xf3u, 0xf2u, 0xfbu, 0x99u),
    GUI_RGBA(0xf3u, 0xf2u, 0xfbu, 0xd1u),
    GUI_RGBA(0x13u, 0x13u, 0x31u, 0xccu),
    GUI_RGB(0xdfu, 0xdfu, 0xf0u),
    GUI_RGB(0x5eu, 0x5bu, 0x8au),
    GUI_RGB(0x1cu, 0x19u, 0x40u),
    GUI_RGB(0x3au, 0x33u, 0x80u),
    GUI_RGB(0x2au, 0x25u, 0x60u),
    GUI_RGB(0x6fu, 0xdcu, 0xb4u),
    GUI_RGB(0x24u, 0x21u, 0x4fu),
    GUI_RGBA(0xdfu, 0xdfu, 0xf0u, 0x2eu),
    GUI_RGBA(0xdfu, 0xdfu, 0xf0u, 0x14u),
    GUI_RGBA(0xa4u, 0x8cu, 0xffu, 0x33u),
    GUI_RGB(0x2fu, 0x2au, 0x66u),
    GUI_RGBA(0x6fu, 0xdcu, 0xb4u, 0x38u),
    GUI_RGBA(0x6fu, 0xdcu, 0xb4u, 0x73u),
    GUI_RGBA(0x5au, 0x50u, 0xbeu, 0x8cu),
    GUI_RGBA(0x6fu, 0xdcu, 0xb4u, 0xb3u),
    GUI_RGBA(0xdfu, 0xdfu, 0xf0u, 0x14u),
    GUI_RGBA(0xdfu, 0xdfu, 0xf0u, 0x29u),
    GUI_RGBA(0x99u, 0x66u, 0xccu, 0x33u),
    GUI_RGBA(0x99u, 0x66u, 0xccu, 0x00u),
    GUI_RGB(0x94u, 0x5eu, 0xe8u),
    GUI_RGBA(0x6fu, 0xdcu, 0xb4u, 0x2eu),
    GUI_RGBA(0x1du, 0x18u, 0x50u, 0x80u),
    GUI_RGB(0xffu, 0x6bu, 0x81u),
    GUI_RGB(0xe8u, 0xc4u, 0x6au),
    GUI_RGB(0x7au, 0xa2u, 0xf7u),
    GUI_RGB(0xd7u, 0xd6u, 0xdfu),
    GUI_RGB(0xdcu, 0xddu, 0xecu),
    GUI_RGBA(0x08u, 0x06u, 0x1eu, 0x73u),
    GUI_RGB(0x11u, 0x10u, 0x2bu),
    GUI_RGB(50u, 18u, 98u),
    GUI_RGB(94u, 40u, 166u),
    GUI_RGB(148u, 94u, 232u),
    GUI_RGB(199u, 163u, 255u),
    GUI_RGB(0x5au, 0x78u, 0xa6u),
    GUI_RGBA(0x6fu, 0xdcu, 0xb4u, 0x59u),
    GUI_RGBA(0xf3u, 0xf2u, 0xfbu, 0x7du),
    GUI_RGB(0xffu, 0xffu, 0xffu),
    GUI_RGBA(0xf3u, 0xf2u, 0xfbu, 0x1au),
    GUI_RGBA(0xf3u, 0xf2u, 0xfbu, 0x4du),
    GUI_RGBA(0xffu, 0xffu, 0xffu, 0xe6u),
    GUI_RGBA(0xffu, 0xecu, 0xc8u, 0xb3u),
    GUI_RGBA(0x00u, 0x00u, 0x00u, 0xd9u),
    GUI_RGBA(0x00u, 0x00u, 0x00u, 0x73u),
    GUI_RGBA(0xa4u, 0x8cu, 0xffu, 0x59u),
    GUI_RGBA(0x8au, 0xb8u, 0xffu, 0xf2u),
    GUI_RGBA(0x94u, 0x5eu, 0xe8u, 0xf2u),
    GUI_RGBA(0xffu, 0xffu, 0xffu, 0xb3u),
    GUI_RGBA(0x00u, 0x00u, 0x00u, 0x59u),
    GUI_RGB(0x6fu, 0xdcu, 0xb4u),
    GUI_RGB(0xe8u, 0xc4u, 0x6au),
    GUI_RGB(0xffu, 0x6bu, 0x81u),
    {GUI_RGB(0x6fu, 0xdcu, 0xb4u), GUI_RGB(0x8au, 0xb8u, 0xffu), GUI_RGB(0xb4u, 0x9cu, 0xffu)},
    {GUI_RGB(0xffu, 0x8fu, 0xa3u), GUI_RGB(0x6fu, 0xdcu, 0xb4u), GUI_RGB(0xf2u, 0xd4u, 0x8au),
     GUI_RGB(0x8au, 0xb8u, 0xffu), GUI_RGB(0xb4u, 0x9cu, 0xffu), GUI_RGB(0x7fu, 0xd8u, 0xe8u),
     GUI_RGB(0xd6u, 0xd4u, 0xeeu), GUI_RGB(0x5eu, 0x5bu, 0x8au)},
    {GUI_RGB(0x2au, 0x27u, 0x58u), GUI_RGB(0xffu, 0x8fu, 0xa3u), GUI_RGB(0x6fu, 0xdcu, 0xb4u),
     GUI_RGB(0xf2u, 0xd4u, 0x8au), GUI_RGB(0x8au, 0xb8u, 0xffu), GUI_RGB(0xb4u, 0x9cu, 0xffu),
     GUI_RGB(0x7fu, 0xd8u, 0xe8u), GUI_RGB(0xd6u, 0xd4u, 0xeeu), GUI_RGB(0x5eu, 0x5bu, 0x8au),
     GUI_RGB(0xffu, 0xb3u, 0xc1u), GUI_RGB(0x9fu, 0xe3u, 0xc8u), GUI_RGB(0xffu, 0xe3u, 0xa8u),
     GUI_RGB(0xb5u, 0xd1u, 0xffu), GUI_RGB(0xd2u, 0xc4u, 0xffu), GUI_RGB(0xa8u, 0xecu, 0xf5u),
     GUI_RGB(0xffu, 0xffu, 0xffu)},
    NULL,
    0u,
};

const GuiPalette *gui_palette(const GuiPaletteCfg *args)
{
    (void)args;
    return &s_dark;
}

// The colors of light and shade, which each scheme has as the dark one has them. A shade stays dark and a glint stays
// light on any ground. The fuse gives off light
static const unsigned long long s_palette_kept[] = {
    offsetof(GuiPalette, lifted),         offsetof(GuiPalette, fuse_ash),    offsetof(GuiPalette, fuse_burn),
    offsetof(GuiPalette, fuse_fire),      offsetof(GuiPalette, fuse_core),   offsetof(GuiPalette, tab_line),
    offsetof(GuiPalette, grain),          offsetof(GuiPalette, bead_glint),  offsetof(GuiPalette, bead_caustic),
    offsetof(GuiPalette, bead_rim),       offsetof(GuiPalette, bead_shadow), offsetof(GuiPalette, pointer_glint),
    offsetof(GuiPalette, pointer_shadow),
};
#define PALETTE_KEPT (sizeof(s_palette_kept) / sizeof(s_palette_kept[0]))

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
#define PALETTE_COLORS (offsetof(GuiPalette, token) / sizeof(GuiColor))
_Static_assert((offsetof(GuiPalette, token) % sizeof(GuiColor)) == 0u, "GuiPalette: the colors fill whole words");

void gui_palette_own_init(const GuiPaletteCfg *args)
{
    const GuiPalette *const from = gui_palette_scheme.palette(args);
    GuiPaletteOwn *const own = args->own;
    own->colors = *from;
    own->colors.token = own->token;
    own->colors.token_count = 0u;
    own->scheme = (args->scheme == GUI_SCHEME_LIGHT) ? GUI_SCHEME_LIGHT : GUI_SCHEME_DARK;
    // Explicit cast reads the colors of the palette, which come before its tokens, as words
    GuiColor *const colors = (GuiColor *)(void *)&own->colors;
    for (unsigned int at = 0u; (own->scheme == GUI_SCHEME_LIGHT) && (at < PALETTE_COLORS); at += 1u)
    {
        const unsigned long long offset = (unsigned long long)at * sizeof(GuiColor);
        colors[at] = palette_kept(offset) ? colors[at] : gui_palette_light(colors[at]);
    }
}

void gui_palette_tokens_clear(const GuiPaletteOwnCfg *args)
{
    args->own->colors.token_count = 0u;
}

void gui_palette_token_add(const GuiPaletteOwnNameCfg *args)
{
    GuiPaletteOwn *const own = args->own;
    const unsigned int at = own->colors.token_count;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = GUI_LABEL_MAX});
    if ((at >= GUI_PALETTE_TOKENS) || (length == 0ULL) || (length >= GUI_PALETTE_TOKEN_NAME))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = own->token_text[at], .src = args->name, .bytes = length + 1ULL});
    own->token[at] = (GuiTokenColor){own->token_text[at], args->color};
    own->token_dark[at] = args->color;
    own->colors.token_count = at + 1u;
}

void gui_palette_opacity_layout(const GuiPaletteOwnBarPercentCfg *args)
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
#define PALETTE_NAMED(name_, field_) {name_, offsetof(GuiPalette, field_), 0ULL}
#define PALETTE_NAMED_AT(name_, field_, at_) {name_, offsetof(GuiPalette, field_) + ((at_) * sizeof(GuiColor)), 0ULL}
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
    PALETTE_NAMED("wordmark.foreground", open_text),
    PALETTE_NAMED("wordmark.eye", top_menu_mark),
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
    {"fuse.fire", offsetof(GuiPalette, fuse_fire), offsetof(GuiPalette, tab_line)},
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
    PALETTE_NAMED("wordmark.incised", incised),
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
#define PALETTE_NAMED_COUNT ((unsigned int)(sizeof(s_named) / sizeof(s_named[0])))

unsigned int gui_palette_color_count(const GuiPaletteLengthCfg *args)
{
    return PALETTE_NAMED_COUNT + args->palette->token_count;
}

void gui_palette_color_name(const GuiPaletteAtCfg *args)
{
    VerbaLinea line = {args->name, args->size, 0ULL};
    if (args->at < PALETTE_NAMED_COUNT)
    {
        mmgr_line_put(&line, s_named[args->at].name);
    }
    else
    {
        mmgr_line_put(&line, "token.");
        mmgr_line_put(&line, args->palette->token[args->at - PALETTE_NAMED_COUNT].name);
    }
    (void)mmgr_line_finish(&line);
}

typedef struct
{
    const GuiPalette *palette;
    unsigned long long offset;
    unsigned int value;
    GuiColor color;
    GuiColor foreground_color;
    unsigned long long back;
    unsigned int *tenths;
    char *under;
    unsigned long long size;
} PaletteCtx;
// the color at `offset` of the palette
EMBED_INLINE GuiColor palette_at(const PaletteCtx *args)
{
    return *(const GuiColor *)(const void *)((const unsigned char *)args->palette + args->offset);
}

GuiColor gui_palette_color_get(const GuiPaletteAtCfg *args)
{
    if (args->at < PALETTE_NAMED_COUNT)
    {
        return EMBED_CALL(palette_at, PaletteCtx, .palette = args->palette, .offset = s_named[args->at].offset);
    }
    return args->palette->token[args->at - PALETTE_NAMED_COUNT].color;
}

void gui_palette_color_set(const GuiPaletteOwnCfg *args)
{
    GuiColor color = args->color;
    if (args->at >= PALETTE_NAMED_COUNT)
    {
        args->own->token[args->at - PALETTE_NAMED_COUNT].color = color;
        return;
    }
    *(GuiColor *)(void *)((unsigned char *)&args->own->colors + s_named[args->at].offset) = color;
    if (s_named[args->at].also != 0ULL)
    {
        *(GuiColor *)(void *)((unsigned char *)&args->own->colors + s_named[args->at].also) = color;
    }
    // the ink's tint is the ink at the bar's opacity
    if (s_named[args->at].offset == offsetof(GuiPalette, text_color))
    {
        args->own->colors.glass = (color & 0x00ffffffu) | (args->own->colors.glass & 0xff000000u);
    }
}

// the hex digit of a value from 0 to 15
EMBED_INLINE char palette_digit(const PaletteCtx *args)
{
    return "0123456789abcdef"[args->value & 0xfu];
}

void gui_palette_value_text(const GuiPaletteSizeColorCfg *args)
{
    VerbaLinea line = {args->text, args->size, 0ULL};
    mmgr_line_ch(&line, '#');
    const unsigned int opaque = (GUI_ALPHA_OF(args->color) == 0xffu) && !args->alpha_always;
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

int gui_palette_value_read(const GuiPaletteTextCfg *args)
{
    GuiColor *color = args->color_pointer;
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

// The cube root of `value`, 0 or more, by Newton's steps from 1 or from `value` where it is past 1. Each step lands
// above the root, as the cube is convex there. Thus the steps go down to the root and stop on it
static float palette_cube_root(float value)
{
    if (value <= 0.0f)
    {
        return 0.0f;
    }
    float root = (value > 1.0f) ? value : 1.0f;
    for (unsigned int step = 0u; step < 40u; step += 1u)
    {
        root -= ((root * root * root) - value) / (3.0f * root * root);
    }
    return root;
}

// The byte of sRGB whose linear light is nearest to `light`, from 0 to 1. The bits of the byte come by a binary
// search of the linear table, from the high bit down. A light past the ends gives 0 or 255
static unsigned int palette_encoded(float light)
{
    const float wanted = light * 65535.0f;
    unsigned int byte = 0u;
    for (unsigned int bit = 128u; bit != 0u; bit >>= 1u)
    {
        byte = ((float)s_linear[byte | bit] <= wanted) ? (byte | bit) : byte;
    }
    // the byte above can be the nearer of the two
    const int above = (byte < 255u) && (((float)s_linear[byte + 1u] - wanted) < (wanted - (float)s_linear[byte]));
    return above ? (byte + 1u) : byte;
}

// The depth of the light ground, the OKLab lightness that the dark ground's hue goes to in the light scheme
#define PALETTE_GROUND_LIGHT 0.97f
// A unit of depth is 2^-16. A turn of hue is PALETTE_TURN, and PALETTE_GOLDEN is the golden angle, 65536 (1 - 1/phi)
// rounded. A full turn in radians is PALETTE_TAU. No color in sRGB has an OKLab chroma above PALETTE_REACH
#define PALETTE_UNIT 65536u
#define PALETTE_TURN 65536u
#define PALETTE_GOLDEN 25033u
#define PALETTE_TAU 6.2831853072f
#define PALETTE_REACH 0.5f
// The margin of a channel past the edge of sRGB, as a share of the largest channel: about 80 steps of a float
#define PALETTE_HELD_MARGIN 0.00001f
// The terms of a helix. Its start is one of PALETTE_STARTS starts round the turn. Its ink end has a contrast with the
// ground of PALETTE_INK_CONTRAST at the most. A rung's radius is PALETTE_SHARE of the reach there,
// times the color's own part of the concern's chroma. That part is PALETTE_FLOOR at the least, and thus a gray keeps
// some hue
#define PALETTE_STARTS 256u
#define PALETTE_INK_CONTRAST 9.0f
#define PALETTE_SHARE 0.9f
#define PALETTE_FLOOR 0.35f
// A rung has a contrast of PALETTE_COMFORT with the ground at the least. In the light scheme this is the comfort
// threshold of the effective luminance. In the dark scheme it is the floor of the dimmest rung. The glare cap of the
// dark scheme is the comfort threshold there: no rung looks to have a contrast past PALETTE_GLARE with the ground. The
// table of hue weights has PALETTE_WEIGHTS entries round the turn
#define PALETTE_COMFORT 3.0f
#define PALETTE_GLARE 14.0f
#define PALETTE_WEIGHTS 64u

// One color in OKLab: its lightness, then its two axes of hue and chroma
typedef struct
{
    float lightness;
    float green_red;
    float blue_yellow;
} PaletteLab;

// the linear red, green and blue of `lab` into `linear`, each from 0 to 1 where sRGB holds the color
static void palette_linear(const PaletteLab *lab, float *linear)
{
    const float long_root = lab->lightness + (0.3963377774f * lab->green_red) + (0.2158037573f * lab->blue_yellow);
    const float middle_root = lab->lightness - (0.1055613458f * lab->green_red) - (0.0638541728f * lab->blue_yellow);
    const float short_root = lab->lightness - (0.0894841775f * lab->green_red) - (1.2914855480f * lab->blue_yellow);
    const float cone_long = long_root * long_root * long_root;
    const float cone_middle = middle_root * middle_root * middle_root;
    const float cone_short = short_root * short_root * short_root;
    linear[0] = (4.0767416621f * cone_long) - (3.3077115913f * cone_middle) + (0.2309699292f * cone_short);
    linear[1] = (-1.2684380046f * cone_long) + (2.6097574011f * cone_middle) - (0.3413193965f * cone_short);
    linear[2] = (-0.0041960863f * cone_long) - (0.7034186147f * cone_middle) + (1.7076147010f * cone_short);
}

// Whether sRGB holds each of the three linear channels, with a margin for the error of a float. The error of a channel
// grows with the size of the channels, and thus the margin is PALETTE_HELD_MARGIN of the largest. A fixed margin is
// larger than the channels near black. There it lets a search of the reach go far past the edge of sRGB
static int palette_held(const float *linear)
{
    const float largest =
        arith_max_f32(arith_abs_f32(linear[0]), arith_max_f32(arith_abs_f32(linear[1]), arith_abs_f32(linear[2])));
    const float margin = PALETTE_HELD_MARGIN * largest;
    return (linear[0] >= -margin) && (linear[0] <= 1.0f + margin) && (linear[1] >= -margin) &&
           (linear[1] <= 1.0f + margin) && (linear[2] >= -margin) && (linear[2] <= 1.0f + margin);
}

// The OKLab of `color`, its alpha left out
static PaletteLab palette_lab(GuiColor color)
{
    const float red = (float)s_linear[GUI_RED_OF(color)] / 65535.0f;
    const float green = (float)s_linear[GUI_GREEN_OF(color)] / 65535.0f;
    const float blue = (float)s_linear[GUI_BLUE_OF(color)] / 65535.0f;
    const float long_root = palette_cube_root((0.4122214708f * red) + (0.5363325363f * green) + (0.0514459929f * blue));
    const float middle_root =
        palette_cube_root((0.2119034982f * red) + (0.6806995451f * green) + (0.1073969566f * blue));
    const float short_root =
        palette_cube_root((0.0883024619f * red) + (0.2817188376f * green) + (0.6299787005f * blue));
    const PaletteLab lab = {(0.2104542553f * long_root) + (0.7936177850f * middle_root) - (0.0040720468f * short_root),
                            (1.9779984951f * long_root) - (2.4285922050f * middle_root) + (0.4505937099f * short_root),
                            (0.0259040371f * long_root) + (0.7827717662f * middle_root) - (0.8086757660f * short_root)};
    return lab;
}

// The linear channels of `lab` into `linear`. Where sRGB does not hold its chroma, a binary search finds the most
// share of the chroma that sRGB holds at its lightness and hue
static void palette_held_linear(const PaletteLab *lab, float *linear)
{
    palette_linear(lab, linear);
    if (palette_held(linear))
    {
        return;
    }
    float least = 0.0f;
    float most = 1.0f;
    for (unsigned int step = 0u; step < 16u; step += 1u)
    {
        const float share = (least + most) * 0.5f;
        const PaletteLab tried = {lab->lightness, lab->green_red * share, lab->blue_yellow * share};
        palette_linear(&tried, linear);
        least = palette_held(linear) ? share : least;
        most = palette_held(linear) ? most : share;
    }
    const PaletteLab held = {lab->lightness, lab->green_red * least, lab->blue_yellow * least};
    palette_linear(&held, linear);
}

// the luminance of three linear channels as WCAG 2 weighs them, each channel cut to sRGB
static float palette_luminance(const float *linear)
{
    float channel[3];
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        channel[at] = (linear[at] < 0.0f) ? 0.0f : ((linear[at] > 1.0f) ? 1.0f : linear[at]);
    }
    return (0.2126f * channel[0]) + (0.7152f * channel[1]) + (0.0722f * channel[2]);
}

// the luminance of `color` as WCAG 2 weighs it
static float palette_color_luminance(GuiColor color)
{
    const float linear[3] = {(float)s_linear[GUI_RED_OF(color)] / 65535.0f,
                             (float)s_linear[GUI_GREEN_OF(color)] / 65535.0f,
                             (float)s_linear[GUI_BLUE_OF(color)] / 65535.0f};
    return palette_luminance(linear);
}

// the color of `linear` with the alpha of `alpha_of`
static GuiColor palette_encoded_color(const float *linear, GuiColor alpha_of)
{
    return (alpha_of & 0xff000000u) | (palette_encoded(linear[0]) << 16u) | (palette_encoded(linear[1]) << 8u) |
           palette_encoded(linear[2]);
}

// The luminance in the light scheme of a color of luminance `luminance` in the dark scheme. Its contrast with the light
// ground is its contrast with the dark ground, on the other side of the ground. The light ground is the dark ground's
// hue at the depth PALETTE_GROUND_LIGHT
static float palette_luminance_kept(float luminance)
{
    const PaletteLab ground = palette_lab(s_dark.background_fill);
    const PaletteLab light = {PALETTE_GROUND_LIGHT, ground.green_red, ground.blue_yellow};
    float linear[3];
    palette_held_linear(&light, linear);
    const float ground_light = palette_luminance(linear) + 0.05f;
    const float ground_dark = palette_color_luminance(s_dark.background_fill) + 0.05f;
    const float kept = ((ground_light * ground_dark) / (luminance + 0.05f)) - 0.05f;
    return (kept < 0.0f) ? 0.0f : kept;
}

GuiColor gui_palette_light(GuiColor color)
{
    // The color keeps its hue and chroma where sRGB holds them, and its contrast with the ground. A binary search of
    // the depth finds the luminance that keeps that contrast
    const PaletteLab lab = palette_lab(color);
    const float wanted = palette_luminance_kept(palette_color_luminance(color));
    float low = 0.0f;
    float high = 1.0f;
    float linear[3];
    for (unsigned int step = 0u; step < 24u; step += 1u)
    {
        const float middle = (low + high) * 0.5f;
        const PaletteLab tried = {middle, lab.green_red, lab.blue_yellow};
        palette_held_linear(&tried, linear);
        low = (palette_luminance(linear) < wanted) ? middle : low;
        high = (palette_luminance(linear) < wanted) ? high : middle;
    }
    const PaletteLab found = {(low + high) * 0.5f, lab.green_red, lab.blue_yellow};
    palette_held_linear(&found, linear);
    return palette_encoded_color(linear, color);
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

// The weight of 64 hues in units of 2^-16, as `weights` of the Lean model gives them. Entry `i` is the largest of
// CIECAM97C's hue term `|sin(h / 2 - 45 deg)|` over the sixty-fourth `i` of the OKLab turn. `h` is the CIELAB hue
// there. The term times `(100 - J) / 300` is the lightness that a unit of chroma adds.
//
// That gain is a unit of depth for a unit of OKLab chroma at a depth of 0.379. Each rung of a helix is deeper than
// that, and thus the weight never counts low. The light ink is at 0.384 at the least, and the dimmest dark rung at 0.50
static const unsigned int s_palette_weight[PALETTE_WEIGHTS] = {
    46435u, 43458u, 41217u, 37721u, 34757u, 31276u, 28445u, 25095u, 22379u, 19423u, 16486u, 13971u, 10881u,
    8455u,  6308u,  3735u,  2051u,  4876u,  7241u,  10540u, 13570u, 16808u, 19817u, 23386u, 26584u, 29756u,
    32865u, 35697u, 38580u, 41045u, 43694u, 46258u, 48725u, 50651u, 53459u, 55745u, 57483u, 59556u, 61105u,
    62459u, 63846u, 64660u, 65136u, 65455u, 65536u, 65536u, 65462u, 65267u, 65031u, 64640u, 64178u, 63716u,
    63073u, 62521u, 61805u, 61016u, 60247u, 59057u, 58012u, 56635u, 54787u, 53209u, 51330u, 49007u,
};

// the weight of the hue `hue` in units of a turn: the weight of the sixty-fourth of the turn that holds it
static unsigned int palette_weight(unsigned int hue)
{
    // the product is under 2^23, and the quotient is under PALETTE_WEIGHTS
    return s_palette_weight[((hue % PALETTE_TURN) * PALETTE_WEIGHTS) / PALETTE_TURN];
}

// the hue of rung `rung`, in units of a turn of PALETTE_TURN
static unsigned int palette_helix_hue(const PaletteHelix *helix, unsigned int rung)
{
    // the remainder is under the turn
    return (unsigned int)((helix->start + ((unsigned long long)rung * PALETTE_GOLDEN)) % PALETTE_TURN);
}

// the depth in units of 2^-16 of the luminance `luminance`: its cube root. That root is the OKLab lightness of a gray
static unsigned int palette_depth_of(float luminance)
{
    const float depth = palette_cube_root(luminance);
    // a depth from 0 to 1 is a whole number from 0 to 2^16 in its units
    return (unsigned int)((((depth > 1.0f) ? 1.0f : depth) * (float)PALETTE_UNIT) + 0.5f);
}

// The end of the span of chroma from gray that sRGB holds, by a binary search. The ray has the OKLab lightness
// `lightness`, and `across` and `down` are the cosine and the sine of its hue
static float palette_reach(float lightness, float across, float down)
{
    float low = 0.0f;
    float high = PALETTE_REACH;
    float linear[3];
    for (unsigned int step = 0u; step < 20u; step += 1u)
    {
        const float middle = (low + high) * 0.5f;
        const PaletteLab tried = {lightness, middle * across, middle * down};
        palette_linear(&tried, linear);
        low = palette_held(linear) ? middle : low;
        high = palette_held(linear) ? high : middle;
    }
    return low;
}

float gui_palette_reach(float lightness, float hue)
{
    return palette_reach(lightness, arith_cos_f32(hue), arith_sin_f32(hue));
}

// the radius `share` of the chroma that sRGB holds at `lightness` and a hue, and `room` at the most
static float palette_shell_radius(float lightness, float across, float down, float share, float room)
{
    const float radius = share * palette_reach(lightness, across, down);
    return (radius < room) ? radius : room;
}

// The color on the shell of sRGB at the depth `depth` and the hue `hue` in radians. Its radius is `share` of the
// reach there, and `room` at the most. A binary search of the OKLab lightness finds the
// luminance that the depth names
static void palette_shell_linear(float depth, float hue, float share, float room, float *linear)
{
    const float across = arith_cos_f32(hue);
    const float down = arith_sin_f32(hue);
    const float wanted = depth * depth * depth;
    float low = 0.0f;
    float high = 1.0f;
    for (unsigned int step = 0u; step < 20u; step += 1u)
    {
        const float middle = (low + high) * 0.5f;
        const float radius = palette_shell_radius(middle, across, down, share, room);
        const PaletteLab tried = {middle, radius * across, radius * down};
        palette_linear(&tried, linear);
        low = (palette_luminance(linear) < wanted) ? middle : low;
        high = (palette_luminance(linear) < wanted) ? high : middle;
    }
    const float radius = palette_shell_radius(low, across, down, share, room);
    const PaletteLab found = {low, radius * across, radius * down};
    palette_held_linear(&found, linear);
}

// the hue of `lab` in units of a turn of PALETTE_TURN
static unsigned int palette_hue_of(const PaletteLab *lab)
{
    const float angle = arith_atan2_f32(lab->blue_yellow, lab->green_red);
    const float share = ((angle < 0.0f) ? (angle + PALETTE_TAU) : angle) / PALETTE_TAU;
    // a share of a turn below 1 is a whole number below the turn in its units
    return (unsigned int)(share * (float)PALETTE_TURN) % PALETTE_TURN;
}

// The start of the helix: of PALETTE_STARTS starts round the turn, the one whose rungs fall nearest the hues of their
// own dark colors. Each gap counts by the chroma of its color, and thus a gray counts for nothing
static unsigned int palette_helix_start(const PaletteLab *lab, const unsigned int *rung, const int *first,
                                        unsigned int placed)
{
    unsigned int best = 0u;
    float least = -1.0f;
    for (unsigned int tried = 0u; tried < PALETTE_STARTS; tried += 1u)
    {
        const PaletteHelix helix = {0u, 0u, 0u, tried * (PALETTE_TURN / PALETTE_STARTS)};
        float cost = 0.0f;
        for (unsigned int at = 0u; at < placed; at += 1u)
        {
            const unsigned int own = palette_hue_of(&lab[at]);
            const unsigned int on = palette_helix_hue(&helix, rung[at]);
            const unsigned int apart = (on > own) ? (on - own) : (own - on);
            const unsigned int gap = (apart > (PALETTE_TURN / 2u)) ? (PALETTE_TURN - apart) : apart;
            const float chroma = arith_hypot_f32(lab[at].green_red, lab[at].blue_yellow);
            cost += first[at] ? (chroma * (float)gap) : 0.0f;
        }
        best = ((least < 0.0f) || (cost < least)) ? helix.start : best;
        least = ((least < 0.0f) || (cost < least)) ? cost : least;
    }
    return best;
}

// The ends of the helix of a scheme as luminance in that scheme, and the order of its rungs. `first` is the end at the
// first rung of the Lean helix, and `last` the end at its last rung. `ceiling` is the most luminance of a rung
typedef struct
{
    float first;
    float last;
    float ceiling;
    int turned;
} PaletteHelixEnds;

// The ends of the helix of the light scheme. The strongest color keeps its contrast with the ground up to
// PALETTE_INK_CONTRAST, and the dimmest color keeps its own. The ceiling is the comfort threshold, a contrast of
// PALETTE_COMFORT with the light ground. The first rung of the Lean helix is the strongest
static PaletteHelixEnds palette_helix_light(float strongest, float dimmest)
{
    const float ground_dark = palette_color_luminance(s_dark.background_fill) + 0.05f;
    const float held = (ground_dark * PALETTE_INK_CONTRAST) - 0.05f;
    const PaletteHelixEnds ends = {palette_luminance_kept((strongest < held) ? strongest : held),
                                   palette_luminance_kept(dimmest),
                                   palette_luminance_kept((ground_dark * PALETTE_COMFORT) - 0.05f), 0};
    return ends;
}

// The ends of the helix of the dark scheme. The strongest color is the glare cap at the most, a contrast of
// PALETTE_GLARE with the dark ground. The dimmest color is a contrast of PALETTE_COMFORT at the least. The ceiling is
// the glare cap. The first rung of the Lean helix is the dimmest, and thus the strongest is its last rung
static PaletteHelixEnds palette_helix_dark(float strongest, float dimmest)
{
    const float ground_dark = palette_color_luminance(s_dark.background_fill) + 0.05f;
    const float glare = (ground_dark * PALETTE_GLARE) - 0.05f;
    const float comfort = (ground_dark * PALETTE_COMFORT) - 0.05f;
    const PaletteHelixEnds ends = {(dimmest > comfort) ? dimmest : comfort, (strongest < glare) ? strongest : glare,
                                   glare, 1};
    return ends;
}

// The `count` colors of `dark`, one concern, each put on the helix of `scheme` into `placed_color`. The distinct colors
// rank by their luminance, the most first, and two of one luminance by their value. Two equal colors share a rung. The
// ends of the helix are those of palette_helix_light or palette_helix_dark. A rung's radius is a share of the reach at
// its depth and hue. That share is PALETTE_SHARE times the color's own chroma as a part of the concern's most, with
// PALETTE_FLOOR at the least
static void palette_helix_place(const GuiColor *dark, GuiColor *placed_color, unsigned int count, unsigned int scheme)
{
    float luminance[GUI_PALETTE_TOKENS];
    PaletteLab lab[GUI_PALETTE_TOKENS];
    unsigned int rank[GUI_PALETTE_TOKENS];
    unsigned int rung[GUI_PALETTE_TOKENS];
    int first[GUI_PALETTE_TOKENS];
    const unsigned int placed = (count < GUI_PALETTE_TOKENS) ? count : GUI_PALETTE_TOKENS;
    float most = 0.0f;
    for (unsigned int at = 0u; at < placed; at += 1u)
    {
        luminance[at] = palette_color_luminance(dark[at]);
        lab[at] = palette_lab(dark[at]);
        const float chroma = arith_hypot_f32(lab[at].green_red, lab[at].blue_yellow);
        most = (chroma > most) ? chroma : most;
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
                (luminance[other] > luminance[at]) ||
                ((luminance[other] == luminance[at]) && ((dark[other] & 0x00ffffffu) > (dark[at] & 0x00ffffffu)));
            rank[at] += (first[other] && before) ? 1u : 0u;
        }
        rungs += first[at] ? 1u : 0u;
        top = (rank[at] == 0u) ? at : top;
        bottom = (rank[at] > rank[bottom]) ? at : bottom;
    }
    const PaletteHelixEnds ends = (scheme == GUI_SCHEME_LIGHT) ? palette_helix_light(luminance[top], luminance[bottom])
                                                               : palette_helix_dark(luminance[top], luminance[bottom]);
    for (unsigned int at = 0u; at < placed; at += 1u)
    {
        rung[at] = ends.turned ? (rungs - 1u - rank[at]) : rank[at];
    }
    const unsigned int ink = palette_depth_of(ends.first);
    const unsigned int quiet = palette_depth_of(ends.last);
    const unsigned int ceiling = palette_depth_of(ends.ceiling);
    // the span holds a unit for each step, as the theorem rise_strict asks, and the last rung stays at a depth of 1
    const unsigned int least = (rungs > 1u) ? (rungs - 1u) : 0u;
    const unsigned int wanted = (quiet > ink) ? (quiet - ink) : 0u;
    const unsigned int span = (wanted > least) ? wanted : least;
    const PaletteHelix helix = {(ink + span <= PALETTE_UNIT) ? ink : (PALETTE_UNIT - span), span, rungs,
                                palette_helix_start(lab, rung, first, placed), ceiling};
    for (unsigned int at = 0u; at < placed; at += 1u)
    {
        const float chroma = arith_hypot_f32(lab[at].green_red, lab[at].blue_yellow);
        const float own = (most > 0.0f) ? (chroma / most) : 0.0f;
        const float share = PALETTE_SHARE * (PALETTE_FLOOR + ((1.0f - PALETTE_FLOOR) * own));
        const unsigned int depth = palette_helix_depth(&helix, rung[at]);
        const unsigned int hue = palette_helix_hue(&helix, rung[at]);
        const unsigned int weight = palette_weight(hue);
        // the room of the theorem luminance_ceiling: the chroma whose weighed lightness fills the depth to the ceiling
        const float room = (weight > 0u) ? ((float)(ceiling - depth) / (float)weight) : PALETTE_REACH;
        float linear[3];
        palette_shell_linear((float)depth / (float)PALETTE_UNIT, ((float)hue / (float)PALETTE_TURN) * PALETTE_TAU,
                             share, room, linear);
        placed_color[at] = palette_encoded_color(linear, dark[at]);
    }
}

void gui_palette_tokens_place(const GuiPaletteOwnCfg *args)
{
    GuiPaletteOwn *const own = args->own;
    GuiColor placed_color[GUI_PALETTE_TOKENS];
    palette_helix_place(own->token_dark, placed_color, own->colors.token_count, own->scheme);
    for (unsigned int at = 0u; at < own->colors.token_count; at += 1u)
    {
        own->token[at].color = placed_color[at];
    }
}

GuiColor gui_palette_scheme_color(const GuiPaletteCfg *args)
{
    const unsigned long long offset =
        (args->at < PALETTE_NAMED_COUNT) ? s_named[args->at].offset : offsetof(GuiPalette, editor_text);
    const GuiColor dark = EMBED_CALL(palette_at, PaletteCtx, .palette = &s_dark, .offset = offset);
    return ((args->scheme == GUI_SCHEME_LIGHT) && !palette_kept(offset)) ? gui_palette_light(dark) : dark;
}

// the light of a color as WCAG 2 weighs it, plus its flare of a twentieth. The scale is twenty times that of the linear
// table. Red, green and blue go by their weights in ten-thousandths. The flare is whole at that scale, and the alpha
// does not count
EMBED_INLINE unsigned int palette_light(const PaletteCtx *args)
{
    const unsigned int weighed = (2126u * s_linear[GUI_RED_OF(args->color)]) +
                                 (7152u * s_linear[GUI_GREEN_OF(args->color)]) +
                                 (722u * s_linear[GUI_BLUE_OF(args->color)]);
    return ((weighed / 10000u) * 20u) + 65535u;
}

unsigned int gui_palette_contrast(const GuiPaletteForegroundCfg *args)
{
    const GuiColor under =
        EMBED_CALL(gui_color.over, GuiRasterCfg, .background_color = args->background_fill, .color = args->back);
    const unsigned int foreground_light = EMBED_CALL(
        palette_light, PaletteCtx,
        .color = EMBED_CALL(gui_color.over, GuiRasterCfg, .background_color = under, .color = args->foreground_color));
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
    {offsetof(GuiPalette, editor_text), offsetof(GuiPalette, editor_background)},
    {offsetof(GuiPalette, number), offsetof(GuiPalette, editor_background)},
    {offsetof(GuiPalette, text), offsetof(GuiPalette, background_fill)},
    {offsetof(GuiPalette, text_2), offsetof(GuiPalette, background_fill)},
    {offsetof(GuiPalette, text), offsetof(GuiPalette, surface)},
    {offsetof(GuiPalette, link), offsetof(GuiPalette, background_fill)},
};

// whether `foreground_color` is under the least contrast over the color at `back`. The result is 1, with its contrast
// and the name of that color
EMBED_INLINE int palette_low(const PaletteCtx *args)
{
    GuiColor foreground_color = args->foreground_color;
    unsigned long long back = args->back;
    unsigned int *tenths = args->tenths;
    const unsigned int contrast =
        EMBED_CALL(gui_palette_foreground.contrast, GuiPaletteForegroundCfg, .foreground_color = foreground_color,
                   .back = EMBED_CALL(palette_at, PaletteCtx, .palette = args->palette, .offset = back),
                   .background_fill = args->palette->background_fill);
    if (contrast >= GUI_PALETTE_CONTRAST_MIN)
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

int gui_palette_color_low(const GuiPaletteAtSizeCfg *args)
{
    if (args->at >= PALETTE_NAMED_COUNT)
    {
        return EMBED_CALL(palette_low, PaletteCtx, .palette = args->palette,
                          .foreground_color = args->palette->token[args->at - PALETTE_NAMED_COUNT].color,
                          .back = offsetof(GuiPalette, editor_background), .tenths = args->tenths, .under = args->under,
                          .size = args->size);
    }
    for (unsigned int pair = 0u; pair < (unsigned int)(sizeof(s_contrasts) / sizeof(s_contrasts[0])); pair += 1u)
    {
        if ((s_contrasts[pair].foreground_color == s_named[args->at].offset) &&
            EMBED_CALL(palette_low, PaletteCtx, .palette = args->palette,
                       .foreground_color = EMBED_CALL(palette_at, PaletteCtx, .palette = args->palette,
                                                      .offset = s_named[args->at].offset),
                       .back = s_contrasts[pair].back, .tenths = args->tenths, .under = args->under,
                       .size = args->size))
        {
            return 1;
        }
    }
    return 0;
}

void gui_palette_contrast_text(const GuiPaletteSizeCfg *args)
{
    VerbaLinea line = {args->text, args->size, 0ULL};
    mmgr_line_decimal(&line, args->tenths_value / 10u, 1u);
    mmgr_line_ch(&line, '.');
    mmgr_line_decimal(&line, args->tenths_value % 10u, 1u);
    mmgr_line_put(&line, ":1");
    (void)mmgr_line_finish(&line);
}

GuiColor gui_palette_token(const GuiPaletteLengthCfg *args)
{
    // the whole name first, then each head of it cut at its last dot
    unsigned long long length = args->length;
    while (length != 0ULL)
    {
        for (unsigned int at = 0u; at < args->palette->token_count; at += 1u)
        {
            const char *const known = args->palette->token[at].name;
            if ((cellul.len(&(CatenaFinitaCfg){.src = known, .cap = GUI_LABEL_MAX}) == length) &&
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
