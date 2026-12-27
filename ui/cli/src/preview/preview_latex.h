// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_latex.h: a LaTeX text arranged as the preview's items, as LaTeX sets an article on its pages. The text's own
// macros expand first (preview_latex.c). The class, its size option, the paper, the geometry package and the text's own
// lengths give the pages and the text block on them. Then its title, sections, paragraphs, lists, tables, theorems and
// footnotes set out on the pages, each line justified, each footnote at its page's foot.
//
// The text's formulas set as TeX sets math (preview_latex.c). The text's glyphs take the window's text faces, and the
// math glyphs the math face of the tree. The advances of its own face measure each (preview_latex.c, latex_metrics.h).
//
// The layout runs three times. The first pass reads the labels, the numbers and the sections. The second counts the
// items, the blocks and the text's bytes with those labels known. The third writes them into cells taken at those
// counts, and once into movable cells with the size of what they carry (preview_latex.c)
#ifndef CLI_PREVIEW_LATEX_H
#define CLI_PREVIEW_LATEX_H
#include "preview.h"

typedef struct CliPreviewLatexCfg CliPreviewLatexCfg;

// `length` bytes of `text`, with its first line counted as `first_line`, set on pages after the items that `items`
// carries. The files that it reads with \input, \include and \InputIfFileExists come from `folder`, the folder of the
// text's file, and an EMBED_NULL folder reads none. The rules of LaTeX come from the language plugin of the id
// `plugin`, and an EMBED_NULL plugin gives none. Its items' places and sizes are in hundredths of a point.
//
// The call takes each of its movable cells anew at the size that the old items and the new fill together. It copies the
// old in, and releases the old cell. 1, or 0 where the call cannot take a cell, with the items as they were
int cli_preview_latex_layout(const CliPreviewLatexCfg *args);
struct CliPreviewLatexCfg
{
    const char *text;
    unsigned long long length;
    const char *folder;
    const char *plugin;
    unsigned int first_line;
    CliPreviewItems *items;
};

typedef struct
{
    int (*layout)(const CliPreviewLatexCfg *args);
} CliPreviewLatexNs;
EMBED_TABLE_LAYOUT(CliPreviewLatexNs, layout);
EMBED_TABLE_STORAGE CliPreviewLatexNs cli_preview_latex EMBED_UNUSED = {
    .layout = cli_preview_latex_layout,
};

#endif
