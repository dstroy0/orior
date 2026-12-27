// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_pdf.h: a LaTeX text written as a PDF from the items of the preview's layout. Each page of the layout is a page
// of the PDF at its size, and each item stands at its place on it. The text faces and the math face go in as TrueType
// subsets that keep their glyph ids. Thus each glyph has the advance that the layout gave it. A run's text maps back
// to its characters. A link of the text is a link of the page (latex_pdf.c)
#ifndef CLI_LATEX_PDF_H
#define CLI_LATEX_PDF_H
#include "preview.h"

typedef struct CliLatexPdfCfg CliLatexPdfCfg;

// the max bytes of a PDF that the call writes
#define CLI_LATEX_PDF_BYTES (1ULL << 28u)

// `length` bytes of `text` set on pages and written as a PDF at `path`, with `title` as its title. The files that the
// text reads with \input and \include come from `folder`, and an EMBED_NULL folder reads none. The rules of LaTeX come
// from the language plugin of the id `plugin`, as cli_preview_latex_layout takes them. The count of its pages goes into
// `pages_out` where that is not EMBED_NULL. 1, or 0 with why given
int cli_latex_pdf_written(const CliLatexPdfCfg *args);
// the text of the document under `key` written as cli_latex_pdf_written writes it. 1, or 0 with why given
int cli_latex_pdf_exported(const CliLatexPdfCfg *args);
struct CliLatexPdfCfg
{
    const char *text;
    unsigned long long length;
    const char *key;
    const char *path;
    const char *folder;
    const char *plugin;
    const char *title;
    unsigned int *pages_out;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*written)(const CliLatexPdfCfg *args);
    int (*exported)(const CliLatexPdfCfg *args);
} CliLatexPdfNs;
EMBED_TABLE_LAYOUT(CliLatexPdfNs, written, exported);
EMBED_TABLE_STORAGE CliLatexPdfNs cli_latex_pdf EMBED_UNUSED = {
    .written = cli_latex_pdf_written,
    .exported = cli_latex_pdf_exported,
};

#endif
