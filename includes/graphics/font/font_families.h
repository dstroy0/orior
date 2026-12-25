// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_families.h: a family's font files found in the system's font folders: regular, bold, italic and bold italic.
// Also the monospace fonts the program draws with (font_families.c)
#ifndef PRINT_FONT_FAMILIES_H
#define PRINT_FONT_FAMILIES_H
#include "../../program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct FontFamiliesCfg FontFamiliesCfg;

// the first family of `families`, `count` of them, whose regular face the system's font folders hold. Each family is
// its files regular, bold, italic and bold italic, with an empty name for a face that it lacks. Each face's path goes
// into `paths`, with room for four of PATH_MAX_LEN. A path is empty where the call finds no family or face
void font_find(const FontFamiliesCfg *args);
// the monospace fonts that the program draws with: the first found of those that the editor uses and those that each
// system has
void font_monospace(const FontFamiliesCfg *args);
// the sans fonts of the window's interface and of the LaTeX preview and its PDF: the first found of those that each
// system has
void font_sans(const FontFamiliesCfg *args);
// The symbol font of the window, and of the LaTeX preview and its PDF: the first found of those that each system has.
// It draws a character that the face of a text lacks. Its one file is the first of `paths`
void font_symbol(const FontFamiliesCfg *args);

struct FontFamiliesCfg
{
    const char *const (*families)[4];
    unsigned int count;
    char (*paths)[PATH_MAX_LEN];
};

typedef struct
{
    void (*find)(const FontFamiliesCfg *args);
    void (*monospace)(const FontFamiliesCfg *args);
    void (*sans)(const FontFamiliesCfg *args);
    void (*symbol)(const FontFamiliesCfg *args);
} FontFamiliesNs;
EMBED_TABLE_LAYOUT(FontFamiliesNs, find, monospace, sans, symbol);
EMBED_TABLE_STORAGE FontFamiliesNs font_families EMBED_UNUSED = {
    .find = font_find,
    .monospace = font_monospace,
    .sans = font_sans,
    .symbol = font_symbol,
};

#endif
