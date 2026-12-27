// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// icons.c: the icons as the page's icons module draws them. Each path is in the path language of SVG, and its dots
// are circles. The read of includes/graphics/vector cuts a path into short lines.
//
// The draw puts a capsule on each line. A pixel within half the line's width of it takes the cover of the distance
// left to its edge. The cover of a pixel is the max that any capsule gives it. Thus the line has round ends and joins.
// A dot is a capsule of no length. The draw of the cog starts from its teeth
#include "icons.h"
#include "embed_types.h"
#include "palette.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../base/arith/arith.h"
#include "../graphics/vector/vector.h"
#include "block.h"

// The pen that draws a path. It holds:
//   - the cover that it draws into, floats of 0 to 1 a pixel of the square, and the side of the square.
//   - the pixels of a unit, and the units where the box of the shape starts.
//   - the pixels from the top left of the square to the box.
//   - the half width of the line in pixels.
typedef struct
{
    float *cover;
    unsigned int side;
    float scale;
    float left;
    float top;
    float pad_x;
    float pad_y;
    float radius;
} Pen;

// The points and the contours of the outline of an icon at most. The longest path of an icon, the eye at its largest
// size, cuts into far fewer points
#define ICONS_POINTS 8192u
#define ICONS_CONTOURS 128u
// the bytes of the path of an icon at most
#define ICONS_PATH_BYTES 65536u
// the bytes of the name of an icon at most
#define ICONS_NAME 32u

// The outline that the pen draws now, and the work of its fill. One icon draws at a time, as the work parts of the
// block hold the cover of one icon
// The icon cache of the program. Each call of this file reads and writes it.
static Icons s_icons;
static VectorPoint s_points[ICONS_POINTS];
static unsigned int s_ends[ICONS_CONTOURS];
static unsigned char s_closed[ICONS_CONTOURS];
static VectorFillWork s_fill_work[ICONS_POINTS];
static VectorFillWork s_fill_scratch[ICONS_POINTS];

typedef struct
{
    const Pen *pen_read;
    float x;
    float y;
    const char *d;
    const char *name;
    unsigned int *index;
    const IconShape *shape;
    unsigned int size;
    float stroke;
    RasterMask *mask_bits;
    VectorOutline *outline;
    float *cover;
    unsigned int width;
    unsigned int height;
} IconsCtx;

// a place in units as pixels of the square across and down
EMBED_INLINE float pen_px(const IconsCtx *args)
{
    return ((args->x - args->pen_read->left) * args->pen_read->scale) + args->pen_read->pad_x;
}

EMBED_INLINE float pen_py(const IconsCtx *args)
{
    return ((args->y - args->pen_read->top) * args->pen_read->scale) + args->pen_read->pad_y;
}

// the outline of the icon, with no point and no contour
EMBED_INLINE VectorOutline icons_outline_empty(void)
{
    VectorOutline outline;
    outline.points = s_points;
    outline.points_room = ICONS_POINTS;
    outline.points_count = 0u;
    outline.ends = s_ends;
    outline.closed = s_closed;
    outline.contours_room = ICONS_CONTOURS;
    outline.contours_count = 0u;
    return outline;
}

// each point of `outline`, in the units of the shape, moved to its pixel of the square
EMBED_INLINE void icons_outline_placed(const IconsCtx *args)
{
    for (unsigned int at = 0u; at < args->outline->points_count; at += 1u)
    {
        VectorPoint *const point = &args->outline->points[at];
        const float x = EMBED_CALL(pen_px, IconsCtx, .pen_read = args->pen_read, .x = point->x);
        const float y = EMBED_CALL(pen_py, IconsCtx, .pen_read = args->pen_read, .y = point->y);
        point->x = x;
        point->y = y;
    }
}

// the path `d` read into `outline` in the pixels of the square. A path that the read refuses keeps each part before
// the refusal
EMBED_INLINE void icons_path_read(const IconsCtx *args)
{
    // a path of an icon is far shorter than an unsigned int counts
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = args->d, .cap = ICONS_PATH_BYTES});
    (void)EMBED_CALL(vector_path.read, VectorCfg, .text = args->d, .length = length, .pixels = args->pen_read->scale,
                     .outline = args->outline);
    EMBED_CALL(icons_outline_placed, IconsCtx, .pen_read = args->pen_read, .outline = args->outline);
}

// each line of each contour of `outline` drawn by the round pen, the half width of the line of the pen from it
EMBED_INLINE void icons_outline_stroked(const IconsCtx *args)
{
    const Pen *const pen = args->pen_read;
    unsigned int first = 0u;
    for (unsigned int contour = 0u; contour < args->outline->contours_count; contour += 1u)
    {
        const unsigned int end = args->outline->ends[contour];
        for (unsigned int at = first + 1u; at < end; at += 1u)
        {
            const VectorPoint *const from = &args->outline->points[at - 1u];
            const VectorPoint *const to = &args->outline->points[at];
            EMBED_CALL(vector_cover.capsule, VectorCfg, .cover = pen->cover, .width = pen->side, .height = pen->side,
                       .x0 = from->x, .y0 = from->y, .x1 = to->x, .y1 = to->y, .radius = pen->radius);
        }
        first = end;
    }
}

// The outline `outline` filled on `cover`, `width` by `height`, by the rule nonzero. The row counts lie in the work
// part of the block for a fill, one fill at a time
EMBED_INLINE void icons_outline_filled(const IconsCtx *args)
{
    unsigned char *const counts =
        EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_FILL_WORK, .bytes = args->width);
    if (counts == EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(vector_cover.fill, VectorCfg, .outline_read = args->outline, .rule = VECTOR_NONZERO,
               .cover = args->cover, .width = args->width, .height = args->height, .counts = counts,
               .work = s_fill_work, .scratch = s_fill_scratch);
}

void icons_polygon_fill(const IconsCoverCfg *args)
{
    if (args->corners < 3u)
    {
        return;
    }
    VectorOutline outline = icons_outline_empty();
    const unsigned int saved = (args->corners < ICONS_POINTS) ? args->corners : ICONS_POINTS;
    for (unsigned int at = 0u; at < saved; at += 1u)
    {
        s_points[at].x = args->corner[at * 2u];
        s_points[at].y = args->corner[(at * 2u) + 1u];
    }
    outline.points_count = saved;
    s_ends[0] = saved;
    s_closed[0] = 1u;
    outline.contours_count = 1u;
    EMBED_CALL(icons_outline_filled, IconsCtx, .outline = &outline, .cover = args->cover, .width = args->width,
               .height = args->height);
}

// The cog drawn: eight teeth around a wheel, each tooth's top a little narrower than its root. The outline holds the
// corners of the teeth, in units, and their line back to the first
EMBED_INLINE void pen_cog(const IconsCtx *args)
{
    const float outer = 6.6f;
    const float inner = 4.9f;
    const float step = (2.0f * 3.14159265f) / 8.0f;
    VectorOutline *const outline = args->outline;
    const unsigned int first = outline->points_count;
    for (unsigned int tooth = 0u; tooth < 8u; tooth += 1u)
    {
        const float middle = (float)tooth * step;
        const float turns[4] = {middle - (step * 0.32f), middle - (step * 0.18f), middle + (step * 0.18f),
                                middle + (step * 0.32f)};
        const float radii[4] = {inner, outer, outer, inner};
        for (unsigned int corner = 0u; corner < 4u; corner += 1u)
        {
            outline->points[outline->points_count].x = 8.0f + (radii[corner] * arith_cos_f32(turns[corner]));
            outline->points[outline->points_count].y = 8.0f + (radii[corner] * arith_sin_f32(turns[corner]));
            outline->points_count += 1u;
        }
    }
    outline->points[outline->points_count] = outline->points[first];
    outline->points_count += 1u;
    outline->ends[outline->contours_count] = outline->points_count;
    outline->closed[outline->contours_count] = 1u;
    outline->contours_count += 1u;
    EMBED_CALL(icons_outline_placed, IconsCtx, .pen_read = args->pen_read, .outline = outline);
}

// the shape named `name`, or EMBED_NULL. The table is in the byte order of the names, and the search halves it
EMBED_INLINE const IconShape *icons_shape(const IconsCtx *args)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = ICONS_NAME);
    unsigned int low = 0u;
    unsigned int high = s_icons.shapes_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        // The compare goes to the end of the shorter name, its zero with it, since no zero stops it. The names differ
        // first at `apart`, and the bytes there give the order
        const embed_word other =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_icons.shapes[middle].name, .cap = ICONS_NAME);
        const embed_word reach = ((length < other) ? length : other) + 1u;
        const embed_word apart = EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = args->name,
                                            .other = s_icons.shapes[middle].name, .cap = reach);
        // Explicit casts read the two bytes as their code points
        const int order = (apart >= reach) ? 0
                                           : (int)(unsigned char)args->name[apart] -
                                                 (int)(unsigned char)s_icons.shapes[middle].name[apart];
        if (order == 0)
        {
            *args->index = middle;
            return &s_icons.shapes[middle];
        }
        if (order < 0)
        {
            high = middle;
        }
        else
        {
            low = middle + 1u;
        }
    }
    return EMBED_NULL;
}

int icon_exists(const IconsCfg *args)
{
    unsigned int index = 0u;
    return EMBED_CALL(icons_shape, IconsCtx, .name = args->name, .index = &index) != EMBED_NULL;
}

void icons_init(const IconsCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = &s_icons, .val = 0, .bytes = EMBED_SIZEOF(s_icons)});
    s_icons.shapes = args->shapes;
    s_icons.shapes_count = (args->shapes != EMBED_NULL) ? args->shapes_count : 0u;
    s_icons.ready = 1;
}

int icons_ready(const IconsCfg *args)
{
    (void)args;
    return s_icons.ready;
}

void icons_end(const IconsCfg *args)
{
    (void)args;
    for (unsigned int at = 0u; at < ICON_CACHE_ENTRIES; at += 1u)
    {
        if (s_icons.entry[at].used)
        {
            s_icons.entry[at].mask_bits.cover = EMBED_NULL;
            s_icons.entry[at].used = 0;
        }
    }
    s_icons.count = 0u;
    s_icons.ready = 0;
}

// the shape `index`, drawn at `size` with its line `stroke` wide into `mask`, with the cover in a cell of its own. The
// result is 1, or 0 where the call cannot take a cell
EMBED_INLINE int icons_draw(const IconsCtx *args)
{
    const unsigned long long pixels = (unsigned long long)args->size * args->size;
    // the coverage floats lie in the icons' work part of the block, one icon's at a time
    float *const floats = (float *)(void *)EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_ICON_WORK,
                                                      .bytes = pixels * EMBED_SIZEOF(*floats));
    // the cover comes from the covers ring of the block. The cache empties that ring before it as it fills
    unsigned char *const cover = EMBED_CALL(block_part.take, BlockPartCfg, .part = BLOCK_ICON_COVERS,
                                            .cursor = &s_icons.covers_used, .bytes = pixels);
    if ((floats == EMBED_NULL) || (cover == EMBED_NULL))
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = floats, .val = 0, .bytes = pixels * EMBED_SIZEOF(*floats)});
    Pen pen;
    memor.set(&(MemoriaCfg){.dst = &pen, .val = 0, .bytes = EMBED_SIZEOF(pen)});
    pen.cover = floats;
    pen.side = args->size;
    // a shape on its own box fits the square by the longer side of the box, centered along its shorter side. A shape
    // on no box of its own is on the square of the icon
    static const float s_square[4] = {0.0f, 0.0f, ICON_UNITS, ICON_UNITS};
    const float *const box = (args->shape->box != EMBED_NULL) ? args->shape->box : s_square;
    const float box_width = box[2];
    const float box_height = box[3];
    const float longer = (box_width > box_height) ? box_width : box_height;
    pen.scale = (float)args->size / longer;
    pen.left = box[0];
    pen.top = box[1];
    pen.pad_x = (longer - box_width) * pen.scale / 2.0f;
    pen.pad_y = (longer - box_height) * pen.scale / 2.0f;
    pen.radius = args->stroke / 2.0f;
    // each outline draws as the call makes it, and the next takes its room
    if (args->shape->cog)
    {
        VectorOutline cog = icons_outline_empty();
        EMBED_CALL(pen_cog, IconsCtx, .pen_read = &pen, .outline = &cog);
        EMBED_CALL(icons_outline_stroked, IconsCtx, .pen_read = &pen, .outline = &cog);
    }
    for (unsigned int part = 0u; part < ICONS_PATHS; part += 1u)
    {
        if (args->shape->path[part] != EMBED_NULL)
        {
            VectorOutline path = icons_outline_empty();
            EMBED_CALL(icons_path_read, IconsCtx, .pen_read = &pen, .d = args->shape->path[part], .outline = &path);
            EMBED_CALL(icons_outline_stroked, IconsCtx, .pen_read = &pen, .outline = &path);
        }
    }
    for (unsigned int dot = 0u; dot < args->shape->fills; dot += 1u)
    {
        const float *const fill = &args->shape->fill[dot * 3u];
        const float x = EMBED_CALL(pen_px, IconsCtx, .pen_read = &pen, .x = fill[0]);
        const float y = EMBED_CALL(pen_py, IconsCtx, .pen_read = &pen, .y = fill[1]);
        EMBED_CALL(vector_cover.capsule, VectorCfg, .cover = pen.cover, .width = pen.side, .height = pen.side, .x0 = x,
                   .y0 = y, .x1 = x, .y1 = y, .radius = fill[2] * pen.scale);
    }
    if (args->shape->filled != EMBED_NULL)
    {
        VectorOutline filled = icons_outline_empty();
        EMBED_CALL(icons_path_read, IconsCtx, .pen_read = &pen, .d = args->shape->filled, .outline = &filled);
        EMBED_CALL(icons_outline_filled, IconsCtx, .outline = &filled, .cover = pen.cover, .width = pen.side,
                   .height = pen.side);
    }
    for (unsigned long long at = 0ULL; at < pixels; at += 1ULL)
    {
        // a coverage from 0 to 1 by 255, rounded, is a byte
        cover[at] = (unsigned char)((floats[at] * 255.0f) + 0.5f);
    }
    args->mask_bits->width = args->size;
    args->mask_bits->height = args->size;
    args->mask_bits->left = 0;
    args->mask_bits->top = 0;
    args->mask_bits->cover = cover;
    return 1;
}

const RasterMask *icon_get(const IconsCfg *args)
{
    unsigned int size = args->size;
    float stroke = args->stroke;
    unsigned int index = 0u;
    const IconShape *const shape = EMBED_CALL(icons_shape, IconsCtx, .name = args->name, .index = &index);
    if ((shape == EMBED_NULL) || (size == 0u))
    {
        return EMBED_NULL;
    }
    for (unsigned int at = 0u; at < ICON_CACHE_ENTRIES; at += 1u)
    {
        const IconCacheEntry *const entry = &s_icons.entry[at];
        if (entry->used && (entry->icon == index) && (entry->size == size) && (entry->stroke == stroke))
        {
            return &entry->mask_bits;
        }
    }
    // where the cache is full of entries, or its covers ring has no room for this one, the call first empties it
    if ((s_icons.count >= ICON_CACHE_ENTRIES) || (s_icons.covers_used + ((unsigned long long)size * size) >
                                                  EMBED_CALL(window_block_size.raster_bytes, BlockSizeCfg)))
    {
        for (unsigned int at = 0u; at < ICON_CACHE_ENTRIES; at += 1u)
        {
            if (s_icons.entry[at].used)
            {
                s_icons.entry[at].mask_bits.cover = EMBED_NULL;
                s_icons.entry[at].used = 0;
            }
        }
        s_icons.count = 0u;
        s_icons.covers_used = 0ULL;
    }
    IconCacheEntry *const entry = &s_icons.entry[s_icons.count];
    if (!EMBED_CALL(icons_draw, IconsCtx, .shape = shape, .size = size, .stroke = stroke,
                    .mask_bits = &entry->mask_bits))
    {
        return EMBED_NULL;
    }
    entry->used = 1;
    entry->icon = index;
    entry->size = size;
    entry->stroke = stroke;
    s_icons.count += 1u;
    return &entry->mask_bits;
}
