// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_markdown.h: a Markdown text arranged as the preview's items, as GitHub reads it. It holds headings,
// paragraphs, lists and task lists, quotes, fenced and indented code, tables, rules, links, emphasis and strike. Each
// block starts on the line of the text it came from.
//
// A table of the faces' advances measures the runs, and the call breaks them at spaces to the layout's width. The call
// copies the text that a run draws into the text cell without its marks, and a link's address before it. An address
// that runs script, javascript:, vbscript: or a data: page, is no link (preview_markdown.c).
#ifndef CLI_PREVIEW_MARKDOWN_H
#define CLI_PREVIEW_MARKDOWN_H
#include "preview.h"

typedef struct CliPreviewMarkdownCfg CliPreviewMarkdownCfg;

// the page's pixels the layout is in from the rectangle's sides and top, and below the last block
#define CLI_PREVIEW_PAD 20
#define CLI_PREVIEW_PAD_TOP 16
#define CLI_PREVIEW_PAD_FOOT 24

// `length` bytes of `text`, with its first line counted as `first_line`, arranged `width_px` unscaled pixels wide after
// the items that `items` carries. The call takes each of its movable cells anew at the size that the old items and the
// new fill together. It copies the old in, and releases the old cell. 1, or 0 where the call cannot take a cell, with
// the items as they were
int cli_preview_markdown_layout(const CliPreviewMarkdownCfg *args);
struct CliPreviewMarkdownCfg
{
    const char *text;
    unsigned long long length;
    unsigned int first_line;
    int width_px;
    CliPreviewItems *items;
};

typedef struct
{
    int (*layout)(const CliPreviewMarkdownCfg *args);
} CliPreviewMarkdownNs;
EMBED_TABLE_LAYOUT(CliPreviewMarkdownNs, layout);
EMBED_TABLE_STORAGE CliPreviewMarkdownNs cli_preview_markdown EMBED_UNUSED = {
    .layout = cli_preview_markdown_layout,
};

#endif
