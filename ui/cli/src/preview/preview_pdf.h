// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_pdf.h: the pages of a PDF file arranged as the preview's items. Each page is a picture on a page of the
// column, and the window draws the picture from the file (preview_pdf.c)
#ifndef CLI_PREVIEW_PDF_H
#define CLI_PREVIEW_PDF_H
#include "preview.h"

typedef struct CliPreviewPdfCfg CliPreviewPdfCfg;

// The pages of the PDF file at `path` into `items`, which holds none. Each page has a block of its own, whose line is
// the number of the page. A page of the column is as large as the largest page of the file. 1, or 0 where the file does
// not read or the pool cannot meet the cells, with `items` as it was
int cli_preview_pdf_layout(const CliPreviewPdfCfg *args);
struct CliPreviewPdfCfg
{
    const char *path;
    CliPreviewItems *items;
};

typedef struct
{
    int (*layout)(const CliPreviewPdfCfg *args);
} CliPreviewPdfNs;
EMBED_TABLE_LAYOUT(CliPreviewPdfNs, layout);
EMBED_TABLE_STORAGE CliPreviewPdfNs cli_preview_pdf EMBED_UNUSED = {
    .layout = cli_preview_pdf_layout,
};

#endif
