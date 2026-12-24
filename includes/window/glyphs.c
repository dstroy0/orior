// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// glyphs.c: the text of the window. The call reads the whole file of a face through the caller's faces into its
// segment of the block. Its character map goes after it. The call outlines a glyph at its pixel size, measures it, and
// rasterizes it as coverage in a cell of its own size. It saves the glyph as bytes in an entry that its key finds, and
// lets all entries go together as they fill. A color glyph is a cell of lanes laid out for the one blend, saved the
// same way, and the text draws through it
#include "glyphs.h"

#include "../arith/arith.h"
#include "../platform/owners.h"
#include "block.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../utf8/utf8.h"

// the bytes retained clear after a face's file, as the reader reads past a table's end by a word
#define GLYPHS_FILE_SLACK 64ULL
// the mark of a size key that holds an exact size in 64ths of a pixel and a quarter phase, apart from a whole size
#define GLYPHS_EXACT 0x80000000u

// The key of a glyph's size in the caches: the whole `size`. Where `pitch` is more than 0, the key is the mark and the
// pitch in 64ths of a pixel. The phase goes in the low two bits. A pitch is a few hundred pixels at most, far inside
// the key
static unsigned int glyphs_size_key(unsigned int size, float pitch, unsigned int phase)
{
    if (pitch <= 0.0f)
    {
        return size;
    }
    return GLYPHS_EXACT | (((unsigned int)arith_round_f32(pitch * 64.0f)) << 2u) | (phase & 3u);
}

typedef struct
{
    Glyphs *glyphs;
    unsigned int face;
    unsigned int glyph;
    unsigned int size;
    FontContours *contours;
    float reach;
    unsigned int cover;
    const Glyphs *glyphs_read;
    RasterMask *mask_bits;
    unsigned int character;
    Color color;
    float *advance;
    float pitch;
    unsigned int phase;
} GlyphsCtx;
// the face `face`, read from the file that the system of the caller holds for it. The call reads the ranges of the
// character map through the work part of the glyphs. It then keeps them after the file, in the segment of the face in
// the block. The result is 1, or 0 where the system has no such face. It is also 0 where the file passes the segment,
// or where it holds no font
EMBED_INLINE int glyphs_face_read(const GlyphsCtx *args)
{
    unsigned long long size = 0ULL;
    if (!args->glyphs->faces->size(args->face, &size))
    {
        return 0;
    }
    // the file of the face, kept while the code draws from its font, in the segment of the face in the block. Its slack
    // and its ranges come after it. The call lets go of a file past the segment, and does not read it
    const unsigned long long ranges_bytes = (unsigned long long)FONT_RANGES * sizeof(unsigned int[3]);
    const unsigned long long data_bytes = (size + GLYPHS_FILE_SLACK + 7ULL) & ~7ULL;
    unsigned char *const data = EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_FACES, .segment = args->face,
                                           .bytes = data_bytes + ranges_bytes);
    unsigned int (*const ranges)[3] = (unsigned int (*)[3])(void *)EMBED_CALL(
        block_part.span, BlockPartCfg, .part = BLOCK_GLYPH_WORK, .bytes = ranges_bytes);
    if ((data == NULL) || (ranges == NULL) || !args->glyphs->faces->read(args->face, data, size))
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = data + size, .val = 0, .bytes = GLYPHS_FILE_SLACK});
    Font *const font = &args->glyphs->face[args->face];
    if (!EMBED_CALL(font_data.read, FontDataCfg, .font_out = font, .data = data, .size = size, .ranges = ranges))
    {
        return 0;
    }
    const unsigned long long bytes = (unsigned long long)font->ranges * sizeof(ranges[0]);
    // the ranges lie after the file's bytes and slack, on a word's boundary
    unsigned int (*const saved)[3] = (unsigned int (*)[3])(void *)(data + data_bytes);
    memor.cpy(&(MemoriaCfg){.dst = saved, .src = ranges, .bytes = bytes});
    font->range = saved;
    args->glyphs->data[args->face] = data;
    args->glyphs->data_size[args->face] = size;
    return 1;
}

// the cache emptied: every entry's coverage mask freed and every entry marked unused
EMBED_INLINE void glyphs_clear(const GlyphsCtx *args)
{
    for (unsigned int at = 0u; at < GLYPH_CACHE_ENTRIES; at += 1u)
    {
        CachedGlyph *const entry = &args->glyphs->entry[at];
        if (entry->used)
        {
            entry->mask_bits.cover = NULL;
            entry->used = 0;
        }
    }
    args->glyphs->cached = 0u;
    args->glyphs->entry_order.ordered = 0u;
    args->glyphs->entry_order.run_count = 0u;
    args->glyphs->masks_used = 0ULL;
}

// the cells emptied: every cell's lanes given back and every cell marked unused
EMBED_INLINE void glyphs_cells_clear(const GlyphsCtx *args)
{
    for (unsigned int at = 0u; at < CELL_CACHE_ENTRIES; at += 1u)
    {
        GlyphCell *const cell = &args->glyphs->cell[at];
        if (cell->used)
        {
            cell->red_blue = NULL;
            cell->green = NULL;
            cell->rest = NULL;
            cell->used = 0;
        }
    }
    args->glyphs->celled = 0u;
    args->glyphs->cell_order.ordered = 0u;
    args->glyphs->cell_order.run_count = 0u;
    args->glyphs->cells_used = 0ULL;
    // the ASCII tables point into the cells: they go with them
    memor.set(&(MemoriaCfg){.dst = args->glyphs->ascii, .val = 0, .bytes = sizeof(args->glyphs->ascii)});
}

int glyphs_init(const GlyphsCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = args->glyphs, .val = 0, .bytes = sizeof(*args->glyphs)});
    args->glyphs->faces = args->faces;
    // the outline, the entries of the cache, the cells and the two orders of their keys lie in the tables part of the
    // block. They are one after another on word boundaries. An order holds the places of its cache, then its run and
    // the room of its sort
    const unsigned long long contours_bytes = (sizeof(*args->glyphs->contours) + 7ULL) & ~7ULL;
    const unsigned long long entries_bytes = (GLYPH_CACHE_ENTRIES * sizeof(*args->glyphs->entry) + 7ULL) & ~7ULL;
    const unsigned long long cells_bytes = (CELL_CACHE_ENTRIES * sizeof(*args->glyphs->cell) + 7ULL) & ~7ULL;
    const unsigned long long entry_order_bytes =
        ((GLYPH_CACHE_ENTRIES + (2ULL * GLYPH_RUN)) * sizeof(WindowGlyphPlace) + 7ULL) & ~7ULL;
    const unsigned long long cell_order_bytes = (CELL_CACHE_ENTRIES + (2ULL * GLYPH_RUN)) * sizeof(WindowGlyphPlace);
    unsigned char *const tables =
        EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_GLYPH_TABLES,
                   .bytes = contours_bytes + entries_bytes + cells_bytes + entry_order_bytes + cell_order_bytes);
    if ((args->faces == NULL) || (tables == NULL))
    {
        window_glyphs.free(args);
        mmgr_line_put(args->err_msg, "the cells the window's glyphs are retained in could not be taken");
        return 0;
    }
    args->glyphs->contours = (FontContours *)(void *)tables;
    args->glyphs->entry = (CachedGlyph *)(void *)(tables + contours_bytes);
    args->glyphs->cell = (GlyphCell *)(void *)(tables + contours_bytes + entries_bytes);
    WindowGlyphPlace *const entry_places =
        (WindowGlyphPlace *)(void *)(tables + contours_bytes + entries_bytes + cells_bytes);
    WindowGlyphPlace *const cell_places =
        (WindowGlyphPlace *)(void *)(tables + contours_bytes + entries_bytes + cells_bytes + entry_order_bytes);
    args->glyphs->entry_order = (GlyphOrder){entry_places, 0u, entry_places + GLYPH_CACHE_ENTRIES, 0u,
                                             entry_places + GLYPH_CACHE_ENTRIES + GLYPH_RUN};
    args->glyphs->cell_order = (GlyphOrder){cell_places, 0u, cell_places + CELL_CACHE_ENTRIES, 0u,
                                            cell_places + CELL_CACHE_ENTRIES + GLYPH_RUN};
    memor.set(&(MemoriaCfg){.dst = args->glyphs->contours, .val = 0, .bytes = sizeof(*args->glyphs->contours)});
    memor.set(&(MemoriaCfg){
        .dst = args->glyphs->entry, .val = 0, .bytes = GLYPH_CACHE_ENTRIES * sizeof(*args->glyphs->entry)});
    memor.set(
        &(MemoriaCfg){.dst = args->glyphs->cell, .val = 0, .bytes = CELL_CACHE_ENTRIES * sizeof(*args->glyphs->cell)});
    for (unsigned int face = FACE_CODE; face <= FACE_CODE_BOLD_ITALIC; face += 1u)
    {
        args->glyphs->has[face] = EMBED_CALL(glyphs_face_read, GlyphsCtx, .glyphs = args->glyphs, .face = face);
    }
    args->glyphs->has[FACE_HEAD] = EMBED_CALL(glyphs_face_read, GlyphsCtx, .glyphs = args->glyphs, .face = FACE_HEAD);
    args->glyphs->has[FACE_TEXT] = EMBED_CALL(glyphs_face_read, GlyphsCtx, .glyphs = args->glyphs, .face = FACE_TEXT);
    if (!args->glyphs->has[FACE_CODE])
    {
        window_glyphs.free(args);
        mmgr_line_put(args->err_msg, "the system has no monospace font the window reads");
        return 0;
    }
    return 1;
}

// The sheets of the pen chain given back, and no size baked
static void glyphs_sheets_released(Glyphs *glyphs)
{
    for (unsigned int place = 0u; place < PEN_FACES; place += 1u)
    {
        if (glyphs->pen_sheet[place].cell != NULL)
        {
            EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &glyphs->pen_sheet[place]);
        }
    }
    glyphs->pen_sheet_size = 0u;
}

void glyphs_free(const GlyphsCfg *args)
{
    glyphs_sheets_released(args->glyphs);
    if (args->glyphs->entry != NULL)
    {
        EMBED_CALL(glyphs_clear, GlyphsCtx, .glyphs = args->glyphs);
    }
    if (args->glyphs->cell != NULL)
    {
        EMBED_CALL(glyphs_cells_clear, GlyphsCtx, .glyphs = args->glyphs);
    }
    args->glyphs->entry = NULL;
    args->glyphs->cell = NULL;
    args->glyphs->contours = NULL;
    for (unsigned int face = 0u; face < WINDOW_FACES; face += 1u)
    {
        args->glyphs->has[face] = 0;
        args->glyphs->data[face] = NULL;
        args->glyphs->styled_looked[face] = 0;
    }
    // the faces read on demand look for their files again after the next init
    args->glyphs->symbol_looked = 0;
    args->glyphs->math_looked = 0;
    args->glyphs->pens = 0u;
}

int glyphs_pen_put(const GlyphsPenCfg *args)
{
    Glyphs *const glyphs = args->glyphs;
    const size_t length =
        (args->tag != NULL) ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->tag, .cap = FONT_PROGRAM_TAG) : 0u;
    if ((args->count > PEN_FACES) ||
        ((args->count != 0u) &&
         ((args->pen < FONT_PROGRAM_PEN_MIN) || (args->pen > FONT_PROGRAM_PEN_MAX) || (length >= FONT_PROGRAM_TAG))))
    {
        return 0;
    }
    // the masks and the cells of the faces that go are not valid after the call
    EMBED_CALL(glyphs_clear, GlyphsCtx, .glyphs = glyphs);
    EMBED_CALL(glyphs_cells_clear, GlyphsCtx, .glyphs = glyphs);
    glyphs_sheets_released(glyphs);
    memor.set(&(MemoriaCfg){.dst = glyphs->pen, .val = 0, .bytes = sizeof(glyphs->pen)});
    memor.cpy(&(MemoriaCfg){.dst = glyphs->pen, .src = args->programs, .bytes = args->count * sizeof(glyphs->pen[0])});
    glyphs->pens = args->count;
    memor.set(&(MemoriaCfg){.dst = glyphs->pen_tag, .val = 0, .bytes = sizeof(glyphs->pen_tag)});
    memor.cpy(&(MemoriaCfg){.dst = glyphs->pen_tag, .src = args->tag, .bytes = length});
    glyphs->pen_width = args->pen;
    return 1;
}

int glyphs_head_bold_read(const GlyphsCfg *args)
{
    if (args->glyphs->has[FACE_HEAD_BOLD])
    {
        return 0;
    }
    args->glyphs->has[FACE_HEAD_BOLD] =
        EMBED_CALL(glyphs_face_read, GlyphsCtx, .glyphs = args->glyphs, .face = FACE_HEAD_BOLD);
    return args->glyphs->has[FACE_HEAD_BOLD];
}

void glyphs_head_bold_free(const GlyphsCfg *args)
{
    // the masks of its characters go with it. The call lets go of each mask, and the code draws the others again when a
    // caller asks for them
    EMBED_CALL(glyphs_clear, GlyphsCtx, .glyphs = args->glyphs);
    // its file and ranges lie in the segment of the face in the block. The next read of the face takes them again
    args->glyphs->has[FACE_HEAD_BOLD] = 0;
    args->glyphs->styled_looked[FACE_HEAD_BOLD] = 0;
    args->glyphs->data[FACE_HEAD_BOLD] = NULL;
}

void glyphs_face_free(const GlyphsCfg *args)
{
    if (args->face >= WINDOW_FACES)
    {
        return;
    }
    // the masks and the cells of its characters go with it, and the code draws the others again when a caller asks
    // for them. Its file and ranges lie in the segment of the face in the block, and the next read takes them again
    EMBED_CALL(glyphs_clear, GlyphsCtx, .glyphs = args->glyphs);
    EMBED_CALL(glyphs_cells_clear, GlyphsCtx, .glyphs = args->glyphs);
    args->glyphs->has[args->face] = 0;
    args->glyphs->styled_looked[args->face] = 0;
    args->glyphs->data[args->face] = NULL;
    args->glyphs->math_looked = (args->face == FACE_MATH) ? 0 : args->glyphs->math_looked;
}

// the symbol face, read from the file that the system of the caller holds for it. The call looks for it once. The
// result is 1 where the read succeeds
EMBED_INLINE int glyphs_symbol_read(const GlyphsCtx *args)
{
    Glyphs *const glyphs = args->glyphs;
    if (glyphs->symbol_looked)
    {
        return glyphs->has[FACE_SYMBOL];
    }
    glyphs->symbol_looked = 1;
    glyphs->has[FACE_SYMBOL] = EMBED_CALL(glyphs_face_read, GlyphsCtx, .glyphs = glyphs, .face = FACE_SYMBOL);
    return glyphs->has[FACE_SYMBOL];
}

int glyphs_symbol_had(const GlyphsCfg *args)
{
    return EMBED_CALL(glyphs_symbol_read, GlyphsCtx, .glyphs = args->glyphs);
}

int glyphs_math_read(const GlyphsCfg *args)
{
    Glyphs *const glyphs = args->glyphs;
    if (glyphs->math_looked)
    {
        return glyphs->has[FACE_MATH];
    }
    glyphs->math_looked = 1;
    glyphs->has[FACE_MATH] = EMBED_CALL(glyphs_face_read, GlyphsCtx, .glyphs = glyphs, .face = FACE_MATH);
    return glyphs->has[FACE_MATH];
}

// the first face of the family of the pages that holds `face`: the serif, the sans or the monospace. WINDOW_FACES where
// `face` is no face of the pages. The three families follow each other, four faces each
static unsigned int glyphs_page_family(unsigned int face)
{
    return ((face >= FACE_SERIF) && (face < WINDOW_FACES)) ? FACE_SERIF + (((face - FACE_SERIF) / 4u) * 4u)
                                                           : WINDOW_FACES;
}

int glyphs_styled_read(const GlyphsCfg *args)
{
    Glyphs *const glyphs = args->glyphs;
    const unsigned int face = args->face;
    const int head = (face == FACE_HEAD_BOLD) || (face == FACE_HEAD_ITALIC) || (face == FACE_HEAD_BOLD_ITALIC);
    if (!head && (glyphs_page_family(face) == WINDOW_FACES))
    {
        return 0;
    }
    if (glyphs->styled_looked[face] || glyphs->has[face])
    {
        return glyphs->has[face];
    }
    glyphs->styled_looked[face] = 1;
    glyphs->has[face] = EMBED_CALL(glyphs_face_read, GlyphsCtx, .glyphs = glyphs, .face = face);
    return glyphs->has[face];
}

unsigned int window_face_had(const GlyphsFaceCfg *args)
{
    if (args->face == FACE_PEN)
    {
        return (args->glyphs_read->pens != 0u) ? FACE_PEN : FACE_CODE;
    }
    // A bold italic face of the pages that the system does not hold draws as its family's bold face does. Any other
    // that it does not hold draws as its regular face does. Where the system holds none of the family, the serif draws
    // in the sans of the pages. The sans draws in the interface face of its style, and the monospace in the code face
    // of its style
    const unsigned int first = glyphs_page_family(args->face);
    if ((first != WINDOW_FACES) && !args->glyphs_read->has[args->face])
    {
        static const unsigned int s_heads[4] = {FACE_HEAD, FACE_HEAD_BOLD, FACE_HEAD_ITALIC, FACE_HEAD_BOLD_ITALIC};
        const unsigned int style = args->face - first;
        if ((style == 3u) && args->glyphs_read->has[first + 1u])
        {
            return first + 1u;
        }
        if (args->glyphs_read->has[first])
        {
            return first;
        }
        const unsigned int sans = (first == FACE_PAGE_SANS) ? s_heads[style] : FACE_CODE + style;
        return EMBED_CALL(window_face_had, GlyphsFaceCfg, .glyphs_read = args->glyphs_read,
                          .face = (first == FACE_SERIF) ? FACE_PAGE_SANS + style : sans);
    }
    // a styled interface face that the system does not hold draws in the bold face for bold italic, else the plain one
    const int styled =
        (args->face == FACE_HEAD_BOLD) || (args->face == FACE_HEAD_ITALIC) || (args->face == FACE_HEAD_BOLD_ITALIC);
    if (styled && !args->glyphs_read->has[args->face])
    {
        if ((args->face == FACE_HEAD_BOLD_ITALIC) && args->glyphs_read->has[FACE_HEAD_BOLD])
        {
            return FACE_HEAD_BOLD;
        }
        if (args->glyphs_read->has[FACE_HEAD])
        {
            return FACE_HEAD;
        }
    }
    return ((args->face < WINDOW_FACES) && args->glyphs_read->has[args->face]) ? args->face : FACE_CODE;
}

// the order of two places, by their keys, the face first: below 0, 0 or above 0
static int glyphs_place_order(const void *left, const void *right)
{
    const WindowGlyphPlace *const one = (const WindowGlyphPlace *)left;
    const WindowGlyphPlace *const other = (const WindowGlyphPlace *)right;
    for (unsigned int part = 0u; part < 4u; part += 1u)
    {
        if (one->key[part] != other->key[part])
        {
            return (one->key[part] < other->key[part]) ? -1 : 1;
        }
    }
    return 0;
}

// the place of the key `key` in the cache of `order`, GLYPH_NONE where the cache holds none. The search reads the
// run first, then the order by halves
static unsigned int glyphs_place_found(const GlyphOrder *order, const WindowGlyphPlace *key)
{
    for (unsigned int each = 0u; each < order->run_count; each += 1u)
    {
        if (glyphs_place_order(&order->run[each], key) == 0)
        {
            return order->run[each].place;
        }
    }
    unsigned int low = 0u;
    unsigned int high = order->ordered;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (glyphs_place_order(&order->order[middle], key) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return ((low < order->ordered) && (glyphs_place_order(&order->order[low], key) == 0)) ? order->order[low].place
                                                                                          : GLYPH_NONE;
}

// the key `key` noted in `order`: into the run. Where the run is full, it sorts once and merges into the order from
// its end first
static void glyphs_place_noted(GlyphOrder *order, WindowGlyphPlace key)
{
    if (order->run_count == GLYPH_RUN)
    {
        (void)memor.sort(&(MemoriaCfg){.dst = order->run,
                                       .scratch = order->room,
                                       .count = order->run_count,
                                       .bytes = sizeof(WindowGlyphPlace),
                                       .order = glyphs_place_order});
        unsigned int from_order = order->ordered;
        unsigned int from_run = order->run_count;
        unsigned int to = order->ordered + order->run_count;
        while (from_run != 0u)
        {
            const int order_first = (from_order != 0u) && (glyphs_place_order(&order->order[from_order - 1u],
                                                                              &order->run[from_run - 1u]) > 0);
            to -= 1u;
            if (order_first)
            {
                from_order -= 1u;
                order->order[to] = order->order[from_order];
            }
            else
            {
                from_run -= 1u;
                order->order[to] = order->run[from_run];
            }
        }
        order->ordered += order->run_count;
        order->run_count = 0u;
    }
    order->run[order->run_count] = key;
    order->run_count += 1u;
}

// the cache entry keyed by `face`, `glyph` and `size`, NULL where the cache holds none. Where it holds none and three
// quarters of its entries are in use, the call first empties the cache
EMBED_INLINE CachedGlyph *glyphs_entry(const GlyphsCtx *args)
{
    const WindowGlyphPlace key = {{args->face, args->glyph, args->size, 0u}, 0u};
    const unsigned int place = glyphs_place_found(&args->glyphs->entry_order, &key);
    if (place != GLYPH_NONE)
    {
        return &args->glyphs->entry[place];
    }
    if ((args->glyphs->cached * 4u) >= (GLYPH_CACHE_ENTRIES * 3u))
    {
        glyphs_clear(args);
    }
    return NULL;
}

// the stem dark at `size` pixels an em: how far the code pushes out each side of a stroke, in pixels. It is
// DARKEN_MAX at DARKEN_SMALL pixels and below. It falls in a straight line to DARKEN_MIN at
// DARKEN_LARGE and above. The thin stems of a small glyph need the max to read at full weight
EMBED_INLINE float glyphs_darkening(const GlyphsCtx *args)
{
    if (args->size <= DARKEN_SMALL)
    {
        return DARKEN_MAX;
    }
    if (args->size >= DARKEN_LARGE)
    {
        return DARKEN_MIN;
    }
    const float along = (float)(args->size - DARKEN_SMALL) / (float)(DARKEN_LARGE - DARKEN_SMALL);
    return DARKEN_MAX + ((DARKEN_MIN - DARKEN_MAX) * along);
}

// the coverage, lifted through the gamma of the blend. The code raises each share of 255 to one over TEXT_GAMMA,
// in a table made once. That brings the partly covered edge pixels of a stroke up toward its whole pixels. The text
// then reads crisper and bolder
static unsigned char s_lifted[256];
static int s_lifted_created;

EMBED_INLINE unsigned int glyphs_lift(const GlyphsCtx *args)
{
    if (!s_lifted_created)
    {
        for (unsigned int at = 0u; at < 256u; at += 1u)
        {
            // a share from 0 to 1 raised and scaled to 255, rounded, is a byte
            s_lifted[at] = (unsigned char)((arith_pow_f32((float)at / 255.0f, 1.0f / TEXT_GAMMA) * 255.0f) + 0.5f);
        }
        s_lifted_created = 1;
    }
    return s_lifted[args->cover & 0xffu];
}

// the outline in the contours of the glyphs, drawn as coverage bytes into `mask`, with its cover in a cell of its own.
// The result is 1, or 0 where the call cannot take a cell. A glyph of no pixels is a mask of none
EMBED_INLINE int glyphs_rasterize(const GlyphsCtx *args)
{
    RasterMask *mask_bits = args->mask_bits;
    FontMask measured;
    EMBED_CALL(font_contours.rasterize, FontContoursCfg, .contours = args->glyphs_read->contours, .reach = args->reach,
               .mask_bits = &measured, .cover = NULL, .capacity = 0ULL);
    mask_bits->width = 0u;
    mask_bits->height = 0u;
    mask_bits->left = 0;
    mask_bits->top = 0;
    mask_bits->cover = NULL;
    if (measured.width == 0ULL)
    {
        return 1;
    }
    const unsigned long long capacity = (measured.width * measured.height) + 4ULL;
    // the coverage floats and the edges' scratch lie in the glyphs' work part of the block, one glyph's at a time
    const unsigned long long scratch_bytes =
        EMBED_CALL(font_contours.bytes, FontContoursCfg, .contours = args->glyphs_read->contours);
    float *const floats = (float *)(void *)EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_GLYPH_WORK,
                                                      .bytes = (capacity * sizeof(*floats)) + scratch_bytes);
    // the cover comes from the masks ring. Where the ring has no room for it, the call first empties the ring, as it
    // empties the cache of its entries
    unsigned char *cover = EMBED_CALL(block_part.take, BlockPartCfg, .part = BLOCK_GLYPH_MASKS,
                                      .cursor = &args->glyphs->masks_used, .bytes = measured.width * measured.height);
    if (cover == NULL)
    {
        EMBED_CALL(glyphs_clear, GlyphsCtx, .glyphs = args->glyphs);
        cover = EMBED_CALL(block_part.take, BlockPartCfg, .part = BLOCK_GLYPH_MASKS,
                           .cursor = &args->glyphs->masks_used, .bytes = measured.width * measured.height);
    }
    if ((floats == NULL) || (cover == NULL))
    {
        return 0;
    }
    FontMask drawn;
    EMBED_CALL(font_contours.rasterize, FontContoursCfg, .contours = args->glyphs_read->contours, .reach = args->reach,
               .mask_bits = &drawn, .cover = floats, .capacity = capacity, .scratch = floats + capacity,
               .scratch_bytes = scratch_bytes);
    for (unsigned long long at = 0ULL; at < (drawn.width * drawn.height); at += 1ULL)
    {
        // a coverage from 0 to 1 by 255, rounded, is a byte
        cover[at] = (unsigned char)((floats[at] * 255.0f) + 0.5f);
    }
    // a glyph's sides are far inside what an unsigned int represents
    mask_bits->width = (unsigned int)drawn.width;
    mask_bits->height = (unsigned int)drawn.height;
    mask_bits->left = drawn.left;
    mask_bits->top = drawn.top;
    mask_bits->cover = cover;
    return 1;
}

// The glyph of `character` in the face that draws `face`, into `glyph_out`, and that face into `face_out`. Where its
// face does not hold the character and the symbol face does, the symbol face draws it. The text of the system does
// the same. Where neither holds it, the first program of the pen chain that holds it draws it. A glyph of a pen face
// is its character. The pen face asked for draws the code face's glyph of a character that no program holds
static void glyphs_found(Glyphs *glyphs, unsigned int face, unsigned int character, unsigned int *face_out,
                         unsigned int *glyph_out)
{
    unsigned int had = EMBED_CALL(glyphs_face.face_had, GlyphsFaceCfg, .glyphs_read = glyphs, .face = face);
    unsigned int pen_at = 0u;
    while ((pen_at < glyphs->pens) && (font_program_coded(glyphs->pen[pen_at], character) == FONT_BASE))
    {
        pen_at += 1u;
    }
    const int pen_holds = pen_at < glyphs->pens;
    if (had == FACE_PEN)
    {
        had = pen_holds ? (FACE_PEN + pen_at) : FACE_CODE;
    }
    if (had >= FACE_PEN)
    {
        *face_out = had;
        *glyph_out = character;
        return;
    }
    unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = &glyphs->face[had], .character = character);
    if ((glyph == 0u) && (character > 0x20u) && (had != FACE_SYMBOL) &&
        EMBED_CALL(glyphs_symbol_read, GlyphsCtx, .glyphs = glyphs))
    {
        const unsigned int symbol =
            EMBED_CALL(font_character.glyph, FontCfg, .font = &glyphs->face[FACE_SYMBOL], .character = character);
        if (symbol != 0u)
        {
            had = FACE_SYMBOL;
            glyph = symbol;
        }
    }
    if ((glyph == 0u) && (character > 0x20u) && pen_holds)
    {
        had = FACE_PEN + pen_at;
        glyph = character;
    }
    *face_out = had;
    *glyph_out = glyph;
}

int glyphs_pen_kern(const GlyphsPenCfg *args)
{
    Glyphs *const glyphs = args->glyphs;
    if (glyphs->pens == 0u)
    {
        return 0;
    }
    unsigned int left_face = 0u;
    unsigned int right_face = 0u;
    unsigned int glyph = 0u;
    glyphs_found(glyphs, args->face, args->left, &left_face, &glyph);
    glyphs_found(glyphs, args->face, args->right, &right_face, &glyph);
    if ((right_face < FACE_PEN) || (left_face != right_face) || (args->size < FONT_PROGRAM_PIXELS_MIN) ||
        (args->size > FONT_PROGRAM_PIXELS_MAX))
    {
        return 0;
    }
    if (glyphs->pen_sheet_size != args->size)
    {
        glyphs_sheets_released(glyphs);
        // the broker checked the bytes of each sheet before its program loaded, and the bytes are the same at each size
        int baked = 1;
        for (unsigned int place = 0u; baked && (place < glyphs->pens); place += 1u)
        {
            baked = EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = glyphs->pen[place], .pixels = args->size,
                               .tag = glyphs->pen_tag, .budget = ~0ULL, .owner = g_owner,
                               .sheet_out = &glyphs->pen_sheet[place]) == FONT_READ;
        }
        if (!baked)
        {
            glyphs_sheets_released(glyphs);
            return 0;
        }
        glyphs->pen_sheet_size = args->size;
    }
    return EMBED_CALL(font_sheet.kern, FontSheetCfg, .sheet = &glyphs->pen_sheet[right_face - FACE_PEN],
                      .code = args->left, .right = args->right);
}

// The baseline of the pen face `face` at `size` pixels: the pixels from the top of the cell down to it, rounded
EMBED_INLINE int glyphs_pen_baseline(const GlyphsCtx *args)
{
    const FontProgram *const program = args->glyphs_read->pen[args->face - FACE_PEN];
    // the baseline is from 0 to the em and the size at most FONT_PROGRAM_PIXELS_MAX, which floats hold whole
    return (int)arith_round_f32((float)program->baseline * (float)args->size / (float)program->em);
}

// The glyph of `character` in the pen face `face` at `size` pixels, drawn whole by a frame of its program. The draw's
// room and the cover lie in the work part of the glyphs. The mask goes into `mask_bits` with its cover there, and the
// advance into `advance`: the glyph's width in columns. The result is 1, or 0 where the program cannot draw it at this
// size or the work part has no room
EMBED_INLINE int glyphs_pen_drawn(const GlyphsCtx *args)
{
    const Glyphs *const glyphs = args->glyphs_read;
    const FontProgram *const program = glyphs->pen[args->face - FACE_PEN];
    const FontBakeCfg sized = {.program = program, .pixels = args->size};
    const unsigned long long room_bytes = font_bake_table.frame_bytes(&sized);
    const unsigned int column = FONT_PROGRAM_COLUMN(args->size);
    // the room first, then the cover of a cell two columns wide
    unsigned char *const room = EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_GLYPH_WORK,
                                           .bytes = room_bytes + ((unsigned long long)args->size * 2ULL * column));
    if ((room_bytes == 0ULL) || (room == NULL))
    {
        return 0;
    }
    FontSheetGlyph record;
    const unsigned int answer =
        EMBED_CALL(font_bake_table.frame, FontBakeCfg, .program = program, .pixels = args->size, .tag = glyphs->pen_tag,
                   .pen = glyphs->pen_width, .code = args->character, .stroke = FONT_PROGRAM_STROKES, .share = 0u,
                   .glyph_out = &record, .cover_out = room + room_bytes, .room = room, .room_bytes = room_bytes);
    if (answer != FONT_READ)
    {
        return 0;
    }
    args->mask_bits->width = record.width * column;
    args->mask_bits->height = args->size;
    args->mask_bits->left = 0;
    args->mask_bits->top =
        EMBED_CALL(glyphs_pen_baseline, GlyphsCtx, .glyphs_read = glyphs, .face = args->face, .size = args->size);
    args->mask_bits->cover = room + room_bytes;
    // a width of at most 2 columns of at most FONT_PROGRAM_PIXELS_MAX is a float whole
    *args->advance = (float)(record.width * column);
    return 1;
}

// The mask of `character` in the pen face `face` at `size`, kept in the cache as window_glyph keeps a mask, with its
// advance into `advance`. The result is the mask, or NULL where the code cannot draw it
static const RasterMask *glyphs_pen_masked(const GlyphsCtx *args)
{
    Glyphs *const glyphs = args->glyphs;
    const CachedGlyph *const found = EMBED_CALL(glyphs_entry, GlyphsCtx, .glyphs = glyphs, .face = args->face,
                                                .glyph = args->character, .size = args->size);
    if (found != NULL)
    {
        *args->advance = found->advance;
        return &found->mask_bits;
    }
    RasterMask drawn;
    if (!EMBED_CALL(glyphs_pen_drawn, GlyphsCtx, .glyphs_read = glyphs, .face = args->face,
                    .character = args->character, .size = args->size, .mask_bits = &drawn, .advance = args->advance))
    {
        return NULL;
    }
    // the cover goes from the work part to the masks ring. Where the ring has no room for it, the call first empties
    // the ring, as it empties the cache of its entries
    const unsigned long long bytes = (unsigned long long)drawn.width * drawn.height;
    unsigned char *cover = EMBED_CALL(block_part.take, BlockPartCfg, .part = BLOCK_GLYPH_MASKS,
                                      .cursor = &glyphs->masks_used, .bytes = bytes);
    if (cover == NULL)
    {
        EMBED_CALL(glyphs_clear, GlyphsCtx, .glyphs = glyphs);
        cover = EMBED_CALL(block_part.take, BlockPartCfg, .part = BLOCK_GLYPH_MASKS, .cursor = &glyphs->masks_used,
                           .bytes = bytes);
    }
    if (cover == NULL)
    {
        return NULL;
    }
    memor.cpy(&(MemoriaCfg){.dst = cover, .src = drawn.cover, .bytes = bytes});
    drawn.cover = cover;
    const unsigned int place = glyphs->cached;
    glyphs->entry[place] = (CachedGlyph){1, args->face, args->character, args->size, *args->advance, drawn};
    glyphs_place_noted(&glyphs->entry_order, (WindowGlyphPlace){{args->face, args->character, args->size, 0u}, place});
    glyphs->cached += 1u;
    return &glyphs->entry[place].mask_bits;
}

const RasterMask *window_glyph(const GlyphsFaceLetterCfg *args)
{
    unsigned int size = args->size;
    float *advance = args->advance;
    unsigned int had = 0u;
    unsigned int glyph = 0u;
    glyphs_found(args->glyphs, args->face, args->character, &had, &glyph);
    if (had >= FACE_PEN)
    {
        return glyphs_pen_masked(&(GlyphsCtx){
            .glyphs = args->glyphs, .face = had, .character = args->character, .size = size, .advance = advance});
    }
    const Font *const font = &args->glyphs->face[had];
    // a glyph at an exact size takes its pitch and its phase, and a whole size neither
    const int exact = args->pitch > 0.0f;
    const float pixels = exact ? args->pitch : (float)size;
    const unsigned int key = glyphs_size_key(size, args->pitch, args->phase);
    const float scale = pixels / font->units;
    *advance = EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = font, .glyph = glyph) * scale;
    const CachedGlyph *const found =
        EMBED_CALL(glyphs_entry, GlyphsCtx, .glyphs = args->glyphs, .face = had, .glyph = glyph, .size = key);
    if (found != NULL)
    {
        return &found->mask_bits;
    }
    // the call makes the entry in its own record, and the entry takes the next place of the cache when it is whole.
    // The ring of the mask can empty the cache while the call makes the entry
    CachedGlyph made;
    memor.set(&(MemoriaCfg){.dst = &made, .val = 0, .bytes = sizeof(made)});
    CachedGlyph *const entry = &made;
    args->glyphs->contours->points = 0u;
    args->glyphs->contours->contours = 0u;
    args->glyphs->contours->matrices = 0u;
    // the outline moves right a quarter of a pixel for each place of its phase
    const float matrix[6] = {scale, 0.0f, 0.0f, scale, exact ? (float)(args->phase & 3u) * 0.25f : 0.0f, 0.0f};
    EMBED_CALL(font_glyph_matrix.outline, FontGlyphMatrixCfg, .font = font, .glyph = glyph, .matrix = matrix,
               .depth = 0u, .out = args->glyphs->contours);
    // A glyph at an exact size draws a page as a printed page shows it, with the least dark. A glyph at a whole size
    // takes the dark of its size
    const float reach = exact ? DARKEN_MIN : EMBED_CALL(glyphs_darkening, GlyphsCtx, .size = size);
    if (!EMBED_CALL(glyphs_rasterize, GlyphsCtx, .glyphs = args->glyphs, .glyphs_read = args->glyphs,
                    .mask_bits = &entry->mask_bits, .reach = reach))
    {
        return NULL;
    }
    entry->used = 1;
    entry->face = had;
    entry->glyph = glyph;
    entry->size = key;
    entry->advance = *advance;
    const unsigned int place = args->glyphs->cached;
    args->glyphs->entry[place] = made;
    glyphs_place_noted(&args->glyphs->entry_order, (WindowGlyphPlace){{had, glyph, key, 0u}, place});
    args->glyphs->cached += 1u;
    return &args->glyphs->entry[place].mask_bits;
}

embed_u32 glyph_bake(const GlyphsBakeCfg *args)
{
    Glyphs *const glyphs = args->glyphs;
    const unsigned int phase = args->phase & 3u;
    const embed_u32 found =
        EMBED_CALL(compositor_atlas.find, CompositorGlyphFindCfg, .compositor_read = args->compositor,
                   .face = args->face, .size = args->size, .glyph = args->character, .phase = phase);
    if (found != COMPOSITOR_NO_GLYPH)
    {
        return found;
    }
    unsigned int had = 0u;
    unsigned int glyph = 0u;
    glyphs_found(glyphs, args->face, args->character, &had, &glyph);
    if (had >= FACE_PEN)
    {
        // the pen face draws at whole pixels, the same at each place across a pixel
        RasterMask drawn;
        float pen_advance = 0.0f;
        if (!EMBED_CALL(glyphs_pen_drawn, GlyphsCtx, .glyphs_read = glyphs, .face = had, .character = args->character,
                        .size = args->size, .mask_bits = &drawn, .advance = &pen_advance))
        {
            return COMPOSITOR_NO_GLYPH;
        }
        // an advance of at most 2 columns of at most FONT_PROGRAM_PIXELS_MAX is far inside 16.16
        return EMBED_CALL(compositor_atlas.bake, CompositorGlyphBakeCfg, .compositor = args->compositor,
                          .face = args->face, .size = args->size, .glyph = args->character, .phase = phase,
                          .coverage = drawn.cover, .width = drawn.width, .height = drawn.height, .left = drawn.left,
                          .top = drawn.top, .advance = (embed_i32)(pen_advance * 65536.0f));
    }
    const Font *const font = &glyphs->face[had];
    const float scale = (float)args->size / font->units;
    const float advance = EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = font, .glyph = glyph) * scale;
    glyphs->contours->points = 0u;
    glyphs->contours->contours = 0u;
    glyphs->contours->matrices = 0u;
    // the outline moves right a quarter of a pixel for each place
    const float matrix[6] = {scale, 0.0f, 0.0f, scale, (float)phase * 0.25f, 0.0f};
    EMBED_CALL(font_glyph_matrix.outline, FontGlyphMatrixCfg, .font = font, .glyph = glyph, .matrix = matrix,
               .depth = 0u, .out = glyphs->contours);
    const float reach = EMBED_CALL(glyphs_darkening, GlyphsCtx, .size = args->size);
    FontMask measured;
    EMBED_CALL(font_contours.rasterize, FontContoursCfg, .contours = glyphs->contours, .reach = reach,
               .mask_bits = &measured, .cover = NULL, .capacity = 0ULL);
    // an advance in pixels is a few hundred at the most, far inside 16.16
    const embed_i32 fixed_advance = (embed_i32)((advance * 65536.0f) + 0.5f);
    if (measured.width == 0ULL)
    {
        return EMBED_CALL(compositor_atlas.bake, CompositorGlyphBakeCfg, .compositor = args->compositor,
                          .face = args->face, .size = args->size, .glyph = args->character, .phase = phase,
                          .coverage = NULL, .width = 0u, .height = 0u, .left = 0, .top = 0, .advance = fixed_advance);
    }
    const unsigned long long pixels = measured.width * measured.height;
    const unsigned long long capacity = pixels + 4ULL;
    const unsigned long long scratch_bytes =
        EMBED_CALL(font_contours.bytes, FontContoursCfg, .contours = glyphs->contours);
    // the coverage floats, the edges' scratch and the coverage bytes lie in the glyphs' work part, one glyph's at a
    // time
    float *const floats = (float *)(void *)EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_GLYPH_WORK,
                                                      .bytes = (capacity * sizeof(*floats)) + scratch_bytes + pixels);
    if (floats == NULL)
    {
        return COMPOSITOR_NO_GLYPH;
    }
    FontMask drawn;
    EMBED_CALL(font_contours.rasterize, FontContoursCfg, .contours = glyphs->contours, .reach = reach,
               .mask_bits = &drawn, .cover = floats, .capacity = capacity, .scratch = floats + capacity,
               .scratch_bytes = scratch_bytes);
    unsigned char *const bytes = (unsigned char *)(void *)(floats + capacity) + scratch_bytes;
    for (unsigned long long at = 0ULL; at < (drawn.width * drawn.height); at += 1ULL)
    {
        // a coverage from 0 to 1 by 255, rounded, is a byte
        bytes[at] = (unsigned char)((floats[at] * 255.0f) + 0.5f);
    }
    // a glyph's sides are far inside 32 bits
    return EMBED_CALL(compositor_atlas.bake, CompositorGlyphBakeCfg, .compositor = args->compositor, .face = args->face,
                      .size = args->size, .glyph = args->character, .phase = phase, .coverage = bytes,
                      .width = (embed_u32)drawn.width, .height = (embed_u32)drawn.height, .left = drawn.left,
                      .top = drawn.top, .advance = fixed_advance);
}

float glyphs_ascent(const GlyphsFaceCfg *args)
{
    const unsigned int had = glyphs_face.face_had(args);
    if (had == FACE_PEN)
    {
        // a baseline of at most FONT_PROGRAM_PIXELS_MAX is a float whole
        return (float)EMBED_CALL(glyphs_pen_baseline, GlyphsCtx, .glyphs_read = args->glyphs_read, .face = had,
                                 .size = args->size);
    }
    const Font *const font = &args->glyphs_read->face[had];
    return font->ascent * (float)args->size / font->units;
}

float glyphs_descent(const GlyphsFaceCfg *args)
{
    const unsigned int had = glyphs_face.face_had(args);
    if (had == FACE_PEN)
    {
        // the pen face's cell goes down from the baseline to its foot, at most FONT_PROGRAM_PIXELS_MAX
        return (float)args->size - glyphs_face.ascent(args);
    }
    const Font *const font = &args->glyphs_read->face[had];
    return arith_abs_f32(font->descent) * (float)args->size / font->units;
}

int glyphs_baseline(const GlyphsFaceCfg *args)
{
    const float ascent = glyphs_face.ascent(args);
    const float descent = glyphs_face.descent(args);
    // a baseline is far inside what an int represents
    return args->top + (int)((((float)args->pixel_height - ascent - descent) / 2.0f) + ascent + 0.5f);
}

float glyphs_cell(const GlyphsFaceLetterCfg *args)
{
    float advance = 0.0f;
    (void)EMBED_CALL(glyphs_face_character.glyph, GlyphsFaceLetterCfg, .glyphs = args->glyphs, .face = FACE_CODE,
                     .character = 'M', .size = args->size, .advance = &advance);
    return advance;
}

// the cell keyed by `face`, `character`, `size` and `color`, NULL where the cells hold none. Where they hold none and
// three quarters of the cells are in use, the call first empties them
EMBED_INLINE GlyphCell *glyphs_cell_entry(const GlyphsCtx *args)
{
    const WindowGlyphPlace key = {{args->face, args->character, args->size, args->color}, 0u};
    const unsigned int place = glyphs_place_found(&args->glyphs->cell_order, &key);
    if (place != GLYPH_NONE)
    {
        return &args->glyphs->cell[place];
    }
    if ((args->glyphs->celled * 4u) >= (CELL_CACHE_ENTRIES * 3u))
    {
        glyphs_cells_clear(args);
    }
    return NULL;
}

static const GlyphCell *glyphs_cell_init(const GlyphsCtx *args)
{
    Glyphs *glyphs = args->glyphs;
    unsigned int face = args->face;
    unsigned int character = args->character;
    unsigned int size = args->size;
    Color color = args->color;
    float *advance = args->advance;
    const unsigned int had = EMBED_CALL(glyphs_face.face_had, GlyphsFaceCfg, .glyphs_read = glyphs, .face = face);
    const unsigned int key = glyphs_size_key(size, args->pitch, args->phase);
    const GlyphCell *const found = EMBED_CALL(glyphs_cell_entry, GlyphsCtx, .glyphs = glyphs, .face = had,
                                              .character = character, .size = key, .color = color);
    if (found != NULL)
    {
        *advance = found->advance;
        return found;
    }
    // the call makes the cell in its own record, and the cell takes the next place of the cells when it is whole.
    // The ring of the lanes can empty the cells while the call makes the cell
    GlyphCell made;
    memor.set(&(MemoriaCfg){.dst = &made, .val = 0, .bytes = sizeof(made)});
    GlyphCell *const cell = &made;
    const RasterMask *const mask_bits = EMBED_CALL(glyphs_face_character.glyph, GlyphsFaceLetterCfg, .glyphs = glyphs,
                                                   .face = had, .character = character, .size = size,
                                                   .advance = advance, .pitch = args->pitch, .phase = args->phase);
    if (mask_bits == NULL)
    {
        return NULL;
    }
    cell->face = had;
    cell->character = character;
    cell->size = key;
    cell->color = color;
    cell->advance = *advance;
    cell->width = mask_bits->width;
    cell->height = mask_bits->height;
    cell->left = mask_bits->left;
    cell->top = mask_bits->top;
    cell->red_blue = NULL;
    cell->green = NULL;
    cell->rest = NULL;
    const unsigned long long pixels = (unsigned long long)mask_bits->width * mask_bits->height;
    if (pixels != 0ULL)
    {
        // the lanes come from the cells ring. Where the ring has no room for them, the call first empties the ring, as
        // it empties the cache of its cells. This cell is not among them yet
        cell->red_blue = (unsigned int *)(void *)EMBED_CALL(block_part.take, BlockPartCfg, .part = BLOCK_GLYPH_CELLS,
                                                            .cursor = &glyphs->cells_used,
                                                            .bytes = 3ULL * pixels * sizeof(unsigned int));
        if (cell->red_blue == NULL)
        {
            EMBED_CALL(glyphs_cells_clear, GlyphsCtx, .glyphs = glyphs);
            cell->red_blue = (unsigned int *)(void *)EMBED_CALL(
                block_part.take, BlockPartCfg, .part = BLOCK_GLYPH_CELLS, .cursor = &glyphs->cells_used,
                .bytes = 3ULL * pixels * sizeof(unsigned int));
        }
        if (cell->red_blue == NULL)
        {
            return NULL;
        }
        cell->green = cell->red_blue + pixels;
        cell->rest = cell->green + pixels;
        // the share of the color of each pixel is its cover by the alpha of the color. Two shares of 255 multiplied and
        // divided by 255 give a share of 255. The lanes are the color's channels by the share with half of 255 in, as
        // the raster's blend positions them
        const unsigned int alpha = ALPHA_OF(color);
        for (unsigned long long at = 0ULL; at < pixels; at += 1ULL)
        {
            const unsigned int share =
                ((EMBED_CALL(glyphs_lift, GlyphsCtx, .cover = mask_bits->cover[at]) * alpha) + 127u) / 255u;
            cell->red_blue[at] = ((color & 0x00ff00ffu) * share) + 0x00800080u;
            cell->green[at] = (((color >> 8u) & 0xffu) * share) + 0x80u;
            cell->rest[at] = 255u - share;
        }
    }
    cell->used = 1;
    const unsigned int place = glyphs->celled;
    glyphs->cell[place] = made;
    glyphs_place_noted(&glyphs->cell_order, (WindowGlyphPlace){{had, character, size, color}, place});
    glyphs->celled += 1u;
    return &glyphs->cell[place];
}

// the ASCII table keyed by `face`, `size` and `color`. It is the last table found, where that table has the key. Else
// the call finds it among the tables. Else it takes the next table in turn and clears it for the key
EMBED_INLINE AsciiTable *glyphs_ascii_table(const GlyphsCtx *args)
{
    unsigned int face = args->face;
    unsigned int size = args->size;
    Color color = args->color;
    AsciiTable *const last = &args->glyphs->ascii[args->glyphs->ascii_last];
    if (last->used && (last->face == face) && (last->size == size) && (last->color == color))
    {
        return last;
    }
    for (unsigned int at = 0u; at < ASCII_TABLES; at += 1u)
    {
        AsciiTable *const table = &args->glyphs->ascii[at];
        if (table->used && (table->face == face) && (table->size == size) && (table->color == color))
        {
            args->glyphs->ascii_last = at;
            return table;
        }
    }
    const unsigned int reserved = args->glyphs->ascii_next;
    args->glyphs->ascii_next = (reserved + 1u) % ASCII_TABLES;
    AsciiTable *const table = &args->glyphs->ascii[reserved];
    memor.set(&(MemoriaCfg){.dst = table, .val = 0, .bytes = sizeof(*table)});
    table->used = 1;
    table->face = face;
    table->size = size;
    table->color = color;
    args->glyphs->ascii_last = reserved;
    return table;
}

const GlyphCell *window_glyph_cell(const GlyphsFaceLetterCfg *args)
{
    float *advance = args->advance;
    // a glyph at an exact size, or past the ASCII tables, goes to the cells by its key
    if ((args->pitch > 0.0f) || (args->character < ASCII_FIRST) || (args->character >= ASCII_FIRST + ASCII_COUNT))
    {
        return EMBED_CALL(glyphs_cell_init, GlyphsCtx, .glyphs = args->glyphs, .face = args->face,
                          .character = args->character, .size = args->size, .color = args->color, .advance = advance,
                          .pitch = args->pitch, .phase = args->phase);
    }
    const unsigned int had =
        EMBED_CALL(glyphs_face.face_had, GlyphsFaceCfg, .glyphs_read = args->glyphs, .face = args->face);
    AsciiTable *const table = EMBED_CALL(glyphs_ascii_table, GlyphsCtx, .glyphs = args->glyphs, .face = had,
                                         .size = args->size, .color = args->color);
    const unsigned int at = args->character - ASCII_FIRST;
    if (table->cell[at] != NULL)
    {
        *advance = table->advance[at];
        return table->cell[at];
    }
    const unsigned int cells_before = args->glyphs->celled;
    const GlyphCell *const cell =
        EMBED_CALL(glyphs_cell_init, GlyphsCtx, .glyphs = args->glyphs, .face = had, .character = args->character,
                   .size = args->size, .color = args->color, .advance = advance);
    // a new cell can empty each cell, and each table with them. The call finds the table again before it fills it
    AsciiTable *const saved = (args->glyphs->celled < cells_before)
                                  ? EMBED_CALL(glyphs_ascii_table, GlyphsCtx, .glyphs = args->glyphs, .face = had,
                                               .size = args->size, .color = args->color)
                                  : table;
    saved->cell[at] = cell;
    saved->advance[at] = *advance;
    return cell;
}

void window_glyph_cell_layout(const GlyphsRasterCfg *args)
{
    if (args->cell->red_blue != NULL)
    {
        EMBED_CALL(raster_width_x.lanes_layout, RasterWidthXCfg, .raster = args->raster,
                   .red_blue = args->cell->red_blue, .green = args->cell->green, .rest = args->cell->rest,
                   .width = args->cell->width, .height = args->cell->height, .x = args->x + args->cell->left,
                   .y = args->y - args->cell->top, .clip = args->clip);
    }
}

float window_text_draw(const GlyphsFaceSizeCfg *args)
{
    float x = args->x_f32;
    const int exact = args->pitch > 0.0f;
    unsigned long long at = 0ULL;
    while (at < args->length)
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character = EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = args->text,
                                                  .size = args->length, .at = at, .length = &consumed);
        at += (consumed != 0ULL) ? consumed : 1ULL;
        // A glyph at an exact size stands on the whole pixel at or left of its pen. Its phase draws the rest to a
        // quarter of a pixel. A glyph at a whole size stands on the nearest whole pixel
        const float whole = exact ? arith_floor_f32(x) : arith_round_f32(x);
        // the share of a pixel past the whole one, in quarters, is below 4
        const unsigned int phase = exact ? ((unsigned int)((x - whole) * 4.0f) & 3u) : 0u;
        float advance = 0.0f;
        const GlyphCell *const cell =
            EMBED_CALL(glyphs_face_character.glyph_cell, GlyphsFaceLetterCfg, .glyphs = args->glyphs,
                       .face = args->face, .character = character, .size = args->size, .color = args->color,
                       .advance = &advance, .pitch = args->pitch, .phase = phase);
        if (cell != NULL)
        {
            // a pixel's place is far inside what an int represents
            EMBED_CALL(glyphs_raster.glyph_cell_layout, GlyphsRasterCfg, .raster = args->raster, .cell = cell,
                       .x = (int)whole, .y = args->y, .clip = args->clip);
        }
        x += advance;
    }
    return x;
}

// The advance of `character` in `face` at `size` pixels. The table of the font gives it, and thus a text that no one
// draws makes no mask. The advance of a pen face comes with its glyph
static float glyphs_advance(Glyphs *glyphs, unsigned int face, unsigned int character, unsigned int size)
{
    unsigned int had = 0u;
    unsigned int glyph = 0u;
    glyphs_found(glyphs, face, character, &had, &glyph);
    float advance = 0.0f;
    if (had >= FACE_PEN)
    {
        (void)glyphs_pen_masked(
            &(GlyphsCtx){.glyphs = glyphs, .face = had, .character = character, .size = size, .advance = &advance});
        return advance;
    }
    const Font *const font = &glyphs->face[had];
    // a size in pixels is far inside what a float holds whole
    return EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = font, .glyph = glyph) *
           ((float)size / font->units);
}

float window_text_width(const GlyphsFaceSizeCfg *args)
{
    float width = 0.0f;
    unsigned long long at = 0ULL;
    while (at < args->length)
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character = EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = args->text,
                                                  .size = args->length, .at = at, .length = &consumed);
        at += (consumed != 0ULL) ? consumed : 1ULL;
        width += glyphs_advance(args->glyphs, args->face, character, args->size);
    }
    return width;
}
