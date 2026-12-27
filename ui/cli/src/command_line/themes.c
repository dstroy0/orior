// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// themes.c: the reader's color themes, read from the state store's entry and written back to it. The call finds, adds,
// renames and takes out themes, and sets their colors, icons and images. It matches an icon to a file's name, and
// shares one theme as text. The themes are records in one movable cell that their holder owns, each read into a record
// of the call that reads it
#include "themes.h"
#include "embed_types.h"

#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/window/palette.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

// the scheme that the call draws every theme over, as the entry names it
static const char s_base[] = "dark";

typedef struct
{
    const Json *json;
    unsigned int node;
    CliTheme *theme;
    const CliTheme *theme_read;
    VerbaLinea *out;
    int pretty;
    unsigned int indent;
    const char *text;
    char *out_text;
    unsigned long long capacity;
    const char *pattern;
    const char *name;
    unsigned long long length;
    const CliThemes *themes_read;
    unsigned int at;
    Color color;
    int on;
    const char *mark;
    const char *color_text;
    char character;
    const char *image;
    unsigned int share;
} ThemesCtx;

// the theme at `at` of `themes_read`, read into `theme`, which stays zero where the themes have no cell
EMBED_INLINE void theme_at_read(const ThemesCtx *args)
{
    memor.set(&(MemoriaCfg){.dst = args->theme, .val = 0, .bytes = EMBED_SIZEOF(*args->theme)});
    if (args->themes_read->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->themes_read->cell,
                                .offset = (unsigned long long)args->at * EMBED_SIZEOF(CliTheme),
                                .dst = args->theme,
                                .bytes = EMBED_SIZEOF(CliTheme)});
    }
}

// `theme_read` written as the theme at `at` of `themes_read`
EMBED_INLINE void theme_at_write(const ThemesCtx *args)
{
    if (args->themes_read->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->themes_read->cell,
                                .offset = (unsigned long long)args->at * EMBED_SIZEOF(CliTheme),
                                .src = args->theme_read,
                                .bytes = EMBED_SIZEOF(CliTheme)});
    }
}

int cli_themes_init(const CliThemesOwnerCfg *args)
{
    CliThemes *const themes = args->themes;
    themes->cell =
        g_platform_guard->movable_buf_alloc((unsigned long long)CLI_THEMES_MAX * EMBED_SIZEOF(CliTheme), args->owner);
    themes->owner = args->owner;
    themes->count = 0u;
    return themes->cell != EMBED_NULL;
}

void cli_themes_free(const CliThemesOwnerCfg *args)
{
    CliThemes *const themes = args->themes;
    if (themes->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(themes->cell, themes->owner);
    }
    themes->cell = EMBED_NULL;
    themes->count = 0u;
}

int cli_theme_get(const CliThemesAtCfg *args)
{
    if (args->at >= args->themes->count)
    {
        return 0;
    }
    EMBED_CALL(theme_at_read, ThemesCtx, .themes_read = args->themes, .at = args->at, .theme = args->theme_out);
    return 1;
}

// `text` copied into `out_text`, `capacity` bytes with its end, cut where it is longer
EMBED_INLINE void theme_text_copy(const ThemesCtx *args)
{
    VerbaLinea line = {args->out_text, args->capacity, 0ULL};
    mmgr_line_put(&line, (args->text != EMBED_NULL) ? args->text : "");
    (void)mmgr_line_finish(&line);
}

// the string member `name` of the object `node`, EMBED_NULL where none is or it is no string
EMBED_INLINE const char *theme_member_text(const ThemesCtx *args)
{
    const unsigned int member = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                           .object = args->node, .name = args->name);
    return EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json, .node = member,
                      .length_pointer = EMBED_NULL);
}

// the theme `node` read into `theme`. 1, or 0 where the object names no theme of the window's scheme. The call leaves
// out a color whose value does not read, and an icon without a pattern
EMBED_INLINE int theme_object_read(const ThemesCtx *args)
{
    const Json *const json = args->json;
    CliTheme *const theme = args->theme;
    const char *const name = EMBED_CALL(theme_member_text, ThemesCtx, .json = json, .node = args->node, .name = "name");
    const char *const base = EMBED_CALL(theme_member_text, ThemesCtx, .json = json, .node = args->node, .name = "base");
    const unsigned int colors = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                           .object = args->node, .name = "colors");
    if ((name == EMBED_NULL) || (name[0] == '\0') || (base == EMBED_NULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = base, .other = s_base, .cap = EMBED_SIZEOF(s_base)}) ||
        !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = colors,
                    .type = CFG_JSON_OBJECT))
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = theme, .val = 0, .bytes = EMBED_SIZEOF(*theme)});
    EMBED_CALL(theme_text_copy, ThemesCtx, .text = name, .out_text = theme->name,
               .capacity = EMBED_SIZEOF(theme->name));
    for (unsigned int member = json->node[colors].first; member != JSON_NONE; member = json->node[member].next)
    {
        unsigned long long length = 0ULL;
        const char *const value = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                             .json_read = json, .node = member, .length_pointer = &length);
        Color color = 0u;
        const char *const key = json->text + json->node[member].key;
        if ((value != EMBED_NULL) && (theme->colors < CLI_THEME_COLORS) &&
            (cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_THEME_NAME}) < CLI_THEME_NAME) &&
            EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = value, .length = length,
                       .current = 0xff000000u, .color_pointer = &color))
        {
            CliThemeColor *const one = &theme->color[theme->colors];
            EMBED_CALL(theme_text_copy, ThemesCtx, .text = key, .out_text = one->name,
                       .capacity = EMBED_SIZEOF(one->name));
            one->color = color;
            theme->colors += 1u;
        }
    }
    const unsigned int icons = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = args->node, .name = "icons");
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = icons, .type = CFG_JSON_ARRAY)
                                 ? json->node[icons].first
                                 : JSON_NONE;
         item != JSON_NONE; item = json->node[item].next)
    {
        const char *const pattern =
            EMBED_CALL(theme_member_text, ThemesCtx, .json = json, .node = item, .name = "pattern");
        if ((pattern == EMBED_NULL) || (pattern[0] == '\0') || (theme->icons >= CLI_THEME_ICONS))
        {
            continue;
        }
        CliThemeIcon *const icon = &theme->icon[theme->icons];
        EMBED_CALL(theme_text_copy, ThemesCtx, .text = pattern, .out_text = icon->pattern,
                   .capacity = EMBED_SIZEOF(icon->pattern));
        EMBED_CALL(theme_text_copy, ThemesCtx,
                   .text = EMBED_CALL(theme_member_text, ThemesCtx, .json = json, .node = item, .name = "mark"),
                   .out_text = icon->mark, .capacity = EMBED_SIZEOF(icon->mark));
        EMBED_CALL(theme_text_copy, ThemesCtx,
                   .text = EMBED_CALL(theme_member_text, ThemesCtx, .json = json, .node = item, .name = "color"),
                   .out_text = icon->color, .capacity = EMBED_SIZEOF(icon->color));
        theme->icons += 1u;
    }
    // The image's path, none where the path passes its bound. Then its share, which stays the default where the
    // theme gives no whole number up to the max
    unsigned long long image_length = 0ULL;
    const char *const image = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = json, .object = args->node, .name = "image"),
                                         .length_pointer = &image_length);
    if ((image != EMBED_NULL) && (image_length < CLI_THEME_IMAGE))
    {
        EMBED_CALL(theme_text_copy, ThemesCtx, .text = image, .out_text = theme->image,
                   .capacity = EMBED_SIZEOF(theme->image));
    }
    theme->image_share = CLI_THEME_IMAGE_SHARE;
    const unsigned int share = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = args->node, .name = "image_share");
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = share,
                   .type = CFG_JSON_NUMBER))
    {
        unsigned long long end = 0ULL;
        const unsigned long long value =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = json->text + json->node[share].text, .at = 0ULL,
                       .size = json->node[share].length, .end = &end);
        if ((end == json->node[share].length) && (end != 0ULL) && (value <= CLI_THEME_IMAGE_SHARE_MAX))
        {
            // the share is at most its max, far inside what an unsigned int represents
            theme->image_share = (unsigned int)value;
        }
    }
    return 1;
}

// the tree of `text`, `length` bytes, read in a cell of `owner`: its root, or JSON_NONE where it is no JSON
EMBED_INLINE unsigned int theme_tree_alloc(const CliThemesTextCfg *args, Json *json)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    if ((args->text == EMBED_NULL) || (args->size == 0ULL))
    {
        return JSON_NONE;
    }
    return EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = json,
                      .text = args->text, .size = args->size, .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg,
                      .owner = args->owner);
}

void cli_themes_read(const CliThemesTextCfg *args)
{
    CliThemes *const themes = args->themes;
    themes->count = 0u;
    Json json;
    const unsigned int root = theme_tree_alloc(args, &json);
    if (root == JSON_NONE)
    {
        return;
    }
    // each theme read into a record of this call, then written into the themes' cell
    CliTheme *const one = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*one), args->owner);
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                        .node = root, .type = CFG_JSON_ARRAY)
                                 ? json.node[root].first
                                 : JSON_NONE;
         (one != EMBED_NULL) && (item != JSON_NONE) && (themes->count < CLI_THEMES_MAX); item = json.node[item].next)
    {
        if (EMBED_CALL(theme_object_read, ThemesCtx, .json = &json, .node = item, .theme = one))
        {
            EMBED_CALL(theme_at_write, ThemesCtx, .themes_read = themes, .at = themes->count, .theme_read = one);
            themes->count += 1u;
        }
    }
    g_platform_guard->buf_release(one, args->owner);
    g_platform_guard->buf_release(json.node, args->owner);
}

int cli_theme_read(const CliThemeTextCfg *args)
{
    Json json;
    const unsigned int root =
        theme_tree_alloc(&(CliThemesTextCfg){.text = args->text, .size = args->size, .owner = args->owner}, &json);
    if (root == JSON_NONE)
    {
        return 0;
    }
    const int read = EMBED_CALL(theme_object_read, ThemesCtx, .json = &json, .node = root, .theme = args->theme_out);
    g_platform_guard->buf_release(json.node, args->owner);
    return read;
}

// a line break and `indent` spaces where the text is pretty, nothing where it is compact
EMBED_INLINE void theme_break(const ThemesCtx *args)
{
    if (!args->pretty)
    {
        return;
    }
    mmgr_line_ch(args->out, '\n');
    for (unsigned int at = 0u; at < args->indent; at += 1u)
    {
        mmgr_line_put(args->out, "  ");
    }
}

// `text` written as a JSON string
EMBED_INLINE void theme_quote(const ThemesCtx *args)
{
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = args->text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}));
}

// the member `name` with the string `text` as its value, after a comma where `node` is not 0
EMBED_INLINE void theme_member_write(const ThemesCtx *args)
{
    mmgr_line_put(args->out, (args->node != 0u) ? "," : "");
    EMBED_CALL(theme_break, ThemesCtx, .out = args->out, .pretty = args->pretty, .indent = args->indent);
    EMBED_CALL(theme_quote, ThemesCtx, .out = args->out, .text = args->name);
    mmgr_line_put(args->out, args->pretty ? ": " : ":");
    EMBED_CALL(theme_quote, ThemesCtx, .out = args->out, .text = args->text);
}

// `theme_read` written as a JSON object: its name, its base, its colors by name and its icons where it has any. Last,
// its image and the image's share where it has an image
EMBED_INLINE void theme_write(const ThemesCtx *args)
{
    const CliTheme *const theme = args->theme_read;
    VerbaLinea *const out = args->out;
    const int pretty = args->pretty;
    const unsigned int inner = args->indent + 1u;
    mmgr_line_ch(out, '{');
    EMBED_CALL(theme_member_write, ThemesCtx, .out = out, .pretty = pretty, .indent = inner, .node = 0u, .name = "name",
               .text = theme->name);
    EMBED_CALL(theme_member_write, ThemesCtx, .out = out, .pretty = pretty, .indent = inner, .node = 1u, .name = "base",
               .text = s_base);
    mmgr_line_ch(out, ',');
    EMBED_CALL(theme_break, ThemesCtx, .out = out, .pretty = pretty, .indent = inner);
    EMBED_CALL(theme_quote, ThemesCtx, .out = out, .text = "colors");
    mmgr_line_put(out, pretty ? ": {" : ":{");
    for (unsigned int at = 0u; at < theme->colors; at += 1u)
    {
        char value[CLI_THEME_COLOR_TEXT];
        EMBED_CALL(palette_size_color.value_text, PaletteSizeColorCfg, .color = theme->color[at].color, .text = value,
                   .size = EMBED_SIZEOF(value), .alpha_always = 0);
        EMBED_CALL(theme_member_write, ThemesCtx, .out = out, .pretty = pretty, .indent = inner + 1u, .node = at,
                   .name = theme->color[at].name, .text = value);
    }
    if (theme->colors != 0u)
    {
        EMBED_CALL(theme_break, ThemesCtx, .out = out, .pretty = pretty, .indent = inner);
    }
    mmgr_line_ch(out, '}');
    if (theme->icons != 0u)
    {
        mmgr_line_ch(out, ',');
        EMBED_CALL(theme_break, ThemesCtx, .out = out, .pretty = pretty, .indent = inner);
        EMBED_CALL(theme_quote, ThemesCtx, .out = out, .text = "icons");
        mmgr_line_put(out, pretty ? ": [" : ":[");
        for (unsigned int at = 0u; at < theme->icons; at += 1u)
        {
            const CliThemeIcon *const icon = &theme->icon[at];
            mmgr_line_put(out, (at != 0u) ? "," : "");
            EMBED_CALL(theme_break, ThemesCtx, .out = out, .pretty = pretty, .indent = inner + 1u);
            mmgr_line_ch(out, '{');
            EMBED_CALL(theme_member_write, ThemesCtx, .out = out, .pretty = 0, .node = 0u, .name = "pattern",
                       .text = icon->pattern);
            mmgr_line_put(out, pretty ? ", " : ",");
            EMBED_CALL(theme_member_write, ThemesCtx, .out = out, .pretty = 0, .node = 0u, .name = "mark",
                       .text = icon->mark);
            mmgr_line_put(out, pretty ? ", " : ",");
            EMBED_CALL(theme_member_write, ThemesCtx, .out = out, .pretty = 0, .node = 0u, .name = "color",
                       .text = icon->color);
            mmgr_line_ch(out, '}');
        }
        EMBED_CALL(theme_break, ThemesCtx, .out = out, .pretty = pretty, .indent = inner);
        mmgr_line_ch(out, ']');
    }
    if (theme->image[0] != '\0')
    {
        EMBED_CALL(theme_member_write, ThemesCtx, .out = out, .pretty = pretty, .indent = inner, .node = 1u,
                   .name = "image", .text = theme->image);
        mmgr_line_ch(out, ',');
        EMBED_CALL(theme_break, ThemesCtx, .out = out, .pretty = pretty, .indent = inner);
        EMBED_CALL(theme_quote, ThemesCtx, .out = out, .text = "image_share");
        mmgr_line_put(out, pretty ? ": " : ":");
        mmgr_line_decimal(out, theme->image_share, 1u);
    }
    EMBED_CALL(theme_break, ThemesCtx, .out = out, .pretty = pretty, .indent = args->indent);
    mmgr_line_ch(out, '}');
}

void cli_themes_text(const CliThemesOutCfg *args)
{
    const CliThemes *const themes = args->themes_read;
    mmgr_line_ch(args->out, '[');
    // each theme read into a record of this call for the write
    CliTheme *const one = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*one), themes->owner);
    for (unsigned int at = 0u; (one != EMBED_NULL) && (at < themes->count); at += 1u)
    {
        EMBED_CALL(theme_at_read, ThemesCtx, .themes_read = themes, .at = at, .theme = one);
        mmgr_line_put(args->out, (at != 0u) ? "," : "");
        EMBED_CALL(theme_write, ThemesCtx, .theme_read = one, .out = args->out, .pretty = 0, .indent = 0u);
    }
    g_platform_guard->buf_release(one, themes->owner);
    mmgr_line_ch(args->out, ']');
}

void cli_theme_text(const CliThemeOutCfg *args)
{
    EMBED_CALL(theme_write, ThemesCtx, .theme_read = args->theme_read, .out = args->out, .pretty = 1, .indent = 0u);
    mmgr_line_ch(args->out, '\n');
}

unsigned int cli_theme_find(const CliThemesNameCfg *args)
{
    const CliThemes *const themes = args->themes_read;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_THEME_NAME});
    if ((themes->cell == EMBED_NULL) || (length >= CLI_THEME_NAME))
    {
        return themes->count;
    }
    // a theme's name opens its record. Thus the call orders the name's bytes with their end against it in place
    for (unsigned int at = 0u; at < themes->count; at += 1u)
    {
        if (g_platform_guard->movable_buf_compare(
                &(CarcerMovableCfg){.cell = themes->cell,
                                    .offset = (unsigned long long)at * EMBED_SIZEOF(CliTheme),
                                    .src = args->name,
                                    .bytes = length + 1ULL}) == 0)
        {
            return at;
        }
    }
    return themes->count;
}

// whether a theme or the scheme's own name takes `name`
EMBED_INLINE int theme_name_taken(const CliThemesNameCfg *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = CLI_THEME_BASE_NAME, .cap = CLI_THEME_NAME}) ||
           (cli_theme_find(args) != args->themes_read->count);
}

void cli_theme_free_name(const CliThemesNameCfg *args)
{
    const char *const wanted =
        ((args->name != EMBED_NULL) && (args->name[0] != '\0')) ? args->name : CLI_THEME_BASE_NAME;
    if (!theme_name_taken(&(CliThemesNameCfg){.themes_read = args->themes_read, .name = wanted}))
    {
        EMBED_CALL(theme_text_copy, ThemesCtx, .text = wanted, .out_text = args->name_out, .capacity = CLI_THEME_NAME);
        return;
    }
    // the stem: the name less a space and digits at its end
    unsigned long long stem = cellul.len(&(CatenaFinitaCfg){.src = wanted, .cap = CLI_THEME_NAME});
    unsigned long long digits = stem;
    // Explicit cast reads the byte as its code point
    while ((digits > 0ULL) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)wanted[digits - 1ULL]}))
    {
        digits -= 1ULL;
    }
    if ((digits < stem) && (digits > 0ULL) && (wanted[digits - 1ULL] == ' '))
    {
        stem = digits - 1ULL;
    }
    // the stem leaves room for a space and the number's digits inside the name's bytes
    const unsigned long long room = CLI_THEME_NAME - 12ULL;
    stem = (stem > room) ? room : stem;
    for (unsigned int number = 2u;; number += 1u)
    {
        VerbaLinea line = {args->name_out, CLI_THEME_NAME, 0ULL};
        mmgr_line_put_n(&line, wanted, stem);
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal(&line, number, 1u);
        (void)mmgr_line_finish(&line);
        if (!theme_name_taken(&(CliThemesNameCfg){.themes_read = args->themes_read, .name = args->name_out}))
        {
            return;
        }
    }
}

unsigned int cli_theme_add(const CliThemesAtNameCfg *args)
{
    CliThemes *const themes = args->themes;
    if ((themes->count >= CLI_THEMES_MAX) || (themes->cell == EMBED_NULL))
    {
        return themes->count;
    }
    // the theme made in a record of this call: the one at `from` under the new name, or an empty one
    CliTheme *const theme = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*theme), themes->owner);
    if (theme == EMBED_NULL)
    {
        return themes->count;
    }
    memor.set(&(MemoriaCfg){.dst = theme, .val = 0, .bytes = EMBED_SIZEOF(*theme)});
    if (args->from < themes->count)
    {
        EMBED_CALL(theme_at_read, ThemesCtx, .themes_read = themes, .at = args->from, .theme = theme);
    }
    EMBED_CALL(theme_text_copy, ThemesCtx, .text = args->name, .out_text = theme->name,
               .capacity = EMBED_SIZEOF(theme->name));
    EMBED_CALL(theme_at_write, ThemesCtx, .themes_read = themes, .at = themes->count, .theme_read = theme);
    g_platform_guard->buf_release(theme, themes->owner);
    themes->count += 1u;
    return themes->count - 1u;
}

void cli_theme_remove(const CliThemesAtCfg *args)
{
    CliThemes *const themes = args->themes;
    if (args->at >= themes->count)
    {
        return;
    }
    // each theme after the one taken out moved down one place through a record of this call
    CliTheme *const moved = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*moved), themes->owner);
    for (unsigned int at = args->at + 1u; (moved != EMBED_NULL) && (at < themes->count); at += 1u)
    {
        EMBED_CALL(theme_at_read, ThemesCtx, .themes_read = themes, .at = at, .theme = moved);
        EMBED_CALL(theme_at_write, ThemesCtx, .themes_read = themes, .at = at - 1u, .theme_read = moved);
    }
    g_platform_guard->buf_release(moved, themes->owner);
    themes->count -= (moved != EMBED_NULL) ? 1u : 0u;
}

// the theme at `at` of `themes_read`, read into `theme`, changed by `each`, and written back. The answer is that of
// `each`, or 0 where `at` names no theme or the call cannot take the record
EMBED_INLINE int theme_changed(const CliThemesAtCfg *args, int (*each)(const ThemesCtx *args), const ThemesCtx *with)
{
    const CliThemes *const themes = args->themes;
    if (args->at >= themes->count)
    {
        return 0;
    }
    CliTheme *const theme = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*theme), themes->owner);
    if (theme == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(theme_at_read, ThemesCtx, .themes_read = themes, .at = args->at, .theme = theme);
    ThemesCtx held = *with;
    held.theme = theme;
    const int changed = each(&held);
    if (changed)
    {
        EMBED_CALL(theme_at_write, ThemesCtx, .themes_read = themes, .at = args->at, .theme_read = theme);
    }
    g_platform_guard->buf_release(theme, themes->owner);
    return changed;
}

// the theme's name set to `name`: 1
static int theme_renamed(const ThemesCtx *args)
{
    EMBED_CALL(theme_text_copy, ThemesCtx, .text = args->name, .out_text = args->theme->name,
               .capacity = EMBED_SIZEOF(args->theme->name));
    return 1;
}

void cli_theme_rename(const CliThemesAtNameCfg *args)
{
    (void)theme_changed(&(CliThemesAtCfg){.themes = args->themes, .at = args->at}, theme_renamed,
                        &(ThemesCtx){.name = args->name});
}

// the place of the color `name` among the theme's colors, `colors` where none is
EMBED_INLINE unsigned int theme_color_place(const ThemesCtx *args)
{
    const CliTheme *const theme = args->theme_read;
    for (unsigned int at = 0u; at < theme->colors; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = theme->color[at].name, .other = args->name, .cap = CLI_THEME_NAME}))
        {
            return at;
        }
    }
    return theme->colors;
}

// the color `name` set to `color` in the theme where `on` holds, else put back: 1 where the theme changed
static int theme_color_changed(const ThemesCtx *args)
{
    CliTheme *const theme = args->theme;
    const unsigned int place = EMBED_CALL(theme_color_place, ThemesCtx, .theme_read = theme, .name = args->name);
    if (args->on && (place < theme->colors))
    {
        theme->color[place].color = args->color;
        return 1;
    }
    if (args->on && (theme->colors < CLI_THEME_COLORS))
    {
        CliThemeColor *const one = &theme->color[theme->colors];
        EMBED_CALL(theme_text_copy, ThemesCtx, .text = args->name, .out_text = one->name,
                   .capacity = EMBED_SIZEOF(one->name));
        one->color = args->color;
        theme->colors += 1u;
        return 1;
    }
    if (!args->on && (place < theme->colors))
    {
        for (unsigned int at = place + 1u; at < theme->colors; at += 1u)
        {
            theme->color[at - 1u] = theme->color[at];
        }
        theme->colors -= 1u;
        return 1;
    }
    return 0;
}

void cli_theme_color_set(const CliThemesAtColorCfg *args)
{
    (void)theme_changed(&(CliThemesAtCfg){.themes = args->themes, .at = args->at}, theme_color_changed,
                        &(ThemesCtx){.name = args->name, .color = args->color, .on = args->on});
}

int cli_theme_color_get(const CliThemesAtColorCfg *args)
{
    const CliThemes *const themes = args->themes;
    if (args->at >= themes->count)
    {
        return 0;
    }
    CliTheme *const theme = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*theme), themes->owner);
    if (theme == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(theme_at_read, ThemesCtx, .themes_read = themes, .at = args->at, .theme = theme);
    const unsigned int place = EMBED_CALL(theme_color_place, ThemesCtx, .theme_read = theme, .name = args->name);
    const int set = place < theme->colors;
    if (set)
    {
        *args->color_pointer = theme->color[place].color;
    }
    g_platform_guard->buf_release(theme, themes->owner);
    return set;
}

// the place of the icon of `pattern` among the theme's icons, `icons` where none is
EMBED_INLINE unsigned int theme_icon_place(const ThemesCtx *args)
{
    const CliTheme *const theme = args->theme_read;
    for (unsigned int at = 0u; at < theme->icons; at += 1u)
    {
        if (cellul.eq(
                &(CatenaFinitaCfg){.src = theme->icon[at].pattern, .other = args->pattern, .cap = CLI_THEME_PATTERN}))
        {
            return at;
        }
    }
    return theme->icons;
}

// the icon of `pattern` set in the theme with `mark` and `color_text`, in place of one of the pattern: 1 where the
// theme changed
static int theme_icon_changed(const ThemesCtx *args)
{
    CliTheme *const theme = args->theme;
    unsigned int place = EMBED_CALL(theme_icon_place, ThemesCtx, .theme_read = theme, .pattern = args->pattern);
    if (place == theme->icons)
    {
        if (theme->icons >= CLI_THEME_ICONS)
        {
            return 0;
        }
        theme->icons += 1u;
    }
    CliThemeIcon *const icon = &theme->icon[place];
    EMBED_CALL(theme_text_copy, ThemesCtx, .text = args->pattern, .out_text = icon->pattern,
               .capacity = EMBED_SIZEOF(icon->pattern));
    EMBED_CALL(theme_text_copy, ThemesCtx, .text = args->mark, .out_text = icon->mark,
               .capacity = EMBED_SIZEOF(icon->mark));
    EMBED_CALL(theme_text_copy, ThemesCtx, .text = args->color_text, .out_text = icon->color,
               .capacity = EMBED_SIZEOF(icon->color));
    return 1;
}

void cli_theme_icon_set(const CliThemesAtIconCfg *args)
{
    if ((args->pattern == EMBED_NULL) || (args->pattern[0] == '\0'))
    {
        return;
    }
    (void)theme_changed(&(CliThemesAtCfg){.themes = args->themes, .at = args->at}, theme_icon_changed,
                        &(ThemesCtx){.pattern = args->pattern, .mark = args->mark, .color_text = args->color});
}

// the icon of `pattern` taken off the theme, those after it closing the gap: 1 where the theme changed
static int theme_icon_removed(const ThemesCtx *args)
{
    CliTheme *const theme = args->theme;
    const unsigned int place = EMBED_CALL(theme_icon_place, ThemesCtx, .theme_read = theme, .pattern = args->pattern);
    if (place == theme->icons)
    {
        return 0;
    }
    for (unsigned int at = place + 1u; at < theme->icons; at += 1u)
    {
        theme->icon[at - 1u] = theme->icon[at];
    }
    theme->icons -= 1u;
    return 1;
}

void cli_theme_icon_remove(const CliThemesAtIconCfg *args)
{
    if (args->pattern == EMBED_NULL)
    {
        return;
    }
    (void)theme_changed(&(CliThemesAtCfg){.themes = args->themes, .at = args->at}, theme_icon_removed,
                        &(ThemesCtx){.pattern = args->pattern});
}

// the theme's image set to the path `image` with the share `share`: 1
static int theme_image_changed(const ThemesCtx *args)
{
    EMBED_CALL(theme_text_copy, ThemesCtx, .text = args->image, .out_text = args->theme->image,
               .capacity = EMBED_SIZEOF(args->theme->image));
    args->theme->image_share = args->share;
    return 1;
}

void cli_theme_image_set(const CliThemesAtImageCfg *args)
{
    (void)theme_changed(
        &(CliThemesAtCfg){.themes = args->themes, .at = args->at}, theme_image_changed,
        &(ThemesCtx){.image = args->image,
                     .share = (args->share <= CLI_THEME_IMAGE_SHARE_MAX) ? args->share : CLI_THEME_IMAGE_SHARE_MAX});
}

// a byte in lower case where it is an ASCII capital
EMBED_INLINE char theme_lower(const ThemesCtx *args)
{
    // Explicit cast reads the byte as its code point
    return (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)args->character}))
               ? (char)(args->character + ('a' - 'A'))
               : args->character;
}

// whether `pattern` covers `name`, `length` bytes. A `*` stands for any characters and a `?` for one byte, and the call
// compares the rest without case. The call tries a `*` that fails later again one byte further on
EMBED_INLINE int theme_pattern_covers(const ThemesCtx *args)
{
    const char *const pattern = args->pattern;
    const char *const name = args->name;
    unsigned long long at = 0ULL;
    unsigned long long reading = 0ULL;
    unsigned long long star = 0ULL;
    unsigned long long star_at = 0ULL;
    int starred = 0;
    while (at < args->length)
    {
        if (pattern[reading] == '*')
        {
            starred = 1;
            star = reading;
            star_at = at;
            reading += 1ULL;
        }
        else if ((pattern[reading] == '?') ||
                 ((pattern[reading] != '\0') && (EMBED_CALL(theme_lower, ThemesCtx, .character = pattern[reading]) ==
                                                 EMBED_CALL(theme_lower, ThemesCtx, .character = name[at]))))
        {
            reading += 1ULL;
            at += 1ULL;
        }
        else if (starred)
        {
            reading = star + 1ULL;
            star_at += 1ULL;
            at = star_at;
        }
        else
        {
            return 0;
        }
    }
    reading += cellul.span(&(CatenaFinitaCfg){.src = &pattern[reading], .cap = POOL_BYTES, .other = "*"});
    return pattern[reading] == '\0';
}

const CliThemeIcon *cli_theme_icon_match(const CliThemeNameCfg *args)
{
    const CliTheme *const theme = args->theme_read;
    for (unsigned int at = 0u; (theme != EMBED_NULL) && (at < theme->icons); at += 1u)
    {
        if (EMBED_CALL(theme_pattern_covers, ThemesCtx, .pattern = theme->icon[at].pattern, .name = args->name,
                       .length = args->length))
        {
            return &theme->icon[at];
        }
    }
    return EMBED_NULL;
}
