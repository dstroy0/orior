// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tiff_read.c: the layout and the entry points
#include "../../base/error_frame/error_note.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "tiff_internal.h"

int tiff_layout(TiffFile *file, const TiffPage *page, const char *text, unsigned long long pages,
                unsigned int pages_known, TiffLayout *layout)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = layout, .bytes = EMBED_SIZEOF(*layout), .val = 0);
    if (file->reason != EMBED_NULL)
    {
        return file->reason == EMBED_NULL;
    }
    if ((text != EMBED_NULL) && (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = text,
                                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "ImageJ=", .ci = EMBED_FALSE)))
    {
        tiff_imagej(file, text, pages, pages_known, layout);
    }
    else if ((text != EMBED_NULL) && (tiff_ome_start(text) != EMBED_NULL))
    {
        tiff_ome(file, page, text, pages, pages_known, layout);
    }
    else if ((page->next != 0ULL) != (pages > 1ULL))
    {
        return tiff_fail(file, "the page count does not match the chain of pages");
    }
    else if (pages > 1ULL)
    {
        tiff_layout_axis(layout, '\0', pages, 1ULL);
    }
    unsigned long long total = page->page_bytes;
    for (unsigned int axis = 0u; axis < layout->leading; axis += 1u)
    {
        tiff_multiply(file, total, layout->extent[axis], &total);
    }
    return file->reason == EMBED_NULL;
}

void tiff_extent(const TiffPage *page, const TiffLayout *layout, EngineArrayExtent *extent)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = extent, .bytes = EMBED_SIZEOF(*extent), .val = 0);
    for (unsigned int axis = 0u; axis < layout->leading; axis += 1u)
    {
        extent->sizes[axis] = layout->extent[axis];
        extent->axes[axis] = layout->axes[axis];
    }
    extent->sizes[layout->leading] = page->height;
    extent->axes[layout->leading] = 'y';
    extent->sizes[layout->leading + 1u] = page->width;
    extent->axes[layout->leading + 1u] = 'x';
    extent->rank = layout->leading + 2u;
    extent->element_bytes = page->element_bytes;
    extent->element_type = page->element_type;
}

static int tiff_extent_equal(const EngineArrayExtent *expected, const EngineArrayExtent *given)
{
    int equal = (expected->rank == given->rank) && (expected->element_bytes == given->element_bytes) &&
                (expected->element_type == given->element_type);
    for (unsigned int axis = 0u; equal && (axis < expected->rank); axis += 1u)
    {
        equal = (expected->sizes[axis] == given->sizes[axis]) && (expected->axes[axis] == given->axes[axis]);
    }
    return equal;
}

void tiff_report(const TiffFile *file)
{
    EngineNote engine_note;
    engine_note_begun(&engine_note);
    mmgr_line_put(&engine_note.line, "tiff: ");
    mmgr_line_put(&engine_note.line, (file->path != EMBED_NULL) ? file->path : "(no path)");
    mmgr_line_put(&engine_note.line, ": ");
    mmgr_line_put(&engine_note.line, file->reason);
    mmgr_line_ch(&engine_note.line, '\n');
    engine_note_written(&engine_note);
}

long tiff_describe(const EngineDescribeRequest *request)
{
    TiffFile file;
    TiffChain chain = {{EMBED_NULL, EMBED_NULL, 0ULL, 0ULL, 0ULL, 0u, 0}, 0ULL, 0ULL};
    TiffPage first;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &first, .bytes = EMBED_SIZEOF(first), .val = 0);
    tiff_open(&file, request->path, request->member, request->tools);
    unsigned long long offset = file.first_ifd;
    while ((file.reason == EMBED_NULL) && (offset != 0ULL))
    {
        TiffPage page;
        unsigned long long *offsets = EMBED_NULL;
        unsigned long long *counts = EMBED_NULL;
        tiff_chain_add(&file, &chain, offset);
        tiff_page(&file, offset, &page);
        tiff_page_chunks(&file, &page, &offsets, &counts);
        platform_cell_released(offsets, platform_place_g_program_owner);
        platform_cell_released(counts, platform_place_g_program_owner);
        if (chain.count == 1ULL)
        {
            first = page;
        }
        else if ((file.reason == EMBED_NULL) && !tiff_page_same(&first, &page))
        {
            tiff_fail(&file, "the pages differ in width, height or sample type");
        }
        offset = page.next;
    }
    char *const text = tiff_description(&file, &first.description);
    TiffLayout layout;
    tiff_layout(&file, &first, text, chain.count, 1u, &layout);
    platform_cell_released(text, platform_place_g_program_owner);
    platform_array_ended(&chain.offsets);
    if (file.reason != EMBED_NULL)
    {
        tiff_report(&file);
        return -1L;
    }
    tiff_extent(&first, &layout, request->extent);
    return 0L;
}

int tiff_plane_chain(TiffFile *file, const TiffPage *first_page, const TiffLayout *layout, unsigned long long end,
                     TiffChain *chain)
{
    // the last page the planes take, at the top of each leading axis below `end` on the first
    unsigned long long top = (layout->leading == 0u) ? 0ULL : ((end - 1ULL) * layout->stride[0u]);
    for (unsigned int axis = 1u; axis < layout->leading; axis += 1u)
    {
        top += (layout->extent[axis] - 1ULL) * layout->stride[axis];
    }
    unsigned long long next = first_page->next;
    tiff_chain_add(file, chain, file->first_ifd);
    while ((file->reason == EMBED_NULL) && (chain->count <= top))
    {
        if (next == 0ULL)
        {
            return tiff_fail(file, "the file has fewer pages than its extent");
        }
        tiff_chain_add(file, chain, next);
        tiff_ifd_next(file, next, &next);
    }
    return file->reason == EMBED_NULL;
}

unsigned long long tiff_plane_page(const TiffLayout *layout, unsigned long long plane)
{
    unsigned long long remainder = plane;
    unsigned long long page_index = 0ULL;
    for (unsigned int axis = layout->leading; axis > 0u; axis -= 1u)
    {
        page_index += (remainder % layout->extent[axis - 1u]) * layout->stride[axis - 1u];
        remainder /= layout->extent[axis - 1u];
    }
    return page_index;
}

int tiff_planes(TiffFile *file, const TiffPage *first_page, const TiffLayout *layout, TiffScratch *scratch,
                unsigned long long first, unsigned long long end, unsigned char *out, const unsigned char *in)
{
    if ((file->reason != EMBED_NULL) || (first >= end))
    {
        return file->reason == EMBED_NULL;
    }
    if (layout->leading == 0u)
    {
        return tiff_page_rows(file, first_page, scratch, first, end, out, in);
    }
    TiffChain chain = {{EMBED_NULL, EMBED_NULL, 0ULL, 0ULL, 0ULL, 0u, 0}, 0ULL, 0ULL};
    unsigned long long inner = 1ULL;
    for (unsigned int axis = 1u; axis < layout->leading; axis += 1u)
    {
        inner *= layout->extent[axis];
    }
    const unsigned long long plane_first = first * inner;
    const unsigned long long plane_end = end * inner;
    tiff_plane_chain(file, first_page, layout, end, &chain);
    for (unsigned long long plane = plane_first; (file->reason == EMBED_NULL) && (plane < plane_end); plane += 1ULL)
    {
        TiffPage page;
        tiff_page(file, tiff_chain_at(&chain, tiff_plane_page(layout, plane)), &page);
        if ((file->reason == EMBED_NULL) && !tiff_page_same(first_page, &page))
        {
            tiff_fail(file, "the pages differ in width, height or sample type");
            break;
        }
        const unsigned long long at = (plane - plane_first) * first_page->page_bytes;
        tiff_page_rows(file, &page, scratch, 0ULL, page.height, (out != EMBED_NULL) ? &out[at] : EMBED_NULL,
                       (in != EMBED_NULL) ? &in[at] : EMBED_NULL);
    }
    platform_array_ended(&chain.offsets);
    return file->reason == EMBED_NULL;
}

const char *tiff_leaf_name(const char *path)
{
    const char *name = path;
    for (const char *at = path; *at != '\0'; at += 1)
    {
        name = ((*at == '/') || (*at == '\\')) ? (at + 1) : name;
    }
    return name;
}

long long tiff_read(const EngineArrayRead *request)
{
    TiffFile file;
    TiffScratch scratch;
    TiffPage first;
    TiffLayout layout;
    EngineArrayExtent expected;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scratch, .bytes = EMBED_SIZEOF(scratch), .val = 0);
    const EngineArrayExtent *const given = request->extent;
    unsigned long long total = 0ULL;
    tiff_open(&file, request->path, request->member, request->tools);
    tiff_page(&file, file.first_ifd, &first);
    char *const text = tiff_description(&file, &first.description);
    const unsigned long long pages = (first.next == 0ULL) ? 1ULL : ((given->rank == 3u) ? given->sizes[0u] : 0ULL);
    tiff_layout(&file, &first, text, pages, 0u, &layout);
    platform_cell_released(text, platform_place_g_program_owner);
    tiff_extent(&first, &layout, &expected);
    if ((file.reason == EMBED_NULL) && !tiff_extent_equal(&expected, given))
    {
        tiff_fail(&file, "the extent given is not this file's extent");
    }
    if ((file.reason == EMBED_NULL) && ((request->first > request->end) || (request->end > expected.sizes[0u])))
    {
        tiff_fail(&file, "a range outside axis 0");
    }
    unsigned long long per_index = expected.element_bytes;
    for (unsigned int axis = 1u; (file.reason == EMBED_NULL) && (axis < expected.rank); axis += 1u)
    {
        tiff_multiply(&file, per_index, expected.sizes[axis], &per_index);
    }
    tiff_multiply(&file, per_index, request->end - request->first, &total);
    if ((file.reason == EMBED_NULL) && (total > request->out_capacity))
    {
        tiff_fail(&file, "the output buffer is smaller than the range");
    }
    // The side bytes hold the file less every chunk of the array. A read that fills them thus takes the whole array.
    // Only uncompressed, lossless JPEG and zlib's Deflate chunks come back from their samples. A file of other chunks
    // keeps no side bytes, and its crystal no bridge
    const unsigned int whole = (request->first == 0ULL) && (request->end == expected.sizes[0u]);
    const unsigned int writing = (file.reason == EMBED_NULL);
    scratch.record = (request->side != EMBED_NULL) && whole && tiff_compression_bridged(first.compression);
    if (request->side != EMBED_NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = request->side, .bytes = EMBED_SIZEOF(*request->side), .val = 0);
    }
    // the overviews of a one-page array derive from it, and its walk builds the first one (tiff_derived.c)
    TiffDerived derived;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &derived, .bytes = EMBED_SIZEOF(derived), .val = 0);
    scratch.derived = &derived;
    if (writing && (scratch.record != 0u) && (layout.leading == 0u))
    {
        tiff_derived_begun(&file, &first, file.first_ifd, &derived);
    }
    if (writing)
    {
        tiff_planes(&file, &first, &layout, &scratch, request->first, request->end, request->out, EMBED_NULL);
    }
    if ((file.reason == EMBED_NULL) && (scratch.record != 0u))
    {
        tiff_derived_record(&file, &scratch, &derived);
        tiff_side_fill(&file, &scratch, tiff_leaf_name(request->path), EMBED_NULL, 0ULL, request->side);
    }
    tiff_derived_release(&derived);
    tiff_scratch_release(&scratch);
    if (file.reason != EMBED_NULL)
    {
        if (writing && (total > 0ULL))
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = request->out, .bytes = (embed_word)total, .val = 0);
        }
        tiff_report(&file);
        return -1LL;
    }
    return (long long)total;
}
