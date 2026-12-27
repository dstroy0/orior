// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// themes.h: the reader's color themes. A theme is a name, and the scheme that it sits over. Also the colors that it
// sets in place of the scheme's, by the palette's names. Also the icons that it gives files by patterns of their names,
// and the image behind the editor. The themes are the state store's `themes` entry, read from its JSON and written back
// to it. One theme goes out as text, and reads back from such text (themes.c).
#ifndef CLI_THEMES_H
#define CLI_THEMES_H
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct CliThemesOwnerCfg CliThemesOwnerCfg;
typedef struct CliThemesTextCfg CliThemesTextCfg;
typedef struct CliThemesOutCfg CliThemesOutCfg;
typedef struct CliThemesNameCfg CliThemesNameCfg;
typedef struct CliThemesAtCfg CliThemesAtCfg;
typedef struct CliThemesAtNameCfg CliThemesAtNameCfg;
typedef struct CliThemesAtColorCfg CliThemesAtColorCfg;
typedef struct CliThemesAtIconCfg CliThemesAtIconCfg;
typedef struct CliThemesAtImageCfg CliThemesAtImageCfg;
typedef struct CliThemeOutCfg CliThemeOutCfg;
typedef struct CliThemeTextCfg CliThemeTextCfg;
typedef struct CliThemeNameCfg CliThemeNameCfg;

// the max themes kept, and the max bytes that a theme's name takes with its end. Also the max colors that a theme sets:
// the palette's named colors and a plugin's tokens. Then the max icons that a theme gives. Then the max bytes of an
// icon's pattern, and of its mark, three characters of four bytes each. Last, the max bytes of its color's text, and
// the scheme's own name
#define CLI_THEMES_MAX 24u
#define CLI_THEME_NAME 64u
#define CLI_THEME_COLORS 192u
#define CLI_THEME_ICONS 32u
#define CLI_THEME_PATTERN 64u
#define CLI_THEME_MARK 13u
#define CLI_THEME_COLOR_TEXT 32u
#define CLI_THEME_BASE_NAME "Dark"
// the max bytes of the path of a theme's image with its end. Then the image's share in percent where a theme gives
// none, and its max
#define CLI_THEME_IMAGE 1024u
#define CLI_THEME_IMAGE_SHARE 10u
#define CLI_THEME_IMAGE_SHARE_MAX 100u

// One color a theme sets: the palette's name for it and the color
typedef struct
{
    char name[CLI_THEME_NAME];
    Color color;
} CliThemeColor;

// One icon that a theme gives: the pattern of the file names it covers, `*` for any characters and `?` for one. Also
// the mark, a character or a few. Last, its color, one of the palette's by name or a color's hex value, empty for the
// quieter mark
typedef struct
{
    char pattern[CLI_THEME_PATTERN];
    char mark[CLI_THEME_MARK];
    char color[CLI_THEME_COLOR_TEXT];
} CliThemeIcon;

// A theme: its name, its colors and its icons. Then the path of the PNG image behind the editor, empty for none. Last,
// the image's share of each pixel of the editor's ground in percent
typedef struct
{
    char name[CLI_THEME_NAME];
    CliThemeColor color[CLI_THEME_COLORS];
    unsigned int colors;
    CliThemeIcon icon[CLI_THEME_ICONS];
    unsigned int icons;
    char image[CLI_THEME_IMAGE];
    unsigned int image_share;
} CliTheme;

// The kept themes, in the order of the entry: `count` records of CliTheme in one movable cell that their holder owns.
// Each is at its place times the record's bytes, and the call that reads it reads it into a record of its own
typedef struct
{
    const CarcerMovableEntry *cell;
    const CellOwner *owner;
    unsigned int count;
} CliThemes;

// `themes` given a cell of `owner` for CLI_THEMES_MAX themes, none in it. 1, or 0 where the cells refuse the cell
int cli_themes_init(const CliThemesOwnerCfg *args);
// the cell given back
void cli_themes_free(const CliThemesOwnerCfg *args);
// the theme `at` read into `theme_out`. 1, or 0 where `at` names none
int cli_theme_get(const CliThemesAtCfg *args);

// `themes` read from `text`, the entry's JSON array of themes, `size` bytes, with the tree read in a cell of `owner`.
// The call leaves out a theme of a scheme other than the window's, and a color whose value does not read. It also
// leaves out an icon without a pattern
void cli_themes_read(const CliThemesTextCfg *args);
// `themes` written into `out` as that array, compact
void cli_themes_text(const CliThemesOutCfg *args);
// the theme named `name`: its place, or `count` where none is
unsigned int cli_theme_find(const CliThemesNameCfg *args);
// a name that no theme has, from `name`, into `name_out`, sized CLI_THEME_NAME. It is `name` itself, or its stem with a
// number after it where a theme has `name`. The scheme's own name counts as one that a theme has
void cli_theme_free_name(const CliThemesNameCfg *args);
// a theme added with the name `name`, with the colors and icons of the theme `from`, none where `from` is `count`. Its
// place, or `count` where the themes are full
unsigned int cli_theme_add(const CliThemesAtNameCfg *args);
// the theme `at` taken out
void cli_theme_remove(const CliThemesAtCfg *args);
// the theme `at` renamed `name`
void cli_theme_rename(const CliThemesAtNameCfg *args);
// the color `name` of the theme `at` set to `color` where `on` is 1, else put back to the scheme's; and whether the
// theme sets it, its color into `color_pointer`
void cli_theme_color_set(const CliThemesAtColorCfg *args);
int cli_theme_color_get(const CliThemesAtColorCfg *args);
// the icon of `pattern` in the theme `at` set with `mark` and `color`, in place of one of the pattern; and the icon of
// `pattern` taken off
void cli_theme_icon_set(const CliThemesAtIconCfg *args);
void cli_theme_icon_remove(const CliThemesAtIconCfg *args);
// the image of the theme `at` set to the path `image`, empty for none, with the share `share` in percent
void cli_theme_image_set(const CliThemesAtImageCfg *args);
// the first icon of `theme` whose pattern covers the file name `name`, `length` bytes, characters compared without
// case: the icon, or EMBED_NULL where none does
const CliThemeIcon *cli_theme_icon_match(const CliThemeNameCfg *args);
// `theme` written into `out` as text to share, one member a line
void cli_theme_text(const CliThemeOutCfg *args);
// a theme read from `size` bytes of `text` into `theme_out`, with the tree read in a cell of `owner`. 1, or 0 where the
// text is no theme of the window's scheme
int cli_theme_read(const CliThemeTextCfg *args);

struct CliThemesOwnerCfg
{
    CliThemes *themes;
    const CellOwner *owner;
};

struct CliThemesTextCfg
{
    CliThemes *themes;
    const char *text;
    unsigned long long size;
    const CellOwner *owner;
};

struct CliThemesOutCfg
{
    const CliThemes *themes_read;
    VerbaLinea *out;
};

struct CliThemesNameCfg
{
    const CliThemes *themes_read;
    const char *name;
    char *name_out;
};

struct CliThemesAtCfg
{
    CliThemes *themes;
    unsigned int at;
    CliTheme *theme_out;
};

struct CliThemesAtNameCfg
{
    CliThemes *themes;
    unsigned int at;
    unsigned int from;
    const char *name;
};

struct CliThemesAtColorCfg
{
    CliThemes *themes;
    unsigned int at;
    const char *name;
    Color color;
    int on;
    Color *color_pointer;
};

struct CliThemesAtIconCfg
{
    CliThemes *themes;
    unsigned int at;
    const char *pattern;
    const char *mark;
    const char *color;
};

struct CliThemesAtImageCfg
{
    CliThemes *themes;
    unsigned int at;
    const char *image;
    unsigned int share;
};

struct CliThemeOutCfg
{
    const CliTheme *theme_read;
    VerbaLinea *out;
};

struct CliThemeTextCfg
{
    const char *text;
    unsigned long long size;
    CliTheme *theme_out;
    const CellOwner *owner;
};

struct CliThemeNameCfg
{
    const CliTheme *theme_read;
    const char *name;
    unsigned long long length;
};

typedef struct
{
    void (*read)(const CliThemesTextCfg *args);
} CliThemesTextNs;
EMBED_TABLE_LAYOUT(CliThemesTextNs, read);
EMBED_TABLE_STORAGE CliThemesTextNs cli_themes_text_table EMBED_UNUSED = {
    .read = cli_themes_read,
};

typedef struct
{
    void (*text)(const CliThemesOutCfg *args);
} CliThemesOutNs;
EMBED_TABLE_LAYOUT(CliThemesOutNs, text);
EMBED_TABLE_STORAGE CliThemesOutNs cli_themes_out EMBED_UNUSED = {
    .text = cli_themes_text,
};

typedef struct
{
    unsigned int (*find)(const CliThemesNameCfg *args);
    void (*free_name)(const CliThemesNameCfg *args);
} CliThemesNameNs;
EMBED_TABLE_LAYOUT(CliThemesNameNs, find, free_name);
EMBED_TABLE_STORAGE CliThemesNameNs cli_themes_name EMBED_UNUSED = {
    .find = cli_theme_find,
    .free_name = cli_theme_free_name,
};

typedef struct
{
    void (*remove)(const CliThemesAtCfg *args);
    int (*get)(const CliThemesAtCfg *args);
} CliThemesAtNs;
EMBED_TABLE_LAYOUT(CliThemesAtNs, remove, get);
EMBED_TABLE_STORAGE CliThemesAtNs cli_themes_at EMBED_UNUSED = {
    .remove = cli_theme_remove,
    .get = cli_theme_get,
};

typedef struct
{
    int (*init)(const CliThemesOwnerCfg *args);
    void (*free)(const CliThemesOwnerCfg *args);
} CliThemesOwnerNs;
EMBED_TABLE_LAYOUT(CliThemesOwnerNs, init, free);
EMBED_TABLE_STORAGE CliThemesOwnerNs cli_themes_owner EMBED_UNUSED = {
    .init = cli_themes_init,
    .free = cli_themes_free,
};

typedef struct
{
    unsigned int (*add)(const CliThemesAtNameCfg *args);
    void (*rename)(const CliThemesAtNameCfg *args);
} CliThemesAtNameNs;
EMBED_TABLE_LAYOUT(CliThemesAtNameNs, add, rename);
EMBED_TABLE_STORAGE CliThemesAtNameNs cli_themes_at_name EMBED_UNUSED = {
    .add = cli_theme_add,
    .rename = cli_theme_rename,
};

typedef struct
{
    void (*color_set)(const CliThemesAtColorCfg *args);
    int (*color_get)(const CliThemesAtColorCfg *args);
} CliThemesAtColorNs;
EMBED_TABLE_LAYOUT(CliThemesAtColorNs, color_set, color_get);
EMBED_TABLE_STORAGE CliThemesAtColorNs cli_themes_at_color EMBED_UNUSED = {
    .color_set = cli_theme_color_set,
    .color_get = cli_theme_color_get,
};

typedef struct
{
    void (*icon_set)(const CliThemesAtIconCfg *args);
    void (*icon_remove)(const CliThemesAtIconCfg *args);
} CliThemesAtIconNs;
EMBED_TABLE_LAYOUT(CliThemesAtIconNs, icon_set, icon_remove);
EMBED_TABLE_STORAGE CliThemesAtIconNs cli_themes_at_icon EMBED_UNUSED = {
    .icon_set = cli_theme_icon_set,
    .icon_remove = cli_theme_icon_remove,
};

typedef struct
{
    void (*image_set)(const CliThemesAtImageCfg *args);
} CliThemesAtImageNs;
EMBED_TABLE_LAYOUT(CliThemesAtImageNs, image_set);
EMBED_TABLE_STORAGE CliThemesAtImageNs cli_themes_at_image EMBED_UNUSED = {
    .image_set = cli_theme_image_set,
};

typedef struct
{
    void (*text)(const CliThemeOutCfg *args);
} CliThemeOutNs;
EMBED_TABLE_LAYOUT(CliThemeOutNs, text);
EMBED_TABLE_STORAGE CliThemeOutNs cli_theme_out EMBED_UNUSED = {
    .text = cli_theme_text,
};

typedef struct
{
    int (*read)(const CliThemeTextCfg *args);
} CliThemeTextNs;
EMBED_TABLE_LAYOUT(CliThemeTextNs, read);
EMBED_TABLE_STORAGE CliThemeTextNs cli_theme_text_table EMBED_UNUSED = {
    .read = cli_theme_read,
};

typedef struct
{
    const CliThemeIcon *(*icon_match)(const CliThemeNameCfg *args);
} CliThemeNameNs;
EMBED_TABLE_LAYOUT(CliThemeNameNs, icon_match);
EMBED_TABLE_STORAGE CliThemeNameNs cli_theme_name EMBED_UNUSED = {
    .icon_match = cli_theme_icon_match,
};

#endif
