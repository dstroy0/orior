// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// latex.h: a LaTeX file made into pages for the live preview, from the text in the editor, saved or not.
//
// The code writes the text into a folder that impero keeps for the file, and makes it there. The folder has the file's
// own name where that name is a plain one. Each make finds the last one's .aux, and its references settle. The code
// puts the file's own folder on TEXINPUTS after the make's. The make finds what the file inputs, the images that it
// takes, and a bibliography made beside it where the file is. The code writes nothing into the tree.
//
// The engine that a `% !TEX program = ...` line at the top of the file names makes it, else LuaLaTeX where the file
// takes fontspec or unicode-math, else pdfLaTeX. Each engine stops at the first error.
//
// The tool pdftocairo draws the PDF as SVG, and its pages share one set of glyphs. The code reads the SyncTeX file that
// the engine writes into the boxes that the text set on each page. Each box has the lines that set it, in the page's
// own points. By them, the preview takes the reader from a line to its place on a page. It also takes the reader from a
// place on a page back to its line. A make that fails gives the errors that the log names, each with its file and line,
// and no pages (latex.c, latex_text.c, latex_read.c, latex_sync.c)
#ifndef LATEX_H
#define LATEX_H
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliLatexCfg CliLatexCfg;

// how long an engine or pdftocairo can take before the code stops it, in milliseconds, and the max errors that a make
// gives
#define CLI_LATEX_PATIENCE 120000ULL
#define CLI_LATEX_ERRORS 20u

// the engine that the code makes `length` bytes of LaTeX text with. That is the engine that a `% !TEX program = ...`
// line before the text's first command names, else lualatex where it takes fontspec or unicode-math, else pdflatex
// (latex_text.c)
const char *cli_latex_engine_get(const CliLatexCfg *args);

struct CliLatexCfg
{
    const char *text;
    unsigned long long length;
    const char *root;
    const char *path;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *out_dir;
};

typedef struct
{
    const char *(*engine_get)(const CliLatexCfg *args);
} CliLatexNs;
EMBED_TABLE_LAYOUT(CliLatexNs, engine_get);
EMBED_TABLE_STORAGE CliLatexNs cli_latex EMBED_UNUSED = {
    .engine_get = cli_latex_engine_get,
};

#endif
