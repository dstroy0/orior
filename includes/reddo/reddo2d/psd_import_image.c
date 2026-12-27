// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_import_image.c: the image of a layer of a PSD file, or of a group with `merge`. Its layers draw one after the
// other onto a raster of the part of the file that they cover. The colors carry their alpha up to the last step.
//
// What clips onto a layer, and each `overlay` over it, draws on the colors of the layer as if they had no alpha. The
// layer then gets its alpha back. Thus each blend mode mixes with the whole color, as in Photoshop
#include "psd_import_internal.h"

#include "../../base/arith/arith.h"
#include "../../formats/psd/psd.h"
#include "../../graphics/compositor/compositor.h"
#include "../../graphics/raster/raster_resampled.h"
#include "../../graphics/raster/raster_straight.h"
#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"
#include "png_art.h"

_Static_assert((PSD_NORMAL == COMPOSITOR_NORMAL) && (PSD_ADDITIVE == COMPOSITOR_ADDITIVE) &&
                   (PSD_MULTIPLY == COMPOSITOR_MULTIPLY) && (PSD_SCREEN == COMPOSITOR_SCREEN),
               "psd_import_image.c: the blends of a PSD must have the numbers of the compositor");

// the turn of a circle in degrees, and the part of a pixel that a turned side can pass by the rounding of its sine
#define PSD_HALF_TURN 180.0
#define PSD_TURN_LEAST 0.001

// a raster on the image of the file: its place there, and its pixels
typedef struct
{
    PsdReadRect place;
    Raster raster;
} PsdSheet;

static int psd_within(const PsdImport *import, unsigned int record, unsigned int within)
{
    return EMBED_CALL(reddo2d_psd_layers.inside, Reddo2dPsdLayersCfg, .records_read = import->records, .record = record,
                      .within = within);
}

static int psd_tagged(const PsdImport *import, unsigned int record, unsigned int tag)
{
    return (import->records[record].tags & (1u << tag)) != 0u;
}

// the part that `one` and `other` share, with a side of 0 where they share none
static PsdReadRect psd_rect_met(PsdReadRect one, PsdReadRect other)
{
    // each side is under PSD_READ_SIDE_MAX, and each sum fits a long long
    const long long left = (one.left > other.left) ? one.left : other.left;
    const long long top = (one.top > other.top) ? one.top : other.top;
    const long long one_right = (long long)one.left + one.width;
    const long long other_right = (long long)other.left + other.width;
    const long long one_foot = (long long)one.top + one.height;
    const long long other_foot = (long long)other.top + other.height;
    const long long width = ((one_right < other_right) ? one_right : other_right) - left;
    const long long height = ((one_foot < other_foot) ? one_foot : other_foot) - top;
    const int meets = (width > 0) && (height > 0);
    // the shared part is inside each of the two, and its numbers fit those of a rectangle
    return meets ? (PsdReadRect){(int)left, (int)top, (unsigned int)width, (unsigned int)height}
                 : (PsdReadRect){one.left, one.top, 0u, 0u};
}

// the least rectangle round both, where one with a side of 0 counts for nothing
static PsdReadRect psd_rect_joined(PsdReadRect one, PsdReadRect other)
{
    if ((one.width == 0u) || (one.height == 0u))
    {
        return other;
    }
    if ((other.width == 0u) || (other.height == 0u))
    {
        return one;
    }
    const long long left = (one.left < other.left) ? one.left : other.left;
    const long long top = (one.top < other.top) ? one.top : other.top;
    const long long one_right = (long long)one.left + one.width;
    const long long other_right = (long long)other.left + other.width;
    const long long one_foot = (long long)one.top + one.height;
    const long long other_foot = (long long)other.top + other.height;
    // both are inside the image of the file, and so is the rectangle round them
    return (PsdReadRect){(int)left, (int)top,
                         (unsigned int)(((one_right > other_right) ? one_right : other_right) - left),
                         (unsigned int)(((one_foot > other_foot) ? one_foot : other_foot) - top)};
}

// the whole image of the file
static PsdReadRect psd_canvas(const PsdImport *import)
{
    return (PsdReadRect){0, 0, import->file.width, import->file.height};
}

// A clear raster of `width` by `height` from the owner of the import. The answer is REDDO2D_READ, REDDO2D_RANGE for
// more pixels than an image of the art has, or REDDO2D_NO_CELL
static unsigned int psd_raster_taken(const PsdImport *import, unsigned long long width, unsigned long long height,
                                     Raster *raster)
{
    *raster = (Raster){0};
    if ((width * height) > REDDO2D_PNG_PIXELS)
    {
        return REDDO2D_RANGE;
    }
    // the pixels are REDDO2D_PNG_PIXELS at most, and so each side and the bytes fit their types
    const embed_word bytes = (embed_word)(width * height) * EMBED_SIZEOF(Color);
    raster->width = (unsigned int)width;
    raster->height = (unsigned int)height;
    raster->pixels = g_platform_guard->temporary_buf_alloc(bytes, import->args->owner);
    if (raster->pixels == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = raster->pixels, .val = 0, .bytes = bytes);
    return REDDO2D_READ;
}

static void psd_raster_given(const PsdImport *import, Raster *raster)
{
    if (raster->pixels != EMBED_NULL)
    {
        g_platform_guard->buf_release(raster->pixels, import->args->owner);
        raster->pixels = EMBED_NULL;
    }
}

// The pixels of the record `at` with its place into `sheet`. Their colors carry their alpha. A record with no pixel
// gives a raster with none
static unsigned int psd_layer_read(const PsdImport *import, unsigned int at, PsdSheet *sheet)
{
    const PsdReadLayer *const layer = &import->layers[at];
    sheet->place = layer->place;
    sheet->raster = (Raster){0};
    if ((layer->place.width == 0u) || (layer->place.height == 0u))
    {
        return REDDO2D_READ;
    }
    unsigned int answer = psd_raster_taken(import, layer->place.width, layer->place.height, &sheet->raster);
    // the room of the layer serves the mask of each group round it too
    unsigned long long room = 0ULL;
    for (unsigned int own = at; own != REDDO2D_NONE; own = import->records[own].parent)
    {
        const unsigned long long needs = EMBED_CALL(psd_read.room, PsdReadCfg, .layer_read = &import->layers[own]);
        room = (needs > room) ? needs : room;
    }
    unsigned char *plane = EMBED_NULL;
    if (answer == REDDO2D_READ)
    {
        answer = (room > REDDO2D_FILE_BYTES) ? REDDO2D_RANGE : REDDO2D_READ;
    }
    if (answer == REDDO2D_READ)
    {
        // the room is REDDO2D_FILE_BYTES at most, which a size holds
        plane = g_platform_guard->temporary_buf_alloc((embed_word)room, import->args->owner);
        answer = (plane != EMBED_NULL) ? REDDO2D_READ : REDDO2D_NO_CELL;
    }
    if (answer == REDDO2D_READ)
    {
        unsigned int read = EMBED_CALL(psd_read.pixels, PsdReadCfg, .file_read = &import->file, .layer_read = layer,
                                       .raster = &sheet->raster, .room = plane, .room_bytes = room);
        unsigned int group = import->records[at].parent;
        while ((read == PSD_READ_WHOLE) && (group != REDDO2D_NONE))
        {
            read = EMBED_CALL(psd_read.masked, PsdReadCfg, .file_read = &import->file,
                              .layer_read = &import->layers[group], .place_read = &layer->place,
                              .raster = &sheet->raster, .room = plane, .room_bytes = room);
            group = import->records[group].parent;
        }
        answer = (read == PSD_READ_WHOLE) ? REDDO2D_READ : REDDO2D_MARKUP;
    }
    if (plane != EMBED_NULL)
    {
        g_platform_guard->buf_release(plane, import->args->owner);
    }
    const unsigned long long count = (unsigned long long)sheet->raster.width * sheet->raster.height;
    for (unsigned long long pixel = 0ULL; (answer == REDDO2D_READ) && (pixel < count); pixel += 1ULL)
    {
        sheet->raster.pixels[pixel] = raster_premultiplied(sheet->raster.pixels[pixel]);
    }
    return answer;
}

// `from` blended onto `to` by `mode`, with the share `light` of its colors and its alpha. Only the part inside `to`
// draws
static void psd_sheet_blended(PsdSheet *to, const PsdSheet *from, Color light, unsigned int mode)
{
    const PsdReadRect met = psd_rect_met(to->place, from->place);
    if (from->raster.pixels == EMBED_NULL)
    {
        return;
    }
    for (unsigned int row = 0u; row < met.height; row += 1u)
    {
        // the shared part is inside both places, and thus no difference is below 0
        const embed_word target = ((embed_word)(met.top - to->place.top) + row) * to->raster.width;
        const embed_word source = ((embed_word)(met.top - from->place.top) + row) * from->raster.width;
        EMBED_CALL(compositor_blend.row, CompositorBlendCfg,
                   .target = to->raster.pixels + target + (embed_word)(met.left - to->place.left),
                   .source = from->raster.pixels + source + (embed_word)(met.left - from->place.left),
                   .count = met.width, .light = light, .dark = 0u, .mode = mode);
    }
}

// The opacity of the record `at` with that of each group round it, as a color with that share in each of its bytes
static Color psd_opacity(const PsdImport *import, unsigned int at)
{
    float share = 1.0f;
    for (unsigned int own = at; own != REDDO2D_NONE; own = import->records[own].parent)
    {
        // an opacity goes from 0 to 255
        share *= (float)import->layers[own].opacity / 255.0f;
    }
    // the share is from 0 to 1, and the product from 0 to 255
    return (Color)arith_round_f32(share * 255.0f) * 0x01010101u;
}

// 1 where the record `over` draws onto the layer `at`: it clips onto that layer or a group round it, or it is an
// `overlay` over it
static int psd_atop(const PsdImport *import, unsigned int at, unsigned int over)
{
    const Reddo2dPsdRecord *const record = &import->records[over];
    if (record->out != 0u)
    {
        return 0;
    }
    return ((record->base != REDDO2D_NONE) && psd_within(import, at, record->base)) ||
           (psd_tagged(import, over, REDDO2D_PSD_OVERLAY) && !psd_within(import, at, over));
}

// The layers of the record `over` blended onto `sheet`, whose colors have no alpha
static unsigned int psd_atop_drawn(const PsdImport *import, unsigned int over, PsdSheet *sheet)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (at <= over) && (answer == REDDO2D_READ); at += 1u)
    {
        if ((import->layers[at].kind != PSD_READ_LAYER) || (import->records[at].out != 0u) ||
            !psd_within(import, at, over))
        {
            continue;
        }
        PsdSheet own;
        answer = psd_layer_read(import, at, &own);
        if (answer == REDDO2D_READ)
        {
            psd_sheet_blended(sheet, &own, psd_opacity(import, at), import->layers[at].blend);
        }
        psd_raster_given(import, &own.raster);
    }
    return answer;
}

// The layer `at` drawn onto `sheet`, a clear one, with all that draws onto the layer
static unsigned int psd_layer_drawn(const PsdImport *import, unsigned int at, PsdSheet *sheet)
{
    PsdSheet own;
    unsigned int answer = psd_layer_read(import, at, &own);
    if (answer == REDDO2D_READ)
    {
        psd_sheet_blended(sheet, &own, psd_opacity(import, at), COMPOSITOR_NORMAL);
    }
    psd_raster_given(import, &own.raster);
    unsigned int first = at + 1u;
    while ((first < import->file.layers) && !psd_atop(import, at, first))
    {
        first += 1u;
    }
    if ((answer != REDDO2D_READ) || (first >= import->file.layers))
    {
        return answer;
    }
    Raster before;
    answer = psd_raster_taken(import, sheet->raster.width, sheet->raster.height, &before);
    const unsigned long long count = (unsigned long long)sheet->raster.width * sheet->raster.height;
    for (unsigned long long pixel = 0ULL; (answer == REDDO2D_READ) && (pixel < count); pixel += 1ULL)
    {
        before.pixels[pixel] = sheet->raster.pixels[pixel];
        sheet->raster.pixels[pixel] = raster_straight(sheet->raster.pixels[pixel]) | 0xff000000u;
    }
    for (unsigned int over = first; (answer == REDDO2D_READ) && (over < import->file.layers); over += 1u)
    {
        answer = psd_atop(import, at, over) ? psd_atop_drawn(import, over, sheet) : REDDO2D_READ;
    }
    for (unsigned long long pixel = 0ULL; (answer == REDDO2D_READ) && (pixel < count); pixel += 1ULL)
    {
        const Color color = (sheet->raster.pixels[pixel] & 0x00ffffffu) | (before.pixels[pixel] & 0xff000000u);
        sheet->raster.pixels[pixel] = raster_premultiplied(color);
    }
    psd_raster_given(import, &before);
    return answer;
}

// 1 where the layer `at` draws in the image of the record `record`. It is that layer, or it stands in that group. No
// record between the two draws elsewhere
static int psd_drawn_in(const PsdImport *import, unsigned int at, unsigned int record)
{
    if ((import->layers[at].kind != PSD_READ_LAYER) || (import->records[at].out != 0u))
    {
        return 0;
    }
    unsigned int own = at;
    while ((own != REDDO2D_NONE) && (own != record) && (import->records[own].base == REDDO2D_NONE) &&
           !psd_tagged(import, own, REDDO2D_PSD_OVERLAY) && !psd_tagged(import, own, REDDO2D_PSD_ORIGIN))
    {
        own = import->records[own].parent;
    }
    return own == record;
}

// the image of the record `record` drawn into `sheet`, whose place is the part of the file that its layers cover
static unsigned int psd_record_drawn(const PsdImport *import, unsigned int record, PsdSheet *sheet)
{
    const PsdReadRect canvas = psd_canvas(import);
    unsigned int layers = 0u;
    sheet->place = (PsdReadRect){0, 0, 0u, 0u};
    sheet->raster = (Raster){0};
    for (unsigned int at = 0u; at <= record; at += 1u)
    {
        if (psd_drawn_in(import, at, record))
        {
            sheet->place = psd_rect_joined(sheet->place, psd_rect_met(import->layers[at].place, canvas));
            layers += 1u;
        }
    }
    if ((sheet->place.width == 0u) || (sheet->place.height == 0u))
    {
        return REDDO2D_READ;
    }
    unsigned int answer = psd_raster_taken(import, sheet->place.width, sheet->place.height, &sheet->raster);
    for (unsigned int at = 0u; (at <= record) && (answer == REDDO2D_READ); at += 1u)
    {
        if (!psd_drawn_in(import, at, record))
        {
            continue;
        }
        if (layers == 1u)
        {
            answer = psd_layer_drawn(import, at, sheet);
            continue;
        }
        PsdSheet own = {.place = psd_rect_met(import->layers[at].place, canvas)};
        if ((own.place.width == 0u) || (own.place.height == 0u))
        {
            continue;
        }
        answer = psd_raster_taken(import, own.place.width, own.place.height, &own.raster);
        answer = (answer == REDDO2D_READ) ? psd_layer_drawn(import, at, &own) : answer;
        if (answer == REDDO2D_READ)
        {
            psd_sheet_blended(sheet, &own, 0xffffffffu, import->layers[at].blend);
        }
        psd_raster_given(import, &own.raster);
    }
    return answer;
}

// the box of the pixels of `sheet` that are not clear, on the image of the file
static PsdReadRect psd_pixels_box(const PsdSheet *sheet)
{
    const embed_word bytes = (embed_word)sheet->raster.width * EMBED_SIZEOF(Color);
    PsdReadRect box = {sheet->place.left, sheet->place.top, 0u, 0u};
    for (unsigned int row = 0u; row < sheet->raster.height; row += 1u)
    {
        const Color *const line = sheet->raster.pixels + ((embed_word)row * sheet->raster.width);
        const embed_word before =
            EMBED_CALL(memor.run, MemoriaCfg, .src = line, .val = 0, .bytes = bytes) / EMBED_SIZEOF(Color);
        if (before == sheet->raster.width)
        {
            continue;
        }
        const embed_word after =
            EMBED_CALL(memor.run_last, MemoriaCfg, .src = line, .val = 0, .bytes = bytes) / EMBED_SIZEOF(Color);
        // the counts are the width of the raster at most, which fits an int
        const PsdReadRect own = {sheet->place.left + (int)before, sheet->place.top + (int)row,
                                 sheet->raster.width - (unsigned int)(before + after), 1u};
        box = psd_rect_joined(box, own);
    }
    return box;
}

// the part of the image of the file that the image `image` keeps, by its trim
static PsdReadRect psd_kept(const PsdImport *import, const Reddo2dPsdImage *image, const PsdSheet *sheet)
{
    const PsdReadLayer *const layer = &import->layers[image->record];
    const unsigned int own =
        (import->args->settings_read->trim != 0u) ? REDDO2D_PSD_TRIM_PIXELS : REDDO2D_PSD_TRIM_CANVAS;
    const int masked = (image->trim == REDDO2D_PSD_TRIM_MASK) && (layer->masked != 0u);
    // with no mask, the tag counts for nothing
    const unsigned int trim =
        ((image->trim == REDDO2D_PSD_TRIM_IMPORT) || (image->trim == REDDO2D_PSD_TRIM_MASK)) ? own : image->trim;
    if (masked)
    {
        return psd_rect_met(layer->mask, psd_canvas(import));
    }
    return (trim == REDDO2D_PSD_TRIM_CANVAS) ? psd_canvas(import) : psd_pixels_box(sheet);
}

// The raster `raster` at `scale` in its place, with a side of 1 pixel at least
static unsigned int psd_scaled(const PsdImport *import, double scale, Raster *raster)
{
    const double width = arith_max(arith_round((double)raster->width * scale), 1.0);
    const double height = arith_max(arith_round((double)raster->height * scale), 1.0);
    if ((scale == 1.0) || (raster->pixels == EMBED_NULL))
    {
        return REDDO2D_READ;
    }
    if ((width * height) > (double)REDDO2D_PNG_PIXELS)
    {
        return REDDO2D_RANGE;
    }
    Raster target;
    // both sides are 1 to REDDO2D_PNG_PIXELS, as the line above checks
    unsigned int answer = psd_raster_taken(import, (unsigned long long)width, (unsigned long long)height, &target);
    if ((answer == REDDO2D_READ) && (EMBED_CALL(raster_resample.put, RasterResampledCfg, .target = &target,
                                                .source = raster, .way = RASTER_RESAMPLED_AUTO) == 0u))
    {
        answer = REDDO2D_RANGE;
    }
    if (answer != REDDO2D_READ)
    {
        psd_raster_given(import, &target);
        return answer;
    }
    psd_raster_given(import, raster);
    *raster = target;
    return REDDO2D_READ;
}

// The raster `raster` turned by `degrees` with the clock, with `pad` clear pixels round it, in its place
static unsigned int psd_turned(const PsdImport *import, double degrees, unsigned int pad, Raster *raster)
{
    if ((degrees == 0.0) && (pad == 0u))
    {
        return REDDO2D_READ;
    }
    const double turn = degrees * ARITH_PI / PSD_HALF_TURN;
    const double across = arith_cos(turn);
    const double down = arith_sin(turn);
    const double wide = (double)raster->width;
    const double high = (double)raster->height;
    const double width = arith_ceil((arith_abs(wide * across) + arith_abs(high * down)) - PSD_TURN_LEAST);
    const double height = arith_ceil((arith_abs(wide * down) + arith_abs(high * across)) - PSD_TURN_LEAST);
    Raster target;
    // each side is under twice the pixels of an image, and the take below checks their product
    const unsigned int answer = psd_raster_taken(import, (unsigned long long)width + (2ULL * pad),
                                                 (unsigned long long)height + (2ULL * pad), &target);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    static const float s_uvs[8] = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f};
    static const embed_u32 s_triangles[6] = {0u, 1u, 2u, 0u, 2u, 3u};
    float positions[8];
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const double x = ((double)s_uvs[2u * corner] - 0.5) * wide;
        const double y = ((double)s_uvs[(2u * corner) + 1u] - 0.5) * high;
        // a place on the target is far inside a float
        positions[2u * corner] = (float)((x * across) - (y * down) + (0.5 * (double)target.width));
        positions[(2u * corner) + 1u] = (float)((x * down) + (y * across) + (0.5 * (double)target.height));
    }
    (void)EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &target, .source = raster,
                     .positions = positions, .uvs = s_uvs, .triangles = s_triangles, .vertices = 4u, .count = 6u,
                     .linear = degrees != 0.0, .premultiplied = 1);
    psd_raster_given(import, raster);
    *raster = target;
    return REDDO2D_READ;
}

unsigned int psd_image_drawn(PsdImport *import, unsigned int at, Raster *raster_out)
{
    const Reddo2dPsdImage *const image = &import->set.images[at];
    const Reddo2dPsdSettings *const settings = import->args->settings_read;
    PsdPlaced *const placed = &import->placed[at];
    *placed = (PsdPlaced){0};
    *raster_out = (Raster){0};
    PsdSheet sheet;
    unsigned int answer = psd_record_drawn(import, image->record, &sheet);
    PsdSheet kept = {.place = {0, 0, 0u, 0u}};
    if ((answer == REDDO2D_READ) && (sheet.raster.pixels != EMBED_NULL))
    {
        kept.place = psd_kept(import, image, &sheet);
    }
    if ((kept.place.width != 0u) && (kept.place.height != 0u))
    {
        answer = psd_raster_taken(import, kept.place.width, kept.place.height, &kept.raster);
        if (answer == REDDO2D_READ)
        {
            psd_sheet_blended(&kept, &sheet, 0xffffffffu, COMPOSITOR_NORMAL);
        }
    }
    psd_raster_given(import, &sheet.raster);
    const double scale = (double)settings->scale * (double)image->scale;
    // a padding of the file is not below 0 where it counts
    const unsigned int pad = (image->pad < 0) ? settings->pad : (unsigned int)image->pad;
    if ((answer == REDDO2D_READ) && (kept.raster.pixels != EMBED_NULL))
    {
        answer = psd_scaled(import, scale, &kept.raster);
        answer = (answer == REDDO2D_READ) ? psd_turned(import, (double)image->rotate, pad, &kept.raster) : answer;
    }
    if ((answer != REDDO2D_READ) || (kept.raster.pixels == EMBED_NULL))
    {
        psd_raster_given(import, &kept.raster);
        return answer;
    }
    const unsigned long long count = (unsigned long long)kept.raster.width * kept.raster.height;
    for (unsigned long long pixel = 0ULL; pixel < count; pixel += 1ULL)
    {
        kept.raster.pixels[pixel] = raster_straight(kept.raster.pixels[pixel]);
    }
    placed->width = kept.raster.width;
    placed->height = kept.raster.height;
    placed->x =
        ((double)kept.place.left + (0.5 * (double)kept.place.width) - import->origin[0]) * (double)settings->scale;
    placed->y =
        ((double)kept.place.top + (0.5 * (double)kept.place.height) - import->origin[1]) * (double)settings->scale;
    *raster_out = kept.raster;
    return REDDO2D_READ;
}
