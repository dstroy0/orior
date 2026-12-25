// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// editorconfig.h: a file's indentation as `.editorconfig` files set it (editorconfig.c). The call reads each from the
// file's folder up, until one declares `root = true`, or to the disk's root. The nearer goes over the farther, and in
// each the last section whose pattern names the file goes over those before it. The call reads only indentation:
// `indent_style`, `indent_size`, which `tab` makes the tab's width, and `tab_width`.
//
// A section's pattern names a file by its name wherever it is, or by its path from the folder of its `.editorconfig`
// where it has a `/`. In it, `*` is any characters of a name, `**` any characters and folders, and `?` one character.
// Also `[abc]` and `[!abc]` are one character of or not of those, and `{a,b}` is either text. Last, `{num1..num2}` is
// any whole number between num1 and num2, as `{1..3}`
#ifndef EDITORCONFIG_H
#define EDITORCONFIG_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliEditorconfigPatternCfg CliEditorconfigPatternCfg;
typedef struct CliEditorconfigCfg CliEditorconfigCfg;

// The indentation found: tabs where `tabs` is 1, spaces where it is 0, and -1 where nothing set it; the width of a
// step in `size` where `sized` is 1
typedef struct
{
    int tabs;
    int sized;
    unsigned int size;
} CliIndent;

// the indentation the `.editorconfig` files above the file at `path` give it
void cli_indent(const CliEditorconfigCfg *args);
// whether a section's pattern, `size` bytes, names the file at `relative` from the `.editorconfig`'s folder, whose
// name is `name` (editorconfig_names.c)
int cli_editorconfig_names(const CliEditorconfigPatternCfg *args);

struct CliEditorconfigPatternCfg
{
    const char *pattern;
    unsigned long long size;
    const char *relative;
    const char *name;
};

struct CliEditorconfigCfg
{
    const char *path;
    CliIndent *indent;
};

typedef struct
{
    void (*indent)(const CliEditorconfigCfg *args);
} CliEditorconfigNs;
EMBED_TABLE_LAYOUT(CliEditorconfigNs, indent);
EMBED_TABLE_STORAGE CliEditorconfigNs cli_editorconfig EMBED_UNUSED = {
    .indent = cli_indent,
};

typedef struct
{
    int (*names)(const CliEditorconfigPatternCfg *args);
} CliEditorconfigPatternNs;
EMBED_TABLE_LAYOUT(CliEditorconfigPatternNs, names);
EMBED_TABLE_STORAGE CliEditorconfigPatternNs cli_editorconfig_pattern EMBED_UNUSED = {
    .names = cli_editorconfig_names,
};

#endif
