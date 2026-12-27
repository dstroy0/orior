// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_pdf.c: the pages of a PDF file as items. The items and their blocks go into one movable cell, as the LaTeX
// layout stores its own, and the path of the file into another. The items' unit is a hundredth of a TeX point
#include "preview_pdf.h"

#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "latex_pictures.h"

// the gap above each page, as the pages of a LaTeX text have it, and the most pages that the column has
#define SHEET_GAP 1200
#define SHEET_MOST 16384u
// the longest side of a page in the items' unit, two hundred inches, which section C.2 of ISO 32000 gives as the most
#define SHEET_SIDE 1445400.0f

// `points` big points in the items' unit, at least one
static int sheet_units(float points)
{
    const float units = (points * 7227.0f) / 72.0f;
    // the bounds keep the side inside an int
    return (units > 1.0f) ? (int)((units < SHEET_SIDE) ? units : SHEET_SIDE) : 1;
}

// the items of the `pages` pages with the sizes `sizes` written into `cell`, and the rows of `items` that name them
static void sheets_placed(unsigned char *cell, const float (*sizes)[2], unsigned int path_bytes, CliPreviewItems *items)
{
    CliPreviewItem *const item = (CliPreviewItem *)(void *)cell;
    CliPreviewBlock *const block = (CliPreviewBlock *)(void *)(cell + items->block_at);
    unsigned int *const order = (unsigned int *)(void *)(cell + items->order_at);
    for (unsigned int page = 0u; page < items->pages; page += 1u)
    {
        const int width = sheet_units(sizes[page][0]);
        const int height = sheet_units(sizes[page][1]);
        // the bounds of the pages and of their sides keep the column inside an int
        const int top = SHEET_GAP + ((int)page * (items->page_height + SHEET_GAP));
        item[2u * page] = (CliPreviewItem){.type = CLI_PREVIEW_ITEM_BLOCK,
                                           .y = top,
                                           .width = items->page_width,
                                           .height = items->page_height,
                                           .role = CLI_PREVIEW_ROLE_NONE,
                                           .stroke = CLI_PREVIEW_ROLE_NONE,
                                           .line = page};
        item[(2u * page) + 1u] = (CliPreviewItem){.type = CLI_PREVIEW_ITEM_PICTURE,
                                                  .x = (items->page_width - width) / 2,
                                                  .y = top,
                                                  .width = width,
                                                  .height = height,
                                                  .length = path_bytes,
                                                  .role = CLI_PREVIEW_ROLE_LINE,
                                                  .stroke = CLI_PREVIEW_ROLE_NONE,
                                                  .line = page,
                                                  .page = page};
        block[page] = (CliPreviewBlock){.line = page, .top = top, .item = 2u * page};
        order[page] = page;
    }
}

int cli_preview_pdf_layout(const CliPreviewPdfCfg *args)
{
    PdfHead head = {0};
    unsigned long long size = 0ULL;
    unsigned char *const bytes = latex_picture_pdf(args->path, &size);
    if ((bytes == EMBED_NULL) || (EMBED_CALL(formats_pdf.head, PdfCfg, .bytes = bytes, .size = size, .head = &head,
                                             .owner = g_preview_owner) != PDF_READ))
    {
        g_platform_guard->buf_release(bytes, g_preview_owner);
        return 0;
    }
    const unsigned int pages = (head.pages < SHEET_MOST) ? head.pages : SHEET_MOST;
    float (*const sizes)[2] =
        g_platform_guard->temporary_buf_alloc((unsigned long long)pages * EMBED_SIZEOF(sizes[0]), g_preview_owner);
    int read = (sizes != EMBED_NULL) &&
               (EMBED_CALL(formats_pdf.head, PdfCfg, .bytes = bytes, .size = size, .head = &head, .sizes = sizes,
                           .sizes_most = pages, .owner = g_preview_owner) == PDF_READ);
    // a path is below PATH_MAX_LEN bytes
    const unsigned int path_bytes =
        (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    CliPreviewItems items = {.items = 2u * pages,
                             .block_at = CLI_PREVIEW_ITEM_AT(2u * pages),
                             .blocks = pages,
                             .text_bytes = path_bytes,
                             .page_width = 1,
                             .page_height = 1,
                             .page_gap = SHEET_GAP,
                             .pages = pages};
    for (unsigned int page = 0u; read && (page < pages); page += 1u)
    {
        const int width = sheet_units(sizes[page][0]);
        const int height = sheet_units(sizes[page][1]);
        items.page_width = (width > items.page_width) ? width : items.page_width;
        items.page_height = (height > items.page_height) ? height : items.page_height;
    }
    // a column that an int cannot count keeps the pages that it can
    const unsigned int fits = (unsigned int)((0x7fffffff - SHEET_GAP) / (items.page_height + SHEET_GAP));
    items.pages = (pages < fits) ? pages : fits;
    items.blocks = items.pages;
    items.items = 2u * items.pages;
    items.block_at = CLI_PREVIEW_ITEM_AT(items.items);
    items.order_at = CLI_PREVIEW_BLOCK_AT(&items, items.blocks);
    items.height = SHEET_GAP + ((int)items.pages * (items.page_height + SHEET_GAP));
    const unsigned long long cell_bytes = CLI_PREVIEW_ORDER_AT(&items, items.blocks);
    unsigned char *const placed =
        read ? g_platform_guard->temporary_buf_alloc(cell_bytes, g_preview_owner) : EMBED_NULL;
    if (placed != EMBED_NULL)
    {
        sheets_placed(placed, (const float (*)[2])sizes, path_bytes, &items);
        items.cell = g_platform_guard->movable_buf_alloc(cell_bytes, g_preview_owner);
        items.text_cell = g_platform_guard->movable_buf_alloc(path_bytes, g_preview_owner);
    }
    read = (items.cell != EMBED_NULL) && (items.text_cell != EMBED_NULL);
    if (read)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = items.cell, .offset = 0u, .src = placed, .bytes = cell_bytes});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = items.text_cell, .offset = 0u, .src = args->path, .bytes = path_bytes});
        *args->items = items;
    }
    else
    {
        // a call that gives back no cell does nothing
        (void)((items.cell != EMBED_NULL) && g_platform_guard->movable_buf_release(items.cell, g_preview_owner));
        (void)((items.text_cell != EMBED_NULL) &&
               g_platform_guard->movable_buf_release(items.text_cell, g_preview_owner));
    }
    g_platform_guard->buf_release(placed, g_preview_owner);
    g_platform_guard->buf_release(sizes, g_preview_owner);
    g_platform_guard->buf_release(bytes, g_preview_owner);
    return read;
}
