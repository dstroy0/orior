// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// theme_css.h: the colors of the window as CSS, one variable each, and a theme read back from them. The text has the
// colors of the window alone, and none of a language (theme_css.c)
#ifndef CLI_THEME_CSS_H
#define CLI_THEME_CSS_H
#include "../../../../includes/window/palette.h"
#include "themes.h"

typedef struct
{
    const Palette *palette;
    const char *name;
    VerbaLinea *out;
} CliThemeCssWriteCfg;

typedef struct
{
    const Palette *palette;
    const char *text;
    unsigned long long size;
    CliTheme *theme_out;
    VerbaLinea *unread_out;
} CliThemeCssReadCfg;

// The colors of the window in `palette` go into `out`, each as a variable of one rule. The name of the variable
// is the name of the color with `-` for each `.`. The variable `--theme` holds the name of the theme, `name`
void cli_theme_css_write(const CliThemeCssWriteCfg *args);
// `size` bytes of `text` read into `theme_out`, the last value where a variable comes twice. A color of six digits is
// opaque. The call passes over comments, and over each variable that names no color of the window.
//
// 1, or 0 where a color of the window has a value that does not read, which goes into `unread_out`. Also 0 where the
// text sets no color of the window, and `unread_out` then stays empty
int cli_theme_css_read(const CliThemeCssReadCfg *args);

#endif
