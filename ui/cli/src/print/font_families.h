// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_families.h: a family's font files found in the system's font folders, regular, bold, italic and bold italic, and
// the monospace fonts impero draws with (font_families.c)
#ifndef PRINT_FONT_FAMILIES_H
#define PRINT_FONT_FAMILIES_H
#include "embed_dispatch_layout.h"
#include "print.h"

typedef struct CliFontFamiliesCfg CliFontFamiliesCfg;

// the first family of `families`, `count` of them, whose regular face the system's font folders hold. Each family is
// its files regular, bold, italic and bold italic, with an empty name for a face that it lacks. Each face's path goes
// into `paths`, with room for four of PATH_MAX_LEN. A path is empty where the call finds no family or face
void cli_font_find(const CliFontFamiliesCfg *args);
// the monospace fonts that impero draws with: the first found of those that the editor uses and those that each system
// has
void cli_font_monospace(const CliFontFamiliesCfg *args);
// the sans fonts of the window's interface and of the LaTeX preview and its PDF: the first found of those that each
// system has
void cli_font_sans(const CliFontFamiliesCfg *args);
// The symbol font of the window, and of the LaTeX preview and its PDF: the first found of those that each system has.
// It draws a character that the face of a text lacks. Its one file is the first of `paths`
void cli_font_symbol(const CliFontFamiliesCfg *args);

struct CliFontFamiliesCfg
{
    const char *const (*families)[4];
    unsigned int count;
    char (*paths)[PATH_MAX_LEN];
};

typedef struct
{
    void (*find)(const CliFontFamiliesCfg *args);
    void (*monospace)(const CliFontFamiliesCfg *args);
    void (*sans)(const CliFontFamiliesCfg *args);
    void (*symbol)(const CliFontFamiliesCfg *args);
} CliFontFamiliesNs;
EMBED_TABLE_LAYOUT(CliFontFamiliesNs, find, monospace, sans, symbol);
EMBED_TABLE_STORAGE CliFontFamiliesNs cli_font_families EMBED_UNUSED = {
    .find = cli_font_find,
    .monospace = cli_font_monospace,
    .sans = cli_font_sans,
    .symbol = cli_font_symbol,
};

#endif
