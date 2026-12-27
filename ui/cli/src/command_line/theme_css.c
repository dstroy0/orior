// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// theme_css.c: the colors of the window as CSS, and a theme read back from them (theme_css.h)
#include "theme_css.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the variable that has the name of the theme, less its two dashes
#define CSS_THEME "theme"
// the bytes of the value of a color with its end
#define CSS_VALUE 16u
// the alpha of an opaque color, which a value of six digits has in CSS
#define CSS_OPAQUE 0xff000000u

// The text that a read walks, with the palette that names the colors. Then the theme that takes them, and the value
// that did not read
typedef struct
{
    const Palette *palette;
    const char *text;
    unsigned long long size;
    unsigned long long at;
    CliTheme *theme;
    VerbaLinea *unread;
    const char *name;
    Color color;
} CssCtx;

// the count of the colors of the window, which come before the tokens of a language
static unsigned int css_colors(const Palette *palette)
{
    return EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = palette) - palette->token_count;
}

// the name of the color `at` into `name`, sized CLI_THEME_NAME
static void css_color_name(const Palette *palette, unsigned int at, char *name)
{
    EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = palette, .at = at, .name = name,
               .size = CLI_THEME_NAME);
}

// a name of a color made the name of its variable
static void css_variable(char *name)
{
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = name,
               .size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_THEME_NAME}), .from = '.', .to = '-');
}

void cli_theme_css_write(const CliThemeCssWriteCfg *args)
{
    mmgr_line_put(args->out, "/* The window colors of tabvla. File, User Stylesheet, Import reads them. */\n:root {\n"
                             "    --" CSS_THEME ": \"");
    EMBED_CALL(text_size_set.append_mark, TextSizeSetCfg, .out = args->out, .text = args->name, .set = "\"\\",
               .mark = '\\');
    mmgr_line_put(args->out, "\";\n");
    const unsigned int colors = css_colors(args->palette);
    for (unsigned int at = 0u; at < colors; at += 1u)
    {
        char name[CLI_THEME_NAME];
        char value[CSS_VALUE];
        css_color_name(args->palette, at, name);
        css_variable(name);
        EMBED_CALL(palette_size_color.value_text, PaletteSizeColorCfg,
                   .color = EMBED_CALL(window_palette_at.name_color, PaletteAtCfg, .palette = args->palette, .at = at),
                   .text = value, .size = EMBED_SIZEOF(value));
        mmgr_line_put(args->out, "    --");
        mmgr_line_put(args->out, name);
        mmgr_line_put(args->out, ": ");
        mmgr_line_put(args->out, value);
        mmgr_line_put(args->out, ";\n");
    }
    mmgr_line_put(args->out, "}\n");
}

// the first place from `at` past the bytes of the name of a variable
static unsigned long long css_name_end(const CssCtx *args)
{
    return EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = args->text, .at = args->at,
                      .size = args->size, .classes = TEXT_CHARACTERS | TEXT_DIGITS, .set = "-_");
}

// the first place from `at` past the whitespace
static unsigned long long css_white_end(const CssCtx *args)
{
    return EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = args->text, .at = args->at,
                      .size = args->size, .set = TEXT_WHITE);
}

// the quoted text at `at`, `size` past its closing quote, as the name of the theme. A backslash goes, and the byte
// after it stays
static void css_theme_named(const CssCtx *args)
{
    VerbaLinea line = {args->theme->name, EMBED_SIZEOF(args->theme->name), 0ULL};
    const unsigned long long end = args->size - 1ULL;
    for (unsigned long long at = args->at + 1ULL; at < end;)
    {
        const unsigned long long stop = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                   .text = args->text, .at = at, .size = end, .set = "\\");
        mmgr_line_put_n(&line, args->text + at, stop - at);
        if ((stop + 1ULL) < end)
        {
            mmgr_line_ch(&line, args->text[stop + 1ULL]);
        }
        at = stop + 2ULL;
    }
    if (mmgr_line_finish(&line) == 0ULL)
    {
        // a name that does not fit is no name, and the theme then takes a free one
        args->theme->name[0] = '\0';
    }
}

// the color `name` set to `color` in the theme, in the place of an earlier value of it
static void css_color_set(const CssCtx *args)
{
    CliTheme *const theme = args->theme;
    unsigned int at = 0u;
    while ((at < theme->colors) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = theme->color[at].name, .other = args->name, .cap = CLI_THEME_NAME}))
    {
        at += 1u;
    }
    if (at >= CLI_THEME_COLORS)
    {
        return;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = theme->color[at].name, .src = args->name, .cap = CLI_THEME_NAME});
    theme->color[at].color = args->color;
    theme->colors += (at == theme->colors) ? 1u : 0u;
}

// The variable of `length` bytes at `variable` with the value from `at` to before `size`. 1, or 0 where it is a color
// of the window and the value does not read
static int css_value_taken(const CssCtx *args, const char *variable, unsigned long long length)
{
    const unsigned int colors = css_colors(args->palette);
    for (unsigned int at = 0u; at < colors; at += 1u)
    {
        char name[CLI_THEME_NAME];
        char named[CLI_THEME_NAME];
        css_color_name(args->palette, at, name);
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = named, .src = name, .cap = EMBED_SIZEOF(named)});
        css_variable(named);
        if ((cellul.len(&(CatenaFinitaCfg){.src = named, .cap = EMBED_SIZEOF(named)}) != length) ||
            (memor.cmp(&(MemoriaCfg){.src = named, .other = variable, .bytes = length}) != 0))
        {
            continue;
        }
        const unsigned long long bytes = args->size - args->at;
        Color color = 0u;
        if (!EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = args->text + args->at, .length = bytes,
                        .current = CSS_OPAQUE, .color_pointer = &color))
        {
            // the notice shows the start of a long value
            mmgr_line_put_n(args->unread, args->text + args->at, (bytes < CLI_THEME_NAME) ? bytes : CLI_THEME_NAME);
            return 0;
        }
        EMBED_CALL(css_color_set, CssCtx, .theme = args->theme, .name = name, .color = color);
        return 1;
    }
    return 1;
}

// The declaration whose two dashes are at `at`, with its value taken. The place past it, or 0 where a value does not
// read. A variable with no colon after it, as in var(), is no declaration
static unsigned long long css_declared(const CssCtx *args)
{
    const char *const text = args->text;
    const unsigned long long name = args->at + 2ULL;
    const unsigned long long end = css_name_end(args);
    const unsigned long long colon = EMBED_CALL(css_white_end, CssCtx, .text = text, .at = end, .size = args->size);
    if ((colon >= args->size) || (text[colon] != ':'))
    {
        return end;
    }
    const unsigned long long value =
        EMBED_CALL(css_white_end, CssCtx, .text = text, .at = colon + 1ULL, .size = args->size);
    unsigned long long stop = 0ULL;
    const int quoted =
        (value < args->size) && ((text[value] == '"') || (text[value] == '\'')) &&
        EMBED_CALL(text_at_size.quoted_end, TextAtSizeCfg, .text = text, .at = value, .size = args->size, .end = &stop);
    if (!quoted)
    {
        const unsigned long long past = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                   .at = value, .size = args->size, .set = ";}");
        stop = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = text, .at = past,
                          .size = args->size, .set = TEXT_WHITE);
        stop = (stop > value) ? stop : value;
    }
    const int theme = ((end - name) == (EMBED_SIZEOF(CSS_THEME) - 1u)) &&
                      (memor.cmp(&(MemoriaCfg){.src = CSS_THEME, .other = text + name, .bytes = end - name}) == 0);
    const CssCtx taken = {.palette = args->palette,
                          .text = text,
                          .at = value,
                          .size = stop,
                          .theme = args->theme,
                          .unread = args->unread};
    if (theme && quoted)
    {
        css_theme_named(&taken);
    }
    return (theme || css_value_taken(&taken, text + name, end - name)) ? stop : 0ULL;
}

int cli_theme_css_read(const CliThemeCssReadCfg *args)
{
    // the two bytes that open a comment, a quoted text and a variable
    static const char s_opens[] = "/\"'-";
    const char *const text = args->text;
    const unsigned long long size = args->size;
    memor.set(&(MemoriaCfg){.dst = args->theme_out, .val = 0, .bytes = EMBED_SIZEOF(*args->theme_out)});
    CssCtx walk = {
        .palette = args->palette, .text = text, .size = size, .theme = args->theme_out, .unread = args->unread_out};
    unsigned long long at = 0ULL;
    for (;;)
    {
        at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at, .size = size,
                        .set = s_opens);
        if (at >= size)
        {
            break;
        }
        walk.at = at;
        const char next = ((at + 1ULL) < size) ? text[at + 1ULL] : '\0';
        if (text[at] == '/')
        {
            at = (next == '*') ? (EMBED_CALL(text_at_size_first.to_pair, TextAtSizeFirstCfg, .text = text,
                                             .at = at + 2ULL, .size = size, .first = '*', .second = '/') +
                                  2ULL)
                               : (at + 1ULL);
        }
        else if (text[at] != '-')
        {
            at = EMBED_CALL(text_at_size.quoted_end, TextAtSizeCfg, .text = text, .at = at, .size = size, .end = &at)
                     ? at
                     : (at + 1ULL);
        }
        else if ((next != '-') ||
                 (EMBED_CALL(text_at_size_classes.back_end_class, TextAtSizeClassesCfg, .text = text, .at = at,
                             .size = size, .classes = TEXT_CHARACTERS | TEXT_DIGITS, .set = "-_") != at))
        {
            // a dash inside another name
            at = css_name_end(&walk);
        }
        else
        {
            at = css_declared(&walk);
            if (at == 0ULL)
            {
                return 0;
            }
        }
    }
    return args->theme_out->colors != 0u;
}
